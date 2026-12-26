#include "adaptation_internal.hpp"
#include "initiative_plan.hpp"

namespace corerpg::psych {
using namespace detail;
using namespace detail::adapt;
using enum TimelineStatus;
namespace {
using CO = CommitmentOperation;
using OO = organization::Operation;
using autonomy::Procedure;

AgendaRequest request(Link a, EntityId actor, U due, U id) {
    AgendaRequest r;
    r.key = {due, priority(a), id};
    r.actor = actor;
    r.payload = i6::PayloadAccess::make(a, encode(a));
    for (U edge : {a.origin, a.segment, a.previous, a.cause})
        if (edge) r.causes.push_back({edge, CauseKind::association});
    std::ranges::sort(r.causes, {}, &AgendaCause::id);
    r.causes.erase(std::ranges::unique(r.causes, {}, &AgendaCause::id).begin(), r.causes.end());
    return r;
}

U deadline(const Root& root, const AgendaRecord& original, U tick) {
    const auto& t = root.timeline;
    U end = tick + std::min<U>(UINT64_MAX - tick, root.adaptation->front());
    if (auto id = mandate(t, original.request))
        end = std::min(end, act_of(t.find(id))->window.end);
    if (const auto w = work(t, original.request)) {
        const auto* plan = i6::get<i6::Plan>(w.plan);
        const auto* open = i6::get<i6::Open>(t.find(plan->project));
        require(open);
        end = std::min(end, open->end);
    }
    return end;
}

std::uint32_t cursor(const Timeline& t, const Procedure& p, U origin, U segment, const Link* old) {
    const auto offset = old ? old->cursor : 0U;
    const auto* progress = t.commitment(segment);
    const bool transit = p.transit && (!old || !arrived(t, *old));
    if (!progress || progress->cursor <= unsigned(transit)) return offset;
    const auto receipt = confirmed(t, origin, segment, progress->checkpoint, offset, transit);
    require(receipt && receipt->author == t.find(segment)->request.actor &&
        receipt->ordinal + 1 == offset + progress->cursor - unsigned(transit));
    return receipt->ordinal + 1;
}

void index_link(Root::Recovery& index, const Timeline& t, const Link& a, U id) {
    index.latest.put(a.origin, id);
    if (a.kind == Kind::suspend) index.suspended.put(a.segment, id);
    if (!mandate(t, t.find(a.origin)->request)) {
        const auto actor = t.find(a.origin)->request.actor;
        if (a.kind == Kind::abandon) index.waiting.erase(actor);
        else index.waiting.put(actor, a.origin);
    }
}

bool rejected_step(const AgendaRecord& e, U segment) {
    const auto* s = std::get_if<AgendaCommitmentStep>(&e.request.payload);
    return s && s->operation.commitment == segment && e.receipt.state == TimedState::rejected &&
        (s->operation.operation == CO::checkpoint || s->operation.operation == CO::start ||
         s->operation.operation == CO::reserve || s->operation.operation == CO::reserve_stock);
}

bool valid_signal(const Root& root, const AgendaRecord& source, const AgendaRecord& job) {
    if (source.request.key.id <= root.adaptation_cut) return false;
    if (auto* review = act_of(&source)) {
        auto* order = act_of(root.timeline.find(mandate(root.timeline, job.request)));
        return order && review->operation == OO::review && order->scope == review->scope &&
            source.receipt.state == TimedState::accepted && source.receipt.intervention != job.request.actor.value();
    }
    if (source.request.actor != job.request.actor) return false;
    if (rejected_step(source, job.request.key.id)) return true;
    const auto* wake = std::get_if<AgendaDecisionWake>(&source.request.payload);
    if (!wake || wake->requested_action || source.receipt.state != TimedState::no_change ||
        wake->trigger == DecisionTrigger::commitment) return false;
    for (auto edge : source.request.causes)
        if (!new_fact(root.adaptation_cut, *root.timeline.find(edge.id))) return false;
    return true;
}
} // namespace

// Called in admission order, including pending records. Neither a later
// coverage decision nor the current stock can prove a historical grant.
void detail::adapt::validate(Root& root, const Policy& policy, const AgendaRecord& e, const Link& a) {
    const auto& t = root.timeline;
    const auto& r = e.request;
    const auto* source = t.find(a.cause);
    const auto* job = t.find(a.segment);
    const auto* p = procedure(policy, job);
    const auto* original = t.find(a.origin);
    const auto* previous = t.find(a.previous);
    const auto* prior = i6::get<Link>(previous);
    const bool superseded = a.kind == Kind::abandon && a.reason == Reason::withdrawal && prior &&
        (prior->kind == Kind::review || prior->kind == Kind::resume) && previous->request.key.due + 1 == r.key.due;
    require(root.adaptation && valid(a, r) && r.key.id > root.adaptation_cut && p && !p->automated &&
        p->contact == autonomy::Contact::individual && !root.player_controlled(r.actor) &&
        procedure(policy, original) && source && source->request.key < r.key &&
        get(root.recovery.latest, a.origin) == a.previous &&
        (!a.previous || (prior && prior->origin == a.origin &&
            (superseded || (previous->receipt.state == TimedState::accepted && previous->request.key < r.key)) &&
            prior->end == a.end && prior->kind != Kind::abandon)));
    if (a.kind == Kind::suspend) {
        require(!root.recovery.suspended.get(a.segment) &&
            r.key.due == source->request.key.due + unsigned(source->request.key.priority != AgendaClass::control));
        if (act_of(source)) require(a.reason == Reason::unavailable);
        else if (rejected_step(*source, a.segment)) require(a.reason == Reason::resources);
        else require(a.reason == Reason::capacity || a.reason == Reason::permission ||
            a.reason == Reason::priority || a.reason == Reason::evidence);
    } else if (a.kind != Kind::abandon) require(prior && a.reason == prior->reason);
    else require(a.reason >= Reason::deadline);
    index_link(root.recovery, t, a, r.key.id);
    if (a.kind == Kind::suspend) {
        const auto* search = search_for(t, work(t, original->request));
        const auto* parent = link_of(t, job->request);
        require(r.actor == job->request.actor &&
            valid_signal(root, *source, *job) && parent == previous &&
            (prior ? prior->kind == Kind::resume && a.generation == prior->generation &&
                a.attempt == prior->attempt && a.retries == prior->retries :
                a.origin == a.segment && a.end == deadline(root, *original, source->request.key.due) &&
                a.generation == 1 && a.attempt == (search ? search->attempt : 1) &&
                a.retries == (search ? search->reactivations : 0)) &&
            a.cursor == cursor(t, *p, a.origin, a.segment, prior));
        const auto* fence = t.find(r.key.id - 1);
        require(fence && fence->request.actor == r.actor && fence->request.key.due == r.key.due &&
            fence->request.key < r.key);
        if (const auto* op = std::get_if<AgendaCommitmentStep>(&fence->request.payload))
            require(op->operation.operation == CO::cancel && op->operation.commitment == a.segment);
        else {
            const auto* control = std::get_if<AgendaControl>(&fence->request.payload);
            require(control && control->kind == AgendaControlKind::interrupt_before && control->target == a.segment);
        }
        return;
    }
    require(prior && prior->segment == a.segment && prior->cursor == a.cursor &&
        a.generation == prior->generation + unsigned(a.kind == Kind::resume));
    const bool retry = a.kind == Kind::review && prior->kind != Kind::suspend;
    if (a.kind == Kind::review) {
        if (retry) require(r.key.due > previous->request.key.due);
        else require(r.key.due == previous->request.key.due);
    }
    const bool retry_execution = a.kind == Kind::resume && prior->reason == Reason::resources;
    if (a.kind == Kind::abandon && a.reason == Reason::limit)
        require(a.attempt == initiative::max_attempts &&
            (a.retries == initiative::max_reactivations || prior->reason == Reason::resources));
    require(a.attempt == prior->attempt + unsigned(retry_execution || (retry && prior->retries == 2)) &&
        a.retries == (retry_execution ? 0 : retry ? (prior->retries + 1) % 3 : prior->retries));
    if (a.kind != Kind::resume) {
        require(r.actor == job->request.actor && a.cause == prior->cause);
        return;
    }
    const auto* progress = t.commitment(a.segment);
    require(prior->kind == Kind::review && r.key.due == previous->request.key.due + 1 &&
        (progress ? progress->state > CommitmentState::completed &&
            t.find(progress->continuation)->request.key < r.key : job->receipt.state == TimedState::cancelled));
    if (auto order = mandate(t, job->request)) {
        const auto* warrant = act_of(t.find(order));
        const auto* review = accepted(t, a.cause, OO::review);
        require(review && review->scope == warrant->scope && during(review->window, r.key.due) &&
            source->receipt.intervention == r.actor.value());
    } else require(r.actor == job->request.actor && a.cause == prior->cause);
}

std::optional<RecoveryView> Campaign::recovery(EntityId principal, U origin) const {
    if (!root || !root->adaptation || root->partial() || !principal.is_valid() ||
        !root->policy().visible(root->world, principal, principal, Purpose::self)) return {};
    const auto& t = root->timeline;
    const auto* job = t.find(origin);
    if (!job || job->request.actor != principal) return {};
    const auto* record = t.find(get(root->recovery.latest, origin));
    const auto* link = i6::get<Link>(record);
    if (link && record->receipt.state == TimedState::pending)
        link = i6::get<Link>(record = t.find(link->previous));
    if (!link || record->request.actor != principal || t.find(link->segment)->request.actor != principal)
        return {};
    return RecoveryView{static_cast<RecoveryReason>(link->reason), link->cursor, link->attempt, link->retries,
        link->kind == Kind::resume, link->kind == Kind::abandon};
}

TimelineStatus Campaign::schedule_adaptation(const AgendaRequest& r) {
    const auto& a = std::get<Link>(i6::extension(r)->act);
    auto staged = root->recovery;
    index_link(staged, root->timeline, a, r.key.id);
    const auto result = append_initiative(r);
    if (result == completed) root->recovery = std::move(staged);
    return result;
}

TimelineStatus Campaign::withdraw(U id, EntityId participant) {
    if (!root || root->partial() || now() == UINT64_MAX) return invalid_request;
    const auto origin = get(root->recovery.waiting, participant);
    const auto latest = get(root->recovery.latest, origin);
    const auto* pending = root->timeline.find(latest);
    const auto* link = i6::get<Link>(pending);
    if (!link || pending->receipt.state != TimedState::pending || root->busy(participant))
        return withdraw_at(id, participant, now() + 1);
    if (id != last_agenda_id() + 1 || !id) return invalid_request;
    try {
        auto stop = *link;
        stop.previous = latest;
        stop.kind = Kind::abandon;
        stop.reason = Reason::withdrawal;
        return schedule_adaptation(request(stop, participant, pending->request.key.due + 1, id));
    } catch (const std::bad_alloc&) {
        return allocation_failure;
    }
}

TimelineStatus Campaign::adapt_event(const AgendaRecord& event) {
    auto& t = root->timeline;
    const auto& policy = root->policy();
    const auto& rules = *policy.autonomy_rules;
    const auto actor = event.request.actor;
    const auto id = event.request.key.id;
    const auto* wake = std::get_if<AgendaDecisionWake>(&event.request.payload);
    U segment{};
    Reason reason = Reason::unavailable;
    if (wake) {
        if (wake->trigger == DecisionTrigger::commitment) {
            for (auto edge : event.request.causes) {
                const auto* prior = t.find(edge.id);
                if (const auto* step = std::get_if<AgendaCommitmentStep>(&prior->request.payload);
                    step && (root->recovery.suspended.get(step->operation.commitment) ||
                        prior->receipt.state != TimedState::accepted || step->operation.operation == CO::cancel))
                    return completed;
            }
        }
        if (const auto* origin = root->recovery.waiting.get(actor)) {
            const auto* latest = t.find(get(root->recovery.latest, *origin));
            if (latest->receipt.state == TimedState::pending || i6::get<Link>(latest)->kind != Kind::resume)
                return completed;
        }
        if (wake->trigger == DecisionTrigger::opportunity && event.request.causes.size() == 1) {
            const auto source = event.request.causes.front().id;
            if (const auto* order = accepted(t, source, OO::order); order && order->subject == actor &&
                post(*policy.organization_rules, order->scope)->automatic_work) {
                if (root->organization.jobs.get(source) || source <= root->adaptation_cut ||
                    get(root->organization.orders, order->scope) != source ||
                    duty(t, get(root->organization.coverage, order->scope)).person != actor) return completed;
                const auto view = project_decision(actor, order->value);
                if (view.count != 1 || !view.candidates[0].gates.allow() || view.candidates[0].begin > now() ||
                    !rules.permit(root->world, actor, view.candidates[0].key, now())) return completed;
                const auto& option = view.candidates[0];
                const auto result = admit_session(t.last_agenda_id() + 1, actor, std::span{&actor, 1},
                    {id, option.key, std::min(option.end, order->window.end), 0}, nullptr, source);
                return result == authorization_required ? completed : result;
            }
        }
        const auto active = root->occupations.find(actor);
        if (active == root->occupations.end() || !root->busy(actor)) return no_change;
        segment = active->second.proposal;
    } else if (const auto* org = act_of(&event)) {
        // Coverage, mandate or availability may change between the decision
        // and I3 control. An unexecuted order cannot earn the next stage.
        if (org->operation == OO::resume_work && !root->organization.jobs.get(id)) {
            const auto* grant = link_of(t, event.request);
            const auto* prior = i6::get<Link>(grant);
            if (!prior || prior->kind != Kind::resume ||
                get(root->recovery.latest, prior->origin) != grant->request.key.id) return no_change;
            auto next = *prior;
            next.previous = grant->request.key.id;
            const auto owner = t.find(prior->segment)->request.actor;
            const bool exhausted = prior->attempt == 3 && prior->retries == 2;
            if (event.receipt.state == TimedState::accepted || exhausted || now() + 1 >= prior->end) {
                next.kind = Kind::abandon;
                next.reason = exhausted ? Reason::limit : now() + 1 >= prior->end ?
                    Reason::deadline : Reason::withdrawal;
            } else {
                next.kind = Kind::review;
                if (++next.retries > 2) {
                    ++next.attempt;
                    next.retries = 0;
                }
            }
            return schedule_adaptation(request(next, owner, now() + 1, t.last_agenda_id() + 1));
        }
        if (org->operation != OO::review || !new_fact(root->adaptation_cut, event)) return no_change;
        const U order = get(root->organization.orders, org->scope);
        segment = get(root->organization.jobs, order);
    } else if (const auto* s = std::get_if<AgendaCommitmentStep>(&event.request.payload)) {
        segment = s->operation.commitment;
        if (!rejected_step(event, segment)) return no_change;
        reason = Reason::resources;
    } else return no_change;

    const auto* job = t.find(segment);
    const auto* p = procedure(policy, job);
    if (!p || p->automated || p->contact != autonomy::Contact::individual ||
        root->player_controlled(job->request.actor) || !valid_signal(*root, event, *job)) return no_change;
    const auto owner = job->request.actor;
    const auto active = root->occupations.find(owner);
    if (active == root->occupations.end() || active->second.proposal != segment || !root->busy(owner) ||
        root->recovery.suspended.get(segment)) return completed;
    const auto* parent = link_of(t, job->request);
    const auto* prior = i6::get<Link>(parent);
    if (prior && prior->kind != Kind::resume) return completed;
    // Do not turn a training assignment or a collective mandate into a
    // personal job. Their domains retain admission and consent authority.
    if (!mandate(t, job->request) && std::ranges::any_of(job->request.causes,
        [](auto edge) { return edge.kind == CauseKind::requires_success; })) return no_change;
    if (wake) {
        auto view = project_decision(owner, 0, bool(work(t, job->request)));
        std::optional<autonomy::Key> incumbent;
        reason = Reason::permission;
        for (auto& option : std::span{view.candidates}.first(view.count)) {
            const bool own = option.key.action == p->action;
            option.gates.commitments = true;
            option.gates.feasible = rules.permit(root->world, owner, option.key, now());
            if (own) {
                if (!option.gates.capability || !option.gates.competence) reason = Reason::capacity;
                if (option.gates.allow() && option.begin <= now() && now() < option.end) incumbent = option.key;
            } else {
                const auto it = std::ranges::find(rules.procedures, option.key.action, &Procedure::action);
                if (it == rules.procedures.end() || it->contact != autonomy::Contact::individual) {
                    option.gates.feasible = false;
                    continue;
                }
                const auto initial = prior ? prior->origin : segment;
                const auto* original = procedure(policy, t.find(initial));
                const bool sibling = family(*root, initial, original->action, it->action) != 0;
                if (sibling) {
                    // The writer will check the remaining resources after
                    // release. The worker's own holds must not veto a sibling.
                    option.gates.feasible &= compatible(*original, *it, cursor(t, *p, initial, segment, prior));
                } else {
                    const bool reserved = std::ranges::any_of(root->initiative_rules->tasks, [&](const auto& task) {
                        return task.initiative_only && task.operation == option.key.action;
                    });
                    option.gates.feasible &= !reserved && routine_ready(owner, *it, option.end);
                }
            }
        }
        if (incumbent) {
            auto winner = autonomy::select(view.options(), now(), incumbent, rules.hysteresis);
            if (!winner.choice || winner.choice->key == *incumbent) return completed;
            const auto* original = procedure(policy, prior ? t.find(prior->origin) : job);
            const auto alternate = std::ranges::find(rules.procedures, winner.choice->key.action, &Procedure::action);
            if (alternate != rules.procedures.end() && family(*root, prior ? prior->origin : segment,
                    original->action, alternate->action)) {
                if (!compatible(*original, *alternate, cursor(t, *p, prior ? prior->origin : segment, segment, prior)))
                    return completed;
                reason = Reason::evidence;
            } else reason = Reason::priority;
        }
    }

    const U due = now() + unsigned(event.request.key.priority != AgendaClass::control);
    const U end = prior ? prior->end : deadline(*root, *job, now());
    const U origin = prior ? prior->origin : segment;
    if (!due || due >= end || t.last_agenda_id() >= UINT64_MAX - 1) return no_change;
    auto a = prior ? *prior : Link{Kind::suspend, reason, 1, 0, origin, segment, 0, id, end, 1, 0};
    if (!prior) {
        if (const auto* search = search_for(t, work(t, job->request))) {
            a.attempt = search->attempt;
            a.retries = search->reactivations;
        }
    }
    a.kind = Kind::suspend;
    a.reason = reason;
    a.previous = parent ? parent->request.key.id : 0;
    a.segment = segment;
    a.cause = id;
    a.cursor = cursor(t, *p, origin, segment, prior);
    const auto first = t.last_agenda_id() + 1;
    const auto saved = t.continuation();
    auto next = request(a, owner, due, first + 1);
    const auto result = withdraw_at(first, owner, due);
    if (result != completed) return result;
    try {
        const auto status = schedule_adaptation(next);
        if (status != completed) t.discard_appended(first, saved);
        return status;
    } catch (...) {
        t.discard_appended(first, saved);
        throw;
    }
}

TimelineStatus Campaign::dispatch_adaptation(const AgendaRecord& event) {
    auto& t = root->timeline;
    const auto& policy = root->policy();
    const auto& rules = *policy.autonomy_rules;
    const auto& a = *i6::get<Link>(&event);
    const auto* job = t.find(a.segment);
    const auto owner = job->request.actor;
    const auto current = event.request.key.id;
    if (get(root->recovery.latest, a.origin) != current) return no_change;
    if (a.kind == Kind::abandon) return abandon_initiative(event);
    const U first = t.last_agenda_id() + 1;
    if (!first) return limit_exceeded;
    Link next = a;
    next.previous = current;
    auto enqueue = [&](Kind kind, U tick, EntityId actor) {
        next.kind = kind;
        return schedule_adaptation(request(next, actor, tick, first));
    };
    if (a.kind == Kind::suspend) {
        // A separate definitive withdrawal may have beaten this fence.
        if (t.find(current - 1)->receipt.state != TimedState::accepted) {
            next.reason = Reason::withdrawal;
            return enqueue(Kind::abandon, now(), owner);
        }
        return enqueue(Kind::review, now(), owner);
    }
    const auto retry = [&](U delay) {
        if (delay >= a.end - now() || (a.attempt == 3 && a.retries == 2)) {
            next.reason = delay >= a.end - now() ? Reason::deadline : Reason::limit;
            return enqueue(Kind::abandon, std::min(now() + 1, a.end), owner);
        }
        if (++next.retries > 2) {
            next.retries = 0;
            ++next.attempt;
        }
        return enqueue(Kind::review, now() + delay, owner);
    };
    const auto wait = [&] { return retry(U{1} + (a.attempt - 1) * 3 + a.retries); };
    const auto* progress = t.commitment(a.segment);
    if (progress ? progress->state <= CommitmentState::completed : job->receipt.state != TimedState::cancelled)
        return wait();
    const auto w = work(t, job->request);
    if (const auto* plan = i6::get<i6::Plan>(w.plan); plan && root->initiatives.controls.get(plan->project)) {
        next.reason = Reason::withdrawal;
        return enqueue(Kind::abandon, now() + 1, owner);
    }

    const auto* original = procedure(policy, t.find(a.origin));
    const auto order = mandate(t, job->request);
    const auto* warrant = act_of(t.find(order));
    EntityId candidate = owner;
    U coverage{};
    if (order) {
        coverage = get(root->organization.coverage, warrant->scope);
        const auto seat = duty(t, coverage);
        candidate = seat.person;
        if (!candidate.is_valid() || !during(seat.window, now()) || root->player_controlled(candidate)) return wait();
    }
    const bool admitting = a.kind == Kind::resume;
    if (admitting && (event.request.actor != candidate || (order && coverage != a.cause))) return wait();
    auto view = project_decision(candidate, 0, bool(w));
    auto permit = [&](autonomy::Candidate& option) {
        return option.gates.allow() && option.begin <= now() && now() < option.end &&
            rules.permit(root->world, candidate, option.key, now());
    };
    // A superior personal obligation runs once while the original work is
    // fenced. The successor review and the session form one append.
    if (!admitting && !order && a.reason == Reason::priority &&
        i6::get<Link>(t.find(a.previous))->kind == Kind::suspend) {
        auto urgent = project_decision(candidate, 0);
        for (auto& option : std::span{urgent.candidates}.first(urgent.count)) {
            const auto p = std::ranges::find(rules.procedures, option.key.action, &Procedure::action);
            option.gates.feasible = permit(option) && p != rules.procedures.end() &&
                p->action != original->action && p->contact == autonomy::Contact::individual &&
                routine_ready(candidate, *p, option.end);
        }
        const auto choice = autonomy::select(urgent.options(), now(), {}, rules.hysteresis);
        if (choice.choice) {
            const auto key = choice.choice->key;
            const auto& option = *std::ranges::find(urgent.options(), key, &autonomy::Candidate::key);
            const auto& p = *std::ranges::find(rules.procedures, key.action, &Procedure::action);
            U delay = 2 + U{p.transit};
            for (const auto& stage : p.stages) delay += stage.duration;
            auto saved = t.continuation();
            auto index = root->recovery;
            const auto status = retry(delay);
            if (status != completed) return status;
            const auto result = admit_session(first + 1, owner, std::span{&owner, 1}, {current, key, option.end, 0});
            if (result == completed || result == authorization_required) return completed;
            t.discard_appended(first, saved);
            root->recovery = std::move(index);
            return result;
        }
    }

    if (a.cursor >= original->stages.size() || a.end - now() <= 1) return retry(a.end - now());
    if (!order) {
        const auto* current_method = procedure(policy, job);
        std::optional<autonomy::Key> incumbent;
        for (auto& option : std::span{view.candidates}.first(view.count)) {
            const auto p = std::ranges::find(rules.procedures, option.key.action, &Procedure::action);
            bool feasible = p != rules.procedures.end() && permit(option) &&
                compatible(*original, *p, a.cursor) &&
                (p->action == original->action || family(*root, a.origin, original->action, p->action));
            if (feasible) {
                auto remaining = *p;
                trim(remaining, t, a);
                feasible = routine_ready(candidate, remaining, std::min(option.end, a.end) - unsigned(!admitting));
                if (p->action == current_method->action) incumbent = option.key;
            }
            option.gates.feasible = feasible;
        }
        const auto selection = autonomy::select(view.options(), now(), incumbent, rules.hysteresis);
        if (!selection.choice) return wait();
        const auto chosen = selection.choice->key;
        if (chosen.action != original->action) {
            // At most four single-child methods, hence one charged I6 page.
            // Revalidate the guard at admission without expanding a second page.
            const auto task = family(*root, a.origin, original->action, chosen.action);
            const auto& catalog = *root->initiative_rules;
            if (!task) return wait();
            auto eligible = project_decision(candidate, 0, bool(w));
            for (auto& opt : std::span{eligible.candidates}.first(eligible.count))
                opt.gates.feasible = permit(opt);
            struct Context {
                const autonomy::OperationalView& options;
                std::uint32_t selected;
            } context{eligible, chosen.action};
            const auto guard = [](const void* input, std::uint32_t action) {
                const auto& guard_view = static_cast<const Context*>(input)->options;
                return std::ranges::any_of(guard_view.options(), [&](const auto& opt) {
                    return opt.key.action == action && opt.gates.allow() &&
                        opt.begin <= guard_view.tick && guard_view.tick < opt.end;
                });
            };
            if (!admitting) {
                const auto* prior = search_for(t, w);
                const auto examined = prior && prior->attempt == a.attempt ? prior->examined : std::uint8_t{};
                i6::Search search{a.origin, revision(), a.generation, a.attempt, a.retries, examined,
                    i6::SearchResult::pending, {{task}}, {}};
                i6::expand(catalog, search, {&context, candidate, chosen.destination,
                    [](const void* input, const initiative::Task& leaf, std::span<const i6::Node>, std::uint32_t) {
                        return leaf.operation == static_cast<const Context*>(input)->selected ?
                            i6::Feasibility::eligible : i6::Feasibility::infeasible;
                    }, guard});
                if (search.result != i6::SearchResult::found || search.nodes.size() != 1 ||
                    search.nodes.front().definition != chosen.action) return wait();
            } else {
                const bool valid_guard = std::ranges::any_of(catalog.methods, [&](const auto& method) {
                    if (method.task != task || method.children.size() != 1) return false;
                    const auto leaf = std::ranges::find(catalog.tasks, method.children.front().task, &initiative::Task::id);
                    return leaf != catalog.tasks.end() && leaf->operation == chosen.action &&
                        (!method.eligible_action || guard(&context, method.eligible_action));
                });
                if (!valid_guard) return wait();
            }
        }
        for (auto& option : std::span{view.candidates}.first(view.count))
            option.gates.feasible &= option.key == chosen;
    }
    for (auto& option : std::span{view.candidates}.first(view.count)) {
        const auto p = std::ranges::find(rules.procedures, option.key.action, &Procedure::action);
        if (p == rules.procedures.end() || !permit(option)) continue;
        auto remaining = *p;
        if (order) {
            if (p->site != original->site || p->equipment != original->equipment || p->transit ||
                p->recipe_version != original->recipe_version || p->pattern != original->pattern ||
                p->contact != original->contact || p->participants != original->participants ||
                !std::ranges::equal(p->stages, std::span{original->stages}.subspan(a.cursor))) continue;
        } else {
            trim(remaining, t, a);
        }
        const U end = std::min(option.end, a.end);
        const U extra = unsigned(!admitting) + unsigned(bool(order));
        if (end <= extra || !routine_ready(candidate, remaining, end - extra)) continue;
        if (!admitting) {
            if (order && !during(duty(t, coverage).window, now() + 1)) return wait();
            // A failed material act is an execution attempt even if the
            // projection is already feasible again. No fresh allowance on
            // every generation when the writer repeatedly refuses the step.
            if (a.reason == Reason::resources) {
                if (a.attempt == initiative::max_attempts) {
                    next.reason = Reason::limit;
                    return enqueue(Kind::abandon, now() + 1, owner);
                }
                ++next.attempt;
                next.retries = 0;
            }
            if (order) {
                next.cause = coverage;
            }
            ++next.generation;
            return enqueue(Kind::resume, now() + 1, candidate);
        }
        if (order) {
            const auto seat = duty(t, coverage);
            if (seat.window.end <= 1 || !routine_ready(candidate, remaining, seat.window.end - 1)) return wait();
            const auto& org = *policy.organization_rules;
            const auto issuer = unit(org, post(org, warrant->scope)->unit)->steward;
            return organize_internal(first, now() + 1, issuer, {OO::resume_work,
                warrant->scope, candidate, {}, order, 0, p->action, {now() + 1, end}}, order, true, current);
        }
        const auto status = admit_session(first, candidate, std::span{&candidate, 1}, {current, option.key, end, 0});
        return status == authorization_required ? wait() : status;
    }
    return wait();
}
} // namespace corerpg::psych
