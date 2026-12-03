#include "procedural_origin_internal.hpp"
#include "persistence_internal.hpp"

#include <corerpg/content_catalog.hpp>

#include <algorithm>
#include <bit>
#include <bitset>
#include <iterator>

namespace corerpg::typed::detail {
namespace {

constexpr char origin_magic[] = "CRPG-PROC-ORIGIN-V1";
constexpr char origin_magic_v2[] = "CRPG-PROC-ORIGIN-V2";
constexpr char state_magic_v2[] = "CRPG-PROC-STATE-V2";
constexpr char state_magic[] = "CRPG-PROC-STATE-V1";
constexpr std::size_t record_header = 32;
static_assert(sizeof(origin_magic) == sizeof(origin_magic_v2));
static_assert(sizeof(state_magic) == sizeof(state_magic_v2));

unsigned read_version(OriginBytes magic, std::span<const char> v1, std::span<const char> v2) {
    if (std::ranges::equal(magic, v1)) return 1;
    require_admission(std::ranges::equal(magic, v2));
    return 2;
}

bool extended_origin(OriginBytes payload) noexcept {
    return payload.size() >= sizeof(origin_magic_v2) &&
        std::ranges::equal(payload.first(sizeof(origin_magic_v2)), std::span{origin_magic_v2});
}

struct LogicalReference {
    OriginKey key{};
    EntityId legacy;
    bool operator==(const LogicalReference&) const = default;
    auto operator<=>(const LogicalReference& other) const noexcept {
        if (legacy.is_valid() != other.legacy.is_valid()) return legacy.is_valid() <=> other.legacy.is_valid();
        return legacy.is_valid() ? legacy <=> other.legacy : key <=> other.key;
    }
};

LogicalReference logical(AdmissionTarget input) {
    if (const auto* legacy = std::get_if<EntityId>(&input)) {
        require_admission(legacy->is_valid(), StateStatus::invalid_entity);
        return {{}, *legacy};
    }
    const auto* key = std::get<const ProceduralKey*>(input);
    require_admission(key && valid_key(key_parts(*key)));
    return {key_parts(*key), {}};
}

template<class Writer>
void write_text(Writer& out, std::string_view text) {
    out.integer(text.size(), 4);
    out.bytes(text);
}

template<class Writer>
void write_key(Writer& out, OriginKey key) {
    for (const auto part : key) write_text(out, part);
}

struct FixedWriter {
    std::span<std::uint8_t> buffer;
    std::size_t size{};

    void integer(std::uint64_t value, unsigned width) {
        require_admission(width <= buffer.size() - size, StateStatus::limit_exceeded);
        for (unsigned i = 0; i < width; ++i) {
            buffer[size++] = static_cast<std::uint8_t>(value & 0xffU);
            value >>= 8U;
        }
    }

