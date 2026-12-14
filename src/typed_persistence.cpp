#include "psychology_internal.hpp"
#include "typed_persistence_internal.hpp"
#include "persistence_internal.hpp"
#include "procedural_origin_internal.hpp"

#include <algorithm>
#include <bit>

namespace corerpg::typed::detail {
namespace {

using Bytes = std::vector<std::uint8_t>;
enum Tag : std::uint8_t { boolean = 1, signed_integer, unsigned_integer, fixed, enumeration, reference, list };

constexpr std::size_t entity_width = 11;
constexpr std::size_t minimum_property_width = 12;

const ScalarSpec& element_spec(const PropertySpec& property) noexcept {
    if (const auto* scalar = std::get_if<ScalarSpec>(&property.value)) return *scalar;
    return std::get<CollectionSpec>(property.value).element;
}

std::size_t atom_size(const ScalarValue& value) noexcept {
    if (std::holds_alternative<BooleanValue>(value)) return 2;
    if (std::holds_alternative<EnumId>(value)) return 3;
    return 9;
}

void append_atom(Bytes& bytes, const ScalarSpec& spec, const ScalarValue& value) {
    const auto put = [&bytes](std::uint64_t bits, unsigned width) {
        corerpg::detail::append_integer(bytes, bits, width);
    };
    std::visit([&](const auto& atom) {
        using Atom = std::decay_t<decltype(atom)>;
        if constexpr (std::same_as<Atom, BooleanValue>) {
            put(boolean, 1); put(atom.value(), 1);
        } else if constexpr (std::same_as<Atom, SignedValue>) {
            put(signed_integer, 1); put(static_cast<std::uint64_t>(atom.amount.value()), 8);
        } else if constexpr (std::same_as<Atom, UnsignedValue>) {
            put(unsigned_integer, 1); put(atom.amount.value(), 8);
        } else if constexpr (std::same_as<Atom, FixedValue>) {
            put(fixed, 1); put(static_cast<std::uint64_t>(atom.raw.value()), 8);
        } else if constexpr (std::same_as<Atom, EnumId>) {
            const auto symbols = std::get<EnumSpec>(spec).symbols;
            const auto symbol = std::ranges::lower_bound(symbols, atom);
            put(enumeration, 1); put(static_cast<std::size_t>(symbol - symbols.begin()), 2);
        } else {
            put(reference, 1); put(atom.entity.value(), 8);
        }
    }, value);
}

struct Invalid { PersistenceStatus status; };

void require(bool ok, PersistenceStatus status = PersistenceStatus::invalid_typed_state) {
    if (!ok) throw Invalid{status};
}

class Reader {
public:
    explicit Reader(std::span<const std::uint8_t> data) noexcept : data_{data} {}
    std::size_t remaining() const noexcept { return data_.size(); }

    std::span<const std::uint8_t> take(std::size_t size) {
        require(size <= remaining(), PersistenceStatus::invalid_size);
        const auto prefix = data_.first(size);
        data_ = data_.subspan(size);
        return prefix;
    }

