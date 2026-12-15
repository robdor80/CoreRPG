#include "agenda_internal.hpp"
#include "knowledge_internal.hpp"
#include "organization_internal.hpp"

namespace corerpg::psych {
namespace {
using namespace detail;
using namespace autonomy;
using enum TimelineStatus;
using Op = CommitmentOperation;
using Group = std::span<const EntityId>;

U duration(const Procedure &p) noexcept {
    U n = p.transit;
    for (const auto &stage : p.stages) n += stage.duration;
    return n;
}

const Rule &rule(const Policy &policy, const Procedure &p) {
    const auto &catalog = policy.autonomy_rules->catalog;
    const auto at = std::ranges::find(catalog, p.action, &Rule::action);
    require(at != catalog.end());
    return *at;
}

const AgendaCommitment *operation(const AgendaRequest &r) noexcept {
    const auto *s = std::get_if<AgendaCommitmentStep>(&r.payload);
    return s ? &s->operation : nullptr;
}

// Same compiler at admission and load. All identifiers are consecutive.
// The only external edges are the independently resolved decision wakes.
using CreditRole = std::pair<EntityId, std::uint8_t>;
using Credits = std::array<CreditRole, autonomy::max_candidates>;

// An institutional proposal references the precise coverage of each support
// role. The audience comes from those receipts and the versioned job catalog.
const organization::Act *assigned_course(const Timeline &timeline, U id) noexcept {
    const auto *course = detail::organizational::accepted(timeline, id, organization::Operation::run_course);
    return course ? course : detail::organizational::accepted(timeline, id, organization::Operation::supervised_work);
}
const organization::Act *assigned_course(const Timeline &timeline, const AgendaRequest &proposal) noexcept {
    for (const auto edge : proposal.causes)
        if (edge.kind == CauseKind::requires_success)
            if (const auto *course = assigned_course(timeline, edge.id)) return course;
    return nullptr;
}

std::size_t credit_roles(const Policy &policy, const Timeline &timeline, const Organization &organization,
                         const AgendaRequest &proposal, std::uint32_t action, Credits &credits) {
    if (!policy.organization_rules) return 0;
    namespace org = organization;
    if (const auto *course = assigned_course(timeline, proposal)) {
        require(proposal.causes.size() == 1 && course->subject == proposal.actor &&
            action == course->value && course->target != course->subject &&
            course->window.begin <= proposal.key.due && proposal.key.due < course->window.end);
        credits[0] = {course->subject, 0xff};
        credits[1] = {course->target, 0};
        return 2;
    }
    const auto &posts = policy.organization_rules->posts;
    const auto seat = [&](EntityId id) -> const org::Post & {
        const auto row = std::ranges::lower_bound(posts, id, {}, &org::Post::id);
        require(row != posts.end() && row->id == id);
        return *row;
    };
    const org::Act *order = nullptr;
    std::array<std::pair<EntityId, EntityId>, autonomy::max_candidates> staffing{};
    std::size_t count = 0;
    for (const auto edge : proposal.causes) {
        if (edge.kind == CauseKind::association) continue;
        const auto *event = timeline.find(edge.id);
        const auto *payload = event ? std::get_if<org::Payload>(&event->request.payload) : nullptr;
        require(payload && event->receipt.state == TimedState::accepted);
        const auto &act = payload->act();
        if (act.operation == org::Operation::review) {
            require(count + 1 < staffing.size() && event->receipt.intervention);
            staffing[count++] = {act.scope, EntityId{event->receipt.intervention}};
        } else {
            require(!order && (act.operation == org::Operation::order || act.operation == org::Operation::authorize ||
                act.operation == org::Operation::resume_work));
            order = &act;
            if (act.operation == org::Operation::authorize) {
                const auto *request = timeline.find(act.basis);
                const auto *source = request ? std::get_if<org::Payload>(&request->request.payload) : nullptr;
                require(source && source->act().operation == org::Operation::request &&
                    request->receipt.state == TimedState::accepted);
                order = &source->act();
            }
        }
    }
    if (!order) {
        require(!count);
        return 0;
    }
    const auto &lead = seat(order->scope);
    require(count == lead.team_posts.size() && order->subject == proposal.actor && order->value == action &&
            order->window.begin <= proposal.key.due && proposal.key.due < order->window.end);
    unsigned offset = 0;
    for (auto *suffix = order; suffix->operation == org::Operation::resume_work;) {
        const auto *job = organization.jobs.get(suffix->basis);
        const auto *prefix = job ? timeline.commitment(*job) : nullptr;
        require(prefix && prefix->state > CommitmentState::completed);
        const auto &prior = std::get<AgendaCommitmentStep>(timeline.find(*job)->request.payload).operation;
        const auto *original = method(policy, prior.provenance);
        require(original && prefix->cursor >= unsigned(original->transit != 0));
        offset += prefix->cursor - unsigned(original->transit != 0);
        require(offset < 8);
        const auto *previous = timeline.find(suffix->basis);
        require(previous && previous->receipt.state == TimedState::accepted);
        suffix = &std::get<org::Payload>(previous->request.payload).act();
    }
    const auto mask = [offset](const org::Post &position) {
        return static_cast<std::uint8_t>(position.credit_stages >> offset);
    };
    credits[0] = {proposal.actor, mask(lead)};
    std::ranges::sort(std::span{staffing}.first(count));
    for (std::size_t i = 0; i < count; ++i) {
        require(staffing[i].first == lead.team_posts[i]);
        credits[i + 1] = {staffing[i].second, mask(seat(staffing[i].first))};
    }
    return count + 1;
}

void compile(const Procedure &p, typed::CampaignId campaign, U id, U begin, EntityId actor,
             Group members, const std::vector<AgendaCause> &causes, std::vector<AgendaRequest> &plan,
             std::span<const CreditRole> roles = {}) {
    require(begin && id <= UINT64_MAX - 100 && begin <= UINT64_MAX - duration(p) - p.retry);
    const auto finish = begin + duration(p);
    plan.reserve(12 + p.stages.size() + members.size());
    const auto add = [&](Op kind, U due) -> AgendaCommitment & {
        const auto previous = id + plan.size() - 1;
        auto &r = plan.emplace_back();
        r.actor = actor;
        r.key = {due, kind == Op::expire ? AgendaClass::control : AgendaClass::autonomous, previous + 1};
        auto &op = r.payload.emplace<AgendaCommitmentStep>().operation;
        op.operation = kind;
        if (kind != Op::propose) {
            op.commitment = id;
            r.causes.push_back({id, kind == Op::expire ? CauseKind::association : CauseKind::requires_success});
            if (previous != id && kind != Op::expire)
                r.causes.push_back({previous, CauseKind::requires_success});
        }
        if (kind != Op::expire) {
            op.principal = p.principal;
            op.authority = p.authority;
            op.provenance = p.provenance;
        }
        return op;
    };
    auto &proposal = add(Op::propose, begin);
    proposal.participant = actor;
    proposal.window = {begin, finish + 1};
    proposal.cursor = static_cast<std::uint32_t>(p.stages.size() + (p.transit != 0));
    plan.front().causes = causes;
    add(Op::accept, begin);
    const auto reserve = [&](EntityId resource, U amount) -> U {
        if (!resource.is_valid()) return 0;
        auto &op = add(Op::reserve, begin);
        op.resource = resource;
        op.quantity = amount;
        return plan.back().key.id;
    };
    const auto site = reserve(p.site, members.size());
    const auto tool = reserve(p.equipment, 1);
    U stock = 0;
    for (const auto &s : p.stages)
        if (s.consume) stock = reserve(s.counterparty, s.amount);
    add(Op::schedule, begin);
    auto link = [&](U key) {
        auto &edges = plan.back().causes;
        if (key && std::ranges::find(edges, key, &AgendaCause::id) == edges.end()) {
            edges.push_back({key, CauseKind::requires_success});
            std::ranges::sort(edges, {}, &AgendaCause::id);
        }
    };
    add(Op::start, begin).required_reservation = site ? site : tool;
    link(site);
    link(tool);
    const U start = plan.back().key.id;
    U due = begin;
    std::uint32_t cursor = 0;
    const auto checkpoint = [&](U ticks) -> AgendaCommitment & {
        due += ticks;
        auto &op = add(Op::checkpoint, due);
        op.generation = 1;
        op.cursor = cursor++;
        op.required_reservation = site ? site : tool;
        link(site);
        link(tool);
        link(start);
        return op;
    };
    if (p.transit) checkpoint(p.transit);
    unsigned stage = 0;
    for (const auto &s : p.stages) {
        auto &op = checkpoint(s.duration);
        if (s.consume) {
            op.reservation = stock;
            link(stock);
        }
        auto &r = plan.back();
        if (s.amount) {
            AgendaTransfer t{campaign, p.principal, p.authority, p.provenance, s.kind, {},
                             s.counterparty, actor, {}, s.debit, s.credit, s.amount};
            if (s.outbound) std::swap(t.source, t.target);
            std::get<AgendaCommitmentStep>(r.payload).set_effect(t);
        }
        if (roles.empty()) r.lifecycle.emplace().recipients.assign(members.begin(), members.end());
        else for (const auto member : members) {
            const auto role = std::ranges::find(roles, member, &CreditRole::first);
            require(role != roles.end());
            if (role->second & (1U << stage)) {
                if (!r.lifecycle) r.lifecycle.emplace();
                r.lifecycle->recipients.push_back(member);
            }
        }
        ++stage;
    }
    auto &end = add(Op::complete, finish);
    end.cursor = cursor;
    end.generation = 1;
    const U closing = plan.back().key.id;
    add(Op::expire, finish + 1);
    for (auto member : members) {
        auto &r = plan.emplace_back();
        r.actor = member;
        r.key = {finish + p.retry, AgendaClass::decision, id + plan.size() - 1};
        r.payload = AgendaDecisionWake{DecisionTrigger::commitment};
        r.causes.push_back({closing, CauseKind::association});
    }
}

bool recognized(const Root &r, EntityId owner, EntityId target) {
    const auto &rules = r.policy().autonomy_rules;
    return !target.is_valid() || owner == target ||
        (rules && rules->initial_site && rules->initial_site(owner) == target) ||
        corerpg::detail::known_entity(r.world.knowledge_of(owner), target);
}

bool contact(const Root &r, EntityId owner, EntityId peer) {
    const auto &social = r.policy().social_rules;
    return recognized(r, owner, peer) || (social &&
        social->grant(r.world, owner, owner, memory::Use::owner, memory::Access::personal) &&
        social->recognizes(r.world, owner, peer, memory::Use::owner, memory::Access::personal));
}

bool access(const Root &r, EntityId actor, const Procedure &p) {
    if (!recognized(r, actor, p.origin) || !recognized(r, actor, p.site) ||
        !recognized(r, actor, p.equipment)) return false;
    for (const auto &stage : p.stages)
        if (!recognized(r, actor, stage.counterparty)) return false;
    return true;
}
} // namespace

const autonomy::Procedure *detail::method(const Policy &policy, U provenance) noexcept {
    if (!policy.autonomy_rules) return nullptr;
    const auto &methods = policy.autonomy_rules->procedures;
    const auto it = std::ranges::find(methods, provenance, &Procedure::provenance);
    return it == methods.end() ? nullptr : &*it;
}

void detail::describe_procedures(Bytes &out, const Policy &policy) {
    const auto &rules = *policy.autonomy_rules;
    if (rules.procedures.empty()) return; // Exact G1 descriptor.
    require(rules.procedures.size() <= max_candidates);
    put(out, 1, 1);
    put(out, rules.procedures.size(), 1);
    U last = 0;
    for (const auto &p : rules.procedures) {
        const auto &r = rule(policy, p);
        require(p.principal && p.authority && p.provenance && method(policy, p.provenance) == &p &&
                p.action > last && p.retry && !p.stages.empty() && p.stages.size() <= 8 &&
                p.participants && p.participants <= 32 && p.contact <= Contact::cooperation &&
                (p.contact == Contact::individual ? p.participants == 1 : p.participants > 1 && rules.consent) &&
                (!p.transit || (p.site.is_valid() && p.origin.is_valid() && p.origin != p.site)) &&
                (!p.equipment.is_valid() || p.equipment != p.site) && !r.during_commitment);
        last = p.action;
        for (auto word : {p.principal, p.authority, p.provenance, p.origin.value(), p.site.value(),
                          p.equipment.value()}) put(out, word, 8);
        put(out, p.action, 4);
        put(out, p.transit, 4);
        put(out, p.retry, 4);
        put(out, static_cast<unsigned>(p.contact), 1);
        put(out, p.participants, 1);
        put(out, p.stages.size(), 1);
        unsigned consumed = 0;
        for (const auto &s : p.stages) {
            require(s.duration && s.kind && std::ranges::binary_search(policy.descriptor.kinds, s.kind) &&
                    s.counterparty.is_valid() == (s.amount != 0) &&
                    (!s.consume || (s.amount && !s.outbound && ++consumed == 1)));
            put(out, s.kind, 8);
            put(out, s.duration, 4);
            put(out, s.amount, 8);
            put(out, s.counterparty.value(), 8);
            put(out, s.outbound, 1);
            put(out, s.consume, 1);
            for (const auto *key : {&s.debit, &s.credit}) {
                require(key->size() <= 64 && key->empty() == !s.amount);
                put(out, key->size(), 1);
                out.insert(out.end(), key->begin(), key->end());
            }
        }
    }
}

bool detail::Root::busy(EntityId actor) const noexcept {
    if (timeline.commitments_.active_participants.contains(actor)) return true;
    const auto it = occupations.find(actor);
    if (it == occupations.end() || !it->second.proposal) return false;
    const auto id = it->second.proposal;
    const auto *progress = timeline.commitment(id);
    return progress ? progress->state < CommitmentState::completed
                    : timeline.find(id)->receipt.state == TimedState::pending;
}

std::optional<EntityId> Campaign::location(EntityId principal, EntityId actor) const {
    if (!root || principal != actor || root->partial() ||
        !root->policy().visible(root->world, actor, actor, Purpose::self)) return {};
    const auto it = root->occupations.find(actor);
    if (it == root->occupations.end() || !it->second.location.is_valid()) {
        const auto &rules = root->policy().autonomy_rules;
        if (!rules || !rules->initial_site || !root->block().row(actor)) return {};
        const auto site = rules->initial_site(actor);
        return site.is_valid() && recognized(*root, actor, site) ? std::optional{site} : std::nullopt;
    }
    if (const auto *progress = root->timeline.commitment(it->second.proposal);
        progress && progress->state == CommitmentState::active && !progress->cursor) {
        const auto *p = method(root->policy(), operation(root->timeline.find(it->second.proposal)->request)->provenance);
        if (p && p->transit) return {};
    }
    return it->second.location;
}

std::optional<CommitmentProgress> Campaign::activity(EntityId principal, EntityId actor) const {
    if (!root || principal != actor || root->partial() ||
        !root->policy().visible(root->world, actor, actor, Purpose::self)) return {};
    const auto it = root->occupations.find(actor);
    if (it != root->occupations.end())
        if (auto *progress = root->timeline.commitment(it->second.proposal)) return *progress;
    return {};
}

std::optional<ReservationCapacity> Campaign::availability(EntityId resource) const {
    if (root && !root->partial())
        if (auto *balance = root->timeline.reservation_capacity(resource)) return *balance;
    return {};
}

bool Campaign::routine_ready(EntityId actor, const Procedure &p, U end) const {
    if (now() >= end || end - now() <= duration(p) + 1 || !access(*root, actor, p)) return false;
    const auto it = root->occupations.find(actor);
    EntityId position;
    if (it != root->occupations.end()) position = it->second.location;
    const auto placement = root->policy().autonomy_rules->initial_site;
    if (!position.is_valid() && placement) position = placement(actor);
    if (p.site.is_valid() && position != (p.transit ? p.origin : p.site)) return false;
    const auto available = [&](EntityId id, U amount) {
        const auto *capacity = root->timeline.reservation_capacity(id);
        return capacity && capacity->available() >= amount;
    };
    if ((p.site.is_valid() && !available(p.site, 1)) ||
        (p.equipment.is_valid() && !available(p.equipment, 1))) return false;
    for (const auto &stage : p.stages)
        if (stage.consume && !available(stage.counterparty, stage.amount)) return false;
    return true;
}

TimelineStatus Campaign::invite(U id, EntityId actor, EntityId recipient) {
    if (!root || root->partial() || actor == recipient || !recipient.is_valid() || now() == UINT64_MAX ||
        !root->policy().autonomy_rules) return invalid_request;
    const auto offer = intention(actor, actor);
    if (!offer || !contact(*root, actor, recipient) || !root->block().row(recipient))
        return authorization_required;
    const auto &methods = root->policy().autonomy_rules->procedures;
    const auto p = std::ranges::find(methods, offer->key.action, &Procedure::action);
    if (p == methods.end() || p->contact == Contact::individual || now() + 1 >= offer->expires)
        return authorization_required;
    return wake(recipient, id, now() + 1, DecisionTrigger::opportunity, offer->id);
}

TimelineStatus Campaign::undertake(U id, EntityId actor, Group members) {
    if (!root || root->partial() || !root->policy().autonomy_rules || !id || members.empty() ||
        members.size() > 32 || !std::ranges::is_sorted(members) ||
        std::ranges::adjacent_find(members) != members.end() || !std::ranges::binary_search(members, actor))
        return invalid_request;
    if (const auto *prior = root->timeline.find(id)) {
        const auto &r = prior->request;
        const auto *op = operation(r);
        if (!op || op->operation != Op::propose || !method(root->policy(), op->provenance) ||
            r.actor != actor || r.causes.size() != members.size()) return key_conflict;
        if (std::ranges::any_of(r.causes, [](auto e) { return e.kind == CauseKind::requires_success; }))
            return key_conflict;
        for (auto edge : r.causes)
            if (!std::ranges::binary_search(members, root->timeline.find(edge.id)->request.actor))
                return key_conflict;
        return no_change;
    }
    try {
        const auto intent = intention(actor, actor);
        if (!intent) return authorization_required;
        return admit_session(id, actor, members, *intent);
    } catch (const std::bad_alloc &) {
        return allocation_failure;
    }
}

TimelineStatus Campaign::admit_session(U id, EntityId actor, Group members,
                                        const Intention &intent, const Intention *accepted, U organization_order, std::span<const U> staffing) {
    const auto &policy = root->policy();
    const auto &rules = *policy.autonomy_rules;
    const auto found = std::ranges::find(rules.procedures, intent.key.action, &Procedure::action);
    if (found == rules.procedures.end() || members.size() > found->participants ||
        (found->contact != Contact::individual && members.size() < 2)) return invalid_request;
    const auto &p = *found;
    auto &t = root->timeline;
    const auto *course = assigned_course(t, organization_order);
    if (!course && policy.organization_rules &&
        std::ranges::any_of(policy.organization_rules->continuity,
            [&](const auto &configured) { return configured.training_action == p.action || configured.supervised_action == p.action; }))
        return authorization_required;
    if (id != t.last_agenda_id() + 1 || !id) return invalid_request;
    if (now() >= UINT64_MAX - duration(p) - p.retry || id > UINT64_MAX - 100) return limit_exceeded;
    const auto begin = now() + 1;
    try {
        // Debug MSVC allocates proxies even on empty vector construction
        // and move. Use throwing constructors and fill the plan in place.
        std::vector<AgendaCause> causes(0);
        std::map<EntityId, Occupation> additions{std::less<EntityId>{}};
        for (auto member : members) {
            const auto response = member == actor ? std::optional{intent} :
                                  accepted ? std::optional{*accepted} : current_intention(member);
            if ((!course && (!response || response->key.action != p.action)) ||
                root->busy(member) || !access(*root, member, p)) return authorization_required;
            auto deadline = response ? response->expires : U{};
            if (course) {
                if (member != course->subject && member != course->target) return invalid_request;
                const auto view = project_decision(member, p.action);
                if (view.count != 1 || !view.candidates[0].gates.allow() ||
                    !rules.permit(root->world, member, view.candidates[0].key, now()))
                    return authorization_required;
                deadline = std::min(course->window.end, view.candidates[0].end);
            }
            if (begin + duration(p) >= deadline) return authorization_required;
            if (p.contact != Contact::individual) {
                if (!contact(*root, member, actor) || !contact(*root, actor, member))
                    return authorization_required;
                if (!course) {
                    const auto view = project_decision(member, p.action);
                    if (view.count != 1 || !rules.consent(member, actor, p.contact, view.candidates[0]))
                        return authorization_required;
                }
            }
            const auto it = root->occupations.find(member);
            auto place = it == root->occupations.end() ? EntityId{} : it->second.location;
            if (!place.is_valid() && rules.initial_site) place = rules.initial_site(member);
            if (p.site.is_valid() && place != (p.transit ? p.origin : p.site)) return authorization_required;
            if (it == root->occupations.end()) additions.try_emplace(member, Occupation{id, place});
            if (!course) causes.push_back({response->id, CauseKind::association});
        }
        if (organization_order) causes.push_back({organization_order, CauseKind::requires_success});
        for (const auto id : staffing) causes.push_back({id, CauseKind::requires_success});
        std::ranges::sort(causes, {}, &AgendaCause::id);
        std::vector<AgendaRequest> plan(0);
        Credits roles{};
        std::size_t count = 0;
        if (organization_order) {
            AgendaRequest planned;
            planned.key.due = begin;
            planned.actor = actor;
            planned.causes = causes;
            count = credit_roles(policy, t, root->organization, planned, p.action, roles);
        }
        compile(p, root->state().profile.campaign, id, begin, actor, members, causes, plan,
                std::span{roles}.first(count));
        auto staged = std::make_shared<Block>(root->block());
        for (auto member : members) staged->set_intention(member, {});
        for (const auto &r : plan) {
            const auto *op = operation(r);
            if (!op) continue;
            if (op->operation == Op::reserve) {
                const auto *balance = t.reservation_capacity(op->resource);
                if (!balance || balance->available() < op->quantity) return authorization_required;
            }
            if (!r.lifecycle) continue;
            if (!staged->selected(r)) return invalid_request;
            for (auto member : audience(r)) {
                const auto profile = policy.select(r, member);
                if (!profile || !profile->valid() || profile->permits_enrollment ||
                    staged->row(member)->profile != profile->profile) return authorization_required;
                if (!staged->memories.reserve(staged->shelf(r, member)) ||
                    !staged->society.reserve(member, staged->plan(r, member))) return limit_exceeded;
                staged->reserve_body(r, member);
                staged->reserve(member, false);
            }
        }
        if (!staged->fits(root->state())) return limit_exceeded;
        auto &slot = root->world.typed_state_;
        std::shared_ptr<State> detached;
        if (slot.share().use_count() > 1) detached = std::make_shared<State>(*slot);
        auto jobs = root->organization.jobs;
        if (organization_order) jobs.put(organization_order, id);
        // No callbacks, execution or delivery inside this private append.
        // On failure undo only these pending nodes, including expiry and heap.
        const auto saved = t.state_.continuation;
        for (const auto &r : plan) {
            const auto status = t.schedule(root->world, r);
            if (status == completed) continue;
            t.discard_appended(id, saved);
            return status;
        }
        root->occupations.merge(additions);
        for (auto member : members) root->occupations.find(member)->second.proposal = id;
        root->organization.jobs = std::move(jobs);
        if (detached) slot.publish(std::move(detached));
        const_cast<State &>(*slot).psychology = std::move(staged);
        return completed;
    } catch (const Invalid &) {
        return invalid_request;
    } catch (const std::bad_alloc &) {
        return allocation_failure;
    }
}

TimelineStatus Campaign::withdraw(U id, EntityId participant) {
    if (!root || root->partial() || now() == UINT64_MAX) return invalid_request;
    const auto it = root->occupations.find(participant);
    if (it == root->occupations.end()) return authorization_required;
    const auto parent = it->second.proposal;
    const auto *progress = root->timeline.commitment(parent);
    if (progress && progress->state >= CommitmentState::completed) return no_change;
    try {
        AgendaRequest r;
        r.actor = participant;
        r.key = {now() + 1, AgendaClass::control, id};
        if (!progress) {
            const auto *proposal = root->timeline.find(parent);
            if (proposal->receipt.state != TimedState::pending) return no_change;
            const auto &source = *operation(proposal->request);
            r.payload = AgendaControl{AgendaControlKind::interrupt_before, parent, 0,
                                      source.principal, source.authority, source.provenance};
            return root->timeline.schedule(root->world, r);
        }
        auto &op = r.payload.emplace<AgendaCommitmentStep>().operation;
        op.operation = Op::cancel;
        op.commitment = parent;
        const auto &source = *operation(root->timeline.find(parent)->request);
        op.principal = source.principal;
        op.authority = source.authority;
        op.provenance = source.provenance;
        r.causes.push_back({parent, CauseKind::association});
        return root->timeline.schedule(root->world, r);
    } catch (const std::bad_alloc &) {
        return allocation_failure;
    }
}

// Called for the next agenda key only, with the due tick used for projections.
bool Campaign::stage_allowed(const AgendaRequest &r) const {
    const auto *op = operation(r);
    if (!op || op->operation == Op::expire || op->operation == Op::cancel) return true;
    const auto *p = method(root->policy(), op->provenance);
    if (!p) {
        if (op->operation != Op::start && op->operation != Op::recover && op->operation != Op::handoff)
            return true;
        const auto it = root->occupations.find(r.actor);
        return it == root->occupations.end() || !root->busy(r.actor);
    }
    if (op->operation != Op::checkpoint && op->operation != Op::start) return true;
    const auto &t = root->timeline;
    const auto &proposal = t.find(op->commitment)->request;
    const auto &rules = *root->policy().autonomy_rules;
    const auto *progress = t.commitment(op->commitment);
    if (!progress) return false;
    for (std::size_t n = 0; n < progress->held; ++n) {
        const auto *held = t.reservation(progress->reservations[n]);
        const auto resource = typed::TypedState::entity(root->world, held->resource);
        if (!resource || resource->lifecycle != typed::Lifecycle::active) return false;
    }
    const auto *course = assigned_course(t, proposal);
    const auto permitted = [&](EntityId actor) {
        const auto profile = typed::TypedState::entity(root->world, actor);
        const auto it = root->occupations.find(actor);
        if (!profile || profile->lifecycle != typed::Lifecycle::active ||
            it == root->occupations.end() || it->second.proposal != op->commitment ||
            !access(*root, actor, *p)) return false;
        if (p->site.is_valid() && it->second.location != (p->transit && !op->cursor ? p->origin : p->site))
            return false;
        const auto view = project_decision(actor, p->action);
        if (view.count != 1) return false;
        auto option = view.candidates[0];
        option.gates.commitments = true; // This is the participant's own reservation.
        if (!option.gates.allow() || view.tick < option.begin || view.tick >= option.end ||
            !rules.permit(root->world, actor, option.key, view.tick)) return false;
        if (p->contact != Contact::individual && (!contact(*root, actor, r.actor) || !contact(*root, r.actor, actor) ||
            (!course && !rules.consent(actor, r.actor, p->contact, option)))) return false;
        return true;
    };
    if (course) return permitted(course->subject) && permitted(course->target);
    for (const auto edge : proposal.causes)
        if (edge.kind == CauseKind::association && !permitted(t.find(edge.id)->request.actor)) return false;
    return true;
}

void Campaign::index_activity(const AgendaRecord &event) noexcept {
    const auto *op = operation(event.request);
    if (!op || op->operation != Op::checkpoint || op->cursor || event.receipt.state != TimedState::accepted)
        return;
    const auto *p = method(root->policy(), op->provenance);
    if (!p || !p->transit) return;
    const auto &proposal = root->timeline.find(op->commitment)->request;
    if (const auto *course = assigned_course(root->timeline, proposal)) {
        root->occupations.find(course->subject)->second.location = p->site;
        root->occupations.find(course->target)->second.location = p->site;
    }
    for (auto edge : proposal.causes) {
        if (edge.kind == CauseKind::requires_success) continue;
        const auto actor = root->timeline.find(edge.id)->request.actor;
        root->occupations.find(actor)->second.location = p->site;
    }
}

void detail::Root::rebuild_activities(const Block &b) {
    if (!b.expanded || !b.policy->autonomy_rules || b.policy->autonomy_rules->procedures.empty()) return;
    const auto &rules = *b.policy->autonomy_rules;
    for (U id = b.activation + 1; id && id <= timeline.last_agenda_id(); ++id) {
        const auto &r = timeline.find(id)->request;
        const auto *op = operation(r);
        if (!op) continue;
        const auto *p = method(*b.policy, op->provenance);
        if (!p) {
            if (op->commitment) {
                const auto *parent = operation(timeline.find(op->commitment)->request);
                require(parent && !method(*b.policy, parent->provenance));
            }
            continue;
        }
        if (op->operation == Op::cancel) {
            const auto &parent = timeline.find(op->commitment)->request;
            const auto *course = assigned_course(timeline, parent);
            require(operation(parent)->provenance == op->provenance &&
                    ((course && (course->subject == r.actor || course->target == r.actor)) ||
                     std::ranges::any_of(parent.causes, [&](auto e) {
                        return e.kind == CauseKind::association && timeline.find(e.id)->request.actor == r.actor;
                    })));
            continue;
        }
        require(op->operation == Op::propose && !r.causes.empty());
        std::vector<EntityId> members(0);
        if (const auto *course = assigned_course(timeline, r)) {
            members.push_back(course->subject);
            members.push_back(course->target);
        }
        for (auto edge : r.causes) {
            const auto *decision = timeline.find(edge.id);
            if (edge.kind == CauseKind::requires_success) continue;
            const auto *wake = std::get_if<AgendaDecisionWake>(&decision->request.payload);
            require(wake && edge.kind == CauseKind::association &&
                    (!wake->requested_action || wake->requested_action == p->action) &&
                    decision->receipt.state == TimedState::no_change &&
                    decision->request.key.due < r.key.due);
            members.push_back(decision->request.actor);
        }
        std::ranges::sort(members);
        require(!members.empty() && members.size() <= p->participants &&
                (p->contact == Contact::individual || members.size() >= 2) &&
                std::ranges::adjacent_find(members) == members.end() &&
                std::ranges::binary_search(members, r.actor));
        std::vector<AgendaRequest> plan(0);
        Credits roles{};
        const auto count = credit_roles(*b.policy, timeline, organization, r, p->action, roles);
        require(!count || count == members.size());
        for (const auto edge : r.causes) {
            if (edge.kind != CauseKind::requires_success) continue;
            const auto &a = std::get<organization::Payload>(timeline.find(edge.id)->request.payload).act();
            if (a.operation == organization::Operation::review) continue;
            require(!organization.jobs.get(edge.id));
            organization.jobs.put(edge.id, id);
        }
        compile(*p, state().profile.campaign, id, r.key.due, r.actor, members, r.causes, plan,
                std::span{roles}.first(count));
        bool arrived = false;
        for (const auto &expected : plan) {
            const auto *actual = timeline.find(expected.key.id);
            require(actual && corerpg::detail::same_request(expected, actual->request));
            const auto *step = operation(expected);
            if (p->transit && step && step->operation == Op::checkpoint && !step->cursor)
                arrived = actual->receipt.state == TimedState::accepted;
        }
        for (auto actor : members) {
            auto &slot = occupations[actor];
            if (slot.proposal) {
                const auto *prior = timeline.commitment(slot.proposal);
                require(prior ? prior->state >= CommitmentState::completed &&
                                timeline.find(prior->continuation)->request.key.due < r.key.due
                              : timeline.find(slot.proposal)->receipt.state != TimedState::pending);
            } else if (rules.initial_site) slot.location = rules.initial_site(actor);
            require(!p->site.is_valid() || slot.location == (p->transit ? p->origin : p->site));
            slot.proposal = id;
            if (arrived) slot.location = p->site;
        }
        id += plan.size() - 1;
    }
}
} // namespace corerpg::psych