    void bytes(auto data) {
        require_admission(data.size() <= buffer.size() - size, StateStatus::limit_exceeded);
        for (const auto byte : data) buffer[size++] = static_cast<std::uint8_t>(byte);
    }
};

struct VectorWriter {
    std::vector<std::uint8_t>& buffer;
    void integer(std::uint64_t v, unsigned width) { corerpg::detail::append_integer(buffer, v, width); }
    void bytes(const auto& data) { buffer.insert(buffer.end(), data.begin(), data.end()); }
};

void write_ref(FixedWriter& out, const LogicalReference& ref) {
    if (ref.legacy.is_valid()) {
        out.integer(2, 1);
        out.integer(ref.legacy.value(), 8);
    } else {
        out.integer(1, 1);
        write_key(out, ref.key);
    }
}

enum Tag : std::uint8_t { boolean = 1, signed_integer, unsigned_integer, fixed, enumeration, reference };

void write_atom(FixedWriter& out, const AdmissionScalar& atom) {
    if (const auto* ref = std::get_if<AdmissionReference>(&atom)) {
        out.integer(reference, 1);
        write_ref(out, logical(ref->target));
        require_admission(ref->type.value().size() <= SchemaLimits::max_key_bytes);
        write_text(out, ref->type.value());
        return;
    }
    std::visit([&](const auto& value) {
        using T = std::decay_t<decltype(value)>;
        if constexpr (std::same_as<T, BooleanValue>) {
            out.integer(boolean, 1);
            out.integer(value.value(), 1);
        } else if constexpr (std::same_as<T, SignedValue>) {
            out.integer(signed_integer, 1);
            out.integer(static_cast<std::uint64_t>(value.amount.value()), 8);
            write_text(out, value.unit.value());
        } else if constexpr (std::same_as<T, UnsignedValue>) {
            out.integer(unsigned_integer, 1);
            out.integer(value.amount.value(), 8);
            write_text(out, value.unit.value());
        } else if constexpr (std::same_as<T, FixedValue>) {
            out.integer(fixed, 1);
            out.integer(static_cast<std::uint64_t>(value.raw.value()), 8);
            out.integer(static_cast<std::uint8_t>(value.scale), 1);
            write_text(out, value.unit.value());
        } else if constexpr (std::same_as<T, EnumId>) {
            out.integer(enumeration, 1);
            write_text(out, value.value());
        } else {
            // Numeric references must use the explicit logical legacy variant.
            throw AdmissionFailure{StateStatus::invalid_property};
        }
    }, std::get<ScalarValue>(atom));
}

class Reader {
public:
    explicit Reader(OriginBytes bytes) : remaining_{bytes} {}
    std::size_t remaining() const noexcept { return remaining_.size(); }
    OriginBytes take(std::size_t size) {
        require_admission(size <= remaining());
        const auto prefix = remaining_.first(size);
        remaining_ = remaining_.subspan(size);
        return prefix;
    }

    std::uint64_t integer(unsigned width) {
        const auto bytes = take(width);
        std::uint64_t value = 0;
        for (unsigned i = 0; i < width; ++i) value |= static_cast<std::uint64_t>(bytes[i]) << (8U * i);
        return value;
    }

    std::string_view text(std::uint64_t limit) {
        const auto size = integer(4);
        require_admission(size <= limit, StateStatus::limit_exceeded);
        const auto data = take(static_cast<std::size_t>(size));
        return {reinterpret_cast<const char*>(data.data()), data.size()};
    }

    OriginKey key() {
        const OriginKey result{text(64), text(128), text(64), text(128)};
        require_admission(valid_key(result));
        return result;
    }

    LogicalReference ref() {
        const auto tag = integer(1);
        if (tag == 1) return {key(), {}};
        require_admission(tag == 2);
        const EntityId id{integer(8)};
        require_admission(id.is_valid(), StateStatus::invalid_entity);
        return {{}, id};
    }

private:
    OriginBytes remaining_;
};

struct ResolvedOrigin {
    const State& state;
    std::span<const EntityId> scope;
    bool scoped;
    bool framing_only;

    EntityId resolve(const LogicalReference& ref) const {
        // Key resolution uses the complete registry after framing has passed.
        if (framing_only) return ref.legacy;
        auto id = ref.legacy;
        if (id.is_valid()) {
            require_admission(!state.origins->find(id), StateStatus::invalid_entity);
        } else {
            const auto* target = state.origins->find(ref.key);
            require_admission(target != nullptr, StateStatus::invalid_entity);
            id = target->entity;
        }
        require_admission(!scoped || std::ranges::binary_search(scope, id), StateStatus::invalid_scope);
        require_admission(state.entity(id) != nullptr, StateStatus::unregistered_entity);
        return id;
    }