    std::uint64_t integer(unsigned width) {
        const auto bytes = take(width);
        std::uint64_t value = 0;
        for (unsigned i = 0; i < width; ++i) {
            value |= static_cast<std::uint64_t>(bytes[i]) << (8U * i);
        }
        return value;
    }

private:
    std::span<const std::uint8_t> data_;
};

ScalarValue read_atom(Reader& read, const ScalarSpec& spec, std::uint64_t tag) {
    return std::visit([&](const auto& schema) -> ScalarValue {
        using Spec = std::decay_t<decltype(schema)>;
        if constexpr (std::same_as<Spec, BooleanSpec>) {
            require(tag == boolean);
            const auto value = read.integer(1);
            require(value <= 1);
            return BooleanValue{value != 0};
        } else if constexpr (std::same_as<Spec, SignedSpec>) {
            require(tag == signed_integer);
            return SignedValue{SignedInteger{std::bit_cast<std::int64_t>(read.integer(8))}, schema.unit};
        } else if constexpr (std::same_as<Spec, UnsignedSpec>) {
            require(tag == unsigned_integer);
            return UnsignedValue{UnsignedInteger{read.integer(8)}, schema.unit};
        } else if constexpr (std::same_as<Spec, FixedSpec>) {
            require(tag == fixed);
            return FixedValue{SignedInteger{std::bit_cast<std::int64_t>(read.integer(8))}, schema.scale, schema.unit};
        } else if constexpr (std::same_as<Spec, EnumSpec>) {
            require(tag == enumeration);
            const auto symbol = static_cast<std::size_t>(read.integer(2));
            require(symbol < schema.symbols.size());
            return schema.symbols[symbol];
        } else {
            require(tag == reference);
            return ReferenceValue{EntityId{read.integer(8)}, schema.target};
        }
    }, spec);
}

void read_properties(Reader& read, State& state, std::size_t count) {
    RecordKey previous{};
    std::array<ScalarValue, SchemaLimits::max_collection_items> atoms;
    for (std::size_t i = 0; i < count; ++i) {
        const EntityId id{read.integer(8)};
        const auto rank = static_cast<std::size_t>(read.integer(2));
        const auto* entity = state.entity(id);
        require(entity != nullptr);
        const auto& type = *state.profile.schema.find_type(entity->type);
        require(rank < type.properties.size());
        const auto& spec = type.properties[rank];
        const RecordKey key{id, spec.id};
        require(previous < key);
        previous = key;

        const auto tag = read.integer(1);
        ValueView value;
        if (const auto* collection = std::get_if<CollectionSpec>(&spec.value)) {
            require(tag == list);
            const auto size = static_cast<std::size_t>(read.integer(2));
            require(size >= collection->min_count && size <= collection->max_count);
            require(size <= StateLimits::max_collection_items - state.collection_items,
                    PersistenceStatus::limit_exceeded);
            require(size <= read.remaining() / 2, PersistenceStatus::invalid_size);
            const auto range = std::span{atoms}.first(size);
            for (auto& atom : range) atom = read_atom(read, collection->element, read.integer(1));
            value = std::span<const ScalarValue>{range};
        } else {
            value = read_atom(read, std::get<ScalarSpec>(spec.value), tag);
        }
        require(set_property(state, id, spec, value) == StateStatus::ok);
    }
}

} // namespace

std::size_t encoded_property_size(const StoredValue& value) noexcept {
    constexpr std::size_t key_width = 10;
    if (const auto* scalar = std::get_if<ScalarValue>(&value)) return key_width + atom_size(*scalar);
    const auto& collection = *std::get<std::shared_ptr<const Collection>>(value);
    // The schema gives the whole collection a single scalar type and width.
    return key_width + 3 + (collection.empty() ? 0 : collection.size() * atom_size(collection.front()));
}

std::size_t encoded_state_size(const State& state) noexcept {
    return typed_header_size + state.descriptor->size() + entity_width * state.entities.size() + state.property_bytes;
}

bool fits_save_budget(const State& state) noexcept {
    if (state.psychology && !state.psychology->fits(state)) return false;
    const auto ceilings = archive_ceilings(state.profile.save_budget.storage);
    const auto maximum = std::min({state.profile.save_budget.limits.max_bytes, ceilings.root_bytes,
        static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max())});
    if (state.save_base_bytes == 0 || state.save_base_bytes > maximum) return false;
    const auto typed_bytes = encoded_state_size(state);
    const auto procedural_bytes = procedural_size(state);
    const auto available = maximum - state.save_base_bytes;
    return typed_bytes <= ceilings.typed_bytes && typed_bytes <= available &&
        procedural_bytes <= ceilings.origin_bytes && procedural_bytes <= available - typed_bytes;
}

