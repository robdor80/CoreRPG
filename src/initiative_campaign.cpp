#include "initiative_agenda.hpp"
#include "initiative_plan.hpp"
#include "knowledge_internal.hpp"
#include "psychology_internal.hpp"

namespace corerpg::psych {
namespace {
namespace i6 = corerpg::detail::i6;
using namespace detail;
using enum TimelineStatus;

const initiative::Rule* find_rule(const initiative::Catalog& rules, std::uint32_t id) {
    const auto at = std::ranges::lower_bound(rules.rules, id, {}, &initiative::Rule::id);
    return at != rules.rules.end() && at->id == id ? &*at : nullptr;
}

InitiativeKey key(EntityId actor, const initiative::Rule& rule, const i6::Open& value) {
    return {actor, rule.goal, value.scope, value.object};
}

struct Cause {
    initiative::Trigger trigger;
    U kind{};
    EntityId scope, object;
    U episode{};
};

std::optional<Cause> observed(const AgendaRecord& event, EntityId actor) noexcept {
    const auto& request = event.request;
    const auto id = request.key.id;
    if (actor == request.actor) {
        if (const auto* wake = std::get_if<AgendaDecisionWake>(&request.payload);
            wake && wake->trigger == DecisionTrigger::opportunity && event.receipt.state == TimedState::no_change)
            return Cause{initiative::Trigger::opportunity, wake->requested_action, {}, {}, id};
        if (event.receipt.state != TimedState::accepted) return {};
        if (const auto* crossing = std::get_if<AgendaTemporalCrossing>(&request.payload))
            return Cause{initiative::Trigger::crossing, crossing->subsystem, actor, actor, id};
        if (const auto* logistics = i6::logistics_payload(request)) {
            const auto& act = logistics->act();
            return Cause{initiative::Trigger::logistics, static_cast<U>(act.operation),
                act.scope, act.account, act.operation == logistics::Operation::deficit && act.root ? act.root : id};
        }
        if (const auto* organization = std::get_if<organization::Payload>(&request.payload)) {
            const auto& act = organization->act();
            return Cause{initiative::Trigger::organization, static_cast<U>(act.operation), act.scope, act.target, id};
        }
    }
    if (event.receipt.state != TimedState::accepted) return {};
    if (const auto* step = std::get_if<AgendaCommitmentStep>(&request.payload);
        step && step->operation.operation == CommitmentOperation::checkpoint &&
        std::ranges::binary_search(audience(request), actor))
        return Cause{initiative::Trigger::activity, step->operation.provenance, {}, step->operation.resource, id};
    if (const auto* effect = transfer(request); effect && std::ranges::binary_search(audience(request), actor))
        return Cause{initiative::Trigger::memory, effect->action_kind, effect->read_dependency,
            effect->source == actor ? effect->target : effect->source, id};
    return {};
}

bool match(const initiative::Rule& rule, const Cause& cause, U scope, U object) noexcept {
    return rule.trigger == cause.trigger && (!rule.kind || rule.kind == cause.kind) &&
        (rule.scope.is_valid() ? rule.scope : cause.scope).value() == scope &&
        (rule.object.is_valid() ? rule.object : cause.object).value() == object;
}

bool recognized(const Root& root, EntityId actor, EntityId entity) noexcept {
    return actor == entity || corerpg::detail::known_entity(root.world.knowledge_of(actor), entity);
}

bool granted(const Root& root, EntityId actor, const initiative::Rule& rule, const Cause& cause,
             U scope, U object, U tick) {
    const auto& social = *root.policy().social_rules;
    const auto access = social.definitions[rule.goal - 1].access;
    if (!social.grant(root.world, actor, actor, memory::Use::owner, access)) return false;
    if (cause.trigger == initiative::Trigger::logistics) {
        const auto* event = root.timeline.find(cause.episode);
        const auto* source = event ? i6::logistics_payload(event->request) : nullptr;
        return source && event->request.actor == actor && cause.object.value() == object &&
            cause.scope.value() == scope && root.policy().logistics_rules->permit(root.world, actor,
                EntityId{object}, logistics::Access::inspect, source->act().terms, tick);
    }
    return recognized(root, actor, EntityId{scope}) && recognized(root, actor, EntityId{object});
}

const AgendaRecord* evaluation_for(const Timeline& timeline, const AgendaRequest& request) {
    for (const auto& edge : request.causes) {
        const auto* cause = timeline.find(edge.id);
        if (i6::get<i6::Evaluation>(cause)) return cause;
    }
    return nullptr;
}

bool opening_matches(const Root& root, const AgendaRequest& request, const initiative::Rule& rule,
                     const i6::Open& value) {
    const auto* selection = evaluation_for(root.timeline, request);
    const auto* evaluation = i6::get<i6::Evaluation>(selection);
    if (!evaluation || selection->request.actor != request.actor ||
        selection->receipt.state != TimedState::no_change ||
        evaluation->scope != value.scope || evaluation->object != value.object ||
        evaluation->episode != value.episode || value.end > evaluation->end ||
        request.key.due - selection->request.key.due != 1 ||
        value.cooldown - value.end != rule.cooldown) return false;
    const auto* observed_event = root.timeline.find(selection->request.causes.back().id);
    const auto source = observed_event ? observed(*observed_event, request.actor) : std::nullopt;
    return source && source->episode == value.episode && match(rule, *source, value.scope, value.object) &&
        value.end - observed_event->request.key.due <= rule.window;
}

bool goal_matches(const Objective& goal, const initiative::Rule& rule, U object, U tick) {
    const auto refs = std::span{goal.goal.links}.first(goal.goal.count);
    return goal.goal.definition == rule.goal && goal.goal.state == social::State::active &&
        (!goal.goal.end || tick < goal.goal.end) &&
        std::ranges::find(refs, social::Reference{social::Link::entity, object}) != refs.end();
}

U existing_goal(const Block& block, EntityId actor, const initiative::Rule& rule, U object, U tick) {
    const auto* prior = block.society.find(actor);
    if (!prior) return 0;
    for (const auto& entry : prior->goals)
        if (goal_matches(entry, rule, object, tick)) return entry.id;
    return 0;
}

constexpr social::Plan goal_charge{0, 2, true};
U open_goal(Block& block, const AgendaRequest& request, const initiative::Rule& rule,
            const i6::Open& value, bool replay) {
    if (value.goal) {
        const auto* person = block.society.find(request.actor);
        return person && value.goal <= person->goals.size() &&
            goal_matches(person->goals[value.goal - 1], rule, value.object, request.key.due) ? value.goal : 0;
    }
    social::Goal goal{static_cast<social::Key>(rule.goal), rule.priority, social::State::active, value.end, 2};
    goal.links[0] = {social::Link::entity, value.object};
    goal.links[1] = {social::Link::evidence, value.episode};
    return block.initiative_goal(request.actor, {0, goal}, goal_charge, request.key.due, request.key.id, replay);
}

bool close_goal(Block& block, const AgendaRequest& request, const i6::Open& open,
                const InitiativeEntry& entry, i6::CloseResult result, bool replay) {
    if (open.goal) return false; // The project did not create this objective.
    const auto* person = block.society.find(request.actor);
    if (!person || !entry.goal || entry.goal > person->goals.size()) return false;
    const auto& goal = person->goals[entry.goal - 1].goal;
    if (goal.state >= social::State::achieved) return false;
    social::Goal update{0, goal.priority, result == i6::CloseResult::achieved ?
        social::State::achieved : social::State::retired};
    return block.initiative_goal(request.actor, {entry.goal, update}, {}, request.key.due,
        request.key.id, replay) != 0;
}

AgendaRequest request_for(EntityId actor, U due, U id, i6::Act act, std::initializer_list<AgendaCause> causes) {
    std::array<std::uint8_t, i6::max_body_bytes> storage{};
    const auto bytes = i6::encode(act, storage);
    require(!bytes.empty());
    AgendaRequest request;
    request.key = {due, i6::priority(act), id};
    request.actor = actor;
    request.payload = i6::PayloadAccess::make(std::move(act), bytes);
    request.causes.assign(causes);
    std::ranges::sort(request.causes, {}, &AgendaCause::id);
    request.causes.erase(std::ranges::unique(request.causes, {}, &AgendaCause::id).begin(), request.causes.end());
    return request;
}

std::optional<initiative::ProjectView> projected(const Initiatives& index, const i6::Act& act) {
    using State = initiative::ProjectState;
    return std::visit([&](const auto& value) -> std::optional<initiative::ProjectView> {
        using T = std::decay_t<decltype(value)>;
        if constexpr (std::is_same_v<T, i6::Evaluation> || std::is_same_v<T, i6::Open>) return {};
        else {
            const auto* prior = index.projects.get(value.project);
            if (!prior || prior->state >= State::achieved) return {};
            auto result = *prior;
            if constexpr (std::is_same_v<T, i6::Plan>) {
                if (prior->stages) return {};
                result.stages = static_cast<std::uint8_t>(value.nodes.size());
                result.state = State::activity;
            } else if constexpr (std::is_same_v<T, i6::Milestone>) {
                if (value.node != prior->completed || prior->completed >= prior->stages) return {};
                ++result.completed;
                result.state = State::activity;
            } else if constexpr (std::is_same_v<T, i6::Proposal>) {
                result.state = State::waiting_for_response;
            } else if constexpr (std::is_same_v<T, i6::Review>) {
                result.state = State::review;
            } else if constexpr (std::is_same_v<T, i6::Close>) {
                switch (value.result) {
                case i6::CloseResult::achieved:
                    if (!prior->stages || prior->stages != prior->completed) return {};
                    result.state = State::achieved;
                    break;
                case i6::CloseResult::expired: result.state = State::expired; break;
                case i6::CloseResult::abandoned: result.state = State::abandoned; break;
                case i6::CloseResult::rejected: result.state = State::rejected; break;
                }
            } else return {};
            return result;
        }
    }, act);
}

bool publishes_progress(const i6::Act& act) {
    return std::holds_alternative<i6::Plan>(act) || std::holds_alternative<i6::Milestone>(act) ||
        std::holds_alternative<i6::Proposal>(act) || std::holds_alternative<i6::Review>(act);
}

std::optional<U> add(U tick, U delay) noexcept {
    if (delay > UINT64_MAX - tick) return {};
    return tick + delay;
}

} // namespace

bool Initiatives::available(InitiativeKey key, std::uint32_t rule, U episode, U tick) const noexcept {
    const auto* prior = by_key.get(key);
    const auto* count = by_actor.get(key.actor);
    const auto* group = by_scope.get({rule, key.scope});
    return (!prior || (!prior->open && prior->episode != episode && tick >= prior->cooldown)) &&
        (!count || *count < initiative::max_open_actor) && (!group || *group < initiative::max_open_scope);
}

void Initiatives::opened(InitiativeKey key, std::uint32_t rule, InitiativeEntry entry) {
    const auto* count = by_actor.get(key.actor);
    const auto group = std::pair{rule, key.scope};
    const auto* scoped = by_scope.get(group);
    by_actor.put(key.actor, count ? *count + 1 : 1);
    by_scope.put(group, scoped ? *scoped + 1 : 1);
    by_key.put(key, entry);
}

void Initiatives::closed(InitiativeKey key, std::uint32_t rule, U cooldown) {
    const auto* known = by_key.get(key);
    require(known && known->open);
    auto entry = *known;
    entry.open = false;
    entry.cooldown = cooldown;
    const auto group = std::pair{rule, key.scope};
    const auto* count = by_actor.get(key.actor);
    const auto* scoped = by_scope.get(group);
    require(count && *count && scoped && *scoped);
    if (*count == 1) by_actor.erase(key.actor);
    else by_actor.put(key.actor, *count - 1);
    if (*scoped == 1) by_scope.erase(group);
    else by_scope.put(group, *scoped - 1);
    by_key.put(key, entry);
}

TimelineStatus Campaign::append_initiative(const AgendaRequest& request) {
    if (!root->initiative_rules) return invalid_request;
    return root->timeline.schedule_internal(root->world, request, true);
}

TimelineStatus Campaign::initiative_notice(const AgendaRecord& event, EntityId actor) {
    if (!root->initiative_rules || i6::extension(event.request)) return no_change;
    const auto completion = initiative_completion(event);
    if (completion != no_change) return completion;
    const auto review = initiative_review(event);
    if (review != no_change) return review;
    if (!root->block().row(actor)) return no_change;
    const auto observation = observed(event, actor);
    if (!observation || now() == UINT64_MAX) return no_change;
    if (observation->trigger == initiative::Trigger::memory) {
        const auto* journal = root->block().memories.find({actor, memory::Access::personal});
        if (!journal || std::ranges::none_of(*journal, [&](const auto& memory) {
            return memory.event == observation->episode && !memory.withdrawn;
        })) return no_change;
    }
    auto& t = root->timeline;
    const auto start = t.last_agenda_id() + 1;
    const auto resume = t.continuation();
    auto staged = root->initiatives;
    try {
        for (const auto& rule : root->initiative_rules->rules) {
            const auto scope = (rule.scope.is_valid() ? rule.scope : observation->scope).value();
            const auto object = (rule.object.is_valid() ? rule.object : observation->object).value();
            if (!scope || !object || !match(rule, *observation, scope, object) ||
                !granted(*root, actor, rule, *observation, scope, object, now()) ||
                !staged.available({actor, rule.goal, scope, object}, rule.id, observation->episode, now()))
                continue;
            const auto group = std::tuple{actor, scope, object};
            if (staged.pending.get(group)) continue;
            const auto end = add(event.request.key.due, root->initiative_window);
            if (!end || *end <= now() + 1 || t.last_agenda_id() == UINT64_MAX) continue;
            const auto id = t.last_agenda_id() + 1;
            auto evaluation = request_for(actor, now() + 1, id, i6::Evaluation{scope, object,
                observation->episode, *end, 0}, {{event.request.key.id, CauseKind::association},
                                                {observation->episode, CauseKind::association}});
            staged.pending.put(group, id);
            const auto status = append_initiative(evaluation);
            if (status != completed) {
                if (start) t.discard_appended(start, resume);
                return status;
            }
        }
        root->initiatives = std::move(staged);
        return completed;
    } catch (const std::bad_alloc&) {
        if (start) t.discard_appended(start, resume);
        return allocation_failure;
    } catch (const Invalid&) {
        if (start) t.discard_appended(start, resume);
        return invalid_request;
    }
}

TimelineStatus Campaign::execute_initiative(const AgendaRequest& request, AgendaReceipt& receipt) {
    if (!root->initiative_rules) return invalid_request;
    const auto& catalog = *root->initiative_rules;
    const auto& act = i6::extension(request)->act;
    const auto actor = request.actor;
    if (const auto* open = std::get_if<i6::Open>(&act)) {
        const auto* rule = find_rule(catalog, open->rule);
        if (!rule || rule->version != open->version || !opening_matches(*root, request, *rule, *open))
            return invalid_request;
        const auto* evaluation = evaluation_for(root->timeline, request);
        const auto* source = root->timeline.find(evaluation->request.causes.back().id);
        const auto observation = observed(*source, actor);
        const auto& policy = *root->policy().autonomy_rules;
        const auto projected = project_decision(actor, rule->action);
        const bool eligible = projected.count == 1 && projected.candidates[0].gates.allow() &&
            request.key.due >= projected.candidates[0].begin && request.key.due < projected.candidates[0].end &&
            policy.permit(root->world, actor, projected.candidates[0].key, request.key.due) &&
            granted(*root, actor, *rule, *observation, open->scope, open->object, request.key.due);
        auto staged = std::make_shared<Block>(root->block());
        const auto index_key = key(actor, *rule, *open);
        auto index = root->initiatives;
        const auto profile = typed::TypedState::entity(root->world, actor);
        const auto goal = eligible && profile && profile->lifecycle == typed::Lifecycle::active &&
            index.available(index_key, rule->id, open->episode, request.key.due) ?
            open_goal(*staged, request, *rule, *open, false) : 0;
        if (!goal) {
            if (!open->goal) staged->society.record(actor, goal_charge, {}, false);
            attach(*root, std::move(staged));
            receipt.state = TimedState::rejected;
            receipt.rejection = ActionRejection::precondition_failed;
            return completed;
        }
        if (!open->goal && revision() == UINT64_MAX) return capacity_failure;
        index.opened(index_key, rule->id, {request.key.id, open->episode, goal, open->cooldown, true});
        index.projects.put(request.key.id, {request.key.id, goal, open->end, actor,
            EntityId{open->scope}, EntityId{open->object}, initiative::ProjectState::planning});
        attach(*root, std::move(staged));
        root->initiatives = std::move(index);
        receipt.intervention = goal;
        if (!open->goal) receipt.revision_after = ++root->world.revision_;
    } else if (const auto* close = std::get_if<i6::Close>(&act)) {
        const auto* origin = root->timeline.find(close->project);
        const auto* open = i6::get<i6::Open>(origin);
        const auto* rule = open ? find_rule(catalog, open->rule) : nullptr;
        if (!rule || origin->request.actor != actor) return invalid_request;
        const auto index_key = key(actor, *rule, *open);
        const auto* entry = root->initiatives.by_key.get(index_key);
        if (!entry || !entry->open || entry->project != close->project) {
            receipt.state = TimedState::no_change;
            return completed;
        }
        auto staged = std::make_shared<Block>(root->block());
        auto index = root->initiatives;
        const auto changed = close_goal(*staged, request, *open, *entry, close->result, false);
        if (changed && revision() == UINT64_MAX) return capacity_failure;
        const auto next = projected(index, act);
        if (!next) return invalid_request;
        index.projects.put(next->id, *next);
        index.closed(index_key, rule->id, close->cooldown);
        attach(*root, std::move(staged));
        root->initiatives = std::move(index);
        if (changed) receipt.revision_after = ++root->world.revision_;
    } else if (std::holds_alternative<i6::Evaluation>(act) || std::holds_alternative<i6::Search>(act)) {
        receipt.state = TimedState::no_change;
        return completed;
    } else if (publishes_progress(act)) {
        const auto next = projected(root->initiatives, act);
        if (!next) return invalid_request;
        root->initiatives.projects.put(next->id, *next);
    }
    receipt.state = TimedState::accepted;
    return completed;
}

void Root::replay_initiative(Block &block, const AgendaRecord &event) {
    const auto* extension = i6::extension(event.request);
    if (!extension) return;
    require(initiative_rules != nullptr);
    const auto& catalog = *initiative_rules;
    const auto& request = event.request;
    const auto actor = request.actor;
    if (const auto* open = std::get_if<i6::Open>(&extension->act)) {
        const auto* rule = find_rule(catalog, open->rule);
        require(rule && rule->version == open->version && block.row(actor) &&
            opening_matches(*this, request, *rule, *open));
        if (event.receipt.state != TimedState::accepted) return;
        const auto index_key = key(actor, *rule, *open);
        require(initiatives.available(index_key, rule->id, open->episode, request.key.due));
        if (!open->goal) require(block.society.reserve(actor, goal_charge));
        const auto goal = open_goal(block, request, *rule, *open, true);
        require(goal && event.receipt.intervention == goal &&
            event.receipt.revision_after - event.receipt.revision_before == U(!open->goal));
        initiatives.opened(index_key, rule->id, {request.key.id, open->episode, goal, open->cooldown, true});
        initiatives.projects.put(request.key.id, {request.key.id, goal, open->end, actor,
            EntityId{open->scope}, EntityId{open->object}, initiative::ProjectState::planning});
    } else if (const auto* close = std::get_if<i6::Close>(&extension->act)) {
        const auto* origin = timeline.find(close->project);
        const auto* open = i6::get<i6::Open>(origin);
        const auto* rule = open ? find_rule(catalog, open->rule) : nullptr;
        require(rule && origin->request.actor == actor);
        if (event.receipt.state != TimedState::accepted) return;
        const auto index_key = key(actor, *rule, *open);
        const auto* entry = initiatives.by_key.get(index_key);
        require(entry && entry->open && entry->project == close->project);
        const auto changed = close_goal(block, request, *open, *entry, close->result, true);
        require(event.receipt.revision_after - event.receipt.revision_before == U(changed));
        const auto next = projected(initiatives, extension->act);
        require(next.has_value());
        initiatives.projects.put(next->id, *next);
        initiatives.closed(index_key, rule->id, close->cooldown);
    } else if (const auto* search = std::get_if<i6::Search>(&extension->act)) {
        const auto* origin = timeline.find(search->project);
        const auto* open = i6::get<i6::Open>(origin);
        require(open && origin->request.actor == actor && origin->receipt.state == TimedState::accepted &&
            request.key.due < open->end && i6::search_matches(catalog, *search));
        if (search->examined == 0) {
            const auto* rule = find_rule(catalog, open->rule);
            require(rule && search->stack.size() == 1 && search->stack.front().task == rule->root &&
                search->nodes.empty());
        }
    } else if (const auto* plan = std::get_if<i6::Plan>(&extension->act)) {
        const auto* origin = timeline.find(plan->project);
        const auto* open = i6::get<i6::Open>(origin);
        require(open && origin->request.actor == actor && origin->receipt.state == TimedState::accepted &&
            request.key.due < open->end && i6::plan_matches(catalog, *plan));
        require(std::ranges::any_of(request.causes, [&](const auto& edge) {
            const auto* source = timeline.find(edge.id);
            const auto* search = i6::get<i6::Search>(source);
            return search && search->project == plan->project && search->generation == plan->generation &&
                search->result == i6::SearchResult::found && search->nodes == plan->nodes &&
                source->receipt.state == TimedState::no_change;
        }));
    }
    else if (const auto* milestone = std::get_if<i6::Milestone>(&extension->act)) {
        const auto* domain = timeline.find(milestone->receipt);
        const auto* step = domain ? std::get_if<AgendaCommitmentStep>(&domain->request.payload) : nullptr;
        require(step && step->operation.operation == CommitmentOperation::complete &&
            domain->receipt.state == TimedState::accepted && domain->request.actor == actor);
        const auto* activity = timeline.find(step->operation.commitment);
        require(activity);
        unsigned matches{};
        for (const auto& cause : activity->request.causes) {
            const auto work = i6::work(timeline, timeline.find(cause.id));
            const auto* plan = i6::get<i6::Plan>(work.plan);
            if (plan && plan->project == milestone->project && work.node == milestone->node &&
                work.node < plan->nodes.size() && plan->generation == milestone->generation &&
                plan->nodes[work.node].domain == milestone->domain)
                ++matches;
        }
        require(matches == activity->request.causes.size() && matches);
    } else if (const auto* proposal = std::get_if<i6::Proposal>(&extension->act)) {
        const auto* origin = timeline.find(proposal->project);
        const auto* open = i6::get<i6::Open>(origin);
        require(open && origin->request.actor == actor && proposal->participant != actor.value() &&
            proposal->end <= open->end);
    } else if (const auto* hypothesis = std::get_if<i6::Hypothesis>(&extension->act)) {
        const auto work = i6::work(timeline, &event);
        const auto* plan = i6::get<i6::Plan>(work.plan);
        const auto* open = i6::get<i6::Open>(timeline.find(hypothesis->project));
        require(plan && open && plan->project == hypothesis->project && work.node < plan->nodes.size() &&
            plan->nodes[work.node].domain == initiative::Domain::production &&
            plan->nodes[work.node].definition == hypothesis->trial && hypothesis->proposition == open->object &&
            std::ranges::binary_search(hypothesis->sources, open->episode));
    } else if (const auto* review = std::get_if<i6::Review>(&extension->act)) {
        const auto* hypothesis = i6::get<i6::Hypothesis>(timeline.find(review->hypothesis));
        require(hypothesis && hypothesis->project == review->project);
        require(std::ranges::any_of(request.causes, [&](const auto& edge) {
            const auto* receipt = timeline.find(edge.id);
            const auto* organization = receipt ? std::get_if<organization::Payload>(&receipt->request.payload) : nullptr;
            return organization && organization->act().operation == organization::Operation::review_experiment &&
                organization->act().basis == review->trial && organization->act().grant == review->grant &&
                receipt->request.actor == actor &&
                (receipt->receipt.state == TimedState::accepted) == (review->result == i6::ReviewResult::accept);
        }));
    } else if (const auto* response = std::get_if<i6::Response>(&extension->act)) {
        const auto* offer = timeline.find(response->proposal);
        const auto* proposal = i6::get<i6::Proposal>(offer);
        require(proposal && response->terms == proposal->terms && response->project == proposal->project &&
            request.key.due < proposal->end &&
            (actor == offer->request.actor || actor.value() == proposal->participant));
    } else
        require(std::holds_alternative<i6::Evaluation>(extension->act));
    if (event.receipt.state == TimedState::accepted && publishes_progress(extension->act)) {
        const auto next = projected(initiatives, extension->act);
        require(next.has_value());
        initiatives.projects.put(next->id, *next);
    }
}

void Root::rebuild_pending_initiatives(Block &block) {
    if (!initiative_rules) return;
    const auto& catalog = *initiative_rules;
    const auto inspect = [&](const AgendaRecord &record) {
        const auto* extension = i6::extension(record.request);
        if (!extension) return;
        const auto actor = record.request.actor;
        if (const auto* evaluation = std::get_if<i6::Evaluation>(&extension->act)) {
            const auto key = std::tuple{actor, evaluation->scope, evaluation->object};
            require(!initiatives.pending.get(key));
            initiatives.pending.put(key, record.request.key.id);
        } else if (record.receipt.state == TimedState::pending) {
            if (const auto* open = std::get_if<i6::Open>(&extension->act)) {
                const auto* rule = find_rule(catalog, open->rule);
                require(rule && rule->version == open->version && block.row(actor) &&
                    opening_matches(*this, record.request, *rule, *open));
                if (!open->goal) require(block.society.reserve(actor, goal_charge));
            } else
                replay_initiative(block, record);
        }
    };
    if (const auto* event = current()) inspect(*event);
    for (const auto& [id, pending] : timeline.pending_) inspect(pending);
}

TimelineStatus Campaign::dispatch_initiative(const AgendaRecord& event) {
    const auto& catalog = *root->initiative_rules;
    const auto& act = i6::extension(event.request)->act;
    const auto actor = event.request.actor;
    const auto current = event.request.key.id;
    auto& timeline = root->timeline;
    if (std::holds_alternative<i6::Close>(act)) return no_change;
    const auto next = add(now(), 1);
    if (!next || timeline.last_agenda_id() == UINT64_MAX) return limit_exceeded;
    const auto id = timeline.last_agenda_id() + 1;

    if (const auto* evaluation = std::get_if<i6::Evaluation>(&act)) {
        const auto group = std::tuple{actor, evaluation->scope, evaluation->object};
        auto index = root->initiatives;
        index.pending.erase(group);
        const auto* source = timeline.find(event.request.causes.back().id);
        const auto cause = source ? observed(*source, actor) : std::nullopt;
        if (!cause || cause->episode != evaluation->episode || now() >= evaluation->end) {
            root->initiatives = std::move(index);
            return no_change;
        }
        const auto& policy = root->policy();
        const auto view = project_decision(actor, 0, true);
        std::array<autonomy::Candidate, initiative::max_rules> candidates{};
        unsigned count{};
        for (const auto& rule : catalog.rules) {
            if (!match(rule, *cause, evaluation->scope, evaluation->object) ||
                !granted(*root, actor, rule, *cause, evaluation->scope, evaluation->object, now()) ||
                !index.available({actor, rule.goal, evaluation->scope, evaluation->object}, rule.id,
                    evaluation->episode, now())) continue;
            const auto projected = std::ranges::find(view.options(), rule.action, [](const auto& candidate) {
                return candidate.key.action;
            });
            if (projected == view.options().end() || !projected->gates.allow() ||
                !policy.autonomy_rules->permit(root->world, actor, projected->key, now()))
                continue;
            auto candidate = *projected;
            candidate.goal_priority = std::max(candidate.goal_priority, rule.priority);
            candidate.key = {rule.id, rule.version, rule.goal, EntityId{evaluation->object}};
            const auto deadline = add(source->request.key.due, rule.window);
            if (!deadline) continue;
            candidate.end = std::min(candidate.end, *deadline);
            if (candidate.begin >= candidate.end || *next >= candidate.end) continue;
            candidates[count++] = candidate;
        }
        const auto selection = autonomy::select(std::span{candidates}.first(count), now());
        if (!selection.choice) {
            root->initiatives = std::move(index);
            return no_change;
        }
        const auto& chosen = *std::ranges::find(std::span{candidates}.first(count),
            selection.choice->key, &autonomy::Candidate::key);
        const auto& rule = *find_rule(catalog, chosen.key.action);
        const auto cooldown = add(chosen.end, rule.cooldown);
        if (!cooldown) return limit_exceeded;
        const auto prior = existing_goal(root->block(), actor, rule, evaluation->object, now());
        auto staged = std::make_shared<Block>(root->block());
        if (!prior && (!staged->society.reserve(actor, goal_charge) || !staged->fits(root->state()))) {
            root->initiatives = std::move(index);
            return no_change;
        }
        auto opening = request_for(actor, *next, id, i6::Open{rule.id, rule.version,
            evaluation->scope, evaluation->object, evaluation->episode, prior, chosen.end, *cooldown},
            {{evaluation->episode, CauseKind::association}, {current, CauseKind::association}});
        auto &slot = root->world.typed_state_;
        std::shared_ptr<State> detached;
        if (slot.share().use_count() > 1) detached = std::make_shared<State>(*slot);
        const auto status = append_initiative(opening);
        if (status != completed) return status;
        if (detached) slot.publish(std::move(detached));
        const_cast<State&>(*slot).psychology = std::move(staged);
        root->initiatives = std::move(index);
        return completed;
    }

    if (const auto* open = std::get_if<i6::Open>(&act)) {
        if (event.receipt.state != TimedState::accepted) return no_change;
        const auto& rule = *find_rule(catalog, open->rule);
        i6::Search initial{current, revision(), 1, 1, 0, 0, i6::SearchResult::pending,
            {{rule.root}}, {}};
        if (*next >= open->end) {
            return append_initiative(request_for(actor, open->end, id,
                i6::Close{current, open->cooldown, 1, i6::CloseResult::expired}, {{current, CauseKind::association}}));
        }
        return append_initiative(request_for(actor, *next, id, std::move(initial), {{current, CauseKind::association}}));
    }

    if (const auto* pending = std::get_if<i6::Search>(&act)) {
        const auto* open = i6::get<i6::Open>(timeline.find(pending->project));
        if (!open) return invalid_request;
        if (*next >= open->end)
            return append_initiative(request_for(actor, open->end, id,
                i6::Close{pending->project, open->cooldown, pending->generation, i6::CloseResult::expired},
                {{pending->project, CauseKind::association}, {current, CauseKind::association}}));
        auto search = *pending;
        const auto& rule = *find_rule(catalog, open->rule);
        const auto causes = {AgendaCause{search.project, CauseKind::association}, AgendaCause{current, CauseKind::association}};
        if (search.result == i6::SearchResult::found)
            return append_initiative(request_for(actor, *next, id,
                i6::Plan{search.project, search.generation, std::move(search.nodes)}, causes));
        if (search.result == i6::SearchResult::waiting) {
            if (search.reactivations < initiative::max_reactivations && search.examined < initiative::max_expansions) {
                ++search.reactivations;
            } else if (search.attempt < initiative::max_attempts) {
                ++search.attempt;
                ++search.generation;
                search.reactivations = 0;
                search.examined = 0;
            } else {
                return append_initiative(request_for(actor, *next, id,
                    i6::Close{search.project, open->cooldown, search.generation, i6::CloseResult::abandoned}, causes));
            }
            search.result = i6::SearchResult::pending;
            search.premises = revision();
            require(search.nodes.empty() && search.stack.empty());
            search.stack.push_back({rule.root});
            return append_initiative(request_for(actor, *next, id, std::move(search), causes));
        }
        if (search.result == i6::SearchResult::infeasible || search.result == i6::SearchResult::limit)
            return append_initiative(request_for(actor, *next, id,
                i6::Close{search.project, open->cooldown, search.generation, i6::CloseResult::abandoned}, causes));
        struct Inputs { const Campaign* owner; EntityId actor; U end; } inputs{this, actor, open->end};
        const i6::PlanningView view{&inputs, actor, EntityId{open->object},
            [](const void* input, const initiative::Task& task, std::span<const i6::Node>) {
                const auto& context = *static_cast<const Inputs*>(input);
                const auto& campaign = *context.owner;
                if (task.domain != initiative::Domain::activity && task.domain != initiative::Domain::production)
                    return i6::Feasibility::infeasible;
                const auto projection = campaign.project_decision(context.actor, task.operation);
                if (projection.count != 1 || !projection.candidates[0].gates.allow() ||
                    !campaign.root->policy().autonomy_rules->permit(campaign.root->world, context.actor,
                        projection.candidates[0].key, projection.tick))
                    return i6::Feasibility::infeasible;
                const auto& procedures = campaign.root->policy().autonomy_rules->procedures;
                const auto procedure = std::ranges::find(procedures, task.operation, &autonomy::Procedure::action);
                if (procedure == procedures.end() || procedure->automated)
                    return i6::Feasibility::infeasible;
                return campaign.routine_ready(context.actor, *procedure, context.end) ?
                    i6::Feasibility::eligible : i6::Feasibility::waiting;
            }};
        i6::expand(catalog, search, view);
        return append_initiative(request_for(actor, *next, id, std::move(search), causes));
    }
    if (std::holds_alternative<i6::Plan>(act) || std::holds_alternative<i6::Milestone>(act) ||
        std::holds_alternative<i6::Hypothesis>(act))
        return start_initiative_node(event);

    if (const auto* review = std::get_if<i6::Review>(&act)) {
        const auto* project = timeline.find(review->project);
        const auto* open = i6::get<i6::Open>(project);
        const auto work = i6::work(timeline, timeline.find(review->hypothesis));
        const auto* plan = i6::get<i6::Plan>(work.plan);
        if (!open || !plan || plan->project != review->project || work.node >= plan->nodes.size()) return invalid_request;
        const auto owner = project->request.actor;
        if (review->result != i6::ReviewResult::accept)
            return append_initiative(request_for(owner, *next, id, i6::Close{review->project,
                open->cooldown, plan->generation, i6::CloseResult::rejected},
                {{review->project, CauseKind::association}, {current, CauseKind::association}}));
        const auto* trial = timeline.find(review->trial);
        const auto* stage = trial ? std::get_if<AgendaCommitmentStep>(&trial->request.payload) : nullptr;
        const auto* progress = stage ? timeline.commitment(stage->operation.commitment) : nullptr;
        if (!progress || progress->state != CommitmentState::completed) return invalid_request;
        return append_initiative(request_for(owner, *next, id, i6::Milestone{plan->project,
            progress->continuation, plan->generation, work.node, initiative::Domain::production},
            {{plan->project, CauseKind::association}, {work.plan->request.key.id, CauseKind::association},
                {progress->continuation, CauseKind::requires_success}, {current, CauseKind::association}}));
    }

    if (const auto* proposal = std::get_if<i6::Proposal>(&act)) {
        const auto* open = i6::get<i6::Open>(timeline.find(proposal->project));
        i6::Work work;
        for (const auto& cause : event.request.causes) {
            work = i6::work(timeline, timeline.find(cause.id));
            if (work) break;
        }
        const auto* plan = i6::get<i6::Plan>(work.plan);
        if (!open || !plan || work.node >= plan->nodes.size()) return invalid_request;
        const auto operation = plan->nodes[work.node].definition;
        const auto projected = project_decision(actor, operation);
        const auto& policy = *root->policy().autonomy_rules;
        const auto procedure = std::ranges::find(policy.procedures, operation, &autonomy::Procedure::action);
        if (procedure == policy.procedures.end()) return invalid_request;
        const bool consent = projected.count == 1 && projected.candidates[0].gates.allow() &&
            policy.permit(root->world, actor, projected.candidates[0].key, now()) &&
            policy.consent(actor, actor, procedure->contact, projected.candidates[0]);
        return append_initiative(request_for(actor, *next, id, i6::Response{proposal->project, current,
            actor.value(), proposal->terms, consent ? i6::ResponseResult::accept : i6::ResponseResult::decline},
            {{proposal->project, CauseKind::association}, {current, CauseKind::association}}));
    }

    if (const auto* response = std::get_if<i6::Response>(&act)) {
        const auto* offer = timeline.find(response->proposal);
        const auto* proposal = i6::get<i6::Proposal>(offer);
        const auto* original = timeline.find(response->project);
        const auto* open = i6::get<i6::Open>(original);
        if (!proposal || !open || response->terms != proposal->terms) return invalid_request;
        const auto owner = original->request.actor;
        if (response->result == i6::ResponseResult::decline || *next >= proposal->end) {
            return append_initiative(request_for(owner, *next, id, i6::Close{response->project, open->cooldown,
                1, response->result == i6::ResponseResult::decline ? i6::CloseResult::rejected : i6::CloseResult::expired},
                {{response->project, CauseKind::association}, {current, CauseKind::association}}));
        }
        const auto work = i6::work(timeline, &event);
        const auto* plan = i6::get<i6::Plan>(work.plan);
        if (!plan || work.node >= plan->nodes.size()) return invalid_request;
        const auto action = plan->nodes[work.node].definition;
        const auto peer = EntityId{proposal->participant};
        const auto& policy = *root->policy().autonomy_rules;
        const auto procedure = std::ranges::find(policy.procedures, action, &autonomy::Procedure::action);
        if (actor == owner) {
            const auto projected = project_decision(peer, action);
            const bool consent = procedure != policy.procedures.end() && projected.count == 1 &&
                recognized(*root, peer, owner) && projected.candidates[0].gates.allow() &&
                policy.permit(root->world, peer, projected.candidates[0].key, now()) &&
                policy.consent(peer, owner, procedure->contact, projected.candidates[0]);
            return append_initiative(request_for(peer, *next, id, i6::Response{response->project,
                response->proposal, peer.value(), response->terms,
                consent ? i6::ResponseResult::accept : i6::ResponseResult::decline},
                {{response->project, CauseKind::association}, {response->proposal, CauseKind::association},
                    {current, CauseKind::association}}));
        }
        U proposal_owner_response{};
        for (const auto& cause : event.request.causes) {
            const auto* prior = timeline.find(cause.id);
            if (const auto* confirmation = i6::get<i6::Response>(prior);
                confirmation && prior->request.actor == owner && confirmation->proposal == response->proposal &&
                confirmation->result == i6::ResponseResult::accept) proposal_owner_response = cause.id;
        }
        if (actor != peer || !proposal_owner_response || procedure == policy.procedures.end() ||
            *next < proposal->begin) return invalid_request;
        const auto initiator_view = project_decision(owner, action);
        const auto peer_view = project_decision(peer, action);
        TimelineStatus admitted = authorization_required;
        if (initiator_view.count == 1 && peer_view.count == 1 &&
            initiator_view.candidates[0].gates.allow() && peer_view.candidates[0].gates.allow() &&
            policy.permit(root->world, owner, initiator_view.candidates[0].key, now()) &&
            policy.permit(root->world, peer, peer_view.candidates[0].key, now())) {
            const std::array members{std::min(owner, peer), std::max(owner, peer)};
            const autonomy::Intention initiator{proposal_owner_response, initiator_view.candidates[0].key,
                std::min(proposal->end, initiator_view.candidates[0].end), 0};
            const autonomy::Intention participant{current, peer_view.candidates[0].key,
                std::min(proposal->end, peer_view.candidates[0].end), 0};
            admitted = admit_session(id, owner, members, initiator, &participant);
        }
        if (admitted != authorization_required) return admitted;
        return append_initiative(request_for(owner, *next, id, i6::Close{response->project,
            open->cooldown, plan->generation, i6::CloseResult::abandoned},
            {{response->project, CauseKind::association}, {current, CauseKind::association}}));
    }
    return no_change;
}

TimelineStatus Campaign::start_initiative_node(const AgendaRecord& event) {
    auto& timeline = root->timeline;
    const auto work = i6::work(timeline, &event);
    const auto* plan = i6::get<i6::Plan>(work.plan);
    if (!plan) return invalid_request;
    const auto* open = i6::get<i6::Open>(timeline.find(plan->project));
    if (!open || timeline.last_agenda_id() == UINT64_MAX || now() == UINT64_MAX) return invalid_request;
    const auto actor = event.request.actor;
    const auto id = timeline.last_agenda_id() + 1;
    const auto due = now() + 1;
    const auto close = [&](i6::CloseResult result) {
        return append_initiative(request_for(actor, due, id, i6::Close{plan->project,
            open->cooldown, plan->generation, result}, {{plan->project, CauseKind::association},
                {event.request.key.id, CauseKind::association}}));
    };
    if (work.node == plan->nodes.size()) return close(i6::CloseResult::achieved);
    if (work.node > plan->nodes.size() || due >= open->end) return close(i6::CloseResult::expired);
    const auto& node = plan->nodes[work.node];
    const auto& policy = *root->policy().autonomy_rules;
    const auto procedure = std::ranges::find(policy.procedures, node.definition, &autonomy::Procedure::action);
    const auto view = project_decision(actor, node.definition);
    if (procedure == policy.procedures.end() || view.count != 1 || !view.candidates[0].gates.allow() ||
        !policy.permit(root->world, actor, view.candidates[0].key, now()))
        return close(i6::CloseResult::abandoned);
    const auto end = std::min(open->end, view.candidates[0].end);
    if (node.domain == initiative::Domain::production && !work.hypothesis &&
        std::ranges::any_of(procedure->stages, [](const auto& stage) { return stage.trial.measurement.is_valid(); }))
        return append_initiative(request_for(actor, due, id, i6::Hypothesis{plan->project, open->object,
            node.definition, procedure->recipe_version, {open->episode}},
            {{plan->project, CauseKind::association}, {event.request.key.id, CauseKind::association},
                {open->episode, CauseKind::association}}));
    if (procedure->contact != autonomy::Contact::individual) {
        const EntityId peer{node.argument};
        if (!peer.is_valid() || actor == peer || !recognized(*root, actor, peer) ||
            !root->block().row(peer) || due >= end || end - due <= 3)
            return close(i6::CloseResult::abandoned);
        return append_initiative(request_for(actor, due, id, i6::Proposal{plan->project, peer.value(),
            due + 3, end, static_cast<std::uint32_t>(work.node + 1), node.role},
            {{plan->project, CauseKind::association}, {event.request.key.id, CauseKind::association}}));
    }

    const autonomy::Intention intention{event.request.key.id, view.candidates[0].key, end, 0};
    const auto status = admit_session(id, actor, std::span{&actor, 1}, intention);
    return status == authorization_required ? close(i6::CloseResult::abandoned) : status;
}

TimelineStatus Campaign::initiative_completion(const AgendaRecord& event) {
    const auto* step = std::get_if<AgendaCommitmentStep>(&event.request.payload);
    if (!step || (step->operation.operation != CommitmentOperation::complete &&
        step->operation.operation != CommitmentOperation::expire)) return no_change;
    const auto& timeline = root->timeline;
    const auto* activity = timeline.find(step->operation.commitment);
    if (!activity) return no_change;
    for (const auto& cause : activity->request.causes) {
        const auto basis = timeline.find(cause.id);
        const auto work = i6::work(timeline, basis);
        const auto* plan = i6::get<i6::Plan>(work.plan);
        if (!plan || work.node >= plan->nodes.size()) continue;
        const auto actor = activity->request.actor;
        const auto* open = i6::get<i6::Open>(timeline.find(plan->project));
        if (!open) return invalid_request;
        const auto current = event.request.key.id;
        const auto* progress = timeline.commitment(step->operation.commitment);
        const auto successful = step->operation.operation == CommitmentOperation::complete &&
            event.receipt.state == TimedState::accepted;
        if (!successful && (step->operation.operation != CommitmentOperation::expire ||
            (progress && progress->state == CommitmentState::completed))) return no_change;
        const auto due = add(now(), 1);
        if (!due || timeline.last_agenda_id() == UINT64_MAX) return limit_exceeded;
        const auto id = timeline.last_agenda_id() + 1;
        if (successful && work.hypothesis) {
            const auto* rule = find_rule(*root->initiative_rules, open->rule);
            if (!rule) return invalid_request;
            if (rule->review_required) {
                const auto* trial = progress ? timeline.find(progress->checkpoint) : nullptr;
                const auto* checkpoint = trial ? std::get_if<AgendaCommitmentStep>(&trial->request.payload) : nullptr;
                const auto& units = root->policy().organization_rules->units;
                const auto unit = std::ranges::find(units, EntityId{open->scope}, &organization::Unit::id);
                if (unit != units.end() && checkpoint && checkpoint->batch() &&
                    checkpoint->batch()->trial.measurement.is_valid() && *due < open->end) {
                    const organization::Act review{organization::Operation::review_experiment, unit->id,
                        {}, {}, trial->request.key.id, 0, 0, {}};
                    return organize_internal(id, *due, unit->steward, review, trial->request.key.id, true);
                }
                return append_initiative(request_for(actor, *due, id, i6::Close{plan->project,
                    open->cooldown, plan->generation, i6::CloseResult::abandoned},
                    {{plan->project, CauseKind::association}, {current, CauseKind::association}}));
            }
        }
        if (successful)
            return append_initiative(request_for(actor, *due, id, i6::Milestone{plan->project, current,
                plan->generation, work.node, plan->nodes[work.node].domain},
                {{plan->project, CauseKind::association}, {work.plan->request.key.id, CauseKind::association},
                    {current, CauseKind::requires_success}}));
        return append_initiative(request_for(actor, *due, id, i6::Close{plan->project,
            open->cooldown, plan->generation, i6::CloseResult::abandoned},
            {{plan->project, CauseKind::association}, {current, CauseKind::association}}));
    }
    return no_change;
}
TimelineStatus Campaign::initiative_review(const AgendaRecord& event) {
    const auto* payload = std::get_if<organization::Payload>(&event.request.payload);
    if (!payload || payload->act().operation != organization::Operation::review_experiment)
        return no_change;
    const auto& review = payload->act();
    auto& timeline = root->timeline;
    const auto* checkpoint = timeline.find(review.basis);
    const auto* stage = checkpoint ? std::get_if<AgendaCommitmentStep>(&checkpoint->request.payload) : nullptr;
    const auto* activity = stage ? timeline.find(stage->operation.commitment) : nullptr;
    if (!activity) return no_change;
    for (const auto& edge : activity->request.causes) {
        const auto work = i6::work(timeline, timeline.find(edge.id));
        const auto* hypothesis = i6::get<i6::Hypothesis>(work.hypothesis);
        if (!hypothesis) continue;
        const auto due = add(now(), 1);
        if (!due || timeline.last_agenda_id() == UINT64_MAX) return limit_exceeded;
        const auto result = event.receipt.state == TimedState::accepted ?
            i6::ReviewResult::accept : i6::ReviewResult::reject;
        return append_initiative(request_for(event.request.actor, *due, timeline.last_agenda_id() + 1,
            i6::Review{hypothesis->project, work.hypothesis->request.key.id, review.basis, review.grant, result},
            {{hypothesis->project, CauseKind::association}, {work.hypothesis->request.key.id, CauseKind::association},
                {review.basis, CauseKind::association}, {event.request.key.id, CauseKind::association}}));
    }
    return no_change;
}
std::optional<initiative::ProjectView> Campaign::project(EntityId principal, U id) const {
    if (!root || root->partial() || !root->initiative_rules || !principal.is_valid()) return {};
    const auto* project = root->initiatives.projects.get(id);
    if (!project || principal != project->owner ||
        !root->policy().visible(root->world, principal, project->owner, Purpose::self)) return {};
    const auto* open = i6::get<i6::Open>(root->timeline.find(id));
    const auto* rule = open ? find_rule(*root->initiative_rules, open->rule) : nullptr;
    const auto* original = root->timeline.find(id);
    const auto* selection = original ? evaluation_for(root->timeline, original->request) : nullptr;
    const auto* source = selection ? root->timeline.find(selection->request.causes.back().id) : nullptr;
    const auto observation = source ? observed(*source, principal) : std::nullopt;
    if (!rule || !observation || !granted(*root, principal, *rule, *observation, open->scope, open->object, now()))
        return {};
    const auto& policy = *root->policy().social_rules;
    const auto access = policy.definitions[rule->goal - 1].access;
    if (!policy.grant(root->world, principal, principal, memory::Use::owner, access)) return {};
    auto view = *project;
    if (view.state == initiative::ProjectState::waiting_for_response) {
        const auto occupancy = root->occupations.find(principal);
        const auto* activity = occupancy == root->occupations.end() ? nullptr :
            root->timeline.find(occupancy->second.proposal);
        if (activity)
            for (const auto& edge : activity->request.causes) {
                const auto work = i6::work(root->timeline, root->timeline.find(edge.id));
                const auto* plan = i6::get<i6::Plan>(work.plan);
                if (plan && plan->project == id) view.state = initiative::ProjectState::activity;
            }
    }
    return view;
}

} // namespace corerpg::psych
