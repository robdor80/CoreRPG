#include "agenda_internal.hpp"
#include "adaptation_internal.hpp"
#include "initiative_agenda.hpp"
#include "knowledge_internal.hpp"
#include "organization_internal.hpp"

namespace corerpg::psych {
namespace i6 = corerpg::detail::i6;
namespace {
using namespace detail;
using namespace autonomy;
using enum TimelineStatus;
using Op = CommitmentOperation;
using Group = std::span<const EntityId>;
// Proposal, acceptance, schedule, start, completion and expiry, plus transit,
// up to eight stages, all live reservations and one wake per worker.
constexpr U max_plan = 6 + 1 + 8 + CommitmentProgress::max_live_reservations + autonomy::max_candidates;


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
             std::span<const CreditRole> roles = {}, bool initiative = false) {
    require(begin && id <= UINT64_MAX - max_plan && begin <= UINT64_MAX - duration(p) - p.retry);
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
    const auto reserve = [&](EntityId resource, U amount, Op kind = Op::reserve) -> U {
        if (!resource.is_valid()) return 0;
        auto &op = add(kind, begin);
        op.resource = resource;
        op.quantity = amount;
        return plan.back().key.id;
    };
    const auto site = reserve(p.site, p.automated ? 1 : members.size());
    const auto tool = reserve(p.equipment, 1);
    U stock = 0;
    std::array<std::array<U, production::max_movements>, 8> reserved{};
    for (std::size_t stage = 0; stage < p.stages.size(); ++stage) {
        const auto &s = p.stages[stage];
        if (s.consume) stock = reserve(s.counterparty, s.amount);
        for (std::size_t i = 0; i < s.materials.size(); ++i)
            if (s.materials[i].input)
                reserved[stage][i] = reserve(s.materials[i].stock, s.materials[i].quantity, Op::reserve_stock);
    }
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
        if (!s.materials.empty()) {
            production::Batch batch{s.kind, p.recipe_version,
                std::vector<production::Movement>(0), s.trial, s.operation};
            batch.movements.reserve(s.materials.size());
            for (std::size_t i = 0; i < s.materials.size(); ++i) {
                const auto &line = s.materials[i];
                const auto hold = reserved[stage][i];
                batch.movements.push_back({line.stock, line.quantity, hold, line.when});
                link(hold);
            }
            std::get<AgendaCommitmentStep>(r.payload).set_batch(corerpg::detail::batch_source(batch));
        }
        if (roles.empty() && !members.empty()) r.lifecycle.emplace().recipients.assign(members.begin(), members.end());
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
    if (initiative) return;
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
        !recognized(r, actor, p.equipment) || !recognized(r, actor, p.pattern)) return false;
    for (const auto &stage : p.stages) {
        if (!recognized(r, actor, stage.counterparty) || !recognized(r, actor, stage.trial.measurement)) return false;
        for (const auto &line : stage.materials)
            if (!recognized(r, actor, line.stock)) return false;
    }
    return true;
}
} // namespace

const autonomy::Procedure *detail::method(const Policy &policy, U provenance) noexcept {
    if (!policy.autonomy_rules) return nullptr;
    const auto &methods = policy.autonomy_rules->procedures;
    const auto it = std::ranges::find(methods, provenance, &Procedure::provenance);
    return it == methods.end() ? nullptr : &*it;
}

bool detail::knows_material_method(const Root &root, EntityId actor, std::uint32_t action) noexcept {
    if (root.policy().production_manifest.empty()) return true;
    const auto &methods = root.policy().autonomy_rules->procedures;
    const auto recipe = std::ranges::lower_bound(methods, action, {}, &Procedure::action);
    return recipe == methods.end() || recipe->action != action || !recipe->recipe_version ||
        (!recipe->automated && access(root, actor, *recipe));
}

