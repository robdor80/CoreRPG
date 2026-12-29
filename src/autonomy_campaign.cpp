#include "agenda_internal.hpp"
#include "knowledge_internal.hpp"
#include "psychology_internal.hpp"

#include <corerpg/definition_id.hpp>

namespace corerpg::psych {
namespace {
using namespace autonomy;
using namespace detail;
using enum TimelineStatus;

auto signal(Signal s) noexcept { return static_cast<std::size_t>(s); }

std::int16_t scaled_signal(std::int64_t n) noexcept {
    return static_cast<std::int16_t>(std::clamp<std::int64_t>(n, -signal_limit, signal_limit));
}

std::optional<std::int16_t> value(const Row &row, std::uint16_t ordinal, U now) noexcept {
    const auto at = std::ranges::lower_bound(row.values, DimensionId{ordinal}, {}, &Value::id);
    if (at == row.values.end() || at->id.ordinal != ordinal || (at->until && now >= at->until))
        return {};
    return scaled_signal(at->effective());
}

const Rule *rule_for(const Rules &rules, std::uint32_t action) noexcept {
    const auto found = std::ranges::lower_bound(rules.catalog, action, {}, &Rule::action);
    return found == rules.catalog.end() || found->action != action ? nullptr : &*found;
}

bool recognized(std::span<const KnowledgeRecord> facts, EntityId owner, EntityId subject) noexcept {
    return !subject.is_valid() || owner == subject || corerpg::detail::known_entity(facts, subject);
}

const Objective *objective(const Root &root, EntityId actor, const Rule &rule,
                           std::span<const KnowledgeRecord> facts) {
    if (!rule.objective || !root.policy().social_rules)
        return nullptr;
    const auto &policy = *root.policy().social_rules;
    const auto access = policy.definitions[rule.objective - 1].access;
    const auto *person = root.block().society.find(actor);
    if (!person || !policy.grant(root.world, actor, actor, memory::Use::owner, access))
        return nullptr;
    const auto tick = root.timeline.now();
    const Objective *best = nullptr;
    for (const auto &row : person->goals) {
        const auto &goal = row.goal;
        if (goal.definition != rule.objective || goal.state != social::State::active ||
            (goal.end && tick >= goal.end) ||
            std::ranges::any_of(std::span{goal.links}.first(goal.count), [&](social::Reference ref) {
                return ref.kind == social::Link::entity &&
                       !recognized(facts, actor, EntityId{ref.key});
            }))
            continue;
        if (!best || goal.priority > best->goal.priority)
            best = &row;
    }
    return best;
}
} // namespace

void detail::describe_autonomy(Bytes &out, const Policy &policy) {
    using namespace autonomy;
    if (!policy.autonomy_rules) {
        put(out, 0, 4);
        return;
    }
    const auto &rules = *policy.autonomy_rules;
    require(rules.version && rules.permit && !rules.manifest.empty() && rules.manifest.size() <= 65536 &&
            !rules.catalog.empty() && rules.catalog.size() <= max_candidates);
    put(out, rules.version, 4);
    put(out, rules.hysteresis, 4);
    put(out, rules.manifest.size(), 4);
    out.insert(out.end(), rules.manifest.begin(), rules.manifest.end());
    require(rules.wake_kinds.size() <= 64 && std::ranges::is_sorted(rules.wake_kinds) &&
            std::ranges::adjacent_find(rules.wake_kinds) == rules.wake_kinds.end());
    put(out, rules.wake_kinds.size(), 1);
    for (auto kind : rules.wake_kinds) {
        require(std::ranges::binary_search(policy.descriptor.kinds, kind));
        put(out, kind, 8);
    }
    put(out, rules.wake_crossings, 1);
    put(out, rules.wake_commitments, 1);
    put(out, rules.catalog.size(), 1);
    std::uint32_t previous{};
    for (const auto &r : rules.catalog) {
        require(r.action > previous && r.version && r.begin < r.end &&
                r.resource.is_valid() == (r.quantity != 0) &&
                r.memory_access >= memory::Access::personal && r.memory_access <= memory::Access::restricted &&
                r.minimum_capacity <= 1000 && (!r.minimum_capacity || !r.capacity.empty()) &&
                (!r.obligation || r.objective) && (!r.objective || (policy.social_rules &&
                  r.objective <= policy.social_rules->definitions.size())) &&
                r.minimum_competence == scaled_signal(r.minimum_competence) &&
                (!r.credential || corerpg::detail::valid_fact_key(*r.credential)) &&
                r.cost == scaled_signal(r.cost));
        previous = r.action;
        put(out, r.action, 4); put(out, r.version, 4);
        put(out, r.destination.value(), 8); put(out, r.resource.value(), 8); put(out, r.quantity, 8);
        put(out, r.begin, 8); put(out, r.end, 8);
        for (auto v : {r.obligation, r.objective, r.personality, r.preference, r.need, r.aptitude,
                       r.interest, r.competence, r.minimum_capacity, r.remembered_kind})
            put(out, v, 2);
        put(out, static_cast<U>(r.minimum_competence), 2);
        put(out, static_cast<U>(r.cost), 2);
        put(out, r.during_commitment, 1);
        for (const auto *key : {&r.capacity, &r.condition}) {
            require(key->empty() || (key->size() <= 64 && DefinitionId::is_valid_text(*key)));
            put(out, key->size(), 1);
            out.insert(out.end(), key->begin(), key->end());
        }
        for (auto weight : r.weights) {
            require(weight == scaled_signal(weight));
            put(out, static_cast<U>(weight), 2);
        }
        put(out, r.credential.has_value(), 1);
        if (r.credential) {
            put(out, r.credential->subject.value(), 8);
            put(out, static_cast<unsigned>(r.credential->kind), 1);
            put(out, r.credential->relation_kind.value(), 8);
            put(out, r.credential->target.value(), 8);
        }
        put(out, static_cast<unsigned>(r.memory_access), 1);
        put(out, r.belief.has_value(), 1);
        if (r.belief) {
            const auto &c = *r.belief;
            require(c.subject && c.predicate && c.meaning >= memory::Meaning::number &&
                    c.meaning <= memory::Meaning::unknown && (!c.end || c.begin < c.end));
            put(out, c.subject, 8); put(out, c.predicate, 2); put(out, c.scope, 2);
            put(out, static_cast<unsigned>(c.meaning), 1);
            put(out, static_cast<U>(c.value), 4); put(out, c.begin, 8); put(out, c.end, 8);
        }
    }
    describe_procedures(out, policy);
}

void detail::Block::set_intention(EntityId actor, std::optional<autonomy::Intention> record) {
    const bool present = intentions.get(actor);
    if (record) {
        intentions.put(actor, *record);
        if (!present) {
            ++intentions_count;
            bytes += intention_bytes;
        }
    } else if (present) {
        intentions.erase(actor);
        --intentions_count;
        bytes -= intention_bytes;
    }
}

autonomy::OperationalView Campaign::project_decision(EntityId actor, std::uint32_t requested, bool include_initiative) const {
    OperationalView view;
    view.actor = actor;
    view.tick = now();
    const auto &policy = root->policy();
    const auto *row = root->block().row(actor);
    if (!policy.autonomy_rules || !row || !policy.visible(root->world, actor, actor, Purpose::self))
        return view;
    const auto facts = root->world.knowledge_of(actor);
    const auto busy = root->busy(actor);
    for (const auto &rule : policy.autonomy_rules->catalog) {
        if (!include_initiative && root->initiative_rules &&
            std::ranges::any_of(root->initiative_rules->tasks, [&](const auto& task) {
                return task.initiative_only && task.operation == rule.action;
            })) continue;
        if ((requested && requested != rule.action) || !recognized(facts, actor, rule.destination) ||
            !recognized(facts, actor, rule.resource) || !knows_material_method(*root, actor, rule.action))
            continue;
        const auto *goal = objective(*root, actor, rule, facts);
        if (rule.objective && !goal)
            continue;
        auto &c = view.candidates[view.count++];
        c.key = {rule.action, rule.version, goal ? goal->id : 0, rule.destination};
        c.begin = rule.begin;
        c.end = goal && goal->goal.end ? std::min(rule.end, goal->goal.end) : rule.end;
        // A goal with no overlap cannot enable the action at any tick.
        if (c.begin >= c.end) {
            --view.count;
            continue;
        }
        c.obligation = rule.obligation;
        c.goal_priority = goal ? goal->goal.priority : 0;
        c.weights = rule.weights;
        c.signals = memory_signals(*root, actor, rule);
        const auto own = [&](auto ordinal) { return value(*row, ordinal, now()).value_or(0); };
        c.signals[signal(Signal::personality)] = own(rule.personality);
        c.signals[signal(Signal::preference)] = own(rule.preference);
        c.signals[signal(Signal::need)] = own(rule.need);
        c.signals[signal(Signal::aptitude)] = own(rule.aptitude);
        c.signals[signal(Signal::cost)] = rule.cost;
        const auto interest = std::ranges::lower_bound(row->interests, TopicId{rule.interest}, {}, &Interest::id);
        if (interest != row->interests.end() && interest->id.ordinal == rule.interest)
            c.signals[signal(Signal::interest)] = scaled_signal(interest->value);
        const auto capacity = rule.capacity.empty() ? std::optional<body::Capacity>{} :
            project_capacity(actor, actor, rule.capacity, body::Use::self, true);
        if (!rule.condition.empty()) {
            const auto measure = project_condition(actor, actor, rule.condition, body::Use::self, true);
            if (measure) c.signals[signal(Signal::physiology)] = scaled_signal(measure->value);
        }
        const auto *credential = rule.credential ? corerpg::detail::find_fact(facts, *rule.credential) : nullptr;
        const auto competence = value(*row, rule.competence, now());
        c.gates = {true, !rule.credential || (credential && credential->present),
                   root->development_action_allowed(actor, rule.action) &&
                   (rule.capacity.empty() || (capacity && capacity->score >= rule.minimum_capacity)),
                   !rule.competence || (competence && *competence >= rule.minimum_competence),
                   true, true, !busy || rule.during_commitment, true};
    }
    return view;
}

std::optional<autonomy::OperationalView> Campaign::decision_view(EntityId principal, EntityId actor) const {
    if (!root || root->partial() || !actor.is_valid() || principal != actor ||
        !root->policy().autonomy_rules || !root->block().row(actor) ||
        !root->policy().visible(root->world, actor, actor, Purpose::self) ||
        !root->development_read_allowed(principal, actor))
        return {};
    return project_decision(actor);
}

std::uint64_t Campaign::last_agenda_id() const noexcept {
    return root ? root->timeline.last_agenda_id() : 0;
}

TimelineStatus Campaign::wake(EntityId actor, U id, U due, DecisionTrigger trigger, U cause, std::uint32_t action) {
    try {
        AgendaRequest request;
        request.key = {due, AgendaClass::decision, id};
        request.actor = actor;
        request.payload = AgendaDecisionWake{trigger, action};
        if (cause) request.causes.push_back({cause, CauseKind::association});
        return schedule(request);
    } catch (const std::bad_alloc &) {
        return allocation_failure;
    }
}

TimelineStatus Campaign::wake_after(EntityId actor, const AgendaRecord &event, DecisionTrigger trigger) {
    auto &timeline = root->timeline;
    if (timeline.last_agenda_id() == UINT64_MAX) return limit_exceeded;
    AgendaRequest request;
    request.key = {event.request.key.due, AgendaClass::decision, timeline.last_agenda_id() + 1};
    request.actor = actor;
    request.payload = AgendaDecisionWake{trigger, 0};
    request.causes.push_back({event.request.key.id, CauseKind::association});
    return timeline.schedule(root->world, request);
}

namespace {
bool effective(const Root &root, EntityId actor, const Rule &rule, const Key &key) noexcept {
    const auto profile = typed::TypedState::entity(root.world, actor);
    if (!profile || profile->lifecycle != typed::Lifecycle::active ||
        !root.development_action_allowed(actor, rule.action))
        return false;
    if (rule.quantity) {
        const auto *capacity = root.timeline.reservation_capacity(rule.resource);
        if (!capacity || capacity->available() < rule.quantity)
            return false;
    }
    return root.policy().autonomy_rules->permit(root.world, actor, key, root.timeline.now());
}
} // namespace

std::optional<autonomy::Intention> Campaign::intention(EntityId principal, EntityId actor) const {
    if (!root || root->partial() || !actor.is_valid() || principal != actor || !root->policy().autonomy_rules ||
        !root->development_read_allowed(principal, actor))
        return {};
    return current_intention(actor);
}

std::optional<autonomy::Intention> Campaign::current_intention(EntityId actor) const {
    const auto *current = root->block().intentions.get(actor);
    if (!current || now() >= current->expires)
        return {};
    const auto view = project_decision(actor, current->key.action);
    const auto candidate = std::ranges::find(view.options(), current->key, &Candidate::key);
    if (candidate == view.options().end() || !candidate->gates.allow() ||
        now() < candidate->begin || now() >= candidate->end)
        return {};
    const auto *rule = rule_for(*root->policy().autonomy_rules, current->key.action);
    return rule && effective(*root, actor, *rule, current->key)
        ? std::optional{*current} : std::nullopt;
}

TimelineStatus Campaign::resolve_decision(const AgendaRecord &event) {
    if (!root->policy().autonomy_rules)
        return invalid_request;
    if (event.receipt.state != TimedState::no_change)
        return no_change;
    const auto &trigger = std::get<AgendaDecisionWake>(event.request.payload);
    const auto &rules = *root->policy().autonomy_rules;
    const auto actor = event.request.actor;
    if (root->player_controlled(actor) && !trigger.requested_action) return no_change;
    const auto id = event.request.key.id;
    const auto *old = root->block().intentions.get(actor);
    if (old && trigger.trigger == DecisionTrigger::boundary && old->review != id)
        return no_change;
    if (root->adaptation && !trigger.requested_action) {
        const auto result = adapt_event(event);
        if (result != no_change) return result;
    }
    auto view = project_decision(actor, trigger.requested_action);
    U next = UINT64_MAX;
    for (auto &candidate : std::span{view.candidates}.first(view.count)) {
        const auto *rule = rule_for(rules, candidate.key.action);
        if (candidate.gates.allow()) {
            if (candidate.begin > view.tick)
                next = std::min(next, candidate.begin);
            else {
                candidate.gates.feasible = effective(*root, actor, *rule, candidate.key);
                const auto p = std::ranges::find(rules.procedures, rule->action, &Procedure::action);
                if (p != rules.procedures.end() && p->contact == Contact::individual &&
                    (!candidate.gates.feasible || !routine_ready(actor, *p, candidate.end))) {
                    candidate.gates.feasible = false;
                    if (view.tick < candidate.end && p->retry < candidate.end - view.tick)
                        next = std::min(next, view.tick + p->retry);
                }
            }
        }
    }
    const bool live = old && view.tick < old->expires;
    const auto selected = autonomy::select(view.options(), view.tick,
        live ? std::optional{old->key} : std::nullopt, rules.hysteresis);
    if (selected.status == autonomy::Status::invalid || selected.status == autonomy::Status::limit)
        return invalid_request;

    if (trigger.requested_action && !selected.choice) return no_change;
    std::optional<Intention> fresh;
    if (selected.choice) {
        const auto &choice = *selected.choice;
        const auto &c = *std::ranges::find(view.options(), choice.key, &Candidate::key);
        fresh = Intention{live && choice.retained ? old->id : id, choice.key, c.end, 0};
        next = std::min(next, c.end);
    }
    if (fresh && !rules.procedures.empty()) {
        const auto p = std::ranges::find(rules.procedures, fresh->key.action, &Procedure::action);
        // A linked opportunity is an invitation, never a requested action.
        // Match the exact, still eligible proposal after the recipient ranked
        // all options. On refusal neither actor is bound to the session.
        if (p != rules.procedures.end() && p->contact != Contact::individual &&
            trigger.trigger == DecisionTrigger::opportunity && !trigger.requested_action &&
            event.request.causes.size() == 1) {
            const auto source = event.request.causes.front().id;
            const auto &prior = root->timeline.find(source)->request;
            if (prior.actor != actor && std::holds_alternative<AgendaDecisionWake>(prior.payload)) {
                const auto offer = current_intention(prior.actor);
                if (offer && offer->id == source && offer->key.action == p->action) {
                    const std::array members{std::min(actor, prior.actor), std::max(actor, prior.actor)};
                    auto accepted = *fresh;
                    accepted.id = id;
                    const auto status = admit_session(root->timeline.last_agenda_id() + 1,
                                                      prior.actor, members, *offer, &accepted);
                    if (status != authorization_required) return status;
                }
            }
        }
        if (p != rules.procedures.end() && p->contact == Contact::individual) {
            const auto status = admit_session(root->timeline.last_agenda_id() + 1, actor,
                                              std::span{&actor, 1}, *fresh);
            if (status != authorization_required) return status;
            if (p->retry < fresh->expires - view.tick)
                next = std::min(next, view.tick + p->retry);
        }
    }
    // A prior live review already covers this exact frontier for the same intent.
    auto &timeline = root->timeline;
    const auto *planned = old && old->review ? timeline.find(old->review) : nullptr;
    const bool reuse = fresh && live && fresh->id == old->id && planned &&
        planned->receipt.state == TimedState::pending && planned->request.key.due == next;
    if (reuse) fresh->review = old->review;
    if (!reuse && next != UINT64_MAX) {
        if (timeline.last_agenda_id() == UINT64_MAX) return limit_exceeded;
        if (fresh) fresh->review = timeline.last_agenda_id() + 1;
    }

    std::shared_ptr<Block> staged;
    std::shared_ptr<State> detached;
    auto &slot = root->world.typed_state_;
    if ((old || fresh) && (!old || !fresh || *old != *fresh)) {
        staged = std::make_shared<Block>(root->block());
        staged->set_intention(actor, fresh);
        if (!staged->fits(root->state())) return limit_exceeded;
        if (slot.share().use_count() > 1)
            detached = std::make_shared<State>(*slot);
    }
    if (!reuse && next != UINT64_MAX) {
        AgendaRequest review;
        review.key = {next, AgendaClass::decision, timeline.last_agenda_id() + 1};
        review.actor = actor;
        review.payload = AgendaDecisionWake{DecisionTrigger::boundary};
        review.causes.push_back({id, CauseKind::association});
        const auto status = timeline.schedule(root->world, review);
        if (status != completed) return status;
    }
    // All allocations, validation and reservations precede publication and ACK.
    if (staged) {
        if (detached) slot.publish(std::move(detached));
        const_cast<State &>(*slot).psychology = std::move(staged);
    }
    return completed;
}

} // namespace corerpg::psych
