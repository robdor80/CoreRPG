#include "corerpg/typed_schema.hpp"

#include "typed_state_internal.hpp"

#include <algorithm>
#include <functional>
#include <new>
#include <utility>
#include <vector>

namespace corerpg::typed {
namespace {

bool valid_key(std::string_view key, bool dotted = false) noexcept {
    if (key.empty() || key.size() > SchemaLimits::max_key_bytes) {
        return false;
    }
    bool segment_start = true;
    for (const char byte : key) {
        if (byte >= 'a' && byte <= 'z') {
            segment_start = false;
        } else if (!segment_start && dotted && byte == '.') {
            segment_start = true;
        } else if (segment_start || !((byte >= '0' && byte <= '9') || byte == '_')) {
            return false;
        }
    }
    return !segment_start;
}

bool valid_unit(UnitId unit) noexcept {
    return unit.value().empty() || valid_key(unit.value(), true);
}

bool add_bounded(std::size_t& total, std::size_t count, std::size_t limit) noexcept {
    if (count > limit - total) {
        return false;
    }
    total += count;
    return true;
}

struct Counts {
    std::size_t bytes{};
    std::size_t properties{};
    std::size_t symbols{};
    std::size_t members{};

    SchemaStatus key(std::string_view value, bool dotted = false, bool allow_empty = false) noexcept {
        if (!(allow_empty && value.empty()) && !valid_key(value, dotted)) {
            return SchemaStatus::invalid_key;
        }
        return add_bounded(bytes, value.size(), SchemaLimits::max_schema_key_bytes)
                   ? SchemaStatus::ok : SchemaStatus::limit_exceeded;
    }
};

SchemaStatus inspect_scalar(const ScalarSpec& spec, Counts& counts) noexcept {
    if (spec.valueless_by_exception()) {
        return SchemaStatus::invalid_descriptor;
    }
    return std::visit([&counts](const auto& scalar) -> SchemaStatus {
        using Spec = std::decay_t<decltype(scalar)>;
        if constexpr (std::same_as<Spec, BooleanSpec>) {
            return SchemaStatus::ok;
        } else if constexpr (std::same_as<Spec, EnumSpec>) {
            if (scalar.symbols.empty()) {
                return SchemaStatus::invalid_descriptor;
            }
            if (scalar.symbols.size() > SchemaLimits::max_enum_symbols ||
                !add_bounded(counts.symbols, scalar.symbols.size(), SchemaLimits::max_schema_enum_symbols)) {
                return SchemaStatus::limit_exceeded;
            }
            for (const auto symbol : scalar.symbols) {
                if (const auto status = counts.key(symbol.value()); status != SchemaStatus::ok) {
                    return status;
                }
            }
            return SchemaStatus::ok;
        } else if constexpr (std::same_as<Spec, ReferenceSpec>) {
            return counts.key(scalar.target.value());
        } else {
            if (scalar.min > scalar.max) {
                return SchemaStatus::invalid_range;
            }
            if constexpr (std::same_as<Spec, FixedSpec>) {
                if (static_cast<std::uint8_t>(scalar.scale) > SchemaLimits::max_scale) {
                    return SchemaStatus::invalid_scale;
                }
            }
            return counts.key(scalar.unit.value(), true, true);
        }
    }, spec);
}

SchemaStatus inspect_property(const PropertySpec& property, Counts& counts) noexcept {
    if (const auto status = counts.key(property.id.value()); status != SchemaStatus::ok) {
        return status;
    }
    if ((property.presence != Presence::optional && property.presence != Presence::required) ||
        (property.mutability != Mutability::read_only && property.mutability != Mutability::effect_mutable) ||
        (property.visibility != Visibility::privileged_only &&
         property.visibility != Visibility::authorized_observation)) {
        return SchemaStatus::invalid_descriptor;
    }
    if (const auto* scalar = std::get_if<ScalarSpec>(&property.value)) {
        return inspect_scalar(*scalar, counts);
    }
    const auto* collection = std::get_if<CollectionSpec>(&property.value);
    if (collection == nullptr) {
        return SchemaStatus::invalid_descriptor;
    }
    if (collection->min_count > collection->max_count) {
        return SchemaStatus::invalid_cardinality;
    }
    if (collection->max_count > SchemaLimits::max_collection_items) {
        return SchemaStatus::limit_exceeded;
    }
    return inspect_scalar(collection->element, counts);
}

SchemaStatus preflight(const SchemaSpec& input, Counts& counts) noexcept {
    if (input.version == 0) {
        return SchemaStatus::invalid_version;
    }
    if (input.types.empty()) {
        return SchemaStatus::invalid_descriptor;
    }
    if (input.types.size() > SchemaLimits::max_types ||
        input.conservation.size() > SchemaLimits::max_conservation_rules) {
        return SchemaStatus::limit_exceeded;
    }
    if (const auto status = counts.key(input.name_space.value(), true); status != SchemaStatus::ok) {
        return status;
    }
    for (const auto& type : input.types) {
        if (const auto status = counts.key(type.id.value()); status != SchemaStatus::ok) {
            return status;
        }
        if (type.properties.size() > SchemaLimits::max_properties_per_type ||
            !add_bounded(counts.properties, type.properties.size(), SchemaLimits::max_properties)) {
            return SchemaStatus::limit_exceeded;
        }
        for (const auto& property : type.properties) {
            if (const auto status = inspect_property(property, counts); status != SchemaStatus::ok) {
                return status;
            }
        }
    }
    for (const auto& rule : input.conservation) {
        if (const auto status = counts.key(rule.id.value()); status != SchemaStatus::ok) {
            return status;
        }
        if (rule.members.empty()) {
            return SchemaStatus::invalid_conservation;
        }
        if (rule.members.size() > SchemaLimits::max_conservation_members) {
            return SchemaStatus::limit_exceeded;
        }
        counts.members += rule.members.size();
        for (const auto member : rule.members) {
            if (const auto status = counts.key(member.type.value()); status != SchemaStatus::ok) {
                return status;
            }
            if (const auto status = counts.key(member.property.value()); status != SchemaStatus::ok) {
                return status;
            }
        }
    }
    return SchemaStatus::ok;
}

template <class Record, class Id>
const Record* find(std::span<const Record> records, Id id) noexcept {
    const auto it = std::ranges::lower_bound(records, id, {}, &Record::id);
    return it != records.end() && it->id == id ? std::to_address(it) : nullptr;
}

const PropertySpec* find_property(const SchemaSpec& schema, PropertyKey key) noexcept {
    const auto* type = find(schema.types, key.type);
    return type == nullptr ? nullptr : find(type->properties, key.property);
}

const ScalarSpec& scalar_spec(const PropertySpec& property) noexcept {
    if (const auto* scalar = std::get_if<ScalarSpec>(&property.value)) {
        return *scalar;
    }
    return std::get<CollectionSpec>(property.value).element;
}

struct NumericContract {
    enum class Kind { signed_integer, unsigned_integer, fixed };
    Kind kind;
    UnitId unit;
    DecimalScale scale{};
    bool operator==(const NumericContract&) const noexcept = default;
};

std::optional<NumericContract> conservation_contract(const PropertySpec& property) noexcept {
    if (property.presence != Presence::required || property.mutability != Mutability::effect_mutable) {
        return std::nullopt;
    }
    const auto* spec = std::get_if<ScalarSpec>(&property.value);
    if (spec == nullptr) {
        return std::nullopt;
    }
    using Kind = NumericContract::Kind;
    if (const auto* value = std::get_if<SignedSpec>(spec)) {
        return NumericContract{Kind::signed_integer, value->unit};
    }
    if (const auto* value = std::get_if<UnsignedSpec>(spec)) {
        return NumericContract{Kind::unsigned_integer, value->unit};
    }
    if (const auto* value = std::get_if<FixedSpec>(spec)) {
        return NumericContract{Kind::fixed, value->unit, value->scale};
    }
    return std::nullopt;
}

SchemaStatus validate_links(const SchemaSpec& schema) noexcept {
    for (const auto& type : schema.types) {
        for (const auto& property : type.properties) {
            const auto* reference = std::get_if<ReferenceSpec>(&scalar_spec(property));
            if (reference != nullptr && find(schema.types, reference->target) == nullptr) {
                return SchemaStatus::unknown_type;
            }
        }
    }
    for (const auto& rule : schema.conservation) {
        std::optional<NumericContract> required;
        for (const auto member : rule.members) {
            const auto* property = find_property(schema, member);
            if (property == nullptr) {
                return SchemaStatus::unknown_property;
            }
            const auto contract = conservation_contract(*property);
            if (!contract || (required && contract != required)) {
                return SchemaStatus::invalid_conservation;
            }
            required = contract;
        }
    }
    return SchemaStatus::ok;
}

// Canonical schema encoding v1. Hash bytes as they are produced, without a staging buffer.
template <class Sink>
class SchemaEncoding final {
public:
    explicit SchemaEncoding(Sink sink) : sink_{sink} {}
    void integer(std::uint64_t value, unsigned bytes) {
        for (unsigned index = 0; index < bytes; ++index) {
            byte(static_cast<std::uint8_t>(value & 0xffU));
            value >>= 8U;
        }
    }