void detail::describe_procedures(Bytes &out, const Policy &policy) {
    const auto &rules = *policy.autonomy_rules;
    if (rules.procedures.empty()) return; // Exact G1 descriptor.
    require(rules.procedures.size() <= max_candidates);
    put(out, 1, 1);
    put(out, rules.procedures.size(), 1);
    U last = 0;
    for (const auto &p : rules.procedures) {
        require(p.principal && p.authority && p.provenance && method(policy, p.provenance) == &p &&
                p.action > last && p.retry && !p.stages.empty() && p.stages.size() <= 8 &&
                p.participants && p.participants <= 32 && p.contact <= Contact::cooperation &&
                (p.contact == Contact::individual ? p.participants == 1 : p.participants > 1 && rules.consent) &&
                (!p.transit || (p.site.is_valid() && p.origin.is_valid() && p.origin != p.site)) &&
                (!p.equipment.is_valid() || p.equipment != p.site) &&
                (p.automated || !rule(policy, p).during_commitment));
        last = p.action;
        for (auto word : {p.principal, p.authority, p.provenance, p.origin.value(), p.site.value(),
                          p.equipment.value()}) put(out, word, 8);
        put(out, p.action, 4);
        put(out, p.transit, 4);
        put(out, p.retry, 4);
        put(out, static_cast<unsigned>(p.contact), 1);
        put(out, p.participants, 1);
        put(out, p.stages.size(), 1);
        unsigned consumed = 0, stock_inputs = 0;
        bool material = false;
        if (!policy.production_manifest.empty()) {
            put(out, p.recipe_version, 4);
            put(out, p.automated, 1);
            put(out, p.reorder_below, 8);
            put(out, p.pattern.value(), 8);
        }
        require((!p.pattern.is_valid() || p.recipe_version) &&
            (!p.automated || (p.site.is_valid() && !p.transit && p.contact == Contact::individual &&
            p.recipe_version)) && (!p.reorder_below || p.automated));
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
            if (!policy.production_manifest.empty()) {
                require(s.materials.size() <= production::max_movements && (s.materials.empty() || !s.amount));
                put(out, s.materials.size(), 1);
                put(out, static_cast<unsigned>(s.operation), 1);
                put(out, s.trial.measurement.value(), 8);
                put(out, s.trial.unfavorable_below, 8);
                put(out, s.trial.favorable_from, 8);
            }
            require(s.operation <= production::Operation::sink &&
                (s.trial.measurement.is_valid() ? (s.trial.unfavorable_below <= s.trial.favorable_from &&
                    !s.materials.empty()) : (!s.trial.unfavorable_below && !s.trial.favorable_from)) &&
                (!s.materials.empty() || s.operation == production::Operation::transform));
            if (s.operation == production::Operation::move)
                require(s.materials.size() == 2 && s.materials[0].input != s.materials[1].input &&
                    s.materials[0].quantity == s.materials[1].quantity);
            const auto inputs = std::ranges::count_if(s.materials, &autonomy::StageMaterial::input);
            const auto outputs = s.materials.size() - static_cast<std::size_t>(inputs);
            require((s.operation != production::Operation::source || !inputs) &&
                (s.operation != production::Operation::sink || !outputs) &&
                (s.operation != production::Operation::transform || s.materials.empty() || (inputs && outputs)));
            EntityId previous;
            for (const auto &line : s.materials) {
                require(!policy.production_manifest.empty() && line.stock > previous && line.quantity &&
                    line.when <= production::Outcome::inconclusive &&
                    (line.when == production::Outcome::ordinary || (s.trial.measurement.is_valid() &&
                     !line.input && s.operation != production::Operation::move &&
                     s.operation != production::Operation::source)));
                previous = line.stock;
                material = true;
                stock_inputs += line.input;
                put(out, line.stock.value(), 8);
                put(out, line.quantity, 8);
                put(out, line.input, 1);
                put(out, static_cast<unsigned>(line.when), 1);
            }
        }
        require(material == (p.recipe_version != 0));
        require(stock_inputs + consumed + p.site.is_valid() + p.equipment.is_valid() <=
            CommitmentProgress::max_live_reservations);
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
    const auto site = root->confirmed_location(root->block(), it->second);
    return site.is_valid() ? std::optional{site} : std::nullopt;
}

EntityId detail::Root::confirmed_location(const Block &block, const Occupation &occupation) const {
    if (const auto *progress = timeline.commitment(occupation.proposal);
        progress && progress->state == CommitmentState::active && !progress->cursor) {
        const auto *p = method(*block.policy, operation(timeline.find(occupation.proposal)->request)->provenance);
        if (p && p->transit) {
            const auto* link = i6::get<adapt::Link>(adapt::link_of(timeline, timeline.find(occupation.proposal)->request));
            if (!link || link->kind != adapt::Kind::resume || !adapt::arrived(timeline, *link)) return {};
        }
    }
    return occupation.location;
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
    return routine_ready(actor, p, end, {});
}

