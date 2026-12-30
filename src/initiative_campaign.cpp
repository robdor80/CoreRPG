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

const initiative::Task* find_task(const initiative::Catalog& catalog, std::uint32_t id) {
    const auto at = std::ranges::lower_bound(catalog.tasks, id, {}, &initiative::Task::id);
    return at != catalog.tasks.end() && at->id == id ? &*at : nullptr;
}

i6::Work work_cause(const Timeline& timeline, const AgendaRecord& event) {
    for (const auto& edge : event.request.causes) {
        const auto work = i6::work(timeline, timeline.find(edge.id));
        if (work) return work;
    }
    return {};
}

InitiativeKey key(EntityId actor, const initiative::Rule& rule, const i6::Open& value) {
    return {actor, rule.goal, value.scope, value.object};
}

struct Cause {
    initiative::Trigger trigger;
    U kind{};
    EntityId scope, object;
    U episode{};
    EntityId instrument{};
    U outcome{};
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
        std::ranges::binary_search(audience(request), actor)) {
        Cause result{initiative::Trigger::activity, step->operation.provenance, {}, step->operation.resource, id};
        const auto* batch = step->batch();
        if (batch && batch->trial.measurement.is_valid() && event.receipt.intervention &&
            event.receipt.intervention <= static_cast<U>(production::Outcome::inconclusive)) {
            result.instrument = batch->trial.measurement;
            result.outcome = event.receipt.intervention;
        }
        return result;
    }
    if (const auto* effect = transfer(request); effect && std::ranges::binary_search(audience(request), actor))
        return Cause{initiative::Trigger::memory, effect->action_kind, effect->read_dependency,
            effect->source == actor ? effect->target : effect->source, id};
    return {};
}

EntityId cause_object(const initiative::Rule& rule, const Cause& cause) noexcept {
    if (rule.object.is_valid()) return rule.object;
    return rule.trigger == initiative::Trigger::experiment ? cause.instrument : cause.object;
}

bool match(const initiative::Rule& rule, const Cause& cause, U scope, U object) noexcept {
    const bool experiment = rule.trigger == initiative::Trigger::experiment;
    const auto kind = experiment ? cause.outcome : cause.kind;
    return (experiment ? cause.instrument.is_valid() : rule.trigger == cause.trigger) &&
        (!rule.kind || rule.kind == kind) &&
        (rule.scope.is_valid() ? rule.scope : cause.scope).value() == scope &&
        cause_object(rule, cause).value() == object;
}

bool recognized(const Root& root, EntityId actor, EntityId entity) noexcept {
    return actor == entity || corerpg::detail::known_entity(root.world.knowledge_of(actor), entity);
}

bool player_opportunity(const Root& root, const initiative::Rule& rule, U action) {
    if (!action || rule.trigger != initiative::Trigger::opportunity ||
        rule.kind != action || rule.action != action || !rule.scope.is_valid() || !rule.object.is_valid())
        return false;
    if (std::ranges::count_if(root.initiative_rules->rules, [action](const auto& entry) {
            return entry.trigger == initiative::Trigger::opportunity && entry.kind == action && entry.action == action;
        }) != 1) return false;
    const auto* task = find_task(*root.initiative_rules, rule.root);
    if (!task || !task->initiative_only || task->domain != initiative::Domain::activity || task->operation != action)
        return false;
    if (const auto* participant = std::get_if<initiative::ParticipantOption>(&task->parameters);
        participant && participant->person != rule.object) return false;
    const auto& procedures = root.policy().autonomy_rules->procedures;
    const auto procedure = std::ranges::find(procedures, action, &autonomy::Procedure::action);
    return procedure != procedures.end() && procedure->contact != autonomy::Contact::individual;
}

bool granted(const Root& root, EntityId actor, const initiative::Rule& rule, const Cause& cause,
             U scope, U object, U tick) {
    if (root.player_controlled(actor) && (cause.trigger != initiative::Trigger::opportunity ||
        !player_opportunity(root, rule, cause.kind))) return false;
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
    if (cause.trigger == initiative::Trigger::memory || rule.trigger == initiative::Trigger::experiment) {
        const auto* event = root.timeline.find(cause.episode);
        if (!event || !remembers_cause(root, actor, event->request, tick)) return false;
    }
    return recognized(root, actor, EntityId{scope}) && recognized(root, actor, EntityId{object});
}

bool eligible_episode(const Root& root, const Initiatives& index, InitiativeKey key,
                      const initiative::Rule& rule, const Cause& cause, U tick) {
    if (!index.available(key, rule.id, cause.episode, tick)) return false;
    using enum logistics::Operation;
    if (cause.trigger != initiative::Trigger::logistics ||
        (cause.kind != static_cast<U>(need) && cause.kind != static_cast<U>(replenish))) return true;
    const auto* previous = index.by_key.get(key);
    if (!previous) return true;
    const auto prior = root.logistics.rows.find(previous->episode);
    // A still-open request is evidence of the same shortage. Another notice
    // does not acquire a fresh I6 episode by crossing the cooldown alone.
    return prior == root.logistics.rows.end() || !prior->second.progress.outstanding;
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
        (!root.player_controlled(request.actor) || (source->trigger == initiative::Trigger::opportunity &&
            player_opportunity(root, rule, source->kind))) &&
        value.end - observed_event->request.key.due <= rule.window;
}

