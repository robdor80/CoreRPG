// I0 alternative A. The owning representation and all commits are CoreRPG's.
// Static field order is part of this fixture's schema, never an entity ID.
#include "lab.hpp"

#include <corerpg/campaign_persistence.hpp>
#include <corerpg/typed_state.hpp>

#include <algorithm>
#include <stdexcept>
#include <string>

namespace lab {
namespace {
using namespace corerpg;
using namespace corerpg::typed;

constexpr TypeId person{"resident"};
constexpr UnitId points{"points"};
constexpr std::array<PropertyId, 16> fields{
    PropertyId{"a_trait1"}, PropertyId{"a_trait2"}, PropertyId{"a_trait3"},
    PropertyId{"a_trait4"}, PropertyId{"a_trait5"}, PropertyId{"b1_reason"},
    PropertyId{"b2_attention"}, PropertyId{"b3_working_memory"}, PropertyId{"b4_flexibility"},
    PropertyId{"b5_learning"}, PropertyId{"c_dynamic1"}, PropertyId{"c_dynamic2"},
    PropertyId{"c_dynamic3"}, PropertyId{"c_dynamic4"}, PropertyId{"c_dynamic5"},
    PropertyId{"c_dynamic6"}};
enum Column : std::size_t {
    key, weight, target, context, trust, edge_tick, edge_cause, source, kind, appraisal,
    episode_tick, episode_cause, confidence, column_count
};
constexpr std::array<PropertyId, column_count> columns{
    PropertyId{"d_key"}, PropertyId{"d_weight"},
    PropertyId{"e1_target"}, PropertyId{"e2_context"}, PropertyId{"e3_trust"},
    PropertyId{"e4_tick"}, PropertyId{"e5_cause"}, PropertyId{"f1_source"}, PropertyId{"f2_kind"},
    PropertyId{"f3_appraisal"}, PropertyId{"f4_tick"}, PropertyId{"f5_cause"},
    PropertyId{"f6_confidence"}};

ScalarValue number(Id x) { return UnsignedValue{UnsignedInteger{x}, {}}; }
ScalarValue score(Score x) { return SignedValue{SignedInteger{x}, points}; }
ScalarValue reference(Id x) { return ReferenceValue{EntityId{x}, person}; }

Id number_of(const ScalarValue& v) { return std::get<UnsignedValue>(v).amount.value(); }
std::uint16_t small(const ScalarValue& v) { return static_cast<std::uint16_t>(number_of(v)); }
Id ref_of(const ScalarValue& v) { return std::get<ReferenceValue>(v).entity.value(); }
Score score_of(const ScalarValue& v) {
    return static_cast<Score>(std::get<SignedValue>(v).amount.value());
}

using Lists = std::array<std::span<const ScalarValue>, column_count>;
Lists lists(const auto& get) {
    Lists result{};
    for (std::size_t i = 0; i < columns.size(); ++i) {
        const auto read = get(columns[i]);
        if (read.value) result[i] = std::get<std::span<const ScalarValue>>(*read.value);
        else if (read.status != ReadStatus::absent) throw std::logic_error("A: unknown column");
    }
    return result;
}

// Core checks ranges, type and existence of every reference. All additional
// invariants read only the owner's row. Nothing depends on a peer's state.
bool domain(const CompositeValidation& v) {
    if (v.phase == ValidationPhase::apply) {
        const auto& tx = *v.transaction;
        return tx.principal == 1 && tx.authority == 1 && tx.provenance == 1 &&
               tx.action_kind >= 1 && tx.action_kind <= 3;
    }
    const auto entity = v.after.entity(v.anchor);
    if (!entity || entity->type != person || entity->lifecycle != Lifecycle::active) return false;
    const auto get = [&](PropertyId id) { return v.after.property(v.anchor, id); };
    const auto a = lists(get);
    const bool enabled = !a[key].empty();
    for (auto field : fields) if (get(field).value.has_value() != enabled) return false;
    if (!enabled) return std::ranges::all_of(a, [](auto s) { return s.empty(); });

    // A present collection cannot be empty (schema min_count >= 1).
    if (a[key].size() != a[weight].size()) return false;
    for (std::size_t i = 1; i < a[key].size(); ++i)
        if (number_of(a[key][i - 1]) >= number_of(a[key][i])) return false;
    for (std::size_t c = target; c < column_count; ++c)
        if (a[c].size() != a[c < source ? target : source].size()) return false;
    Id previous{};
    for (const auto& peer : a[target]) {
        const auto id = ref_of(peer);
        if (id == v.anchor.value() || id <= previous) return false;
        previous = id;
    }
    previous = 0;
    for (std::size_t i = 0; i < a[source].size(); ++i) {
        const auto cause = number_of(a[episode_cause][i]);
        if (ref_of(a[source][i]) == v.anchor.value() || cause <= previous) return false;
        previous = cause;
    }
    return true;
}

Profile make_profile(std::size_t residents, bool indexed) {
    const ScalarSpec bounded = SignedSpec{SignedInteger{-1000}, SignedInteger{1000}, points};
    const auto range = [](Id lo, Id hi) {
        return UnsignedSpec{UnsignedInteger{lo}, UnsignedInteger{hi}, {}};
    };
    const ScalarSpec stamp = range(1, UINT64_MAX);
    const ScalarSpec ref = ReferenceSpec{person};
    const std::array<ScalarSpec, column_count> types{
        range(1, 256), bounded, ref, range(1, 16), bounded, stamp, stamp,
        ref, range(1, 16), bounded, stamp, stamp, range(0, 1000)};
    std::array<PropertySpec, fields.size() + columns.size()> specs{};
    for (std::size_t i = 0; i < fields.size(); ++i)
        specs[i] = {fields[i], bounded, Presence::optional,
                    i == 10 ? Mutability::effect_mutable : Mutability::read_only};
    for (std::size_t c = 0; c < columns.size(); ++c) {
        const CollectionSpec list{types[c], c < target ? 8u : 1u,
                                  c < target ? 8u : static_cast<std::uint32_t>(SchemaLimits::max_collection_items)};
        specs[fields.size() + c] = {columns[c], list, Presence::optional,
                                    c < target ? Mutability::read_only : Mutability::effect_mutable};
    }
    const TypeSpec type{person, specs};
    const auto schema = SchemaRegistry::build({NamespaceId{"lab.i0"}, 1, {&type, 1}, {}});
    if (schema.status != SchemaStatus::ok) throw std::runtime_error("A: schema rejected");
    CampaignId campaign{3, 5, 1};
    for (unsigned i = 0; i < 8; ++i) campaign[8 + i] = static_cast<std::uint8_t>(Id{residents} >> (8 * i));
    return {campaign, *schema.registry, 305, 1, nullptr, domain, nullptr,
            SaveBudget{{}, 4096, 16 * 1024 * 1024 + 180}, {}, DependencyProjection{1, {}, indexed}};
}

// The same encoder serves enrollment and whole-collection edits.
void encode(std::span<const Edge>, auto put) {
    put(target, &Edge::target, reference);
    put(context, &Edge::context, number);
    put(trust, &Edge::trust, score);
    put(edge_tick, &Edge::tick, number);
    put(edge_cause, &Edge::cause, number);
}
void encode(std::span<const Episode>, auto put) {
    put(source, &Episode::source, reference);
    put(kind, &Episode::kind, number);
    put(appraisal, &Episode::appraisal, score);
    put(episode_tick, &Episode::tick, number);
    put(episode_cause, &Episode::cause, number);
    put(confidence, &Episode::confidence, number);
}

class Typed final : public Store {
    WorldState world;
    Timeline timeline;
    RandomStreams rng{3505};
    Profile profile;
    std::optional<CampaignArchiveSnapshot> snapshot;
    void retain(bool on) override {
        if (on) snapshot.emplace(CampaignPersistence::capture(world, rng, timeline));
        else snapshot.reset();
    }