bool Campaign::routine_ready(EntityId actor, const Procedure &p, U end,
                             std::span<std::pair<EntityId, U>> forecast) const {
    if (p.automated || now() >= end || end - now() <= duration(p) + 1 || !access(*root, actor, p)) return false;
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
    for (const auto &stage : p.stages) {
        if (stage.consume && !available(stage.counterparty, stage.amount)) return false;
        for (const auto &line : stage.materials) {
            if (!line.input) continue;
            const auto planned = std::ranges::find(forecast, line.stock, &std::pair<EntityId, U>::first);
            if (planned != forecast.end()) {
                if (line.quantity > planned->second) return false;
                planned->second -= line.quantity;
                continue;
            }
            const auto stock = root->timeline.stock(root->world, line.stock);
            if (!stock || stock->available() < line.quantity) return false;
        }
    }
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
    if (found == rules.procedures.end() || found->automated || members.size() > found->participants ||
        (found->contact != Contact::individual && members.size() < 2)) return invalid_request;
    auto &t = root->timeline;
    const auto *course = assigned_course(t, organization_order);
    const auto *link = i6::get<adapt::Link>(t.find(intent.id));
    const bool initiative = link || bool(i6::work(t, t.find(intent.id)));
    std::optional<Procedure> suffix;
    if (link && link->kind == adapt::Kind::resume && !organization_order) {
        suffix.emplace(*found);
        adapt::trim(*suffix, t, *link);
    }
    const auto &p = suffix ? *suffix : *found;
    if (!course && policy.organization_rules &&
        std::ranges::any_of(policy.organization_rules->continuity,
            [&](const auto &configured) { return configured.training_action == p.action || configured.supervised_action == p.action; }))
        return authorization_required;
    if (id != t.last_agenda_id() + 1 || !id) return invalid_request;
    if (now() >= UINT64_MAX - duration(p) - p.retry || id > UINT64_MAX - max_plan) return limit_exceeded;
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
                if (!course && !initiative && root->player_controlled(member)) return authorization_required;
                if (!contact(*root, member, actor) || !contact(*root, actor, member))
                    return authorization_required;
                if (!course) {
                    const auto view = project_decision(member, p.action, initiative);
                    if (view.count != 1 || (!(initiative && root->player_controlled(member)) &&
                            !rules.consent(member, actor, p.contact, view.candidates[0])))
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
                std::span{roles}.first(count), initiative);
        auto staged = std::make_shared<Block>(root->block());
        for (auto member : members) staged->set_intention(member, {});
        for (const auto &r : plan) {
            const auto *op = operation(r);
            if (!op) continue;
            if (op->operation == Op::reserve) {
                const auto *balance = t.reservation_capacity(op->resource);
                if (!balance || balance->available() < op->quantity) return authorization_required;
            }
            if (op->operation == Op::reserve_stock) {
                const auto balance = t.stock(root->world, op->resource);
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

TimelineStatus Campaign::admit_automatic(const AgendaRecord &order, const Procedure &p) {
    auto &t = root->timeline;
    const auto &act = std::get<organization::Payload>(order.request.payload).act();
    const auto previous = root->organization.jobs.get(act.basis);
    if (previous) {
        const auto *progress = t.commitment(*previous);
        if (progress ? progress->state <= CommitmentState::completed :
            t.find(*previous)->receipt.state == TimedState::pending) return completed;
    }
    const auto id = t.last_agenda_id() + 1;
    if (id > UINT64_MAX - max_plan || !id || now() >= UINT64_MAX - duration(p) - p.retry)
        return limit_exceeded;
    if (now() + 1 + duration(p) >= act.window.end) return completed;
    const std::vector<AgendaCause> causes{{order.request.key.id, CauseKind::requires_success}};
    std::vector<AgendaRequest> plan(0);
    compile(p, root->state().profile.campaign, id, now() + 1, p.site, {}, causes, plan);
    auto jobs = root->organization.jobs;
    jobs.put(act.basis, id);
    jobs.put(order.request.key.id, id);
    const auto saved = t.state_.continuation;
    for (const auto &request : plan) {
        const auto status = t.schedule(root->world, request);
        if (status != completed) {
            t.discard_appended(id, saved);
            return status;
        }
    }
    root->organization.jobs = std::move(jobs);
    return completed;
}

TimelineStatus Campaign::withdraw_at(U id, EntityId participant, U due) {
    const auto it = root->occupations.find(participant);
    if (it == root->occupations.end()) return authorization_required;
    const auto parent = it->second.proposal;
    const auto *progress = root->timeline.commitment(parent);
    if (progress && progress->state >= CommitmentState::completed) return no_change;
    try {
        AgendaRequest r;
        r.actor = participant;
        r.key = {due, AgendaClass::control, id};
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
    if (op->operation == Op::reserve_stock && root->policy().logistics_rules &&
        root->policy().logistics_rules->transit_account(root->world, op->resource)) return false;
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
    bool initiative = false;
    if (root->initiative_rules) {
        for (const auto& edge : proposal.causes) {
            const auto work = i6::work(t, t.find(edge.id));
            const auto* plan = i6::get<i6::Plan>(work.plan);
            if (!plan) continue;
            if (root->initiatives.controls.get(plan->project)) return false;
            initiative = true;
        }
        const auto& checkpoint = std::get<AgendaCommitmentStep>(r.payload);
        const auto* batch = checkpoint.batch();
        const auto measurement = batch ? batch->trial.measurement : EntityId{};
        if (initiative && measurement.is_valid() &&
            (!organizational::active(root->world, measurement) || !t.stock(root->world, measurement)))
            return false;
    }
    bool site = !p->site.is_valid(), equipment = !p->equipment.is_valid();
    for (std::size_t n = 0; n < progress->held; ++n) {
        const auto *held = t.reservation(progress->reservations[n]);
        const auto resource = typed::TypedState::entity(root->world, held->resource);
        if (!resource || resource->lifecycle != typed::Lifecycle::active) return false;
        if (!held->material) {
            site |= held->resource == p->site;
            equipment |= held->resource == p->equipment;
        }
    }
    if (!site || !equipment ||
        (p->pattern.is_valid() && !organizational::active(root->world, p->pattern))) return false;
    if (p->automated) return root->development_action_allowed(r.actor, p->action);
    const auto *course = assigned_course(t, proposal);
    const auto permitted = [&](EntityId actor) {
        const auto profile = typed::TypedState::entity(root->world, actor);
        const auto it = root->occupations.find(actor);
        if (!profile || profile->lifecycle != typed::Lifecycle::active ||
            it == root->occupations.end() || it->second.proposal != op->commitment ||
            !access(*root, actor, *p)) return false;
        const auto *link = i6::get<adapt::Link>(adapt::link_of(t, proposal));
        const bool arrived = link && link->kind == adapt::Kind::resume && adapt::arrived(t, *link);
        if (p->site.is_valid() && it->second.location != (p->transit && !arrived && !op->cursor ? p->origin : p->site))
            return false;
        const auto view = project_decision(actor, p->action, initiative);
        if (view.count != 1) return false;
        auto option = view.candidates[0];
        option.gates.commitments = true; // This is the participant's own reservation.
        if (!option.gates.allow() || view.tick < option.begin || view.tick >= option.end ||
            !rules.permit(root->world, actor, option.key, view.tick)) return false;
        if (p->contact != Contact::individual && (!contact(*root, actor, r.actor) || !contact(*root, r.actor, actor) ||
            (!course && !(initiative && root->player_controlled(actor)) &&
                !rules.consent(actor, r.actor, p->contact, option)))) return false;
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
    Index<U,U> claimed;
    for (U id = b.activation + 1; id && id <= timeline.last_agenda_id(); ++id) {
        const auto &r = timeline.find(id)->request;
        if (const auto *link = i6::get<adapt::Link>(timeline.find(id))) {
            adapt::validate(*this, *b.policy, *timeline.find(id), *link);
            continue;
        }
        const auto *op = operation(r);
        if (!op) continue;
        const auto *p = method(*b.policy, op->provenance);
        if (!p) {
            const auto &step = std::get<AgendaCommitmentStep>(r.payload);
            require(!step.batch() && op->operation != Op::reserve_stock);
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
        if (p->automated) {
            using OrgOp = organization::Operation;
            require(r.causes.size() == 1 && r.causes.front().kind == CauseKind::requires_success);
            const auto order_id = r.causes.front().id;
            const auto *order = organizational::accepted(timeline, order_id, OrgOp::authorize_production);
            require(order && r.actor == p->site && !organization.jobs.get(order_id));
            const auto *need = organizational::accepted(timeline, order->basis, OrgOp::request_production);
            require(need && need->value == p->action && need->target == p->site);
            const auto previous = organization.jobs.get(order->basis);
            if (previous) {
                const auto *prior = timeline.commitment(*previous);
                if (prior)
                    require(prior->state > CommitmentState::completed &&
                        timeline.find(prior->continuation)->request.key < r.key);
                else {
                    const auto *rejected = timeline.find(*previous);
                    require(rejected->receipt.state != TimedState::pending && rejected->request.key < r.key);
                }
            }
            std::vector<AgendaRequest> plan(0);
            compile(*p, state().profile.campaign, id, r.key.due, r.actor, {}, r.causes, plan);
            require(r.key.due == timeline.find(order_id)->request.key.due + 1 &&
                r.key.due + duration(*p) < order->window.end);
            for (const auto &expected : plan) {
                const auto *actual = timeline.find(expected.key.id);
                require(actual && corerpg::detail::same_request(expected, actual->request));
            }
            organization.jobs.put(order->basis, id);
            organization.jobs.put(order_id, id);
            id += plan.size() - 1;
            continue;
        }
        std::vector<EntityId> members(0);
        if (const auto *course = assigned_course(timeline, r)) {
            members.push_back(course->subject);
            members.push_back(course->target);
        }
        std::optional<Procedure> suffix;
        const auto *permit = adapt::link_of(timeline, r);
        if (permit) {
            const auto &link = *i6::get<adapt::Link>(permit);
            const auto source = permit->request.key.id;
            const auto *original = adapt::procedure(*b.policy, timeline.find(link.origin));
            require(original && adaptation && permit->receipt.state == TimedState::accepted &&
                permit->request.actor == r.actor && !claimed.get(source) && p->contact == Contact::individual);
            claimed.put(source, id);
            if (link.kind == adapt::Kind::resume) {
                require(adapt::get(recovery.latest, link.origin) == source);
                const U order = adapt::mandate(timeline, r);
                if (order) {
                    const auto *issuer = timeline.find(order);
                    const auto *act = adapt::act_of(issuer);
                    require(act->operation == organization::Operation::resume_work &&
                        act->basis == adapt::mandate(timeline, timeline.find(link.segment)->request) &&
                        adapt::link_of(timeline, issuer->request) == permit &&
                        issuer->request.key.due == permit->request.key.due + 1);
                } else {
                    require(!adapt::mandate(timeline, timeline.find(link.segment)->request) &&
                        (original == p || adapt::family(*this, link.origin, original->action, p->action)) &&
                        adapt::compatible(*original, *p, link.cursor));
                    suffix.emplace(*p);
                    adapt::trim(*suffix, timeline, link);
                    p = &*suffix;
                }
                require(r.key.due == permit->request.key.due + 1 + unsigned(bool(order)) &&
                    r.key.due + duration(*p) < link.end);
            } else require(link.kind == adapt::Kind::review && link.reason == adapt::Reason::priority &&
                original != p && r.key.due == permit->request.key.due + 1);
        }
        i6::Work initiative;
        for (auto edge : r.causes) {
            const auto *decision = timeline.find(edge.id);
            if (edge.kind == CauseKind::requires_success) continue;
            const auto *wake = std::get_if<AgendaDecisionWake>(&decision->request.payload);
            require(edge.kind == CauseKind::association && decision->request.key.due < r.key.due);
            if (decision == permit) {
                require(permit);
            } else if (wake) {
                require(!initiative && (!wake->requested_action || wake->requested_action == p->action) &&
                        decision->receipt.state == TimedState::no_change);
            } else {
                const auto work = i6::work(timeline, decision);
                const auto* plan = i6::get<i6::Plan>(work.plan);
                const auto* project = plan ? timeline.find(plan->project) : nullptr;
                const auto* open = i6::get<i6::Open>(project);
                require(b.initiative_rules && work && open && project->request.actor == r.actor &&
                    project->receipt.state == TimedState::accepted && work.node < plan->nodes.size() &&
                    plan->nodes[work.node].definition == p->action && plan->nodes[work.node].actor == r.actor.value() &&
                    (!initiative || (initiative.plan == work.plan && initiative.anchor == work.anchor &&
                        initiative.proposal == work.proposal)) && r.key.due + duration(*p) < open->end);
                if (const auto* offer = i6::get<i6::Proposal>(work.proposal)) {
                    require(decision->request.actor == r.actor || decision->request.actor.value() == offer->participant);
                    require(r.key.due >= offer->begin && r.key.due + duration(*p) < offer->end);
                } else require(p->contact == Contact::individual && decision->request.actor == r.actor);
                initiative = work;
            }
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
        if (initiative) require(r.causes.size() == members.size() &&
            members.size() == (initiative.proposal ? 2 : 1));
        compile(*p, state().profile.campaign, id, r.key.due, r.actor, members, r.causes, plan,
                std::span{roles}.first(count), permit || bool(initiative));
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