    ScalarValue atom(Reader& read) const {
        switch (read.integer(1)) {
        case boolean: {
            const auto value = read.integer(1);
            require_admission(value <= 1);
            return BooleanValue{value != 0};
        }
        case signed_integer:
            return SignedValue{SignedInteger{std::bit_cast<std::int64_t>(read.integer(8))},
                               UnitId{read.text(SchemaLimits::max_key_bytes)}};
        case unsigned_integer:
            return UnsignedValue{UnsignedInteger{read.integer(8)}, UnitId{read.text(SchemaLimits::max_key_bytes)}};
        case fixed:
            return FixedValue{SignedInteger{std::bit_cast<std::int64_t>(read.integer(8))},
                              static_cast<DecimalScale>(read.integer(1)), UnitId{read.text(SchemaLimits::max_key_bytes)}};
        case enumeration:
            return EnumId{read.text(SchemaLimits::max_key_bytes)};
        case reference:
            return ReferenceValue{resolve(read.ref()), TypeId{read.text(SchemaLimits::max_key_bytes)}};
        default:
            throw AdmissionFailure{StateStatus::invalid_property};
        }
    }
};

std::size_t manifest_size(const AdmissionProfile& profile) noexcept {
    auto size = sizeof(state_magic) + 4 + 8 + 4 + 4 + profile.capabilities->encoding().size() + 32 + 4 + 4;
    for (const auto& recipe : profile.recipes->descriptors()) {
        size += 44 + recipe.ref.id().definition().value().size();
        for (const auto& dependency : recipe.dependencies) size += 8 + dependency.id.definition().value().size();
    }
    return size;
}

std::size_t wire_record_size(const OriginRecord& record) noexcept {
    auto size = record_header + record.payload.size();
    for (const auto part : key_parts(record.key)) size += part.size();
    return size;
}

PersistenceStatus failure_status(StateStatus status) noexcept {
    return status == StateStatus::limit_exceeded ? PersistenceStatus::limit_exceeded
                                                : PersistenceStatus::invalid_typed_state;
}

} // namespace

OriginKey key_parts(const ProceduralKey& key) noexcept {
    return {key.pack().value(), key.region(), key.entity_class(), key.local_key()};
}

bool valid_key(OriginKey key) noexcept {
    return ProceduralKey::is_valid_text(key[0], key[1], key[2], key[3]);
}

bool valid_definition(const DefinitionId& id) noexcept {
    const auto text = id.value();
    const auto colon = text.find(':');
    return DefinitionId::is_valid_text(text) && id.pack_id().value() == text.substr(0, colon) &&
        id.local_path() == text.substr(colon + 1);
}

const OriginRecord* OriginRegistry::find(OriginKey key) const noexcept {
    const auto found = std::ranges::lower_bound(records, key, {}, [](const auto& record) {
        return key_parts(record->key);
    });
    return found != records.end() && key_parts((*found)->key) == key ? found->get() : nullptr;
}

const OriginRecord* OriginRegistry::find(EntityId id) const noexcept {
    const auto found = std::ranges::lower_bound(by_entity, id, {}, &OriginRecord::entity);
    return found != by_entity.end() && (*found)->entity == id ? *found : nullptr;
}

void OriginRegistry::prepare(const AdmissionProfile& profile) {
    section_bytes = manifest_size(profile);
    require_admission(section_bytes <= AdmissionLimits::max_section_bytes, StateStatus::limit_exceeded);
    require_admission(records.size() <= StateLimits::max_entities, StateStatus::limit_exceeded);
    by_entity.clear();
    by_entity.reserve(records.size());
    OriginKey previous{};
    for (const auto& record : records) {
        const auto key = key_parts(record->key);
        require_admission(previous < key && valid_key(key));
        previous = key;
        const auto size = wire_record_size(*record);
        require_admission(size <= AdmissionLimits::max_section_bytes - section_bytes, StateStatus::limit_exceeded);
        section_bytes += size;
        by_entity.push_back(record.get());
    }
    std::ranges::sort(by_entity, {}, &OriginRecord::entity);
    require_admission(std::ranges::adjacent_find(by_entity, {}, &OriginRecord::entity) == by_entity.end());
}

void OriginRegistry::prepare_append(const OriginRegistry& existing,
                                    std::span<const std::shared_ptr<const OriginRecord>> additions) {
    require_admission(additions.size() <= StateLimits::max_entities - existing.records.size(),
                      StateStatus::limit_exceeded);
    section_bytes = existing.section_bytes;
    by_entity.reserve(existing.by_entity.size() + additions.size());
    by_entity.assign(existing.by_entity.begin(), existing.by_entity.end());
    auto last_id = by_entity.empty() ? EntityId{} : by_entity.back()->entity;
    OriginKey last_key{};
    for (const auto& record : additions) {
        const auto key = key_parts(record->key);
        require_admission(last_key < key && valid_key(key) && last_id < record->entity);
        last_key = key;
        last_id = record->entity;
        const auto size = wire_record_size(*record);
        require_admission(size <= AdmissionLimits::max_section_bytes - section_bytes, StateStatus::limit_exceeded);
        section_bytes += size;
        by_entity.push_back(record.get());
    }

    records.reserve(existing.records.size() + additions.size());
    const auto key_of = [](const auto& record) { return key_parts(record->key); };
    std::ranges::merge(existing.records, additions, std::back_inserter(records), {}, key_of, key_of);
}

bool same_admission(const std::optional<AdmissionProfile>& a, const std::optional<AdmissionProfile>& b) noexcept {
    if (!a || !b) return a.has_value() == b.has_value();
    return a->validator_id == b->validator_id && a->validator_version == b->validator_version &&
        (a->capabilities == b->capabilities ||
         std::ranges::equal(a->capabilities->encoding(), b->capabilities->encoding())) &&
        (a->recipes == b->recipes ||
         (a->recipes->catalog_fingerprint() == b->recipes->catalog_fingerprint() &&
          std::ranges::equal(a->recipes->descriptors(), b->recipes->descriptors())));
}

bool same_admission_callbacks(const std::optional<AdmissionProfile>& a,
                              const std::optional<AdmissionProfile>& b) noexcept {
    if (!a || !b) return a.has_value() == b.has_value();
    return a->validator == b->validator && a->cross_pack == b->cross_pack;
}

bool same_origins(const State& a, const State& b) noexcept {
    if (!same_admission(a.profile.admission, b.profile.admission)) return false;
    if (a.origins == b.origins) return true;
    return a.origins && b.origins && std::ranges::equal(a.origins->records, b.origins->records,
        [](const auto& left, const auto& right) {
            return left->key == right->key && left->entity == right->entity &&
                *left->recipe == *right->recipe && left->payload == right->payload;
        });
}

std::span<const RecipeDescriptor>::iterator find_recipe(const RecipeManifest& manifest, const RecipeId& id) noexcept {
    return std::ranges::lower_bound(manifest.descriptors(), id, {}, [](const auto& descriptor) -> const RecipeId& {
        return descriptor.ref.id();
    });
}

bool catalog_matches(const AdmissionProfile& profile, const AdmissionCatalog& catalog) noexcept {
    return catalog.fingerprint == profile.recipes->catalog_fingerprint();
}

bool definition_allowed(const AdmissionProfile& profile, const AdmissionCatalog& catalog,
                        const PackId& owner, const DefinitionId& definition) {
    return catalog.catalog.contains(definition) && (owner == definition.pack_id() ||
        (profile.cross_pack && profile.cross_pack(owner, definition)));
}

bool population_group_allowed(const AdmissionProfile& profile, const AdmissionCatalog& catalog,
                              const PackId& owner, const PackId* group_pack,
                              const DefinitionId* group_definition) {
    // An unbound legacy group has no pack identity. Its enrollment and the
    // scoped admission policy still govern access.
    if (!group_definition) return group_pack == nullptr;
    if (!catalog.catalog.contains(*group_definition)) return false;
    if ((!group_pack || owner == *group_pack) && owner == group_definition->pack_id()) return true;
    return profile.cross_pack && profile.cross_pack(owner, *group_definition);
}

OriginBytes encode_origin(const AdmissionCandidate& input, PersistenceLimits limits,
                          std::span<std::uint8_t, AdmissionLimits::max_origin_bytes> buffer) {
    require_admission(input.definition.value().size() <= limits.max_definition_bytes, StateStatus::limit_exceeded);
    require_admission(valid_definition(input.definition), StateStatus::invalid_property);
    require_admission(input.kind == OriginKind::authored || input.kind == OriginKind::procedural);
    require_admission(valid_lifecycle(input.lifecycle), StateStatus::invalid_lifecycle);
    require_admission(input.type.value().size() <= SchemaLimits::max_key_bytes &&
        input.properties.size() <= SchemaLimits::max_properties_per_type &&
        input.relations.size() <= StateLimits::max_effects, StateStatus::limit_exceeded);
    const unsigned flags = (input.declared_population_total ? 1U : 0U) |
                           (input.population_origin ? 2U : 0U);
    FixedWriter out{buffer};
    out.bytes(flags ? std::span{origin_magic_v2} : std::span{origin_magic});
    out.integer(static_cast<std::uint8_t>(input.kind), 1);
    write_text(out, input.definition.value());
    write_text(out, input.type.value());
    out.integer(static_cast<std::uint8_t>(input.lifecycle), 1);
    out.integer(input.properties.size(), 4);
    std::array<const AdmissionProperty*, SchemaLimits::max_properties_per_type> ordered{};
    auto properties = std::span{ordered}.first(input.properties.size());
    std::ranges::transform(input.properties, properties.begin(), [](const auto& property) {
        require_admission(property.id.value().size() <= SchemaLimits::max_key_bytes);
        return &property;
    });
    std::ranges::sort(properties, {}, &AdmissionProperty::id);
    PropertyId previous;
    for (const auto* property : properties) {
        require_admission(previous < property->id);
        previous = property->id;
        write_text(out, property->id.value());
        if (const auto* scalar = std::get_if<AdmissionScalar>(&property->value)) {
            out.integer(1, 1);
            write_atom(out, *scalar);
        } else {
            const auto list = std::get<std::span<const AdmissionScalar>>(property->value);
            require_admission(list.size() <= SchemaLimits::max_collection_items, StateStatus::limit_exceeded);
            out.integer(2, 1);
            out.integer(list.size(), 4);
            for (const auto& item : list) write_atom(out, item);
        }
    }
    out.integer(input.container.has_value(), 1);
    if (input.container) write_ref(out, logical(*input.container));
    out.integer(input.relations.size(), 4);
    std::array<std::pair<RelationKind, LogicalReference>, StateLimits::max_effects> relations{};
    auto edges = std::span{relations}.first(input.relations.size());
    std::ranges::transform(input.relations, edges.begin(), [](const auto& relation) {
        require_admission(relation.kind.is_valid(), StateStatus::invalid_structure);
        return std::pair{relation.kind, logical(relation.target)};
    });
    std::ranges::sort(edges);
    require_admission(std::ranges::adjacent_find(edges, [](const auto& a, const auto& b) {
        return (a <=> b) == 0;
    }) == edges.end());
    for (const auto& [kind, target] : edges) {
        out.integer(kind.value(), 8);
        write_ref(out, target);
    }
    if (flags) {
        out.integer(flags, 1);
        if (input.declared_population_total) out.integer(*input.declared_population_total, 8);
        if (input.population_origin) write_ref(out, logical(*input.population_origin));
    }
    return buffer.first(out.size);
}

namespace {

OriginStructure read_origin(EntityId entity_id, OriginBytes payload, const State& state,
    std::uint64_t definition_limit, std::span<const EntityId> scope, bool scoped, State* initial_state,
    bool framing_only) {
    require_admission(payload.size() <= AdmissionLimits::max_origin_bytes, StateStatus::limit_exceeded);
    Reader read{payload};
    const auto version = read_version(read.take(sizeof(origin_magic)), origin_magic, origin_magic_v2);
    const auto kind = read.integer(1);
    require_admission(kind == 1 || kind == 2);
    OriginStructure origin{};
    origin.definition = read.text(definition_limit);
    require_admission(DefinitionId::is_valid_text(origin.definition), StateStatus::invalid_property);
    origin.type = TypeId{read.text(SchemaLimits::max_key_bytes)};
    const auto lifecycle = static_cast<Lifecycle>(read.integer(1));
    require_admission(valid_lifecycle(lifecycle), StateStatus::invalid_lifecycle);
    const auto* entity = state.entity(entity_id);
    require_admission(entity && entity->type == origin.type, StateStatus::unknown_type);
    const auto& schema = state.profile.schema;
    const auto* type = schema.find_type(origin.type);
    require_admission(type != nullptr, StateStatus::unknown_type);

    const auto count = read.integer(4);
    require_admission(count <= type->properties.size(), StateStatus::limit_exceeded);
    const ResolvedOrigin resolver{state, scope, scoped, framing_only};
    std::array<ScalarValue, SchemaLimits::max_collection_items> atoms;
    auto spec = type->properties.begin();
    for (std::uint64_t i = 0; i < count; ++i) {
        const PropertyId id{read.text(SchemaLimits::max_key_bytes)};
        while (spec != type->properties.end() && spec->id < id) {
            require_admission(spec->presence != Presence::required, StateStatus::missing_property);
            ++spec;
        }
        require_admission(spec != type->properties.end() && spec->id == id, StateStatus::invalid_property);
        const auto form = read.integer(1);
        ValueView value;
        if (form == 1) {
            require_admission(std::holds_alternative<ScalarSpec>(spec->value), StateStatus::invalid_property);
            value = resolver.atom(read);
        } else {
            require_admission(form == 2);
            const auto* collection = std::get_if<CollectionSpec>(&spec->value);
            require_admission(collection != nullptr, StateStatus::invalid_property);
            const auto size = read.integer(4);
            require_admission(size <= atoms.size(), StateStatus::limit_exceeded);
            require_admission(size >= collection->min_count && size <= collection->max_count,
                              StateStatus::invalid_property);
            auto items = std::span{atoms}.first(static_cast<std::size_t>(size));
            for (auto& atom : items) atom = resolver.atom(read);
            value = std::span<const ScalarValue>{items};
        }
        if (initial_state) {
            const auto status = set_property(*initial_state, entity_id, *spec, value);
            require_admission(status == StateStatus::ok, status);
        } else if (!framing_only) {
            require_admission(validate_initial_value(state, {origin.type, id}, *spec, value) == ValueStatus::ok,
                              StateStatus::invalid_property);
        }
        ++spec;
    }
    for (; spec != type->properties.end(); ++spec)
        require_admission(spec->presence != Presence::required, StateStatus::missing_property);

    const auto container = read.integer(1);
    require_admission(container <= 1);
    if (container) {
        origin.container = resolver.resolve(read.ref());
        require_admission(origin.container != entity_id, StateStatus::invalid_structure);
    }
    const auto relations = read.integer(4);
    require_admission(relations <= StateLimits::max_effects - 2U - container, StateStatus::limit_exceeded);
    std::pair<RelationKind, LogicalReference> previous{};
    for (std::uint64_t i = 0; i < relations; ++i) {
        const RelationKind relation{read.integer(8)};
        const auto target = read.ref();
        const auto current = std::pair{relation, target};
        require_admission(relation.is_valid() && previous < current, StateStatus::invalid_structure);
        previous = current;
        origin.relations[origin.relation_count++] = {entity_id, relation, resolver.resolve(target)};
    }
    if (version == 2) {
        const auto flags = read.integer(1);
        require_admission(flags >= 1 && flags <= 3);
        if (flags & 1U) {
            require_admission(relations < StateLimits::max_effects - 2U - container, StateStatus::limit_exceeded);
            origin.declared_population_total = read.integer(8);
        }
        if (flags & 2U) {
            origin.population_origin = resolver.resolve(read.ref());
            require_admission(framing_only || origin.population_origin < entity_id, StateStatus::invalid_structure);
        }
    }
    require_admission(read.remaining() == 0);
    return origin;
}

} // namespace

OriginStructure parse_origin(const OriginRecord& record, const State& state, std::uint64_t definition_limit,
                             std::span<const EntityId> scope, bool scoped, State* initial_state) {
    return read_origin(record.entity, record.payload, state, definition_limit, scope, scoped, initial_state, false);
}

std::size_t procedural_size(const State& state) noexcept {
    return state.origins ? state.origins->section_bytes : 0;
}

void append_origins(std::vector<std::uint8_t>& bytes, const State& state) {
    const auto& profile = *state.profile.admission;
    VectorWriter out{bytes};
    const bool extended = std::ranges::any_of(state.origins->records, [](const auto& record) {
        return extended_origin(record->payload);
    });
    out.bytes(extended ? std::span{state_magic_v2} : std::span{state_magic});
    out.integer(extended ? 2 : 1, 4);
    out.integer(profile.validator_id, 8);
    out.integer(profile.validator_version, 4);
    const auto capabilities = profile.capabilities->encoding();
    out.integer(capabilities.size(), 4);
    out.bytes(capabilities);
    out.bytes(profile.recipes->catalog_fingerprint());
    const auto recipes = profile.recipes->descriptors();
    out.integer(recipes.size(), 4);
    for (const auto& recipe : recipes) {
        write_text(out, recipe.ref.id().definition().value());
        out.integer(recipe.ref.version(), 4);
        out.bytes(recipe.ref.recipe_fingerprint());
        out.integer(recipe.dependencies.size(), 4);
        for (const auto& dependency : recipe.dependencies) {
            write_text(out, dependency.id.definition().value());
            out.integer(dependency.version, 4);
        }
    }
    out.integer(state.origins->records.size(), 4);
    for (const auto& record : state.origins->records) {
        write_key(out, key_parts(record->key));
        out.integer(record->entity.value(), 8);
        const auto recipe = find_recipe(*profile.recipes, record->recipe->id());
        out.integer(static_cast<std::size_t>(recipe - recipes.begin()), 4);
        out.integer(record->payload.size(), 4);
        out.bytes(record->payload);
    }
}

PersistenceStatus decode_origins(OriginBytes bytes, State& state, PersistenceLimits limits) {
    try {
        Reader read{bytes};
        const auto& profile = *state.profile.admission;
        const auto version = read_version(read.take(sizeof(state_magic)), state_magic, state_magic_v2);
        if (read.integer(4) != version) return PersistenceStatus::unsupported_version;
        if (read.integer(8) != profile.validator_id || read.integer(4) != profile.validator_version)
            return PersistenceStatus::profile_incompatible;
        const auto capabilities = profile.capabilities->encoding();
        if (read.integer(4) != capabilities.size() || !std::ranges::equal(read.take(capabilities.size()), capabilities))
            return PersistenceStatus::profile_incompatible;
        const auto& catalog = profile.recipes->catalog_fingerprint();
        if (!std::ranges::equal(read.take(catalog.size()), catalog)) return PersistenceStatus::profile_incompatible;
        const auto recipes = profile.recipes->descriptors();
        if (read.integer(4) != recipes.size()) return PersistenceStatus::profile_incompatible;
        for (const auto& recipe : recipes) {
            const auto id = recipe.ref.id().definition().value();
            if (read.text(256) != id || read.integer(4) != recipe.ref.version() ||
                !std::ranges::equal(read.take(32), recipe.ref.recipe_fingerprint()) ||
                read.integer(4) != recipe.dependencies.size()) return PersistenceStatus::profile_incompatible;
            for (const auto& dependency : recipe.dependencies) {
                if (read.text(256) != dependency.id.definition().value() || read.integer(4) != dependency.version)
                    return PersistenceStatus::profile_incompatible;
            }
        }

        const auto count = read.integer(4);
        if (count > state.entities.size() || count > read.remaining() / record_header)
            return PersistenceStatus::limit_exceeded;
        const auto records = read;
        std::bitset<StateLimits::max_entities> seen;
        bool has_extended_origin = false;
        OriginKey previous{};
        for (std::uint64_t i = 0; i < count; ++i) {
            const auto key = read.key();
            const EntityId id{read.integer(8)};
            const auto ordinal = read.integer(4);
            const auto length = read.integer(4);
            const auto* entity = state.entity(id);
            require_admission(entity && previous < key && ordinal < recipes.size());
            require_admission(key[0] == recipes[static_cast<std::size_t>(ordinal)].ref.id().definition().pack_id().value());
            const auto index = static_cast<std::size_t>(entity - state.entities.data());
            require_admission(!seen.test(index));
            seen.set(index);
            require_admission(length <= AdmissionLimits::max_origin_bytes, StateStatus::limit_exceeded);
            const auto payload = read.take(static_cast<std::size_t>(length));
            has_extended_origin |= extended_origin(payload);
            require_admission(version == 2 || !has_extended_origin);
            static_cast<void>(read_origin(id, payload, state, limits.max_definition_bytes, {}, false, nullptr, true));
            previous = key;
        }
        require_admission(read.remaining() == 0 && (version == 1 || has_extended_origin));

        auto registry = std::make_shared<OriginRegistry>();
        registry->records.reserve(static_cast<std::size_t>(count));
        read = records;
        for (std::uint64_t i = 0; i < count; ++i) {
            const auto key = read.key();
            const EntityId id{read.integer(8)};
            const auto ordinal = static_cast<std::size_t>(read.integer(4));
            const auto length = static_cast<std::size_t>(read.integer(4));
            registry->records.push_back(std::make_shared<const OriginRecord>(
                *ProceduralKey::parse(key[0], key[1], key[2], key[3]), id,
                std::shared_ptr<const RecipeRef>{profile.recipes, &recipes[ordinal].ref}, read.take(length)));
        }
        registry->prepare(profile);
        require_admission(registry->section_bytes == bytes.size());
        state.origins = std::move(registry);
        return PersistenceStatus::success;
    } catch (const AdmissionFailure& error) {
        return failure_status(error.status);
    }
}

PersistenceStatus validate_origins(const State& state, std::uint64_t definition_limit,
    std::span<const PopulationRecord> populations, std::span<const PopulationMembership> memberships,
    const void* bindings, OriginBindingLookup lookup) {
    if (!state.profile.admission) return state.origins ? PersistenceStatus::invalid_typed_state : PersistenceStatus::success;
    if (state.entities.empty() || !state.origins || state.origins->records.size() > state.entities.size())
        return PersistenceStatus::invalid_typed_state;
    try {
        const auto& profile = *state.profile.admission;
        const auto recipes = profile.recipes->descriptors();
        const auto& registry = *state.origins;
        auto bytes = manifest_size(profile);
        require_admission(bytes <= AdmissionLimits::max_section_bytes, StateStatus::limit_exceeded);
        require_admission(registry.by_entity.size() == registry.records.size());
        OriginKey previous{};
        for (const auto& record : state.origins->records) {
            const auto key = key_parts(record->key);
            require_admission(previous < key && valid_key(key) && record->recipe);
            const auto recipe = find_recipe(*profile.recipes, record->recipe->id());
            require_admission(recipe != recipes.end() && recipe->ref == *record->recipe);
            require_admission(key[0] == recipe->ref.id().definition().pack_id().value());
            require_admission(registry.find(record->entity) == record.get());
            require_admission(wire_record_size(*record) <= AdmissionLimits::max_section_bytes - bytes,
                              StateStatus::limit_exceeded);
            bytes += wire_record_size(*record);
            const auto origin = parse_origin(*record, state, definition_limit);
            require_admission(origin.definition == lookup(bindings, record->entity));
            const auto group = std::ranges::lower_bound(populations, record->entity, {}, &PopulationRecord::group);
            const auto member = std::ranges::lower_bound(memberships, record->entity, {}, &PopulationMembership::entity);
            const auto total = group != populations.end() && group->group == record->entity
                ? std::optional{group->total} : std::nullopt;
            const auto source = member != memberships.end() && member->entity == record->entity
                ? member->population : EntityId{};
            require_admission(origin.declared_population_total == total && origin.population_origin == source);
            previous = key;
        }
        require_admission(bytes == registry.section_bytes);
        return PersistenceStatus::success;
    } catch (const AdmissionFailure& error) {
        return failure_status(error.status);
    }
}

} // namespace corerpg::typed::detail