    void key(std::string_view value) {
        integer(value.size(), 4);
        for (const char character : value) {
            byte(static_cast<std::uint8_t>(character));
        }
    }

    void add(const ScalarSpec& spec) {
        std::visit([this](const auto& scalar) {
            using Spec = std::decay_t<decltype(scalar)>;
            if constexpr (std::same_as<Spec, BooleanSpec>) {
                byte(1);
            } else if constexpr (std::same_as<Spec, SignedSpec>) {
                byte(2);
                range(scalar);
            } else if constexpr (std::same_as<Spec, UnsignedSpec>) {
                byte(3);
                range(scalar);
            } else if constexpr (std::same_as<Spec, FixedSpec>) {
                byte(4);
                range(scalar);
                byte(static_cast<std::uint8_t>(scalar.scale));
            } else if constexpr (std::same_as<Spec, EnumSpec>) {
                byte(5);
                integer(scalar.symbols.size(), 4);
                for (const auto symbol : scalar.symbols) {
                    key(symbol.value());
                }
            } else if constexpr (std::same_as<Spec, ReferenceSpec>) {
                byte(6);
                key(scalar.target.value());
            }
        }, spec);
    }

private:
    void byte(std::uint8_t value) {
        sink_(value);
    }

    void range(const auto& spec) {
        integer(static_cast<std::uint64_t>(spec.min.value()), 8);
        integer(static_cast<std::uint64_t>(spec.max.value()), 8);
        key(spec.unit.value());
    }