    bool commit(std::span<const EntityTarget> actors, std::span<const EntityId> reads,
                std::span<const CompositeEffect> effects, Id action) {
        const auto revision = world.revision();
        const CompositeTransaction tx{1, profile.campaign, revision, 1,
            std::get<EntityId>(actors.front()), 1, 1, revision, action, actors, reads, effects};
        const auto result = TypedState::apply(world, tx);
        if (world.revision() != revision + (result.status == StateStatus::ok))
            throw std::logic_error("A: non-atomic revision");
        return result.status == StateStatus::ok;
    }

    template<class Item>
    bool replace(Id owner, std::span<const Item> rows) {
        const EntityId id{owner};
        if (rows.size() > SchemaLimits::max_collection_items ||
            !TypedState::property(world, id, fields.front()).value) return false;
        const EntityTarget actor{id};
        constexpr std::size_t width = std::same_as<Item, Edge> ? 5 : 6;
        std::array<CompositeEffect, width> effects{};
        std::vector<CompositeScalar> atoms;
        atoms.reserve(width * rows.size());
        std::vector<EntityId> reads;
        reads.reserve(rows.size());
        std::size_t at{};
        encode(rows, [&](Column c, auto member, auto convert) {
            if (rows.empty()) {
                effects[at++] = EditEntity{id, UnsetProperty{columns[c]}};
                return;
            }
            const auto start = atoms.size();
            for (const auto& row : rows) {
                auto atom = convert(row.*member);
                if (auto* ref = std::get_if<ReferenceValue>(&atom); ref && ref->entity != id)
                    reads.push_back(ref->entity);
                atoms.emplace_back(atom);
            }
            const auto values = std::span<const CompositeScalar>{atoms}.subspan(start);
            effects[at++] = EditEntity{id, CompositeProperty{columns[c], values}};
        });
        // The entire replacement list must be in scope, even for one append.
        std::ranges::sort(reads);
        const auto unique = std::ranges::unique(reads);
        return commit({&actor, 1}, {reads.begin(), unique.begin()}, effects,
                      std::same_as<Item, Edge> ? 2 : 3);
    }

public:
    Typed(std::size_t n, bool indexed) : profile{make_profile(n, indexed)} {
        if (!n || n > 30'000) throw std::invalid_argument("fixture scale");
        for (std::size_t i = 0; i < n; ++i)
            if (!world.create_entity().is_valid()) throw std::runtime_error("A: create resident");
    }

    bool activate(const Input& input) override {
        if (input.size() != world.entity_count()) throw std::invalid_argument("A: resident count");
        // Exact storage for borrowed enrollment views. No retained copy of the input.
        std::size_t properties{}, items{};
        for (const auto& r : input) {
            if (!r.enabled) {
                if (r != Row{}) throw std::invalid_argument("A: data on disabled row");
                continue;
            }
            properties += 18 + 5 * !r.edges.empty() + 6 * !r.episodes.empty();
            items += 2 * r.interests.size() + 5 * r.edges.size() + 6 * r.episodes.size();
        }
        std::vector<EntityEnrollment> entries;
        std::vector<InitialProperty> props;
        std::vector<ScalarValue> atoms;
        entries.reserve(input.size());
        props.reserve(properties);
        atoms.reserve(items);
        for (const auto& r : input) {
            const auto first = props.size();
            if (r.enabled) {
                for (std::size_t i = 0; i < fields.size(); ++i)
                    props.push_back({fields[i], score(r.fields[i])});
                const auto append = [&](const auto& rows, Column c, auto member, auto convert) {
                    const auto from = atoms.size();
                    for (const auto& item : rows) atoms.push_back(convert(item.*member));
                    props.push_back({columns[c], std::span<const ScalarValue>{atoms}.subspan(from)});
                };
                append(r.interests, key, &Interest::key, number);
                append(r.interests, weight, &Interest::weight, score);
                if (!r.edges.empty()) encode(r.edges, [&](auto... args) { append(r.edges, args...); });
                if (!r.episodes.empty()) encode(r.episodes, [&](auto... args) { append(r.episodes, args...); });
            }
            entries.push_back({EntityId{entries.size() + 1}, person, Lifecycle::active,
                               std::span<const InitialProperty>{props}.subspan(first)});
        }
        const auto revision = world.revision();
        const auto status = TypedState::activate(world, timeline, profile, entries);
        if (world.revision() != revision + (status == StateStatus::ok))
            throw std::logic_error("A: non-atomic activation");
        // Only a real limit rejection is a valid negative result for a scale run.
        if (status != StateStatus::ok && status != StateStatus::limit_exceeded)
            throw std::runtime_error("A: activation status " + std::to_string(static_cast<unsigned>(status)));
        return status == StateStatus::ok;
    }

    Row read(Id owner) const override {
        const auto get = [&](PropertyId p) { return TypedState::property(world, EntityId{owner}, p); };
        Row row;
        if (!get(fields.front()).value) return row;
        row.enabled = true;
        for (std::size_t i = 0; i < fields.size(); ++i)
            row.fields[i] = score_of(std::get<ScalarValue>(get(fields[i]).value.value()));
        const auto a = lists(get);
        row.interests.resize(a[key].size());
        for (std::size_t i = 0; i < row.interests.size(); ++i)
            row.interests[i] = {small(a[key][i]), score_of(a[weight][i])};
        row.edges.resize(a[target].size());
        for (std::size_t i = 0; i < row.edges.size(); ++i)
            row.edges[i] = {ref_of(a[target][i]), number_of(a[edge_tick][i]),
                            number_of(a[edge_cause][i]), small(a[context][i]), score_of(a[trust][i])};
        row.episodes.resize(a[source].size());
        for (std::size_t i = 0; i < row.episodes.size(); ++i)
            row.episodes[i] = {ref_of(a[source][i]), number_of(a[episode_tick][i]),
                               number_of(a[episode_cause][i]), small(a[kind][i]),
                               score_of(a[appraisal][i]), small(a[confidence][i])};
        return row;
    }

    Score peek(Id owner) const override {
        const auto value = TypedState::property(world, EntityId{owner}, fields[10]);
        if (!value.value) throw std::out_of_range("no profile");
        return score_of(std::get<ScalarValue>(*value.value));
    }

    bool adjust(std::span<const Id> ids, int delta) override {
        if (ids.empty() || ids.size() > StateLimits::max_effects || (delta != 1 && delta != -1))
            return false;
        std::array<EntityTarget, StateLimits::max_effects> actors;
        std::array<CompositeEffect, StateLimits::max_effects> effects;
        for (std::size_t i = 0; i < ids.size(); ++i) {
            actors[i] = EntityId{ids[i]};
            effects[i] = EditEntity{actors[i], AdjustProperty{fields[10], 1, delta < 0}};
        }
        return commit(std::span{actors}.first(ids.size()), {}, std::span{effects}.first(ids.size()), 1);
    }

    bool replace_edges(Id owner, std::span<const Edge> rows) override { return replace(owner, rows); }
    bool replace_episodes(Id owner, std::span<const Episode> rows) override { return replace(owner, rows); }

    Bytes save() const override {
        auto result = CampaignPersistence::serialize(CampaignPersistence::capture(world, rng, timeline));
        if (result.status != CampaignArchiveStatus::success) throw std::runtime_error("A: save rejected");
        return std::move(result.bytes);
    }

    bool load(std::span<const std::uint8_t> bytes) override {
        return CampaignPersistence::load_typed(bytes, world, rng, timeline, profile) ==
               CampaignArchiveStatus::success;
    }
};
} // namespace

std::unique_ptr<Store> typed(std::size_t residents, bool indexed) {
    return std::make_unique<Typed>(residents, indexed);
}
} // namespace lab
