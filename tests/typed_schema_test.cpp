#include <corerpg/typed_schema.hpp>

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <limits>
#include <string>
#include <type_traits>
#include <vector>

namespace {
using corerpg::EntityId;
using namespace corerpg::typed;

static_assert(!std::is_constructible_v<SignedInteger, std::uint64_t>);
static_assert(!std::is_constructible_v<UnsignedInteger, std::int64_t>);
static_assert(!std::is_constructible_v<SignedInteger, double>);
static_assert(!std::is_constructible_v<UnsignedInteger, bool>);
static_assert(!std::is_constructible_v<BooleanValue, int>);
static_assert(!std::is_convertible_v<int, SignedInteger>);
static_assert(!std::is_assignable_v<SignedInteger&, int>);
static_assert(!std::is_constructible_v<ScalarValue, int>);
static_assert(!std::is_convertible_v<TypeId, PropertyId>);

constexpr auto signed_min = std::numeric_limits<std::int64_t>::min();
constexpr auto signed_max = std::numeric_limits<std::int64_t>::max();
constexpr auto unsigned_max = std::numeric_limits<std::uint64_t>::max();
constexpr auto required = Presence::required;
constexpr auto mutable_property = Mutability::effect_mutable;
constexpr auto observed = Visibility::authorized_observation;

constexpr TypeId equipment{"equipment"};
constexpr TypeId vessel{"vessel"};
constexpr TypeId stockpile{"stockpile"};
constexpr TypeId tool{"tool"};
constexpr UnitId energy{"energy.mj"};
constexpr UnitId temperature{"temperature.celsius"};
constexpr UnitId ore{"ore.units"};
constexpr PropertyKey power{vessel, PropertyId{"energy"}};
constexpr PropertyKey backup{equipment, PropertyId{"energy"}};
constexpr PropertyKey heat{equipment, PropertyId{"temperature"}};
constexpr PropertyKey online{equipment, PropertyId{"online"}};
constexpr PropertyKey integrity{equipment, PropertyId{"integrity"}};
constexpr PropertyKey installed{vessel, PropertyId{"equipment"}};
constexpr PropertyKey materials{stockpile, PropertyId{"ore"}};
constexpr PropertyKey state{tool, PropertyId{"state"}};
constexpr PropertyKey repairs{tool, PropertyId{"repair_stock"}};

// Synthetic Star Trek fixture: equipment thermal readings, integrity and energy reserves.
struct TrekFixture {
    std::array<EnumId, 3> symbols{EnumId{"nominal"}, EnumId{"damaged"}, EnumId{"offline"}};
    std::array<PropertySpec, 4> equipment_fields{
        PropertySpec{heat.property, ScalarSpec{FixedSpec{
            SignedInteger{signed_min}, SignedInteger{signed_max}, DecimalScale{2}, temperature}}},
        PropertySpec{integrity.property, ScalarSpec{EnumSpec{symbols}}, required, mutable_property, observed},
        PropertySpec{backup.property, ScalarSpec{UnsignedSpec{
            UnsignedInteger{0U}, UnsignedInteger{unsigned_max}, energy}}, required, mutable_property},
        PropertySpec{online.property, ScalarSpec{BooleanSpec{}}},
    };
    std::array<PropertySpec, 2> vessel_fields{
        PropertySpec{installed.property, CollectionSpec{ReferenceSpec{equipment}, 1U, 3U}},
        PropertySpec{power.property, ScalarSpec{UnsignedSpec{
            UnsignedInteger{0U}, UnsignedInteger{unsigned_max}, energy}}, required, mutable_property},
    };
    std::array<TypeSpec, 2> types{TypeSpec{vessel, vessel_fields}, TypeSpec{equipment, equipment_fields}};
    std::array<PropertyKey, 2> energy_members{power, backup};
    std::array<PropertyKey, 1> storage_members{backup};
    std::array<ConservationSpec, 2> rules{
        ConservationSpec{ConservationId{"system_energy"}, energy_members},
        ConservationSpec{ConservationId{"storage_energy"}, storage_members},
    };
    SchemaSpec schema{NamespaceId{"test.trek"}, 7, types, rules};
};

// Synthetic Nimroel fixture: a reserve of material and a broken tool requiring repair.
struct NimroelFixture {
    std::array<EnumId, 2> symbols{EnumId{"usable"}, EnumId{"broken"}};
    std::array<PropertySpec, 1> stockpile_fields{
        PropertySpec{materials.property, ScalarSpec{UnsignedSpec{
            UnsignedInteger{0U}, UnsignedInteger{50U}, ore}}, required, mutable_property},
    };
    std::array<PropertySpec, 2> tool_fields{
        PropertySpec{state.property, ScalarSpec{EnumSpec{symbols}}, required, mutable_property},
        PropertySpec{repairs.property, ScalarSpec{ReferenceSpec{stockpile}}},
    };
    std::array<TypeSpec, 2> types{TypeSpec{stockpile, stockpile_fields}, TypeSpec{tool, tool_fields}};
    std::array<PropertyKey, 1> members{materials};
    std::array<ConservationSpec, 1> rules{ConservationSpec{ConservationId{"ore_transfer"}, members}};
    SchemaSpec schema{NamespaceId{"test.nimroel"}, 1, types, rules};
};

ValueView scalar(auto value) {
    return ScalarValue{value};
}

void expect_build_error(const SchemaSpec& schema, SchemaStatus error) {
    const auto result = SchemaRegistry::build(schema);
    EXPECT_EQ(result.status, error);
    EXPECT_FALSE(result.registry);
}

TEST(TypedSchema, TrekSchemaHasCanonicalOrderAndStableFingerprint) {
    TrekFixture trek;
    const auto first = SchemaRegistry::build(trek.schema);
    ASSERT_EQ(first.status, SchemaStatus::ok);
    ASSERT_TRUE(first.registry);
    // Golden computed by independently encoding the v1 descriptor as little-endian bytes.
    EXPECT_EQ(first.registry->fingerprint(), 0x140c72f10285c9adULL);
    EXPECT_EQ(first.registry->schema().types.front().id, equipment);
    EXPECT_EQ(first.registry->schema().types.front().properties.front().id, backup.property);
    EXPECT_EQ(first.registry->schema().conservation.front().id, ConservationId{"storage_energy"});

    std::ranges::reverse(trek.types);
    std::ranges::reverse(trek.equipment_fields);
    std::ranges::reverse(trek.vessel_fields);
    std::ranges::reverse(trek.symbols);
    std::ranges::reverse(trek.rules);
    std::ranges::reverse(trek.energy_members);
    const auto second = SchemaRegistry::build(trek.schema);
    ASSERT_EQ(second.status, SchemaStatus::ok);
    EXPECT_EQ(second.registry->fingerprint(), first.registry->fingerprint());

    const auto rebuilt = SchemaRegistry::build(first.registry->schema());
    ASSERT_EQ(rebuilt.status, SchemaStatus::ok);
    EXPECT_EQ(rebuilt.registry->fingerprint(), first.registry->fingerprint());
}

TEST(TypedSchema, FingerprintCommitsToVersionAndDescriptorSemantics) {
    TrekFixture trek;
    const auto initial = SchemaRegistry::build(trek.schema);
    ASSERT_EQ(initial.status, SchemaStatus::ok);
    const auto fingerprint = initial.registry->fingerprint();
    auto expect_difference = [&](const SchemaSpec& schema) {
        const auto changed = SchemaRegistry::build(schema);
        ASSERT_EQ(changed.status, SchemaStatus::ok);
        EXPECT_NE(changed.registry->fingerprint(), fingerprint);
    };

    auto changed = trek.schema;
    ++changed.version;
    expect_difference(changed);
    changed = trek.schema;
    changed.name_space = NamespaceId{"test.other"};
    expect_difference(changed);
    trek.equipment_fields[0].visibility = observed;
    expect_difference(trek.schema);
    trek.equipment_fields[0].visibility = Visibility::privileged_only;
    trek.equipment_fields[0].presence = required;
    expect_difference(trek.schema);
    trek.equipment_fields[0].presence = Presence::optional;
    trek.equipment_fields[0].mutability = mutable_property;
    expect_difference(trek.schema);
    trek.equipment_fields[0].mutability = Mutability::read_only;
    auto& fixed = std::get<FixedSpec>(std::get<ScalarSpec>(trek.equipment_fields[0].value));
    fixed.scale = DecimalScale{3};
    expect_difference(trek.schema);
    fixed.scale = DecimalScale{2};
    fixed.unit = UnitId{"temperature.kelvin"};
    expect_difference(trek.schema);
    fixed.unit = temperature;
    fixed.min = SignedInteger{signed_min + 1};
    expect_difference(trek.schema);
    fixed.min = SignedInteger{signed_min};
    auto& collection = std::get<CollectionSpec>(trek.vessel_fields[0].value);
    ++collection.max_count;
    expect_difference(trek.schema);
    --collection.max_count;
    std::get<ReferenceSpec>(collection.element).target = vessel;
    expect_difference(trek.schema);
    std::get<ReferenceSpec>(collection.element).target = equipment;
    trek.symbols[1] = EnumId{"broken"};
    expect_difference(trek.schema);
    trek.symbols[1] = EnumId{"damaged"};
    trek.rules[0].members = trek.storage_members;
    expect_difference(trek.schema);
}

TEST(TypedSchema, RegistryOwnsDeclarationsAndSharedCopiesKeepViewsAlive) {
    const auto registry = [] {
        std::string name = "owned.schema";
        std::string symbol = "created";
        std::array entries{EnumId{symbol}};
        std::array fields{PropertySpec{PropertyId{"value"}, ScalarSpec{EnumSpec{entries}}}};
        std::array types{TypeSpec{TypeId{"record"}, fields}};
        auto result = SchemaRegistry::build({NamespaceId{name}, 1, types, {}});
        name.assign(name.size(), 'x');
        symbol.assign(symbol.size(), 'x');
        entries[0] = EnumId{"other"};
        fields[0].id = PropertyId{"other"};
        types[0].id = TypeId{"other"};
        return result;
    }();
    ASSERT_EQ(registry.status, SchemaStatus::ok);
    const auto copy = *registry.registry;
    EXPECT_EQ(copy.schema().name_space, NamespaceId{"owned.schema"});
    const PropertyKey key{TypeId{"record"}, PropertyId{"value"}};
    ASSERT_NE(copy.find_property(key), nullptr);
    EXPECT_EQ(copy.validate(key, scalar(EnumId{"created"})), ValueStatus::ok);
    EXPECT_EQ(copy.validate(key, scalar(EnumId{"other"})), ValueStatus::unknown_enum_symbol);
    EXPECT_EQ(copy.find_type(TypeId{"missing"}), nullptr);
    EXPECT_EQ(copy.find_type(TypeId{"?"}), nullptr);
}

TEST(TypedSchema, RejectsMalformedKeysAndDescriptors) {
    TrekFixture trek;
    trek.schema.version = 0;
    expect_build_error(trek.schema, SchemaStatus::invalid_version);
    trek.schema.version = 1;
    for (const auto bad : {"", ".test", "test..trek", "test.", "test.7trek", "TEST", "t\xc3\xa9"}) {
        trek.schema.name_space = NamespaceId{bad};
        expect_build_error(trek.schema, SchemaStatus::invalid_key);
    }
    trek.schema.name_space = NamespaceId{std::string_view{"a\0b", 3}};
    expect_build_error(trek.schema, SchemaStatus::invalid_key);
    const std::string too_long(SchemaLimits::max_key_bytes + 1, 'x');
    trek.schema.name_space = NamespaceId{too_long};
    expect_build_error(trek.schema, SchemaStatus::invalid_key);
    trek.schema.name_space = NamespaceId{"test.trek"};
    trek.equipment_fields[0].presence = static_cast<Presence>(255);
    expect_build_error(trek.schema, SchemaStatus::invalid_descriptor);
    trek.equipment_fields[0].presence = Presence::optional;
    trek.equipment_fields[0].mutability = static_cast<Mutability>(255);
    expect_build_error(trek.schema, SchemaStatus::invalid_descriptor);
    trek.equipment_fields[0].mutability = Mutability::read_only;
    trek.equipment_fields[0].visibility = static_cast<Visibility>(255);
    expect_build_error(trek.schema, SchemaStatus::invalid_descriptor);
    trek.equipment_fields[0].visibility = Visibility::privileged_only;
    trek.equipment_fields[1].value = ScalarSpec{EnumSpec{}};
    expect_build_error(trek.schema, SchemaStatus::invalid_descriptor);
    expect_build_error({NamespaceId{"empty"}, 1, {}, {}}, SchemaStatus::invalid_descriptor);
}

TEST(TypedSchema, RejectsDuplicateIdentifiersInEveryScope) {
    TrekFixture trek;
    trek.types[0].id = equipment;
    expect_build_error(trek.schema, SchemaStatus::duplicate_key);
    trek.types[0].id = vessel;
    trek.vessel_fields[0].id = power.property;
    expect_build_error(trek.schema, SchemaStatus::duplicate_key);
    trek.vessel_fields[0].id = installed.property;
    trek.symbols[0] = trek.symbols[1];
    expect_build_error(trek.schema, SchemaStatus::duplicate_key);
    trek.symbols[0] = EnumId{"nominal"};
    trek.rules[1].id = trek.rules[0].id;
    expect_build_error(trek.schema, SchemaStatus::duplicate_key);
    trek.rules[1].id = ConservationId{"storage_energy"};
    trek.energy_members[0] = backup;
    expect_build_error(trek.schema, SchemaStatus::duplicate_key);
}

TEST(TypedSchema, RejectsBadRangesScalesUnitsLinksAndCardinalities) {
    TrekFixture trek;
    auto& fixed = std::get<FixedSpec>(std::get<ScalarSpec>(trek.equipment_fields[0].value));
    fixed.min = SignedInteger{42};
    fixed.max = SignedInteger{41};
    expect_build_error(trek.schema, SchemaStatus::invalid_range);
    fixed.max = SignedInteger{42};
    fixed.scale = DecimalScale{19};
    expect_build_error(trek.schema, SchemaStatus::invalid_scale);
    fixed.scale = DecimalScale{18};
    fixed.unit = UnitId{"meters."};
    expect_build_error(trek.schema, SchemaStatus::invalid_key);
    fixed.unit = temperature;

    auto& collection = std::get<CollectionSpec>(trek.vessel_fields[0].value);
    collection.min_count = 4;
    expect_build_error(trek.schema, SchemaStatus::invalid_cardinality);
    collection.max_count = std::numeric_limits<std::uint32_t>::max();
    expect_build_error(trek.schema, SchemaStatus::limit_exceeded);
    collection.max_count = 4;
    std::get<ReferenceSpec>(collection.element).target = TypeId{"ghost"};
    expect_build_error(trek.schema, SchemaStatus::unknown_type);
    collection.element = ReferenceSpec{equipment};
    EXPECT_EQ(SchemaRegistry::build(trek.schema).status, SchemaStatus::ok);
}

TEST(TypedSchema, ConservationRequiresCompatibleRequiredMutableNumericProperties) {
    TrekFixture trek;
    trek.energy_members[0] = {vessel, PropertyId{"missing"}};
    expect_build_error(trek.schema, SchemaStatus::unknown_property);
    trek.energy_members[0] = integrity;
    expect_build_error(trek.schema, SchemaStatus::invalid_conservation);
    trek.energy_members[0] = heat;
    expect_build_error(trek.schema, SchemaStatus::invalid_conservation);
    trek.energy_members[0] = power;
    auto& other = std::get<UnsignedSpec>(std::get<ScalarSpec>(trek.vessel_fields[1].value));
    other.unit = ore;
    expect_build_error(trek.schema, SchemaStatus::invalid_conservation);
    other.unit = energy;
    trek.vessel_fields[1].mutability = Mutability::read_only;
    expect_build_error(trek.schema, SchemaStatus::invalid_conservation);
    trek.vessel_fields[1].mutability = mutable_property;
    trek.vessel_fields[1].presence = Presence::optional;
    expect_build_error(trek.schema, SchemaStatus::invalid_conservation);
    trek.vessel_fields[1].presence = required;
    trek.equipment_fields[2].value = ScalarSpec{FixedSpec{SignedInteger{0}, SignedInteger{100}, DecimalScale{2}, energy}};
    trek.vessel_fields[1].value = ScalarSpec{FixedSpec{SignedInteger{0}, SignedInteger{100}, DecimalScale{3}, energy}};
    expect_build_error(trek.schema, SchemaStatus::invalid_conservation);
    std::get<FixedSpec>(std::get<ScalarSpec>(trek.vessel_fields[1].value)).scale = DecimalScale{2};
    EXPECT_EQ(SchemaRegistry::build(trek.schema).status, SchemaStatus::ok);
    trek.rules[0].members = {};
    expect_build_error(trek.schema, SchemaStatus::invalid_conservation);
}

TEST(TypedSchema, EnforcesAggregateResourceLimits) {
    TrekFixture trek;
    const std::vector<TypeSpec> many_types(SchemaLimits::max_types + 1, trek.types.front());
    auto schema = trek.schema;
    schema.types = many_types;
    expect_build_error(schema, SchemaStatus::limit_exceeded);
    const std::vector<ConservationSpec> many_rules(SchemaLimits::max_conservation_rules + 1, trek.rules.front());
    schema = trek.schema;
    schema.conservation = many_rules;
    expect_build_error(schema, SchemaStatus::limit_exceeded);
    const std::vector<PropertyKey> many_members(SchemaLimits::max_conservation_members + 1, power);
    trek.rules[0].members = many_members;
    expect_build_error(trek.schema, SchemaStatus::limit_exceeded);
    trek.rules[0].members = trek.energy_members;
    const std::vector<PropertySpec> many_fields(SchemaLimits::max_properties_per_type + 1, trek.vessel_fields.front());
    trek.types[0].properties = many_fields;
    expect_build_error(trek.schema, SchemaStatus::limit_exceeded);
    const auto fields_at_limit = std::span{many_fields}.first(SchemaLimits::max_properties_per_type);
    const std::vector<TypeSpec> dense_types(
        SchemaLimits::max_properties / SchemaLimits::max_properties_per_type + 1,
        TypeSpec{vessel, fields_at_limit});
    schema = trek.schema;
    schema.types = dense_types;
    expect_build_error(schema, SchemaStatus::limit_exceeded);

    const std::vector<EnumId> many_symbols(SchemaLimits::max_enum_symbols + 1, EnumId{"abc"});
    auto& enumeration = std::get<EnumSpec>(std::get<ScalarSpec>(trek.equipment_fields[1].value));
    enumeration.symbols = many_symbols;
    trek.types[0].properties = trek.vessel_fields;
    expect_build_error(trek.schema, SchemaStatus::limit_exceeded);
    std::vector<PropertySpec> enum_fields(
        SchemaLimits::max_schema_enum_symbols / SchemaLimits::max_enum_symbols + 1, trek.equipment_fields[1]);
    for (auto& field : enum_fields) {
        field.value = ScalarSpec{EnumSpec{std::span{many_symbols}.first(SchemaLimits::max_enum_symbols)}};
    }
    trek.types[1].properties = enum_fields;
    expect_build_error(trek.schema, SchemaStatus::limit_exceeded);
    const std::string key(SchemaLimits::max_key_bytes, 'a');
    const std::vector<EnumId> long_symbols(SchemaLimits::max_enum_symbols, EnumId{key});
    for (auto& field : enum_fields) {
        field.value = ScalarSpec{EnumSpec{long_symbols}};
    }
    trek.types[1].properties = std::span{enum_fields}.first(
        SchemaLimits::max_schema_key_bytes / (SchemaLimits::max_key_bytes * SchemaLimits::max_enum_symbols) + 1);
    expect_build_error(trek.schema, SchemaStatus::limit_exceeded);
}

TEST(TypedValue, DistinguishesAbsenceFromFalseZeroAndEmpty) {
    TrekFixture trek;
    const auto result = SchemaRegistry::build(trek.schema);
    ASSERT_EQ(result.status, SchemaStatus::ok);
    const auto& registry = *result.registry;
    EXPECT_EQ(registry.validate(online, std::nullopt), ValueStatus::ok);
    EXPECT_EQ(registry.validate(online, scalar(BooleanValue{false})), ValueStatus::ok);
    EXPECT_EQ(registry.validate(online, scalar(UnsignedValue{UnsignedInteger{0U}, {}})), ValueStatus::wrong_kind);
    EXPECT_EQ(registry.validate(power, std::nullopt), ValueStatus::missing_required);
    EXPECT_EQ(registry.validate(power, scalar(UnsignedValue{UnsignedInteger{0U}, energy})), ValueStatus::ok);
    EXPECT_EQ(registry.validate(installed, std::nullopt), ValueStatus::ok);
    EXPECT_EQ(registry.validate(installed, ValueView{std::span<const ScalarValue>{}}), ValueStatus::invalid_cardinality);
    EXPECT_EQ(registry.validate({vessel, PropertyId{"?"}}, std::nullopt), ValueStatus::invalid_key);
    EXPECT_EQ(registry.validate({vessel, PropertyId{"missing"}}, std::nullopt), ValueStatus::unknown_property);
}

TEST(TypedValue, NumericExtremesUseRawIntegerComparisonsWithoutConversion) {
    constexpr PropertyKey displacement{equipment, PropertyId{"displacement"}};
    constexpr PropertyKey signed_bound{equipment, PropertyId{"signed_bound"}};
    constexpr PropertyKey unsigned_bound{equipment, PropertyId{"unsigned_bound"}};
    const std::array fields{
        PropertySpec{displacement.property, ScalarSpec{SignedSpec{SignedInteger{signed_min}, SignedInteger{signed_max}, {}}}},
        PropertySpec{signed_bound.property, ScalarSpec{SignedSpec{SignedInteger{signed_min + 1}, SignedInteger{signed_max - 1}, {}}}},
        PropertySpec{unsigned_bound.property, ScalarSpec{UnsignedSpec{UnsignedInteger{1U}, UnsignedInteger{unsigned_max - 1}, {}}}},
    };
    const std::array types{TypeSpec{equipment, fields}};
    const auto signed_schema = SchemaRegistry::build({NamespaceId{"test.numeric"}, 1, types, {}});
    ASSERT_EQ(signed_schema.status, SchemaStatus::ok);
    for (const auto edge : {signed_min, signed_max}) {
        EXPECT_EQ(signed_schema.registry->validate(displacement, scalar(SignedValue{SignedInteger{edge}, {}})), ValueStatus::ok);
        EXPECT_EQ(signed_schema.registry->validate(signed_bound, scalar(SignedValue{SignedInteger{edge}, {}})), ValueStatus::out_of_range);
    }
    for (const auto edge : {std::uint64_t{0}, unsigned_max}) {
        EXPECT_EQ(signed_schema.registry->validate(unsigned_bound, scalar(UnsignedValue{UnsignedInteger{edge}, {}})),
                  ValueStatus::out_of_range);
    }

    TrekFixture trek;
    const auto result = SchemaRegistry::build(trek.schema);
    ASSERT_EQ(result.status, SchemaStatus::ok);
    const auto& registry = *result.registry;
    EXPECT_EQ(registry.validate(power, scalar(UnsignedValue{UnsignedInteger{unsigned_max}, energy})), ValueStatus::ok);
    EXPECT_EQ(registry.validate(power, scalar(SignedValue{SignedInteger{-1}, energy})), ValueStatus::wrong_kind);
    EXPECT_EQ(registry.validate(power, scalar(UnsignedValue{UnsignedInteger{1U}, {}})), ValueStatus::unit_mismatch);
    EXPECT_EQ(registry.validate(power, scalar(UnsignedValue{UnsignedInteger{1U}, UnitId{"m."}})), ValueStatus::invalid_key);
    for (const auto edge : {signed_min, signed_max}) {
        EXPECT_EQ(registry.validate(heat, scalar(FixedValue{SignedInteger{edge}, DecimalScale{2}, temperature})), ValueStatus::ok);
    }
    EXPECT_EQ(registry.validate(heat, scalar(FixedValue{SignedInteger{100}, DecimalScale{1}, temperature})), ValueStatus::scale_mismatch);
    EXPECT_EQ(registry.validate(heat, scalar(FixedValue{SignedInteger{100}, DecimalScale{255}, temperature})), ValueStatus::scale_mismatch);
    EXPECT_EQ(registry.validate(heat, scalar(FixedValue{SignedInteger{100}, DecimalScale{2}, UnitId{"temperature.kelvin"}})),
              ValueStatus::unit_mismatch);
    EXPECT_EQ(registry.validate(heat, scalar(SignedValue{SignedInteger{100}, temperature})), ValueStatus::wrong_kind);
}

TEST(TypedValue, NimroelChecksReserveClosedEnumAndSingleReference) {
    NimroelFixture nimroel;
    const auto result = SchemaRegistry::build(nimroel.schema);
    ASSERT_EQ(result.status, SchemaStatus::ok);
    const auto& registry = *result.registry;
    EXPECT_EQ(registry.validate(materials, scalar(UnsignedValue{UnsignedInteger{50U}, ore})), ValueStatus::ok);
    EXPECT_EQ(registry.validate(materials, scalar(UnsignedValue{UnsignedInteger{51U}, ore})), ValueStatus::out_of_range);
    EXPECT_EQ(registry.validate(state, scalar(EnumId{"broken"})), ValueStatus::ok);
    EXPECT_EQ(registry.validate(state, scalar(EnumId{"lost"})), ValueStatus::unknown_enum_symbol);
    EXPECT_EQ(registry.validate(state, scalar(EnumId{"Broken"})), ValueStatus::invalid_key);
    EXPECT_EQ(registry.validate(state, scalar(BooleanValue{false})), ValueStatus::wrong_kind);

    const std::array bindings{EntityTypeBinding{EntityId{12}, stockpile}, EntityTypeBinding{EntityId{21}, tool}};
    EXPECT_EQ(registry.validate(repairs, scalar(ReferenceValue{EntityId{12}, stockpile}), bindings), ValueStatus::ok);
    EXPECT_EQ(registry.validate(repairs, scalar(ReferenceValue{EntityId{21}, stockpile}), bindings), ValueStatus::reference_type_mismatch);
    EXPECT_EQ(registry.validate(repairs, scalar(ReferenceValue{EntityId{12}, tool}), bindings), ValueStatus::reference_type_mismatch);
    EXPECT_EQ(registry.validate(repairs, scalar(ReferenceValue{EntityId{13}, stockpile}), bindings), ValueStatus::unresolved_reference);
    EXPECT_EQ(registry.validate(repairs, scalar(ReferenceValue{EntityId{12}, stockpile})), ValueStatus::unresolved_reference);
    EXPECT_EQ(registry.validate(repairs, scalar(ReferenceValue{EntityId{}, stockpile}), bindings), ValueStatus::invalid_reference);
    EXPECT_EQ(registry.validate(repairs, scalar(ReferenceValue{EntityId{12}, TypeId{"?"}}), bindings), ValueStatus::invalid_key);

    const std::array unsorted{bindings[1], bindings[0]};
    const std::array duplicate{bindings[0], bindings[0]};
    const std::array invalid{EntityTypeBinding{EntityId{12}, TypeId{"ghost"}}};
    const std::array zero{EntityTypeBinding{EntityId{}, stockpile}};
    for (const auto bad : {std::span<const EntityTypeBinding>{unsorted}, std::span<const EntityTypeBinding>{duplicate},
                           std::span<const EntityTypeBinding>{invalid}, std::span<const EntityTypeBinding>{zero}}) {
        EXPECT_EQ(registry.validate(repairs, scalar(ReferenceValue{EntityId{12}, stockpile}), bad), ValueStatus::invalid_bindings);
    }
}

TEST(TypedValue, CollectionsAreHomogeneousOrderedAndBounded) {
    TrekFixture trek;
    const auto result = SchemaRegistry::build(trek.schema);
    ASSERT_EQ(result.status, SchemaStatus::ok);
    const auto& registry = *result.registry;
    const std::array bindings{EntityTypeBinding{EntityId{1}, equipment},
                              EntityTypeBinding{EntityId{unsigned_max}, equipment}};
    std::array<ScalarValue, 3> values{
        ReferenceValue{EntityId{unsigned_max}, equipment}, ReferenceValue{EntityId{1}, equipment},
        ReferenceValue{EntityId{1}, equipment},
    };
    EXPECT_EQ(registry.validate(installed, ValueView{std::span<const ScalarValue>{values}}, bindings), ValueStatus::ok);
    EXPECT_EQ(std::get<ReferenceValue>(values[0]).entity, EntityId{unsigned_max});
    values[1] = BooleanValue{true};
    EXPECT_EQ(registry.validate(installed, ValueView{std::span<const ScalarValue>{values}}, bindings), ValueStatus::wrong_kind);
    EXPECT_EQ(registry.validate(installed, scalar(ReferenceValue{EntityId{1}, equipment}), bindings), ValueStatus::wrong_kind);
    EXPECT_EQ(registry.validate(heat, ValueView{std::span<const ScalarValue>{values}}), ValueStatus::wrong_kind);

    const std::vector<ScalarValue> too_many(SchemaLimits::max_collection_items + 1, values[0]);
    EXPECT_EQ(registry.validate(installed, ValueView{std::span<const ScalarValue>{too_many}}, bindings), ValueStatus::limit_exceeded);
    EXPECT_EQ(registry.validate(installed, ValueView{std::span<const ScalarValue>{too_many}.first(4)}, bindings),
              ValueStatus::invalid_cardinality);
    const std::vector<EntityTypeBinding> too_many_bindings(SchemaLimits::max_reference_bindings + 1, bindings[0]);
    EXPECT_EQ(registry.validate(installed, ValueView{std::span<const ScalarValue>{values}}, too_many_bindings),
              ValueStatus::limit_exceeded);
    std::get<CollectionSpec>(trek.vessel_fields[0].value).max_count = static_cast<std::uint32_t>(SchemaLimits::max_collection_items);
    const auto at_limit = SchemaRegistry::build(trek.schema);
    ASSERT_EQ(at_limit.status, SchemaStatus::ok);
    EXPECT_EQ(at_limit.registry->validate(installed,
                ValueView{std::span<const ScalarValue>{too_many}.first(SchemaLimits::max_collection_items)}, bindings),
              ValueStatus::ok);
}

} // namespace