    Sink sink_;
};

void encode_schema(const SchemaSpec& schema, auto sink) {
    SchemaEncoding hash{sink};
    hash.key("corerpg.typed.schema");
    hash.integer(1, 4);
    hash.key(schema.name_space.value());
    hash.integer(schema.version, 4);
    hash.integer(schema.types.size(), 4);
    for (const auto& type : schema.types) {
        hash.key(type.id.value());
        hash.integer(type.properties.size(), 4);
        for (const auto& property : type.properties) {
            hash.key(property.id.value());
            hash.integer(static_cast<std::uint8_t>(property.presence), 1);
            hash.integer(static_cast<std::uint8_t>(property.mutability), 1);
            hash.integer(static_cast<std::uint8_t>(property.visibility), 1);
            const auto* collection = std::get_if<CollectionSpec>(&property.value);
            hash.integer(collection == nullptr ? 0U : 1U, 1);
            if (collection != nullptr) {
                hash.integer(collection->min_count, 4);
                hash.integer(collection->max_count, 4);
            }
            hash.add(scalar_spec(property));
        }
    }
    hash.integer(schema.conservation.size(), 4);
    for (const auto& rule : schema.conservation) {
        hash.key(rule.id.value());
        hash.integer(rule.members.size(), 4);
        for (const auto member : rule.members) {
            hash.key(member.type.value());
            hash.key(member.property.value());
        }
    }
}

std::uint64_t schema_fingerprint(const SchemaSpec& schema) noexcept {
    std::uint64_t hash{14695981039346656037ULL};
    encode_schema(schema, [&hash](std::uint8_t byte) {
        hash = (hash ^ byte) * std::uint64_t{1099511628211};
    });
    return hash;
}

ValueStatus validate_reference(const ReferenceSpec& spec, const ReferenceValue& value,
                               std::span<const EntityTypeBinding> bindings) noexcept {
    if (!value.entity.is_valid()) {
        return ValueStatus::invalid_reference;
    }
    if (!valid_key(value.type.value())) {
        return ValueStatus::invalid_key;
    }
    if (value.type != spec.target) {
        return ValueStatus::reference_type_mismatch;
    }
    const auto binding = std::ranges::lower_bound(bindings, value.entity, {}, &EntityTypeBinding::entity);
    if (binding == bindings.end() || binding->entity != value.entity) {
        return ValueStatus::unresolved_reference;
    }
    return binding->type == spec.target ? ValueStatus::ok : ValueStatus::reference_type_mismatch;
}

ValueStatus validate_scalar(const ScalarSpec& spec, const ScalarValue& value,
                            std::span<const EntityTypeBinding> bindings) noexcept {
    return std::visit([&value, bindings](const auto& scalar) -> ValueStatus {
        using Spec = std::decay_t<decltype(scalar)>;
        if constexpr (std::same_as<Spec, BooleanSpec>) {
            return std::holds_alternative<BooleanValue>(value) ? ValueStatus::ok : ValueStatus::wrong_kind;
        } else if constexpr (std::same_as<Spec, EnumSpec>) {
            const auto* symbol = std::get_if<EnumId>(&value);
            if (symbol == nullptr) {
                return ValueStatus::wrong_kind;
            }
            if (!valid_key(symbol->value())) {
                return ValueStatus::invalid_key;
            }
            return std::ranges::binary_search(scalar.symbols, *symbol)
                       ? ValueStatus::ok : ValueStatus::unknown_enum_symbol;
        } else if constexpr (std::same_as<Spec, ReferenceSpec>) {
            const auto* reference = std::get_if<ReferenceValue>(&value);
            return reference == nullptr ? ValueStatus::wrong_kind : validate_reference(scalar, *reference, bindings);
        } else {
            using Number = std::conditional_t<std::same_as<Spec, SignedSpec>, SignedValue,
                std::conditional_t<std::same_as<Spec, UnsignedSpec>, UnsignedValue, FixedValue>>;
            const auto* number = std::get_if<Number>(&value);
            if (number == nullptr) {
                return ValueStatus::wrong_kind;
            }
            if (!valid_unit(number->unit)) {
                return ValueStatus::invalid_key;
            }
            if (number->unit != scalar.unit) {
                return ValueStatus::unit_mismatch;
            }
            if constexpr (std::same_as<Spec, FixedSpec>) {
                if (number->scale != scalar.scale) {
                    return ValueStatus::scale_mismatch;
                }
                return number->raw >= scalar.min && number->raw <= scalar.max
                           ? ValueStatus::ok : ValueStatus::out_of_range;
            } else {
                return number->amount >= scalar.min && number->amount <= scalar.max
                           ? ValueStatus::ok : ValueStatus::out_of_range;
            }
        }
    }, spec);
}

template <class Value, class Projection = std::identity>
bool sort_unique(std::span<Value> values, Projection projection = {}) {
    std::ranges::sort(values, {}, projection);
    return std::ranges::adjacent_find(values, {}, projection) == values.end();
}

} // namespace

std::shared_ptr<const std::vector<std::uint8_t>>
detail::canonical_descriptor(const SchemaRegistry& registry) {
    std::size_t size = 0;
    encode_schema(registry.schema(), [&size](std::uint8_t) { ++size; });
    auto bytes = std::make_shared<std::vector<std::uint8_t>>(size);
    auto next = bytes->begin();
    encode_schema(registry.schema(), [&next](std::uint8_t byte) { *next++ = byte; });
    return bytes;
}

struct SchemaRegistry::Storage {
    explicit Storage(const SchemaSpec& input, const Counts& counts)
        : bytes(counts.bytes), types(input.types.size()), properties(counts.properties),
          symbols(counts.symbols), rules(input.conservation.size()), members(counts.members) {}