void append_state(Bytes& bytes, const State& state) {
    const auto put = [&bytes](std::uint64_t value, unsigned width) {
        corerpg::detail::append_integer(bytes, value, width);
    };
    const auto& profile = state.profile;
    bytes.insert(bytes.end(), profile.campaign.begin(), profile.campaign.end());
    put(profile.validator_id, 8);
    put(profile.validator_version, 4);
    put(profile.schema.fingerprint(), 8);
    put(state.descriptor->size(), 4);
    put(state.entities.size(), 4);
    put(state.properties.size(), 4);
    bytes.insert(bytes.end(), state.descriptor->begin(), state.descriptor->end());
    const auto types = profile.schema.schema().types;
    for (const auto& entity : state.entities) {
        const auto* type = profile.schema.find_type(entity.type);
        put(entity.id.value(), 8);
        put(static_cast<std::size_t>(type - types.data()), 2);
        put(static_cast<std::uint8_t>(entity.lifecycle), 1);
    }
    for (const auto& record : state.properties) {
        const auto [id, property] = record.key;
        const auto type = state.entity(id)->type;
        const auto* spec = profile.schema.find_property({type, property});
        const auto fields = profile.schema.find_type(type)->properties;
        put(id.value(), 8);
        put(static_cast<std::size_t>(spec - fields.data()), 2);
        if (const auto* scalar = std::get_if<ScalarValue>(&record.value)) {
            append_atom(bytes, element_spec(*spec), *scalar);
        } else {
            const auto& collection = *std::get<std::shared_ptr<const Collection>>(record.value);
            put(list, 1);
            put(collection.size(), 2);
            for (const auto& atom : collection) append_atom(bytes, element_spec(*spec), atom);
        }
    }
}

DecodedState decode_state(std::span<const std::uint8_t> bytes, std::uint64_t issued, const Profile& profile) {
    try {
        require(valid_profile(profile), PersistenceStatus::profile_incompatible);
        require(bytes.size() <= archive_ceilings(profile.save_budget.storage).typed_bytes,
                PersistenceStatus::limit_exceeded);
        Reader read{bytes};
        require(std::ranges::equal(read.take(profile.campaign.size()), profile.campaign),
                PersistenceStatus::profile_incompatible);
        const auto validator = read.integer(8);
        const auto version = read.integer(4);
        const auto fingerprint = read.integer(8);
        require(validator == profile.validator_id && version == profile.validator_version &&
                    fingerprint == profile.schema.fingerprint(), PersistenceStatus::profile_incompatible);
        const auto descriptor_size = static_cast<std::size_t>(read.integer(4));
        const auto entity_count = static_cast<std::size_t>(read.integer(4));
        const auto property_count = static_cast<std::size_t>(read.integer(4));
        require(entity_count <= StateLimits::max_entities && property_count <= StateLimits::max_properties,
                PersistenceStatus::limit_exceeded);
        const auto descriptor = read.take(descriptor_size);
        require(entity_count <= read.remaining() / entity_width &&
                property_count <= (read.remaining() - entity_count * entity_width) / minimum_property_width,
                PersistenceStatus::invalid_size);
        auto state = std::make_shared<State>(profile);
        // The digest is a fast rejection only. Compare the exact canonical descriptor.
        require(std::ranges::equal(descriptor, *state->descriptor), PersistenceStatus::profile_incompatible);
        state->entities.reserve(entity_count);
        state->properties.reserve(property_count);
        EntityId previous;
        const auto types = profile.schema.schema().types;
        for (std::size_t i = 0; i < entity_count; ++i) {
            const EntityId id{read.integer(8)};
            const auto type = static_cast<std::size_t>(read.integer(2));
            const auto life = static_cast<Lifecycle>(read.integer(1));
            require(id > previous && id.value() <= issued && type < types.size() && valid_lifecycle(life));
            state->entities.push_back({id, types[type].id, life});
            previous = id;
        }
        read_properties(read, *state, property_count);
        require(read.remaining() == 0 && encoded_state_size(*state) == bytes.size(), PersistenceStatus::invalid_size);
        require(validate_complete(*state, issued) == StateStatus::ok);
        return {PersistenceStatus::success, std::move(state)};
    } catch (const Invalid& error) {
        return {error.status, {}};
    }
}

bool same_profile(const State& state, const Profile& profile) {
    return valid_profile(profile) && profile.campaign == state.profile.campaign &&
        profile.validator_id == state.profile.validator_id &&
        profile.validator_version == state.profile.validator_version &&
        static_cast<bool>(profile.composite_validator) == static_cast<bool>(state.profile.composite_validator) &&
        same_dependency_projection(state.profile, profile) &&
        same_admission(state.profile.admission, profile.admission) &&
        profile.schema.fingerprint() == state.profile.schema.fingerprint() &&
        (&state.profile.schema.schema() == &profile.schema.schema() ||
         *state.descriptor == *canonical_descriptor(profile.schema));
}

} // namespace corerpg::typed::detail