bool continuation_matches(const Timeline& timeline, const AgendaRequest& request,
                          const i6::Search& search, const initiative::Rule& rule) {
    const auto fresh = search.result == i6::SearchResult::pending && search.nodes.empty() &&
        search.stack.size() == 1 && search.stack.front() == i6::Frame{rule.root};
    if (request.causes.size() == 1) {
        const auto* open = timeline.find(search.project);
        return fresh && open && request.causes.front() == AgendaCause{search.project, CauseKind::association} &&
            request.key.due - open->request.key.due == 1 && search.generation == 1 && search.attempt == 1 &&
            !search.reactivations && !search.examined;
    }
    if (request.causes.size() != 2 || request.causes.front() != AgendaCause{search.project, CauseKind::association} ||
        request.causes.back().kind != CauseKind::association) return false;
    const auto* cause = timeline.find(request.causes.back().id);
    const auto* previous = i6::get<i6::Search>(cause);
    if (!previous || cause->receipt.state != TimedState::no_change || cause->request.actor != request.actor ||
        request.key.due - cause->request.key.due != 1 || previous->project != search.project) return false;
    if (previous->result == i6::SearchResult::waiting) {
        if (!fresh) return false;
        if (previous->reactivations < initiative::max_reactivations && previous->examined < initiative::max_expansions)
            return search.attempt == previous->attempt && search.generation == previous->generation &&
                search.reactivations == previous->reactivations + 1 && search.examined == previous->examined;
        return search.attempt == previous->attempt + 1 && search.generation == previous->generation + 1 &&
            !search.reactivations && !search.examined;
    }
    return (previous->result == i6::SearchResult::pending || previous->result == i6::SearchResult::pending_wait) &&
        search.premises == previous->premises && search.attempt == previous->attempt &&
        search.generation == previous->generation && search.reactivations == previous->reactivations &&
        search.examined >= previous->examined && search.examined <= previous->examined + initiative::page_expansions;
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
        if constexpr (std::is_same_v<T, i6::Evaluation> || std::is_same_v<T, i6::Open> ||
                      std::is_same_v<T, corerpg::detail::i7::Bond> || std::is_same_v<T, corerpg::detail::i7::Fact> ||
                      std::is_same_v<T, corerpg::detail::i7::Link>) return {};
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

U project_of(const i6::Act& act) {
    return std::visit([](const auto& value) -> U {
        if constexpr (requires { value.project; }) return value.project;
        else return 0;
    }, act);
}

bool is_control(const i6::Act& act) {
    return std::holds_alternative<i6::Withdraw>(act) || std::holds_alternative<i6::Cancel>(act);
}

bool control_matches(const Root& root, const AgendaRequest& request, const i6::Act& act) {
    const auto project = project_of(act);
    const auto* origin = root.timeline.find(project);
    if (!i6::get<i6::Open>(origin) || origin->receipt.state != TimedState::accepted) return false;
    const auto& actor = request.actor;
    if (std::holds_alternative<i6::Cancel>(act)) return origin->request.actor == actor;
    const auto* withdraw = std::get_if<i6::Withdraw>(&act);
    const auto* offer = withdraw ? root.timeline.find(withdraw->proposal) : nullptr;
    const auto* proposal = i6::get<i6::Proposal>(offer);
    return proposal && offer->receipt.state == TimedState::accepted &&
        proposal->project == project && proposal->terms == withdraw->terms &&
        (origin->request.actor == actor || proposal->participant == actor.value());
}

std::optional<initiative::ParticipantOption> participant_option(const initiative::Rule& rule,
    const i6::Node& node, unsigned ordinal) {
    if (!ordinal) return initiative::ParticipantOption{EntityId{node.argument}, node.role};
    if (ordinal > rule.alternative_count) return {};
    const auto candidate = rule.alternatives[ordinal - 1];
    return candidate.person.value() == node.argument ? std::nullopt : std::optional{candidate};
}

bool proposal_matches(const Root& root, const AgendaRecord& event, const i6::Proposal& proposal) {
    const auto* origin = root.timeline.find(proposal.project);
    const auto* open = i6::get<i6::Open>(origin);
    const auto work = i6::work(root.timeline, &event);
    const auto* plan = i6::get<i6::Plan>(work.plan);
    if (!open || !plan || plan->project != proposal.project || work.node >= plan->nodes.size() ||
        proposal.participant == event.request.actor.value() || origin->request.actor != event.request.actor ||
        proposal.begin - event.request.key.due != 3 || proposal.end > open->end) return false;
    const auto* rule = find_rule(*root.initiative_rules, open->rule);
    if (!rule || (proposal.terms - 1) % initiative::max_nodes != work.node) return false;
    const auto ordinal = (proposal.terms - 1) / initiative::max_nodes;
    const auto candidate = participant_option(*rule, plan->nodes[work.node], static_cast<unsigned>(ordinal));
    if (!candidate || candidate->person.value() != proposal.participant || candidate->role != proposal.role)
        return false;
    if (!ordinal) return true;
    return std::ranges::any_of(event.request.causes, [&](const auto& edge) {
        const auto* prior = root.timeline.find(edge.id);
        const auto* response = i6::get<i6::Response>(prior);
        const auto* previous = response ? i6::get<i6::Proposal>(root.timeline.find(response->proposal)) : nullptr;
        return previous && previous->project == proposal.project && previous->end == proposal.end &&
            previous->participant == response->participant && response->terms == previous->terms &&
            (previous->terms - 1) % initiative::max_nodes == work.node && previous->terms < proposal.terms &&
            prior->request.actor != event.request.actor && prior->request.key.due + 1 == event.request.key.due &&
            (prior->receipt.state == TimedState::rejected || (prior->receipt.state == TimedState::accepted &&
                response->result == i6::ResponseResult::decline));
    });
}

U response_confirmation(const Timeline& timeline, const AgendaRequest& request,
                        const AgendaRecord& offer, const i6::Response& response) {
    for (const auto& edge : request.causes) {
        const auto* prior = timeline.find(edge.id);
        const auto* accepted = i6::get<i6::Response>(prior);
        if (accepted && edge.kind == CauseKind::association && prior->request.actor == offer.request.actor &&
            prior->receipt.state == TimedState::accepted && accepted->result == i6::ResponseResult::accept &&
            accepted->proposal == response.proposal && accepted->terms == response.terms)
            return edge.id;
    }
    return 0;
}

bool response_matches(const Timeline& timeline, const AgendaRequest& request, const i6::Response& response) {
    const auto* offer = timeline.find(response.proposal);
    const auto* proposal = i6::get<i6::Proposal>(offer);
    if (!proposal || offer->receipt.state != TimedState::accepted ||
        proposal->project != response.project || proposal->terms != response.terms ||
        request.key.due >= proposal->end) return false;
    if (request.actor == offer->request.actor) return request.key.due - offer->request.key.due == 1;
    return request.actor.value() == proposal->participant && request.key.due >= proposal->begin - 1 &&
        response_confirmation(timeline, request, *offer, response);
}

bool publishes_progress(const i6::Act& act) {
    return std::holds_alternative<i6::Plan>(act) || std::holds_alternative<i6::Milestone>(act) ||
        std::holds_alternative<i6::Proposal>(act) || std::holds_alternative<i6::Review>(act);
}

void clear_audience(Initiatives& index, const Timeline& timeline, U project) {
    const auto* id = index.proposals.get(project);
    const auto* event = id ? timeline.find(*id) : nullptr;
    if (const auto* offer = i6::get<i6::Proposal>(event)) {
        index.social_audience.erase({event->request.actor, project});
        index.social_audience.erase({EntityId{offer->participant}, project});
    }
}

void publish_proposal(Initiatives& index, const Timeline& timeline, const AgendaRequest& request,
                      const i6::Proposal& proposal) {
    clear_audience(index, timeline, proposal.project);
    index.proposals.put(proposal.project, request.key.id);
    index.social_audience.put({request.actor, proposal.project}, request.key.id);
    index.social_audience.put({EntityId{proposal.participant}, proposal.project}, request.key.id);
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
    if (root->development_pending || !root->initiative_rules) return invalid_request;
    if (!root->capable(request.actor) && !root->timeline.find(request.key.id) &&
        !std::holds_alternative<i6::Close>(i6::extension(request)->act)) return authorization_required;
    return root->timeline.schedule_internal(root->world, request, true);
}

TimelineStatus Campaign::initiative_notice(const AgendaRecord& event, EntityId actor) {
    if (!root->initiative_rules || i6::extension(event.request)) return no_change;
    try {
        if (root->adaptation && !std::holds_alternative<AgendaDecisionWake>(event.request.payload)) {
            const auto result = adapt_event(event);
            if (result != no_change) return result;
        }
        const auto completion = initiative_completion(event);
        if (completion != no_change) return completion;
        const auto review = initiative_review(event);
        if (review != no_change) return review;
    } catch (const std::bad_alloc&) {
        return allocation_failure;
    } catch (const Invalid&) {
        return invalid_request;
    }
    if (!root->block().row(actor)) return no_change;
    const auto observation = observed(event, actor);
    if (!observation || now() == UINT64_MAX) return no_change;
    auto& t = root->timeline;
    const auto start = t.last_agenda_id() + 1;
    const auto resume = t.continuation();
    auto staged = root->initiatives;
    try {
        for (const auto& rule : root->initiative_rules->rules) {
            const auto scope = (rule.scope.is_valid() ? rule.scope : observation->scope).value();
            const auto object = cause_object(rule, *observation).value();
            if (!scope || !object || !match(rule, *observation, scope, object) ||
                !granted(*root, actor, rule, *observation, scope, object, now()) ||
                !eligible_episode(*root, staged, {actor, rule.goal, scope, object}, rule, *observation, now()))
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
    if (!root->capable(actor) && !std::holds_alternative<i6::Close>(act)) {
        receipt.state=TimedState::rejected;
        receipt.rejection=ActionRejection::precondition_failed;
        return completed;
    }
    const auto project = project_of(act);
    if (is_control(act)) {
        const auto* current = root->initiatives.projects.get(project);
        if (!control_matches(*root, request, act)) return invalid_request;
        if (!current || current->state >= initiative::ProjectState::achieved ||
            root->initiatives.controls.get(project)) {
            receipt.state = TimedState::no_change;
            return completed;
        }
        root->initiatives.controls.put(project, request.key.id);
        receipt.state = TimedState::accepted;
        return completed;
    }
    const auto* projects = root->initiatives.projects.get(project);
    if (project && !std::holds_alternative<i6::Close>(act) &&
        (root->initiatives.controls.get(project) ||
            (projects && projects->state >= initiative::ProjectState::achieved))) {
        receipt.state = TimedState::no_change;
        return completed;
    }
    if (const auto* open = std::get_if<i6::Open>(&act)) {
        const auto* rule = find_rule(catalog, open->rule);
        if (!rule || rule->version != open->version || !opening_matches(*root, request, *rule, *open))
            return invalid_request;
        const auto* evaluation = evaluation_for(root->timeline, request);
        const auto* source = root->timeline.find(evaluation->request.causes.back().id);
        const auto observation = observed(*source, actor);
        const auto& policy = *root->policy().autonomy_rules;
        const auto projected = project_decision(actor, rule->action, true);
        const bool eligible = projected.count == 1 && projected.candidates[0].gates.allow() &&
            request.key.due >= projected.candidates[0].begin && request.key.due < projected.candidates[0].end &&
            policy.permit(root->world, actor, projected.candidates[0].key, request.key.due) &&
            granted(*root, actor, *rule, *observation, open->scope, open->object, request.key.due);
        auto staged = std::make_shared<Block>(root->block());
        const auto index_key = key(actor, *rule, *open);
        auto index = root->initiatives;
        const auto profile = typed::TypedState::entity(root->world, actor);
        const auto goal = eligible && profile && profile->lifecycle == typed::Lifecycle::active &&
            eligible_episode(*root, index, index_key, *rule, *observation, request.key.due) ?
            open_goal(*staged, request, *rule, *open, false) : 0;
        if (!goal) {
            if (!open->goal) staged->society.record(actor, goal_charge, {}, false);
            attach(*root, std::move(staged));
            receipt.state = TimedState::rejected;
            receipt.rejection = ActionRejection::precondition_failed;
            return completed;
        }
        if (!open->goal && revision() >= UINT64_MAX-root->ledger.revisions) return capacity_failure;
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
        if (changed && revision() >= UINT64_MAX-root->ledger.revisions) return capacity_failure;
        const auto next = projected(index, act);
        if (!next) return invalid_request;
        index.projects.put(next->id, *next);
        clear_audience(index, root->timeline, next->id);
        index.closed(index_key, rule->id, close->cooldown);
        attach(*root, std::move(staged));
        root->initiatives = std::move(index);
        if (changed) receipt.revision_after = ++root->world.revision_;
    } else if (const auto* response = std::get_if<i6::Response>(&act)) {
        const auto* offer = root->timeline.find(response->proposal);
        if (!response_matches(root->timeline, request, *response)) return invalid_request;
        const auto* proposal = i6::get<i6::Proposal>(offer);
        if (response->result == i6::ResponseResult::accept) {
            const auto context = work_cause(root->timeline, *offer);
            const auto* plan = i6::get<i6::Plan>(context.plan);
            if (!plan || context.node >= plan->nodes.size()) return invalid_request;
            const auto action = plan->nodes[context.node].definition;
            const auto& rules = *root->policy().autonomy_rules;
            const auto procedure = std::ranges::find(rules.procedures, action, &autonomy::Procedure::action);
            const auto view = project_decision(actor, action, true);
            const auto profile = typed::TypedState::entity(root->world, actor);
            if (!profile || profile->lifecycle != typed::Lifecycle::active ||
                request.key.due >= proposal->end || procedure == rules.procedures.end() ||
                view.count != 1 || !view.candidates[0].gates.allow() ||
                request.key.due < view.candidates[0].begin || request.key.due >= view.candidates[0].end ||
                !rules.permit(root->world, actor, view.candidates[0].key, request.key.due) ||
                (!root->player_controlled(actor) &&
                    !rules.consent(actor, offer->request.actor, procedure->contact, view.candidates[0]))) {
                receipt.state = TimedState::rejected;
                receipt.rejection = ActionRejection::precondition_failed;
                return completed;
            }
        }
        if (actor == offer->request.actor && response->result == i6::ResponseResult::accept &&
            root->player_controlled(EntityId{proposal->participant}))
            root->initiatives.player_replies.put(response->proposal, {request.key.id, 0});
        receipt.intervention = static_cast<U>(response->result);
    } else if (std::holds_alternative<i6::Evaluation>(act) || std::holds_alternative<i6::Search>(act)) {
        receipt.state = TimedState::no_change;
        return completed;
    } else if (publishes_progress(act)) {
        const auto next = projected(root->initiatives, act);
        if (!next) return invalid_request;
        auto index = root->initiatives;
        index.projects.put(next->id, *next);
        if (const auto* proposal = std::get_if<i6::Proposal>(&act))
            publish_proposal(index, root->timeline, request, *proposal);
        root->initiatives = std::move(index);
    }
    receipt.state = TimedState::accepted;
    return completed;
}

void Root::replay_initiative(Block &block, const AgendaRecord &event) {
    const auto* extension = i6::extension(event.request);
    if (!extension || i6::get<corerpg::detail::i7::Bond>(&event) || i6::get<corerpg::detail::i7::Fact>(&event)) return;
    if (const auto* link = i6::get<corerpg::detail::i7::Link>(&event)) {
        require(adaptation && event.request.key.id > adaptation_cut && recovery.latest.get(link->origin));
        return;
    }
    require(initiative_rules != nullptr);
    const auto& catalog = *initiative_rules;
    const auto& request = event.request;
    const auto actor = request.actor;
    if (is_control(extension->act)) {
        require(control_matches(*this, request, extension->act));
        if (event.receipt.state == TimedState::accepted) {
            const auto project = project_of(extension->act);
            const auto* view = initiatives.projects.get(project);
            require(view && view->state < initiative::ProjectState::achieved &&
                !initiatives.controls.get(project));
            initiatives.controls.put(project, request.key.id);
        }
        return;
    }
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
        clear_audience(initiatives, timeline, next->id);
        initiatives.closed(index_key, rule->id, close->cooldown);
    } else if (const auto* search = std::get_if<i6::Search>(&extension->act)) {
        const auto* origin = timeline.find(search->project);
        const auto* open = i6::get<i6::Open>(origin);
        const auto* rule = open ? find_rule(catalog, open->rule) : nullptr;
        require(rule && origin->request.actor == actor && origin->receipt.state == TimedState::accepted &&
            request.key.due < open->end && i6::search_matches(catalog, *search) &&
            continuation_matches(timeline, request, *search, *rule));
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
        require(domain && domain->receipt.state == TimedState::accepted);
        i6::Work work;
        if (milestone->domain == initiative::Domain::logistics) {
            const auto* freight = i6::logistics_payload(domain->request);
            require(freight && domain->request.actor == actor);
            work = i6::delivery_work(timeline, domain->request);
            const auto* plan = i6::get<i6::Plan>(work.plan);
            const auto* task = plan && work.node < plan->nodes.size() ? find_task(catalog, plan->nodes[work.node].definition) : nullptr;
            const auto* supply = task ? std::get_if<initiative::Replenishment>(&task->parameters) : nullptr;
            require(supply && freight->act().operation == (supply->require_delivery ?
                logistics::Operation::settle : logistics::Operation::replenish));
        } else {
            const auto* step = std::get_if<AgendaCommitmentStep>(&domain->request.payload);
            require(step && step->operation.operation == CommitmentOperation::complete);
            const auto* activity = timeline.find(step->operation.commitment);
            require(activity);
            work = work_cause(timeline, *activity);
        }
        const auto* plan = i6::get<i6::Plan>(work.plan);
        require(plan && work.plan->request.actor == actor && plan->project == milestone->project &&
            work.node == milestone->node && work.node < plan->nodes.size() &&
            plan->generation == milestone->generation && plan->nodes[work.node].domain == milestone->domain);
    } else if (const auto* proposal = std::get_if<i6::Proposal>(&extension->act)) {
        require(proposal_matches(*this, event, *proposal));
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
        require(response_matches(timeline, request, *response));
        if (player_controlled(EntityId{proposal->participant})) {
            if (actor == offer->request.actor) {
                if (event.receipt.state == TimedState::accepted && response->result == i6::ResponseResult::accept)
                    initiatives.player_replies.put(response->proposal, {request.key.id, 0});
            } else {
                const auto* reply = initiatives.player_replies.get(response->proposal);
                require(reply && (!reply->answer || reply->answer == request.key.id));
                initiatives.player_replies.put(response->proposal, {reply->confirmation, request.key.id});
            }
        }
    } else
        require(std::holds_alternative<i6::Evaluation>(extension->act));
    if (event.receipt.state == TimedState::accepted && publishes_progress(extension->act)) {
        const auto next = projected(initiatives, extension->act);
        require(next.has_value());
        initiatives.projects.put(next->id, *next);
        if (const auto* proposal = std::get_if<i6::Proposal>(&extension->act))
            publish_proposal(initiatives, timeline, request, *proposal);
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
    if (!root->capable(event.request.actor)) return no_change;
    if (i6::get<corerpg::detail::i7::Link>(&event)) return dispatch_adaptation(event);
    const auto& catalog = *root->initiative_rules;
    const auto& act = i6::extension(event.request)->act;
    const auto actor = event.request.actor;
    const auto current = event.request.key.id;
    auto& timeline = root->timeline;
    if (std::holds_alternative<i6::Close>(act)) return no_change;
    const auto project = project_of(act);
    if (is_control(act)) {
        if (event.receipt.state != TimedState::accepted) return no_change;
        const auto* origin = timeline.find(project);
        const auto* open = i6::get<i6::Open>(origin);
        if (!open || timeline.last_agenda_id() == UINT64_MAX) return invalid_request;
        const auto owner = origin->request.actor;
        const auto occupied = root->occupations.find(actor);
        const auto* work = occupied == root->occupations.end() ? nullptr : timeline.find(occupied->second.proposal);
        auto linked = false;
        if (work)
            for (const auto& edge : work->request.causes) {
                const auto basis = i6::work(timeline, timeline.find(edge.id));
                const auto* plan = i6::get<i6::Plan>(basis.plan);
                linked |= plan && plan->project == project;
            }
        const auto first = timeline.last_agenda_id() + 1;
        const auto previous = timeline.continuation();
        try {
            if (linked) {
                const auto status = withdraw_at(first, actor, now());
                if (status != completed && status != no_change) return status;
            }
            if (timeline.last_agenda_id() == UINT64_MAX) {
                timeline.discard_appended(first, previous);
                return limit_exceeded;
            }
            const auto successor = request_for(owner, now(), timeline.last_agenda_id() + 1,
                i6::Close{project, open->cooldown, 1, i6::CloseResult::abandoned},
                {{project, CauseKind::association}, {current, CauseKind::association}});
            const auto status = append_initiative(successor);
            if (status != completed) timeline.discard_appended(first, previous);
            return status;
        } catch (...) {
            timeline.discard_appended(first, previous);
            throw;
        }
    }
    if (project && root->initiatives.controls.get(project)) return no_change;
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
                !eligible_episode(*root, index, {actor, rule.goal, evaluation->scope, evaluation->object},
                    rule, *cause, now())) continue;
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
        struct Inputs { const Campaign* owner; EntityId actor, scope, object; U end; };
        const Inputs inputs{this, actor, EntityId{open->scope}, EntityId{open->object}, open->end};
        const i6::PlanningView view{&inputs, actor, EntityId{open->object},
            [](const void* input, const initiative::Task& task, std::span<const i6::Node> planned,
                std::uint32_t predecessors) {
                const auto& context = *static_cast<const Inputs*>(input);
                const auto& campaign = *context.owner;
                const auto& root = *campaign.root;
                if (const auto* supply = std::get_if<initiative::Replenishment>(&task.parameters)) {
                    const auto& rules = *root.policy().logistics_rules;
                    if (!root.policy().visible(root.world, context.actor, context.object, Purpose::inspection) ||
                        !rules.permit(root.world, context.actor, context.object, logistics::Access::inspect,
                            supply->terms, campaign.now()) ||
                        !rules.permit(root.world, context.actor, context.object, logistics::Access::receive,
                            supply->terms, campaign.now())) return i6::Feasibility::infeasible;
                    const auto available = root.timeline.stock(root.world, context.object);
                    return available && available->available() < supply->target_level ?
                        i6::Feasibility::eligible : i6::Feasibility::infeasible;
                }
                if (const auto* order = std::get_if<initiative::ProductionOrder>(&task.parameters)) {
                    const auto& units = root.policy().organization_rules->units;
                    if (std::ranges::find(units, context.scope, &organization::Unit::id) == units.end() ||
                        !recognized(root, context.actor, order->site) ||
                        !root.policy().visible(root.world, context.actor, context.object, Purpose::inspection))
                        return i6::Feasibility::infeasible;
                    return i6::Feasibility::eligible;
                }
                if (task.domain != initiative::Domain::activity && task.domain != initiative::Domain::production)
                    return i6::Feasibility::infeasible;
                const auto projection = campaign.project_decision(context.actor, task.operation, true);
                if (projection.count != 1 || !projection.candidates[0].gates.allow() ||
                    !campaign.root->policy().autonomy_rules->permit(campaign.root->world, context.actor,
                        projection.candidates[0].key, projection.tick))
                    return i6::Feasibility::infeasible;
                const auto& procedures = campaign.root->policy().autonomy_rules->procedures;
                const auto procedure = std::ranges::find(procedures, task.operation, &autonomy::Procedure::action);
                if (procedure == procedures.end() || procedure->automated)
                    return i6::Feasibility::infeasible;
                // Follow recorded dependencies. The amount is a constraint
                // for this decomposition. Admission still requires actual stock.
                for (auto node = planned.rbegin(); node != planned.rend(); ++node)
                    if (predecessors & (1U << node->index)) predecessors |= node->predecessors;
                if (!predecessors)
                    return campaign.routine_ready(context.actor, *procedure, context.end) ?
                        i6::Feasibility::eligible : i6::Feasibility::waiting;
                using Stock = std::pair<EntityId, U>;
                std::array<Stock, 8 * production::max_movements> forecast{};
                std::size_t accounts{};
                const auto amount = [&](EntityId account) -> U* {
                    const auto entries = std::span{forecast}.first(accounts);
                    if (const auto existing = std::ranges::find(entries, account, &Stock::first);
                        existing != entries.end()) return &existing->second;
                    if (!std::ranges::any_of(procedure->stages, [&](const auto& stage) {
                            return std::ranges::any_of(stage.materials, [&](const auto& line) {
                                return line.input && line.stock == account;
                            });
                        })) return nullptr;
                    const auto stock = root.timeline.stock(root.world, account);
                    if (!stock) return nullptr;
                    auto& slot = forecast[accounts++];
                    slot = {account, stock->available()};
                    return &slot.second;
                };
                for (const auto& node : planned) {
                    if (!(predecessors & (1U << node.index))) continue;
                    if (node.domain == initiative::Domain::logistics) {
                        const auto* declaration = find_task(*root.initiative_rules, node.definition);
                        const auto* supply = declaration ? std::get_if<initiative::Replenishment>(&declaration->parameters) : nullptr;
                        if (supply && supply->require_delivery)
                            if (auto* stock = amount(EntityId{node.argument}))
                                *stock = std::max(*stock, supply->target_level);
                    } else if (node.domain == initiative::Domain::production) {
                        const auto previous = std::ranges::find(procedures, node.definition, &autonomy::Procedure::action);
                        if (previous != procedures.end())
                            for (const auto& stage : previous->stages)
                                for (const auto& line : stage.materials) {
                                    if (!line.input && line.when != production::Outcome::ordinary) continue;
                                    auto* stock = amount(line.stock);
                                    if (!stock) continue;
                                    if (line.input) *stock -= std::min(*stock, line.quantity);
                                    else if (const auto sum = add(*stock, line.quantity)) *stock = *sum;
                                    else return i6::Feasibility::infeasible;
                                }
                    }
                }
                return campaign.routine_ready(context.actor, *procedure, context.end, std::span{forecast}.first(accounts)) ?
                    i6::Feasibility::eligible : i6::Feasibility::waiting;
            },
            [](const void* input, std::uint32_t action) {
                const auto& context = *static_cast<const Inputs*>(input);
                const auto& campaign = *context.owner;
                const auto projection = campaign.project_decision(context.actor, action, true);
                const auto& candidate = projection.candidates.front();
                return projection.count == 1 && candidate.gates.allow() &&
                    candidate.begin <= projection.tick && projection.tick < candidate.end &&
                    campaign.root->policy().autonomy_rules->permit(campaign.root->world, context.actor,
                        candidate.key, projection.tick);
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
        const auto projected = project_decision(actor, operation, true);
        const auto& policy = *root->policy().autonomy_rules;
        const auto procedure = std::ranges::find(policy.procedures, operation, &autonomy::Procedure::action);
        if (procedure == policy.procedures.end()) return invalid_request;
        const bool consent = projected.count == 1 && projected.candidates[0].gates.allow() &&
            policy.permit(root->world, actor, projected.candidates[0].key, now()) &&
            (root->player_controlled(actor) || policy.consent(actor, actor, procedure->contact, projected.candidates[0]));
        return append_initiative(request_for(actor, *next, id, i6::Response{proposal->project, current,
            actor.value(), proposal->terms, consent ? i6::ResponseResult::accept : i6::ResponseResult::decline},
            {{proposal->project, CauseKind::association}, {current, CauseKind::association}}));
    }

    if (const auto* response = std::get_if<i6::Response>(&act)) {
        if (event.receipt.state == TimedState::no_change) return no_change;
        const auto* offer = timeline.find(response->proposal);
        const auto* proposal = i6::get<i6::Proposal>(offer);
        const auto* original = timeline.find(response->project);
        const auto* open = i6::get<i6::Open>(original);
        if (!proposal || !open || response->terms != proposal->terms) return invalid_request;
        const auto owner = original->request.actor;
        if (event.receipt.state != TimedState::accepted || response->result == i6::ResponseResult::decline ||
            *next >= proposal->end) {
            const bool rejected = event.receipt.state == TimedState::rejected ||
                response->result == i6::ResponseResult::decline;
            if (rejected && actor != owner && *next < proposal->end && proposal->end - *next > 3) {
                const auto work = i6::work(timeline, offer);
                const auto* plan = i6::get<i6::Plan>(work.plan);
                const auto* rule = find_rule(catalog, open->rule);
                if (!plan || !rule || work.node >= plan->nodes.size()) return invalid_request;
                const auto ordinal = (proposal->terms - 1) / initiative::max_nodes;
                for (auto index = ordinal + 1; index <= rule->alternative_count; ++index) {
                    const auto alternative = participant_option(*rule, plan->nodes[work.node], static_cast<unsigned>(index));
                    if (!alternative || alternative->person == owner || !recognized(*root, owner, alternative->person) ||
                        !root->block().row(alternative->person)) continue;
                    const auto terms = static_cast<std::uint32_t>(work.node + 1 + index * initiative::max_nodes);
                    const auto* anchor = work.hypothesis ? work.hypothesis : work.anchor;
                    return append_initiative(request_for(owner, *next, id, i6::Proposal{response->project,
                        alternative->person.value(), *next + 3, proposal->end, terms, alternative->role},
                        {{response->project, CauseKind::association}, {anchor->request.key.id, CauseKind::association},
                            {current, CauseKind::association}}));
                }
            }
            return append_initiative(request_for(owner, *next, id, i6::Close{response->project, open->cooldown,
                1, rejected ? i6::CloseResult::rejected : i6::CloseResult::expired},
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
            if (root->player_controlled(peer))
                return append_initiative(request_for(owner, proposal->end, id,
                    i6::Close{response->project, open->cooldown, plan->generation, i6::CloseResult::expired},
                    {{response->project, CauseKind::association}, {current, CauseKind::association}}));
            const auto projected = project_decision(peer, action, true);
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
        const auto initiator_view = project_decision(owner, action, true);
        const auto peer_view = project_decision(peer, action, true);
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
    if (node.domain == initiative::Domain::logistics || node.domain == initiative::Domain::organization) {
        const auto* task = find_task(*root->initiative_rules, node.definition);
        if (!task || task->version != node.version) return invalid_request;
        if (const auto* levels = std::get_if<initiative::Replenishment>(&task->parameters)) {
            auto request = i6::empty_logistics_act();
            request.operation = logistics::Operation::replenish;
            request.scope = EntityId{open->scope};
            request.account = EntityId{open->object};
            request.quantity = levels->target_level;
            request.terms = levels->terms;
            request.expires = open->end;
            return provision_internal(id, due, actor, request, event.request.key.id);
        }
        if (const auto* order = std::get_if<initiative::ProductionOrder>(&task->parameters))
            return organize_internal(id, due, actor, {organization::Operation::request_production,
                EntityId{open->scope}, EntityId{open->object}, order->site, 0, 0, order->recipe,
                {due, open->end}}, 0, true, event.request.key.id);
        return invalid_request;
    }
    const auto& policy = *root->policy().autonomy_rules;
    const auto procedure = std::ranges::find(policy.procedures, node.definition, &autonomy::Procedure::action);
    const auto view = project_decision(actor, node.definition, true);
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

TimelineStatus Campaign::abandon_initiative(const AgendaRecord& event) {
    const auto& t = root->timeline;
    const auto* link = i6::get<corerpg::detail::i7::Link>(&event);
    const auto work = work_cause(t, *t.find(link->origin));
    const auto* plan = i6::get<i6::Plan>(work.plan);
    if (!plan || root->initiatives.controls.get(plan->project)) return no_change;
    const auto* open = i6::get<i6::Open>(t.find(plan->project));
    if (now() == UINT64_MAX) return limit_exceeded;
    return append_initiative(request_for(work.plan->request.actor, now() + 1, t.last_agenda_id() + 1,
        i6::Close{plan->project, open->cooldown, plan->generation, i6::CloseResult::abandoned},
        {{plan->project, CauseKind::association}, {event.request.key.id, CauseKind::association}}));
}

TimelineStatus Campaign::initiative_completion(const AgendaRecord& event) {
    const auto& timeline = root->timeline;
    const auto* step = std::get_if<AgendaCommitmentStep>(&event.request.payload);
    i6::Work outgoing;
    bool successful = false;
    const CommitmentProgress* progress = nullptr;
    const auto* freight = i6::logistics_payload(event.request);
    if (step && (step->operation.operation == CommitmentOperation::complete ||
                 step->operation.operation == CommitmentOperation::expire)) {
        const auto* activity = timeline.find(step->operation.commitment);
        if (!activity) return no_change;
        if (root->adaptation && root->recovery.suspended.get(step->operation.commitment)) return no_change;
        outgoing = work_cause(timeline, *activity);
        progress = timeline.commitment(step->operation.commitment);
        successful = step->operation.operation == CommitmentOperation::complete &&
            event.receipt.state == TimedState::accepted;
        if (!successful && (step->operation.operation != CommitmentOperation::expire ||
            (progress && progress->state == CommitmentState::completed))) return no_change;
    } else if (freight) {
        outgoing = i6::delivery_work(timeline, event.request);
        successful = event.receipt.state == TimedState::accepted;
    } else if (const auto* organization = std::get_if<organization::Payload>(&event.request.payload);
               organization && event.receipt.state != TimedState::accepted) {
        outgoing = i6::work(timeline, &event);
    }
    if (outgoing) {
        const auto& work = outgoing;
        const auto* plan = i6::get<i6::Plan>(work.plan);
        if (!plan || work.node >= plan->nodes.size()) return invalid_request;
        const auto actor = work.plan->request.actor;
        if (root->initiatives.controls.get(plan->project)) return no_change;
        const auto* open = i6::get<i6::Open>(timeline.find(plan->project));
        if (!open) return invalid_request;
        const auto current = event.request.key.id;
        const auto due = add(now(), 1);
        if (!due || timeline.last_agenda_id() == UINT64_MAX) return limit_exceeded;
        const auto id = timeline.last_agenda_id() + 1;
        if (successful && freight) {
            using enum logistics::Operation;
            const auto& act = freight->act();
            const auto* task = find_task(*root->initiative_rules, plan->nodes[work.node].definition);
            const auto* supply = task ? std::get_if<initiative::Replenishment>(&task->parameters) : nullptr;
            if (!supply) return invalid_request;
            if (supply->require_delivery && act.operation == replenish) {
                U cursor{};
                const auto settlement_tick = add(*due, 1);
                if (settlement_tick && *settlement_tick < open->end) {
                    for (unsigned page = 0; page < 2; ++page) {
                        logistics::Offers offers{std::vector<U>(0), 0};
                        supply_offers_internal(actor, act.scope, act.account, cursor, offers);
                        for (const auto candidate : offers.candidates) {
                            const auto* record = timeline.find(candidate);
                            const auto& offer = i6::logistics_payload(record->request)->act();
                            if (offer.expires <= *settlement_tick || offer.terms != act.terms) continue;
                            U remaining = event.receipt.intervention;
                            bool suitable = true;
                            for (const auto& line : offer.lines) {
                                if (line.consideration) continue;
                                if (line.destination != act.account || line.quantity > remaining) {
                                    suitable = false;
                                    break;
                                }
                                remaining -= line.quantity;
                            }
                            if (!suitable || remaining) continue;
                            auto order = i6::empty_logistics_act();
                            order.operation = accept;
                            order.root = order.previous = candidate;
                            order.terms = act.terms;
                            return provision_internal(id, *due, actor, order, current);
                        }
                        cursor = offers.after;
                        if (!cursor) break;
                    }
                }
                successful = false;
            } else if (supply->require_delivery && act.operation == accept) {
                const auto* demand = i6::replenishment_for(timeline, event.request);
                if (demand && *due < open->end) {
                    auto order = i6::empty_logistics_act();
                    order.operation = settle;
                    order.root = act.root;
                    order.previous = current;
                    order.prerequisite = demand->request.key.id;
                    order.terms = act.terms;
                    return provision_internal(id, *due, actor, order, current);
                }
                successful = false;
            }
        }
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
    if (event.receipt.state != TimedState::accepted) {
        const auto& units = root->policy().organization_rules->units;
        const auto unit = std::ranges::find(units, review.scope, &organization::Unit::id);
        if (unit == units.end() || unit->steward != event.request.actor ||
            root->organization.closed.get(review.basis)) return no_change;
    }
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
TimelineStatus Campaign::cancel_project(U id, EntityId owner, U project) {
    if (!root || !root->initiative_rules || !owner.is_valid()) return invalid_request;
    const auto* old = root->timeline.find(id);
    if (old) {
        const auto* cancel = i6::get<i6::Cancel>(old);
        return cancel && cancel->project == project && old->request.actor == owner ? no_change : key_conflict;
    }
    if (root->partial() || now() == UINT64_MAX) return invalid_request;
    const auto view = this->project(owner, project);
    if (!view) return authorization_required;
    if (view->state >= initiative::ProjectState::achieved) return no_change;
    try {
        return append_initiative(request_for(owner, now() + 1, id, i6::Cancel{project, 1},
            {{project, CauseKind::association}}));
    } catch (const std::bad_alloc&) {
        return allocation_failure;
    }
}

TimelineStatus Campaign::withdraw_project(U id, EntityId participant, U project) {
    if (!root || !root->initiative_rules || !participant.is_valid()) return invalid_request;
    const auto* old = root->timeline.find(id);
    if (old) {
        const auto* withdrawal = i6::get<i6::Withdraw>(old);
        return withdrawal && withdrawal->project == project && old->request.actor == participant ?
            no_change : key_conflict;
    }
    if (root->partial() || now() == UINT64_MAX) return invalid_request;
    const auto* view = root->initiatives.projects.get(project);
    const auto* proposal = root->initiatives.proposals.get(project);
    const auto* offer = proposal ? i6::get<i6::Proposal>(root->timeline.find(*proposal)) : nullptr;
    if (!view || !offer || (participant != view->owner && participant.value() != offer->participant))
        return authorization_required;
    if (view->state >= initiative::ProjectState::achieved) return no_change;
    try {
        return append_initiative(request_for(participant, now() + 1, id,
            i6::Withdraw{project, *proposal, offer->terms},
            {{project, CauseKind::association}, {*proposal, CauseKind::association}}));
    } catch (const std::bad_alloc&) {
        return allocation_failure;
    }
}

TimelineStatus Campaign::propose_social(U id, EntityId player, EntityId recipient, std::uint32_t action) {
    if (!root || !root->player_controlled(player)) return authorization_required;
    if (root->partial() || now() == UINT64_MAX || !recipient.is_valid() || player == recipient || !action)
        return invalid_request;
    const auto& rules = root->initiative_rules->rules;
    const auto rule = std::ranges::find_if(rules, [&](const auto& entry) {
        return entry.object == recipient && player_opportunity(*root, entry, action);
    });
    if (rule == rules.end() || !recognized(*root, player, recipient) || !recognized(*root, player, rule->scope))
        return authorization_required;
    if (const auto* old = root->timeline.find(id)) {
        const auto* wake = std::get_if<AgendaDecisionWake>(&old->request.payload);
        return old->request.actor == player && wake && wake->trigger == DecisionTrigger::opportunity &&
            wake->requested_action == action && old->request.causes.empty() ? no_change : key_conflict;
    }
    return wake(player, id, now() + 1, DecisionTrigger::opportunity, 0, action);
}

std::optional<initiative::SocialProposal> Campaign::social_proposal(EntityId principal, U project) const {
    if (!root || root->partial() || !root->initiative_rules || !principal.is_valid()) return {};
    if (!root->initiatives.social_audience.get({principal, project})) return {};
    const auto* state = root->initiatives.projects.get(project);
    const auto* id = root->initiatives.proposals.get(project);
    const auto* event = id ? root->timeline.find(*id) : nullptr;
    const auto* offer = i6::get<i6::Proposal>(event);
    if (!state || !offer || state->state >= initiative::ProjectState::achieved || now() >= offer->end ||
        root->initiatives.controls.get(project) ||
        !root->policy().visible(root->world, principal, principal, Purpose::self)) return {};
    const EntityId recipient{offer->participant};
    const EntityId initiator = event->request.actor;
    if (principal == initiator) {
        if (!this->project(principal, project) || !recognized(*root, principal, recipient)) return {};
    } else if (principal != recipient || !recognized(*root, principal, initiator)) return {};
    const auto* reply = root->initiatives.player_replies.get(*id);
    return initiative::SocialProposal{*id, project, offer->begin, offer->end, offer->terms, initiator, recipient,
        principal == recipient && reply && !reply->answer};
}

initiative::SocialProposals Campaign::social_proposals(EntityId principal, U after) const {
    initiative::SocialProposals result;
    if (!root || root->partial() || !root->initiative_rules || !principal.is_valid()) return result;
    constexpr std::size_t page_size = 32;
    root->initiatives.social_audience.each_from({principal, 0}, [&](const auto& key, U) {
        if (key.first != principal) return false;
        const auto visible = social_proposal(principal, key.second);
        if (!visible) return true;
        ++result.total;
        if (key.second <= after) return true;
        if (result.items.size() < page_size) result.items.push_back(*visible);
        else result.next = result.items.back().project;
        return true;
    });
    return result;
}

TimelineStatus Campaign::respond_social(U id, EntityId player, U proposal, std::uint32_t terms,
                                       initiative::SocialResponse answer) {
    if (!root || !root->player_controlled(player)) return authorization_required;
    if (root->partial() || now() == UINT64_MAX || !terms ||
        (answer != initiative::SocialResponse::accept && answer != initiative::SocialResponse::decline))
        return invalid_request;
    const auto result = answer == initiative::SocialResponse::accept ?
        i6::ResponseResult::accept : i6::ResponseResult::decline;
    if (const auto* old = root->timeline.find(id)) {
        const auto* reply = i6::get<i6::Response>(old);
        return old->request.actor == player && reply && reply->proposal == proposal && reply->terms == terms &&
            reply->result == result ? no_change : key_conflict;
    }
    const auto* offer = i6::get<i6::Proposal>(root->timeline.find(proposal));
    const auto* input = root->initiatives.player_replies.get(proposal);
    const auto visible = offer ? social_proposal(player, offer->project) : std::nullopt;
    if (!input || input->answer || !visible || visible->id != proposal || visible->recipient != player ||
        visible->terms != terms || visible->end - now() <= 1)
        return authorization_required;
    try {
        auto index = root->initiatives.player_replies;
        index.put(proposal, {input->confirmation, id});
        const auto status = append_initiative(request_for(player, now() + 1, id,
            i6::Response{offer->project, proposal, player.value(), terms, result},
            {{offer->project, CauseKind::association}, {proposal, CauseKind::association},
                {input->confirmation, CauseKind::association}}));
        if (status == completed) root->initiatives.player_replies = std::move(index);
        return status;
    } catch (const std::bad_alloc&) {
        return allocation_failure;
    }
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

std::optional<initiative::Contribution> Campaign::project_contribution(EntityId participant, U checkpoint) const {
    if (!root || !root->initiative_rules || root->partial() || !participant.is_valid() ||
        !root->policy().visible(root->world, participant, participant, Purpose::self)) return {};
    const auto* receipt = root->block().receipts.get({checkpoint, participant});
    if (!receipt || (receipt->outcome != Outcome::applied && receipt->outcome != Outcome::unchanged)) return {};
    const auto& timeline = root->timeline;
    const auto* record = timeline.find(checkpoint);
    const auto* step = record ? std::get_if<AgendaCommitmentStep>(&record->request.payload) : nullptr;
    if (!step || step->operation.operation != CommitmentOperation::checkpoint ||
        record->receipt.state != TimedState::accepted || !remembers_cause(*root, participant, record->request, now())) return {};
    const auto* activity = timeline.find(step->operation.commitment);
    if (!activity) return {};
    const auto work = work_cause(timeline, *activity);
    const auto* plan = i6::get<i6::Plan>(work.plan);
    if (!plan || work.node >= plan->nodes.size()) return {};
    if (participant == work.plan->request.actor)
        return initiative::Contribution{plan->project, checkpoint, plan->generation, plan->nodes[work.node].role, work.node};
    const auto* participation = i6::get<i6::Proposal>(work.proposal);
    if (!participation || participation->participant != participant.value()) return {};
    return initiative::Contribution{plan->project, checkpoint, plan->generation,
        static_cast<std::uint16_t>(participation->role), work.node};
}

} // namespace corerpg::psych