    SchemaStatus populate(const SchemaSpec& input) {
        // All buffers already have their final sizes. Copying and sorting never invalidate views.
        std::size_t property_offset = 0;
        for (std::size_t index = 0; index < input.types.size(); ++index) {
            const auto& type = input.types[index];
            auto fields = std::span{properties}.subspan(property_offset, type.properties.size());
            property_offset += fields.size();
            for (std::size_t field = 0; field < fields.size(); ++field) {
                fields[field] = type.properties[field];
                auto& property = fields[field];
                property.id = copy(property.id);
                auto* scalar = std::get_if<ScalarSpec>(&property.value);
                if (scalar == nullptr) {
                    scalar = &std::get<CollectionSpec>(property.value).element;
                }
                if (!own_scalar(*scalar)) {
                    return SchemaStatus::duplicate_key;
                }
            }
            if (!sort_unique(fields, &PropertySpec::id)) {
                return SchemaStatus::duplicate_key;
            }
            types[index] = {copy(type.id), fields};
        }
        if (!sort_unique(std::span{types}, &TypeSpec::id)) {
            return SchemaStatus::duplicate_key;
        }

        std::size_t member_offset = 0;
        for (std::size_t index = 0; index < input.conservation.size(); ++index) {
            const auto& rule = input.conservation[index];
            auto keys = std::span{members}.subspan(member_offset, rule.members.size());
            member_offset += keys.size();
            for (std::size_t member = 0; member < keys.size(); ++member) {
                keys[member] = {copy(rule.members[member].type), copy(rule.members[member].property)};
            }
            if (!sort_unique(keys)) {
                return SchemaStatus::duplicate_key;
            }
            rules[index] = {copy(rule.id), keys};
        }
        if (!sort_unique(std::span{rules}, &ConservationSpec::id)) {
            return SchemaStatus::duplicate_key;
        }
        schema = {copy(input.name_space), input.version, types, rules};
        if (const auto status = validate_links(schema); status != SchemaStatus::ok) {
            return status;
        }
        fingerprint = schema_fingerprint(schema);
        return SchemaStatus::ok;
    }

