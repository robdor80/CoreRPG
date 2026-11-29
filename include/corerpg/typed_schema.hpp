#pragma once

#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <type_traits>
#include <variant>

#include "corerpg/entity_id.hpp"

namespace corerpg::typed {

// Keys borrow their bytes. Registry creation takes an owning copy of all declarations.
template <class Tag>
class Key final {
public:
    constexpr Key() noexcept = default;
    constexpr explicit Key(std::string_view value) noexcept : value_{value} {}
    [[nodiscard]] constexpr std::string_view value() const noexcept { return value_; }
    constexpr auto operator<=>(const Key&) const noexcept = default;

private:
    std::string_view value_;
};

using NamespaceId = Key<struct NamespaceTag>;
using TypeId = Key<struct TypeTag>;
using PropertyId = Key<struct PropertyTag>;
using UnitId = Key<struct UnitTag>;
using EnumId = Key<struct EnumTag>;
using ConservationId = Key<struct ConservationTag>;

// Exact or widening integer construction only, with matching signedness.
template <class Rep>
class Integer final {
public:
    constexpr Integer() noexcept = default;

    template <std::integral Input>
        requires (!std::same_as<Input, bool> &&
                  std::is_signed_v<Input> == std::is_signed_v<Rep> &&
                  std::numeric_limits<Input>::digits <= std::numeric_limits<Rep>::digits)
    constexpr explicit Integer(Input value) noexcept : value_{static_cast<Rep>(value)} {}

