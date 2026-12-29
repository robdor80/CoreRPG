#include "agenda_internal.hpp"
#include "psychology_internal.hpp"
#include <corerpg/context_builder.hpp>
#include <corerpg/definition_id.hpp>
#include <corerpg/history.hpp>

namespace corerpg::psych {
namespace detail {
namespace {
U row_bytes(const body::Biology& b) {
    return 25 + 16 * b.measures.size();
}
std::int32_t projected(const Cell& c, const body::Measure& m, U start, U now) noexcept {
    TemporalAnchor anchor{};
    anchor.tick = start;
    anchor.definition.rule = {c.rate, m.minimum, m.maximum};
    anchor.definition.value = c.value;
    return static_cast<std::int32_t>(corerpg::detail::project(anchor, now));
}
bool participant(const AgendaRequest& r, EntityId id) {
    const auto* t = transfer(r);
    return t && (id == t->source || id == t->target);
}
} // namespace
void describe_body(Bytes& out, const Policy& p) {
    const auto& r = *p.body_rules;
    require(p.social_rules && r.version && r.enroll && r.apply && r.grant && !r.manifest.empty() &&
            !r.catalog.empty() && r.catalog.size() <= 64);
    auto key = [&](const std::string& name) {
        require(!name.empty() && name.size() <= 64 && DefinitionId::is_valid_text(name));
        put(out, name.size(), 1);
        out.insert(out.end(), name.begin(), name.end());
    };
    auto number = [&](std::int64_t n, unsigned bytes) { put(out, static_cast<U>(n), bytes); };
    put(out, r.version, 4);
    auto hash = HistoryPersistence::hash(r.manifest);
    out.insert(out.end(), hash.begin(), hash.end());
    put(out, r.catalog.size(), 1);
    std::string_view previous;
    for (const auto& b : r.catalog) {
        require(b.key > previous && b.version && b.profile &&
                b.profile <= p.descriptor.profiles.size() && !b.measures.empty() &&
                b.measures.size() <= body::width && !b.tasks.empty() && b.tasks.size() <= 8);
        previous = b.key;
        const auto& profile = p.descriptor.profiles[b.profile - 1];
        auto distinct = [&](const std::string& name) {
            require(!std::ranges::binary_search(profile.dimensions, name, {}, &Dimension::key));
        };
        key(b.key);
        put(out, b.version, 4);
        put(out, b.profile, 2);
        put(out, b.subsystem, 4);
        if (b.subsystem) {
            distinct(b.temporal_key);
            key(b.temporal_key);
            key(b.temporal_unit);
            require(b.temporal_scale <= 3);
            put(out, b.temporal_scale, 1);
        } else
            require(b.temporal_key.empty() && b.temporal_unit.empty() && !b.temporal_scale);
        put(out, b.measures.size(), 1);
        std::string_view last;
        for (const auto& m : b.measures) {
            require(m.key > last && m.key != b.temporal_key && m.scale <= 3 &&
                    m.minimum <= m.initial && m.initial <= m.maximum && m.max_rate >= 0 &&
                    m.rate >= -m.max_rate && m.rate <= m.max_rate);
            distinct(m.key);
            last = m.key;
            key(m.key);
            key(m.unit);
            put(out, m.scale, 1);
            for (auto v : {m.minimum, m.maximum, m.initial, m.rate, m.max_rate})
                number(v, 4);
        }
        last = {};
        put(out, b.tasks.size(), 1);
        for (const auto& t : b.tasks) {
            require(t.key > last && t.divisor && t.aptitude &&
                    t.aptitude <= profile.dimensions.size() &&
                    profile.dimensions[t.aptitude - 1].family == Family::aptitude &&
                    (!t.temporal_weight || b.subsystem) && t.key != b.temporal_key &&
                    !std::ranges::binary_search(b.measures, t.key, {}, &body::Measure::key));
            last = t.key;
            key(t.key);
            put(out, t.aptitude, 2);
            number(t.offset, 2);
            number(t.factor, 2);
            for (unsigned i = 0; i < body::width; ++i) {
                require(i < b.measures.size() || !t.weights[i]);
                number(t.weights[i], 2);
            }
            number(t.temporal_weight, 2);
            put(out, t.divisor, 2);
        }
        require(out.size() <= 256 * 1024);
    }
}
body::Key Block::enrollment(const AgendaRequest& r, EntityId owner) const noexcept {
    return r.key.id > bodies.activation ? policy->body_rules->enroll(r, owner) : 0;
}
U Block::body_charge(const AgendaRequest& r, EntityId owner) const {
    const auto k = enrollment(r, owner);
    if (!k)
        return 0;
    const auto& catalog = policy->body_rules->catalog;
    require(k <= catalog.size() && participant(r, owner));
    const auto selection = policy->select(r, owner);
    require(selection && selection->profile.ordinal == catalog[k - 1].profile);
    return row_bytes(catalog[k - 1]);
}
void Block::reserve_body(const AgendaRequest& r, EntityId owner) {
    bodies.reserved += body_charge(r, owner);
}
Decision Root::decide(const Block& b, const AgendaRecord& event, EntityId owner, bool replay,
                      bool must_apply) const {
    auto d = personal(b, event, owner, replay, must_apply);
    if (!b.policy->body_rules || event.request.key.id <= b.bodies.activation ||
        (d.outcome != Outcome::applied && d.outcome != Outcome::unchanged) ||
        (!participant(event.request, owner) && !(b.expanded && b.selected(event.request) &&
          std::holds_alternative<AgendaCommitmentStep>(event.request.payload) &&
          method(*b.policy, std::get<AgendaCommitmentStep>(event.request.payload).operation.provenance))))
        return d;
    return b.physical(std::move(d), event, owner);
}
Decision Block::physical(Decision d, const AgendaRecord& event, EntityId owner) const {
    const auto& r = event.request;
    const auto arrival = enrollment(r, owner);
    const auto* old = bodies.find(owner);
    if (!arrival && !old)
        return d;
    const auto k = arrival ? arrival : old->biology;
    const auto& rules = *policy->body_rules;
    const auto& b = rules.catalog[k - 1];
    const auto* person = d.row ? d.row.get() : row(owner);
    auto reject = [&] { return Decision{Outcome::rejected, {}, d.edits}; };
    if ((arrival && old) || !person || person->profile.ordinal != b.profile)
        return reject();
    body::Effects q{};
    require(rules.apply(event, owner, k, q));
    if (!q.count && !arrival)
        return d;
    if (q.count > b.measures.size())
        return reject();
    std::size_t cost = arrival ? 1 : 0;
    for (const auto& e : std::span{q.entries}.first(q.count))
        cost += (e.dose != 0) + e.rate.has_value();
    if (cost + d.edits > 62)
        return reject();
    d.edits += cost;
    auto next = old ? std::make_shared<Body>(*old) : std::make_shared<Body>();
    next->biology = k;
    next->tick = r.key.due;
    if (!old)
        next->enrolled = r.key.id;
    for (unsigned i = 0; i < b.measures.size(); ++i) {
        const auto& m = b.measures[i];
        auto& c = next->cells[i];
        if (old) {
            require(old->tick <= next->tick);
            c.value = projected(c, m, old->tick, next->tick);
        } else
            c = {m.initial, m.rate, r.key.id};
    }
    body::Key last{};
    for (const auto& e : std::span{q.entries}.first(q.count)) {
        if (e.measure <= last || e.measure > b.measures.size() || (!e.dose && !e.rate))
            return reject();
        last = e.measure;
        const auto& m = b.measures[last - 1];
        auto& c = next->cells[last - 1];
        if (e.rate) {
            if (*e.rate < -m.max_rate || *e.rate > m.max_rate || !m.max_rate)
                return reject();
            c.rate = *e.rate;
        }
        if ((c.value > 0 && e.dose > INT64_MAX - c.value) ||
            (c.value < 0 && e.dose < INT64_MIN - c.value))
            return reject();
        c.value = static_cast<std::int32_t>(
            std::clamp<std::int64_t>(e.dose + c.value, m.minimum, m.maximum));
        c.cause = r.key.id;
    }
    d.physical = next;
    d.outcome = Outcome::applied;
    return d;
}
void Block::finish_body(const AgendaRequest& r, EntityId owner, const Decision& d) {
    const auto charge = body_charge(r, owner);
    require(charge <= bodies.reserved);
    bodies.reserved -= charge;
    if (!d.physical)
        return;
    if (charge) {
        ++bodies.owners;
        bodies.measures += static_cast<unsigned>(
            policy->body_rules->catalog[d.physical->biology - 1].measures.size());
        bytes += charge;
    }
    bodies.rows.put(owner, d.physical);
}
bool Bodies::same(const Bodies& other) const noexcept {
    bool equal =
        activation == other.activation && owners == other.owners && measures == other.measures;
    rows.each([&](EntityId id, const BodyPtr& p) {
        const auto* v = other.find(id);
        equal = equal && v && *v == *p;
    });
    return equal;
}
void Block::encode_bodies(Bytes& out, View *comparison) const {
    bodies.rows.each([&](EntityId id, const BodyPtr& p) {
        put(out, id.value(), 8);
        put(out, p->biology, 1);
        put(out, p->enrolled, 8);
        put(out, p->tick, 8);
        for (const auto& c : std::span{p->cells}.first(
                 policy->body_rules->catalog[p->biology - 1].measures.size())) {
            put(out, static_cast<U>(c.value), 4);
            put(out, static_cast<U>(c.rate), 4);
            put(out, c.cause, 8);
        }
        verify_block_chunk(out, comparison);
    });
}
namespace {
const Body* authorized(const Root* r, EntityId principal, EntityId owner, body::Use use,
                       std::string_view key, bool decision) {
    if (!r || !r->policy().body_rules || (!decision && r->partial()) || key.empty() || key.size() > 64 ||
        !principal.is_valid() || !owner.is_valid() || !r->world.contains(principal) ||
        (use == body::Use::self && principal != owner) ||
        !r->policy().body_rules->grant(r->world, principal, owner, use, key, r->timeline.now()))
        return nullptr;
    return r->block().bodies.find(owner);
}
} // namespace
} // namespace detail
std::optional<body::Capacity> Campaign::capacity(EntityId principal, EntityId owner,
                                                 std::string_view key, body::Use use) const {
    return project_capacity(principal, owner, key, use, false);
}
std::optional<body::Capacity> Campaign::project_capacity(EntityId principal, EntityId owner,
    std::string_view key, body::Use use, bool decision) const {
    if (use != body::Use::self && use != body::Use::professional)
        return {};
    const auto* p = detail::authorized(root.get(), principal, owner, use, key, decision);
    if (!p)
        return {};
    return detail::task_capacity(root->block(), root->world, root->timeline, owner, key, now(),
        root.get(), decision && bool(root->adaptation), decision ? EntityId{} : principal);
}

// Only the writer has a position within the tick. Its anchor already
// includes exactly the changes preceding this key. Public readers continue
// to require the completed temporal frontier, including other same-tick acts.
std::optional<std::int64_t> detail::Root::temporal_at_key(TemporalIdentity key, U tick) const noexcept {
    if (!adaptation || tick != timeline.now()) return {};
    const auto it = timeline.temporal_slots_.find(key);
    if (it == timeline.temporal_slots_.end()) return {};
    const auto& anchor = timeline.state_.anchors[it->second];
    if (tick < anchor.tick) return {};
    return corerpg::detail::project(anchor, tick);
}

std::optional<body::Capacity> detail::task_capacity(const Block &block, const WorldState &world,
    const Timeline &timeline, EntityId owner, std::string_view key, U tick, const Root *root,
    bool writer, EntityId principal) {
    const auto *p = block.bodies.find(owner);
    if (!p || !block.policy->body_rules || !world.contains(owner))
        return {};
    const auto& b = block.policy->body_rules->catalog[p->biology - 1];
    const auto it = std::ranges::find(b.tasks, key, &body::Task::key);
    if (it == b.tasks.end())
        return {};
    const auto& values = block.row(owner)->values;
    auto aptitude = std::ranges::find(values, DimensionId{it->aptitude}, &Value::id);
    if (aptitude == values.end())
        return {};
    // At most six i32 * i16 terms, one bounded I1 term and an i16 constant.
    using I = std::int64_t;
    I total = it->offset + I(it->factor) * aptitude->effective();
    for (unsigned i = 0; i < b.measures.size(); ++i)
        if (it->weights[i])
            total +=
                I(it->weights[i]) * detail::projected(p->cells[i], b.measures[i], p->tick, tick);
    if (it->temporal_weight) {
        const TemporalIdentity identity{owner, b.subsystem};
        const bool development = root && root->development_reserved(identity);
        if (development && principal.is_valid() && !root->development_read_allowed(principal, owner)) return {};
        const auto v = development ? root->development_measure(identity, tick, b.temporal_unit, b.temporal_scale) :
            writer && root ? root->temporal_at_key(identity, tick) : timeline.temporal_value(identity, tick);
        if (!v || !std::in_range<std::int32_t>(*v))
            return {};
        total += *v * it->temporal_weight;
    }
    return body::Capacity{owner, tick,
                          static_cast<std::uint16_t>(std::clamp<I>(total / it->divisor, 0, 1000))};
}
std::optional<body::Reading> Campaign::condition(EntityId principal, EntityId owner,
                                                 std::string_view key, body::Use use) const {
    return project_condition(principal, owner, key, use, false);
}
std::optional<body::Reading> Campaign::project_condition(EntityId principal, EntityId owner,
    std::string_view key, body::Use use, bool decision) const {
    if (use != body::Use::self && use != body::Use::inspection)
        return {};
    const auto* p = detail::authorized(root.get(), principal, owner, use, key, decision);
    if (!p)
        return {};
    const auto& b = root->policy().body_rules->catalog[p->biology - 1];
    if (b.subsystem && key == b.temporal_key) {
        const TemporalIdentity identity{owner, b.subsystem};
        const bool development = root->development_reserved(identity);
        if (development && !decision && !root->development_read_allowed(principal, owner)) return {};
        const auto v = development ? root->development_measure(identity, now(), b.temporal_unit, b.temporal_scale) :
            root->timeline.temporal_value(identity, now());
        if (!v || !std::in_range<std::int32_t>(*v))
            return {};
        std::optional<body::Tick> cause;
        if (use == body::Use::inspection) {
            const auto& t = root->timeline;
            const auto& anchor = t.state_.anchors[t.temporal_slots_.at({owner, b.subsystem})];
            if (anchor.cause)
                cause = anchor.cause;
        }
        // Construct the detached string directly in the return object. Moving it
        // through a Reading temporary can allocate a checked MSVC proxy in noexcept.
        return std::optional<body::Reading>{std::in_place, static_cast<std::int32_t>(*v),
                                            b.temporal_scale, b.temporal_unit, now(), cause};
    }
    for (unsigned i = 0; i < b.measures.size(); ++i) {
        const auto& m = b.measures[i];
        if (key == m.key) {
            const auto& c = p->cells[i];
            const auto cause = use == body::Use::inspection ? std::optional{c.cause} : std::nullopt;
            return std::optional<body::Reading>{std::in_place, detail::projected(c, m, p->tick, now()),
                                                m.scale, m.unit, now(), cause};
        }
    }
    return {};
}
} // namespace corerpg::psych

bool corerpg::ContextBuilder::build_capacity(const std::optional<psych::body::Capacity>& input,
                                             psych::body::Capacity& output) noexcept {
    output = input.value_or(psych::body::Capacity{});
    return input.has_value();
}