    template <class Tag>
    Key<Tag> copy(Key<Tag> key) noexcept {
        const auto source = key.value();
        if (source.empty()) {
            return {};
        }
        char* const destination = bytes.data() + byte_offset;
        std::ranges::copy(source, destination);
        byte_offset += source.size();
        return Key<Tag>{std::string_view{destination, source.size()}};
    }

    bool own_scalar(ScalarSpec& spec) {
        return std::visit([this](auto& scalar) {
            using Spec = std::decay_t<decltype(scalar)>;
            if constexpr (std::same_as<Spec, EnumSpec>) {
                auto entries = std::span{symbols}.subspan(symbol_offset, scalar.symbols.size());
                symbol_offset += entries.size();
                std::ranges::transform(scalar.symbols, entries.begin(), [this](EnumId id) { return copy(id); });
                scalar.symbols = entries;
                return sort_unique(entries);
            } else if constexpr (std::same_as<Spec, ReferenceSpec>) {
                scalar.target = copy(scalar.target);
            } else if constexpr (!std::same_as<Spec, BooleanSpec>) {
                scalar.unit = copy(scalar.unit);
            }
            return true;
        }, spec);
    }

    std::vector<char> bytes;
    std::vector<TypeSpec> types;
    std::vector<PropertySpec> properties;
    std::vector<EnumId> symbols;
    std::vector<ConservationSpec> rules;
    std::vector<PropertyKey> members;
    std::size_t byte_offset{};
    std::size_t symbol_offset{};
    SchemaSpec schema;
    std::uint64_t fingerprint{};
};

SchemaRegistry::SchemaRegistry(std::shared_ptr<const Storage> storage) noexcept : storage_{std::move(storage)} {}

SchemaBuildResult SchemaRegistry::build(const SchemaSpec& input) noexcept {
    Counts counts;
    if (const auto status = preflight(input, counts); status != SchemaStatus::ok) {
        return {status, std::nullopt};
    }
    try {
        auto candidate = std::make_shared<Storage>(input, counts);
        if (const auto status = candidate->populate(input); status != SchemaStatus::ok) {
            return {status, std::nullopt};
        }
        return {SchemaStatus::ok, SchemaRegistry{std::move(candidate)}};
    } catch (const std::bad_alloc&) {
        return {SchemaStatus::allocation_failure, std::nullopt};
    }
}

const SchemaSpec& SchemaRegistry::schema() const noexcept { return storage_->schema; }

std::uint64_t SchemaRegistry::fingerprint() const noexcept { return storage_->fingerprint; }

const TypeSpec* SchemaRegistry::find_type(TypeId id) const noexcept {
    return valid_key(id.value()) ? find(schema().types, id) : nullptr;
}

const PropertySpec* SchemaRegistry::find_property(PropertyKey key) const noexcept {
    return valid_key(key.type.value()) && valid_key(key.property.value())
               ? typed::find_property(schema(), key) : nullptr;
}

ValueStatus SchemaRegistry::validate(PropertyKey key, const std::optional<ValueView>& value,
                                     std::span<const EntityTypeBinding> bindings) const noexcept {
    if (!valid_key(key.type.value()) || !valid_key(key.property.value())) {
        return ValueStatus::invalid_key;
    }
    const auto* property = typed::find_property(schema(), key);
    if (property == nullptr) {
        return ValueStatus::unknown_property;
    }
    if (bindings.size() > SchemaLimits::max_reference_bindings) {
        return ValueStatus::limit_exceeded;
    }
    EntityId previous;
    for (const auto binding : bindings) {
        if (binding.entity <= previous || find_type(binding.type) == nullptr) {
            return ValueStatus::invalid_bindings;
        }
        previous = binding.entity;
    }
    if (!value) {
        return property->presence == Presence::required ? ValueStatus::missing_required : ValueStatus::ok;
    }
    if (const auto* scalar = std::get_if<ScalarSpec>(&property->value)) {
        const auto* item = std::get_if<ScalarValue>(&*value);
        return item == nullptr ? ValueStatus::wrong_kind : validate_scalar(*scalar, *item, bindings);
    }

    const auto* items = std::get_if<std::span<const ScalarValue>>(&*value);
    if (items == nullptr) {
        return ValueStatus::wrong_kind;
    }
    const auto& collection = std::get<CollectionSpec>(property->value);
    if (items->size() > SchemaLimits::max_collection_items) {
        return ValueStatus::limit_exceeded;
    }
    if (items->size() < collection.min_count || items->size() > collection.max_count) {
        return ValueStatus::invalid_cardinality;
    }
    for (const auto& item : *items) {
        if (const auto status = validate_scalar(collection.element, item, bindings); status != ValueStatus::ok) {
            return status;
        }
    }
    return ValueStatus::ok;
}

} // namespace corerpg::typed