    [[nodiscard]] constexpr Rep value() const noexcept { return value_; }
    constexpr auto operator<=>(const Integer&) const noexcept = default;

private:
    Rep value_{};
};

using SignedInteger = Integer<std::int64_t>;
using UnsignedInteger = Integer<std::uint64_t>;

// Decimal exponent for raw * 10^(-scale). Only 0 through 18 are supported.
enum class DecimalScale : std::uint8_t {};

struct BooleanSpec {};
struct SignedSpec { SignedInteger min; SignedInteger max; UnitId unit; };
struct UnsignedSpec { UnsignedInteger min; UnsignedInteger max; UnitId unit; };
struct FixedSpec { SignedInteger min; SignedInteger max; DecimalScale scale{}; UnitId unit; };
struct EnumSpec { std::span<const EnumId> symbols; };
struct ReferenceSpec { TypeId target; };
using ScalarSpec = std::variant<BooleanSpec, SignedSpec, UnsignedSpec, FixedSpec, EnumSpec, ReferenceSpec>;

struct CollectionSpec {
    ScalarSpec element;
    std::uint32_t min_count{};
    std::uint32_t max_count{};
};

enum class Presence : std::uint8_t { optional = 0, required = 1 };
enum class Mutability : std::uint8_t { read_only = 0, effect_mutable = 1 };
enum class Visibility : std::uint8_t { privileged_only = 0, authorized_observation = 1 };

struct PropertySpec {
    PropertyId id;
    std::variant<ScalarSpec, CollectionSpec> value;
    Presence presence{Presence::optional};
    Mutability mutability{Mutability::read_only};
    Visibility visibility{Visibility::privileged_only};
};

struct TypeSpec {
    TypeId id;
    std::span<const PropertySpec> properties;
};

struct PropertyKey {
    TypeId type;
    PropertyId property;
    constexpr auto operator<=>(const PropertyKey&) const noexcept = default;
};

// Declares an invariant of equal sums before and after an authorized operation.
// Each member names a required, mutable scalar of the same numeric kind, unit and scale.
struct ConservationSpec {
    ConservationId id;
    std::span<const PropertyKey> members;
};

struct SchemaSpec {
    NamespaceId name_space;
    std::uint32_t version{};
    std::span<const TypeSpec> types;
    std::span<const ConservationSpec> conservation;
};

class BooleanValue final {
public:
    constexpr BooleanValue() noexcept = default;
    template <std::same_as<bool> Input>
    constexpr explicit BooleanValue(Input value) noexcept : value_{value} {}
    [[nodiscard]] constexpr bool value() const noexcept { return value_; }
    constexpr bool operator==(const BooleanValue&) const noexcept = default;

private:
    bool value_{};
};

struct SignedValue {
    SignedInteger amount; UnitId unit;
    bool operator==(const SignedValue&) const = default;
};
struct UnsignedValue {
    UnsignedInteger amount; UnitId unit;
    bool operator==(const UnsignedValue&) const = default;
};
struct FixedValue {
    SignedInteger raw; DecimalScale scale{}; UnitId unit;
    bool operator==(const FixedValue&) const = default;
};
struct ReferenceValue {
    EntityId entity; TypeId type;
    bool operator==(const ReferenceValue&) const = default;
};
using ScalarValue = std::variant<BooleanValue, SignedValue, UnsignedValue, FixedValue, EnumId, ReferenceValue>;
using ValueView = std::variant<ScalarValue, std::span<const ScalarValue>>;

// A trusted, sorted slice of bindings for the current validation, possibly empty.
// The caller supplies campaign-local evidence from a single consistent view.
struct EntityTypeBinding { EntityId entity; TypeId type; };

struct SchemaLimits final {
    static constexpr std::size_t max_key_bytes = 64;
    static constexpr std::size_t max_schema_key_bytes = 256 * 1024;
    static constexpr std::size_t max_types = 256;
    static constexpr std::size_t max_properties_per_type = 128;
    static constexpr std::size_t max_properties = 2048;
    static constexpr std::size_t max_enum_symbols = 128;
    static constexpr std::size_t max_schema_enum_symbols = 8192;
    static constexpr std::size_t max_conservation_rules = 128;
    static constexpr std::size_t max_conservation_members = 32;
    static constexpr std::size_t max_collection_items = 256;
    static constexpr std::size_t max_reference_bindings = max_collection_items;
    static constexpr std::uint8_t max_scale = 18;
};

enum class SchemaStatus : std::uint8_t {
    ok,
    invalid_key,
    invalid_version,
    limit_exceeded,
    duplicate_key,
    invalid_descriptor,
    invalid_range,
    invalid_scale,
    invalid_cardinality,
    unknown_type,
    unknown_property,
    invalid_conservation,
    allocation_failure,
};

enum class ValueStatus : std::uint8_t {
    ok,
    unknown_property,
    missing_required,
    wrong_kind,
    invalid_key,
    unit_mismatch,
    scale_mismatch,
    out_of_range,
    unknown_enum_symbol,
    invalid_cardinality,
    invalid_reference,
    unresolved_reference,
    reference_type_mismatch,
    invalid_bindings,
    limit_exceeded,
};

struct SchemaBuildResult;

class SchemaRegistry final {
public:
    [[nodiscard]] static SchemaBuildResult build(const SchemaSpec& input) noexcept;

    // A copy shares immutable storage. Views remain valid while any owning copy lives.
    SchemaRegistry(const SchemaRegistry&) noexcept = default;
    SchemaRegistry& operator=(const SchemaRegistry&) noexcept = default;

    [[nodiscard]] const SchemaSpec& schema() const noexcept;
    [[nodiscard]] std::uint64_t fingerprint() const noexcept;
    [[nodiscard]] const TypeSpec* find_type(TypeId id) const noexcept;
    [[nodiscard]] const PropertySpec* find_property(PropertyKey key) const noexcept;

    // Privileged structural validation. A disengaged value denotes property absence.
    [[nodiscard]] ValueStatus validate(
        PropertyKey key, const std::optional<ValueView>& value,
        std::span<const EntityTypeBinding> bindings = {}) const noexcept;

private:
    struct Storage;
    explicit SchemaRegistry(std::shared_ptr<const Storage> storage) noexcept;
    std::shared_ptr<const Storage> storage_;
};

struct SchemaBuildResult {
    SchemaStatus status;
    std::optional<SchemaRegistry> registry;
};

} // namespace corerpg::typed
