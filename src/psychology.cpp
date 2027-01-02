#include "persistence_internal.hpp"
#include "organization_internal.hpp"
#include <corerpg/definition_id.hpp>
#include <corerpg/history.hpp>

namespace corerpg::psych {
std::optional<std::uint64_t> Input::derive(std::string_view purpose) const noexcept {
    if (!origin)
        return {};
    const auto derived = SeedPolicy::derive_v1(seed, *origin, recipe_version, purpose);
    if (!derived)
        return {};
    return derived->seed();
}
std::optional<std::int64_t> scaled(std::int64_t value, std::int64_t factor, std::int64_t divisor) noexcept {
    if (divisor <= 0)
        return {};
    if (factor > 0 && (value > INT64_MAX / factor || value < INT64_MIN / factor))
        return {};
    if (factor < 0 &&
        (value < INT64_MAX / factor || (factor == -1 ? value == INT64_MIN : value > INT64_MIN / factor)))
        return {};
    return value * factor / divisor;
}
namespace detail {
void put(Bytes &out, U value, unsigned width) { corerpg::detail::append_integer(out, value, width); }
Bytes describe(const Policy &p, const typed::Profile &core) {
    const auto &d = p.descriptor;
    require(p.authorize && p.select && p.receive && p.propose && p.visible && !d.catalog_manifest.empty() &&
            !d.rules_manifest.empty() && d.rules_version && !d.kinds.empty() && d.kinds.size() <= 64 &&
            !d.profiles.empty() && d.profiles.size() <= 64);
    Bytes out(0);
    auto hash = [&](View artifact) {
        const auto digest = HistoryPersistence::hash(artifact);
        out.insert(out.end(), digest.begin(), digest.end());
    };
    auto key = [&](const std::string &k, bool type = false) {
        require(!k.empty() && k.size() <= 64 &&
                (type ? core.schema.find_type(typed::TypeId{k}) != nullptr : DefinitionId::is_valid_text(k)));
        put(out, k.size(), 1);
        out.insert(out.end(), k.begin(), k.end());
    };
    hash(d.catalog_manifest);
    key(d.rules_key);
    put(out, d.rules_version, 4);
    hash(d.rules_manifest);
    put(out, d.kinds.size(), 2);
    U last = 0;
    for (auto k : d.kinds) {
        require(k > last);
        put(out, k, 8);
        last = k;
    }
    put(out, d.profiles.size(), 2);
    std::string_view prior;
    for (const auto &profile : d.profiles) {
        require(profile.key > prior && profile.version && profile.dimensions.size() <= 64 &&
                profile.topics.size() <= 64);
        prior = profile.key;
        key(profile.key);
        put(out, profile.version, 4);
        key(profile.eligible_type, true);
        put(out, profile.dimensions.size(), 2);
        std::string_view previous;
        for (const auto &a : profile.dimensions) {
            require(a.key > previous && a.minimum >= -1000 && a.maximum <= 1000 && a.minimum <= a.maximum &&
                    a.scale <= 3);
            previous = a.key;
            require(a.family >= Family::trait && a.family <= Family::affect &&
                    (a.family <= Family::preference
                         ? (a.storage == Storage::fixed || a.storage == Storage::acquired)
                         : (a.storage == Storage::current ||
                            (a.storage == Storage::interval && a.family == Family::affect))) &&
                    (a.storage == Storage::interval) == (a.duration > 0));
            key(a.key);
            put(out, static_cast<U>(a.family), 1);
            put(out, static_cast<U>(a.storage), 1);
            key(a.unit);
            put(out, a.scale, 1);
            put(out, static_cast<U>(a.minimum), 2);
            put(out, static_cast<U>(a.maximum), 2);
            put(out, a.saturate, 1);
            put(out, a.duration, 8);
        }
        put(out, profile.topics.size(), 2);
        previous = {};
        for (const auto &topic : profile.topics) {
            require(topic > previous);
            key(topic);
            previous = topic;
        }
        require(out.size() <= 256 * 1024);
    }
    if (p.memory_rules) {
        const auto &m = *p.memory_rules;
        require(m.version && m.partition && m.observe && m.grant && !m.manifest.empty() &&
                m.corroboration && m.corroboration <= depth);
        put(out, m.version, 4);
        hash(m.manifest);
        put(out, m.corroboration, 1);
        require(out.size() <= 256 * 1024);
    }
    if (p.social_rules) {
        const auto &s = *p.social_rules;
        require(p.memory_rules && s.version && !s.manifest.empty() && s.reserve && s.evaluate && s.grant &&
                s.recognizes && s.axes.size() <= 256 && s.definitions.size() <= 256);
        put(out, s.version, 4);
        hash(s.manifest);
        auto access = [&](memory::Access a) {
            require(a >= memory::Access::personal && a <= memory::Access::restricted);
            put(out, static_cast<U>(a), 1);
        };
        put(out, s.axes.size(), 2);
        std::pair<std::string_view, std::string_view> last_axis;
        for (const auto &a : s.axes) {
            const decltype(last_axis) pair{a.dimension, a.context};
            require(pair > last_axis && a.minimum >= -1000 && a.maximum <= 1000 && a.minimum <= a.maximum &&
                    a.scale <= 3 && (!a.initial || (*a.initial >= a.minimum && *a.initial <= a.maximum)));
            last_axis = pair;
            key(a.dimension);
            key(a.context);
            key(a.unit);
            access(a.access);
            put(out, static_cast<U>(a.minimum), 2);
            put(out, static_cast<U>(a.maximum), 2);
            put(out, a.scale, 1);
            put(out, a.saturate, 1);
            put(out, static_cast<U>(a.initial.value_or(INT16_MIN)), 2);
            put(out, a.duration, 8);
            require(out.size() <= 256 * 1024);
        }
        put(out, s.definitions.size(), 2);
        prior = {};
        for (const auto &g : s.definitions) {
            require(g.key > prior && g.version);
            prior = g.key;
            key(g.key);
            put(out, g.version, 4);
            access(g.access);
        }
        require(out.size() <= 256 * 1024);
    }
    if (p.body_rules)
        describe_body(out, p);
#if defined(_ITERATOR_DEBUG_LEVEL) && _ITERATOR_DEBUG_LEVEL != 0
    // MSVC checked-vector moves can allocate a proxy inside noexcept.
    return Bytes(out.begin(), out.end());
#else
    return out;
#endif
}
const AgendaTransfer *transfer(const AgendaRequest &r) noexcept {
    if (const auto *step = std::get_if<AgendaCommitmentStep>(&r.payload))
        return step->operation.operation == CommitmentOperation::checkpoint ? step->effect() : nullptr;
    return std::get_if<AgendaTransfer>(&r.payload);
}
std::span<const EntityId> audience(const AgendaRequest &r) noexcept {
    if (r.lifecycle)
        return r.lifecycle->recipients;
    return {};
}
bool Block::selected(const AgendaRequest &r) const noexcept {
    const auto *effect = transfer(r);
    if (!effect && expanded && r.key.id > activation && !audience(r).empty()) {
        const auto *step = std::get_if<AgendaCommitmentStep>(&r.payload);
        return step && step->operation.operation == CommitmentOperation::checkpoint &&
               method(*policy, step->operation.provenance);
    }
    return effect && r.key.id > activation &&
           std::ranges::binary_search(policy->descriptor.kinds, effect->action_kind);
}
const Profile &Block::profile(ProfileId id) const {
    require(id.ordinal && id.ordinal <= policy->descriptor.profiles.size());
    return policy->descriptor.profiles[id.ordinal - 1];
}
void Block::reserve(EntityId id, bool enrollment) {
    ++pending;
    if (enrollment && !row(id)) {
        auto n = reserved.get(id);
        if (!n)
            ++slots;
        reserved.put(id, n ? *n + 1 : 1);
    }
}
bool Block::fits(const State &s) const noexcept {
    const auto ceilings = archive_ceilings(s.profile.save_budget.storage);
    const auto maximum = std::min(ceilings.root_bytes, s.profile.save_budget.limits.max_bytes);
    const auto typed = typed::detail::encoded_state_size(s) + charge();
    const auto origins = typed::detail::procedural_size(s);
    const auto framing = s.profile.admission ? 0U : 8U;
    if (!s.save_base_bytes || s.save_base_bytes > maximum || framing > maximum - s.save_base_bytes)
        return false;
    const auto available = maximum - s.save_base_bytes - framing;
    return owners + slots <= 65536 && pairs + pending <= max_pairs &&
           typed <= ceilings.typed_bytes && typed <= available &&
           origins <= ceilings.origin_bytes && origins <= available - typed;
}
namespace {
unsigned tag(const Dimension &d, const Value &v) {
    if (d.storage == Storage::acquired && !v.event)
        return 1;
    return static_cast<unsigned>(d.storage);
}
U width(const Profile &p, const Row &row) {
    constexpr unsigned widths[] = {0, 5, 15, 13, 21};
    U size = 22 + 12 * row.interests.size();
    for (const auto &v : row.values)
        size += widths[tag(p.dimensions[v.id.ordinal - 1], v)];
    return size;
}
} // namespace
void Block::record(Pair k, Receipt result, std::shared_ptr<const Row> candidate, bool enrollment, bool replay) {
    const auto owner = k.second;
    const auto *old = row(owner);
    require(!receipts.get(k) && pending);
    --pending;
    if (!old && enrollment) {
        const auto *n = reserved.get(owner);
        require(n && *n);
        if (candidate || *n == 1) {
            reserved.erase(owner);
            --slots;
        } else
            reserved.put(owner, *n - 1);
    }
    if (candidate) {
        if (!old)
            ++owners;
        else
            bytes -= width(profile(old->profile), *old);
        bytes += width(profile(candidate->profile), *candidate);
        rows.put(owner, candidate);
    }
    if (!replay)
        receipts.put(k, result);
    ++pairs;
    bytes += 25;
}
bool Block::same(const Block &other) const noexcept {
    if (independent_vital != other.independent_vital || expanded != other.expanded || intentions_count != other.intentions_count ||
        lineage != other.lineage || activation != other.activation || *descriptor != *other.descriptor ||
        owners != other.owners || pairs != other.pairs || !memories.same(other.memories) ||
        !society.same(other.society) || !bodies.same(other.bodies))
        return false;
    bool equal = true;
    intentions.each([&](EntityId id, const auto &intent) {
        const auto *v = other.intentions.get(id);
        equal = equal && v && *v == intent;
    });
    rows.each([&](EntityId id, const auto &r) {
        const auto *v = other.row(id);
        equal = equal && v && *v == *r;
    });
    receipts.each([&](Pair k, Receipt r) {
        const auto *v = other.receipts.get(k);
        equal = equal && v && *v == r;
    });
    return equal;
}
unsigned Block::schema() const noexcept {
    return expanded ? (policy->organization_rules ? (policy->organization_rules->continuity.empty() ? 6 : 7) : 5) : policy->body_rules ? 4 : policy->social_rules ? 3 : policy->memory_rules ? 2 : 1;
}

// A snapshot writes directly into its outer frame. Restore streams the same
// encoding through a bounded comparison buffer against the original bytes.
void Block::append_to(Bytes &out, View expected) const {
    const auto offset = out.size();
    auto *comparison = expected.empty() ? nullptr : &expected;
    if (comparison) {
        require(!offset && expected.size() == bytes);
        out.reserve(32 * 1024);
    }
    put(out, schema(), 2);
    put(out, 0, 2);
    put(out, descriptor->size(), 4);
    put(out, owners, 4);
    put(out, pairs, 4);
    out.insert(out.end(), lineage.bytes.begin(), lineage.bytes.end());
    put(out, activation, 8);
    out.insert(out.end(), descriptor->begin(), descriptor->end());
    if (policy->memory_rules) {
        put(out, memories.activation, 8);
        put(out, memories.count, 4);
    }
    if (policy->social_rules) {
        put(out, society.activation, 8);
        put(out, society.edges, 4);
        put(out, society.goals, 4);
    }
    if (policy->body_rules) {
        put(out, bodies.activation, 8);
        put(out, bodies.owners, 4);
    }
    if (expanded)
        put(out, intentions_count, 4);
    verify_block_chunk(out, comparison);
    rows.each([&](EntityId id, const auto &r) {
        const auto &p = profile(r->profile);
        put(out, id.value(), 8);
        put(out, r->enrolled, 8);
        put(out, r->profile.ordinal, 2);
        put(out, r->values.size(), 2);
        put(out, r->interests.size(), 2);
        for (const auto &v : r->values) {
            auto kind = tag(p.dimensions[v.id.ordinal - 1], v);
            put(out, v.id.ordinal, 2);
            put(out, kind, 1);
            put(out, static_cast<U>(v.base), 2);
            if (kind == 2)
                put(out, static_cast<U>(v.delta), 2);
            if (kind != 1)
                put(out, v.event, 8);
            if (kind == 4)
                put(out, v.until, 8);
        }
        for (const auto &i : r->interests) {
            put(out, i.id.ordinal, 2);
            put(out, static_cast<U>(i.value), 2);
            put(out, i.event, 8);
        }
        verify_block_chunk(out, comparison);
    });
    memories.encode(out, comparison);
    society.encode(out, comparison);
    if (policy->body_rules)
        encode_bodies(out, comparison);
    intentions.each([&](EntityId actor, const autonomy::Intention &intention) {
        put(out, actor.value(), 8);
        put(out, intention.id, 8);
        put(out, intention.key.action, 4); put(out, intention.key.version, 4);
        put(out, intention.key.goal, 8); put(out, intention.key.destination.value(), 8);
        put(out, intention.expires, 8); put(out, intention.review, 8);
        verify_block_chunk(out, comparison);
    });
    receipts.each([&](Pair k, Receipt r) {
        put(out, k.first, 8);
        put(out, k.second.value(), 8);
        put(out, r.revision_before, 8);
        put(out, static_cast<U>(r.outcome), 1);
        verify_block_chunk(out, comparison);
    });
    verify_block_chunk(out, comparison, true);
    require(comparison ? expected.empty() : out.size() - offset == bytes);
}
Bytes Block::encode() const {
    Bytes out(0);
    out.reserve(bytes);
    append_to(out);
#if defined(_ITERATOR_DEBUG_LEVEL) && _ITERATOR_DEBUG_LEVEL != 0
    // MSVC checked-vector moves can allocate a proxy inside noexcept.
    return Bytes(out.begin(), out.end());
#else
    return out;
#endif
}
Decision Root::personality(const Block &b, const AgendaRecord &event, EntityId owner, bool replay) const {
    const auto &req = event.request;
    auto selection = b.policy->select(req, owner);
    require(selection && selection->valid());
    const auto id = selection->profile;
    const auto &p = b.profile(id);
    if (event.receipt.state != TimedState::accepted)
        return {Outcome::unsuccessful};
    require(AgendaEvent{event}.transaction() == req.key.id &&
            (event.receipt.revision_after > event.receipt.revision_before ||
             (!transfer(req) && b.selected(req))));
    const auto *entity = state().entity(owner);
    if (!entity || entity->type.value() != p.eligible_type)
        return {Outcome::denied};
    if (!replay) {
        if (entity->lifecycle != typed::Lifecycle::active)
            return {Outcome::denied};
        auto permission = b.policy->receive(world, event, owner);
        require(permission == Permission::allow || permission == Permission::deny);
        if (permission == Permission::deny)
            return {Outcome::denied};
    }
    const auto *old = b.row(owner);
    const auto *origin = state().origins ? state().origins->find(owner) : nullptr;
    std::optional<organization::SelectionMode> training_mode;
    if (b.policy->organization_rules && !b.policy->organization_rules->continuity.empty())
        if (const auto *step = std::get_if<AgendaCommitmentStep>(&req.payload))
            if (const auto *parent = timeline.find(step->operation.commitment))
                for (const auto &edge : parent->request.causes) {
                    const auto *run = organizational::accepted(timeline, edge.id, organization::Operation::run_course);
                    if (!run || run->subject != owner) continue;
                    const auto *selection = organizational::accepted(timeline, run->basis, organization::Operation::select_course);
                    require(selection != nullptr);
                    training_mode = static_cast<organization::SelectionMode>(selection->value);
                }
    Proposal proposal{};
    require(b.policy->propose({event, owner, old, origin ? &origin->key : nullptr,
                               origin ? origin->recipe->version() : 0, rng.master_seed(), training_mode},
                              proposal));
    const auto &q = proposal;
    require(q.count <= 64 && q.scores <= 64 &&
            (q.enrollment ? selection->permits_enrollment : q.count + q.scores <= selection->max_edits));
    const auto edits = q.enrollment ? 1 : q.count + q.scores;
    if (!edits)
        return {Outcome::unchanged};
    const Decision reject{Outcome::rejected, {}, edits};
    if (q.enrollment ? old != nullptr : (!old || old->profile != id))
        return reject;
    auto row = old ? std::make_shared<Row>(*old) : std::make_shared<Row>();
    if (!old) {
        row->profile = id;
        row->enrolled = req.key.id;
        row->values.reserve(q.count);
        row->interests.reserve(q.scores);
    }
    const auto cause = q.enrollment ? 0 : req.key.id;
    DimensionId last{};
    for (auto e : std::span{q.values}.first(q.count)) {
        if (e.id <= last || e.id.ordinal > p.dimensions.size())
            return reject;
        last = e.id;
        const auto &d = p.dimensions[e.id.ordinal - 1];
        if (q.enrollment ? d.storage == Storage::interval : d.storage == Storage::fixed)
            return reject;
        auto &table = row->values;
        auto it = std::ranges::lower_bound(table, e.id, {}, &Value::id);
        const bool present = it != table.end() && it->id == e.id;
        auto amount = e.amount;
        const bool adjust = !q.enrollment && d.storage == Storage::acquired;
        if (adjust) {
            if (!present)
                return reject;
            const auto prior = it->effective();
            if ((prior > 0 && amount > INT64_MAX - prior) || (prior < 0 && amount < INT64_MIN - prior))
                return reject;
            amount += prior;
        }
        if (!d.saturate && (amount < d.minimum || amount > d.maximum))
            return reject;
        if (d.duration > UINT64_MAX - req.key.due)
            return reject;
        auto value = static_cast<std::int16_t>(std::clamp<std::int64_t>(amount, d.minimum, d.maximum));
        if (!present)
            it = table.insert(it, Value{e.id});
        if (adjust)
            it->delta = static_cast<std::int16_t>(value - it->base);
        else
            it->base = value;
        it->event = cause;
        it->until = d.duration ? req.key.due + d.duration : 0;
    }
    TopicId prior{};
    for (auto i : std::span{q.interests}.first(q.scores)) {
        if (i.id <= prior || i.id.ordinal > p.topics.size() || i.amount < -1000 || i.amount > 1000)
            return reject;
        prior = i.id;
        auto &table = row->interests;
        auto it = std::ranges::lower_bound(table, i.id, {}, &Interest::id);
        Interest item{i.id, static_cast<std::int16_t>(i.amount), cause};
        if (it != table.end() && it->id == i.id)
            *it = item;
        else
            table.insert(it, item);
    }
    return {Outcome::applied, row, edits};
}
} // namespace detail
} // namespace corerpg::psych
