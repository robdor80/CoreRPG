#include "adaptation_internal.hpp"
#include "initiative_agenda.hpp"
#include "agenda_internal.hpp"
#include "organization_internal.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <corerpg/organization.hpp>

namespace corerpg::psych {
using namespace detail;
using namespace organization;

namespace detail::organizational {
using Op = organization::Operation;
using OrgPermission = organization::Permission;
constexpr U permissions = 31;
constexpr unsigned max_depth = 16;

const Unit *unit(const Rules &rules, EntityId id) noexcept {
    const auto at = std::ranges::lower_bound(rules.units, id, {}, &Unit::id);
    return at != rules.units.end() && at->id == id ? &*at : nullptr;
}
const Post *post(const Rules &rules, EntityId id) noexcept {
    const auto at = std::ranges::lower_bound(rules.posts, id, {}, &Post::id);
    return at != rules.posts.end() && at->id == id ? &*at : nullptr;
}
bool inside(const Rules &rules, EntityId child, EntityId ancestor) noexcept {
    for (unsigned depth = 0; child.is_valid() && depth < max_depth; ++depth) {
        if (child == ancestor) return true;
        const auto *node = unit(rules, child);
        if (!node) return false;
        child = node->parent;
    }
    return false;
}
bool during(CommitmentWindow w, U tick) noexcept { return w.begin <= tick && tick < w.end; }
bool active(const WorldState &world, EntityId person) noexcept {
    const auto profile = typed::TypedState::entity(world, person);
    return profile && profile->lifecycle == typed::Lifecycle::active;
}
auto relationship(EntityId a, EntityId b, EntityId unit) noexcept {
    return a < b ? std::tuple{a, b, unit} : std::tuple{b, a, unit};
}
const Act *act_of(const AgendaRecord *r) noexcept {
    const auto *payload = r ? std::get_if<Payload>(&r->request.payload) : nullptr;
    return payload ? &payload->act() : nullptr;
}
const Act *accepted(const Timeline &t, U id, Op op) noexcept {
    const auto *r = t.find(id);
    const auto *a = act_of(r);
    return a && a->operation == op && r->receipt.state == TimedState::accepted ? a : nullptr;
}
bool eligible_category(U category, U maximum) noexcept { return category && category <= maximum; }

bool shape(const Act &a, U tick) noexcept {
    enum Field { subject = 1, target = 2, basis = 4, grant = 8, value = 16, window = 32 };
    unsigned required = 0;
    unsigned allowed = 0;
    switch (a.operation) {
    case Op::affiliate: required = subject | value; allowed = required | grant; break;
    case Op::delegate: required = subject | value | window; allowed = required | target | grant; break;
    case Op::revoke: required = basis; allowed = required | grant; break;
    case Op::order: required = subject | value | window; allowed = required | grant; break;
    case Op::request: required = subject | value | window; allowed = required; break;
    case Op::request_production: required = subject | target | value | window; allowed = required; break;
    case Op::authorize_production: required = basis | window; allowed = required | grant; break;
    case Op::review_experiment: required = basis; allowed = required | grant; break;
    case Op::authorize: required = basis; allowed = required | grant; break;
    case Op::appoint: required = subject | window; allowed = required | grant; break;
    case Op::release: required = basis; allowed = required | grant; break;
    case Op::review: required = window; allowed = required | grant | value; break;
    case Op::absence: required = subject | value | window; allowed = required | grant; break;
    case Op::return_to_duty: required = subject | basis; allowed = required | grant; break;
    case Op::assess: required = subject | basis | value; allowed = required | grant; break;
    case Op::certify: required = subject | basis | value; allowed = required | grant | window; break;
    case Op::revoke_certificate: required = subject | basis | value; allowed = required | grant; break;
    case Op::seek_promotion: required = value; allowed = required | window; break;
    case Op::decide_promotion: required = basis | value; allowed = required | window | grant; break;
    case Op::declare_relationship: required = subject | value; allowed = required | basis; break;
    case Op::consent: required = basis | value; allowed = required; break;
    case Op::register_relationship: required = basis; allowed = required | grant; break;
    case Op::end_registration: required = basis; allowed = required | grant; break;
    case Op::resolve_conflict: required = basis | subject; allowed = required | grant; break;
    case Op::resume_work: required = basis | subject | value | window; allowed = required | grant; break;
    case Op::require_declaration: required = subject | window; allowed = required | grant; break;
    case Op::audit_unit:
    case Op::audit_staff: allowed = grant | value; break;
    case Op::correct_staff: required = basis | subject | window | value; allowed = required | grant; break;
    case Op::publish_course: required = basis | window | value; allowed = required | grant; break;
    case Op::consider_course:
    case Op::apply_course: required = allowed = basis; break;
    case Op::resolve_course: required = basis; allowed = required | grant; break;
    case Op::select_course: required = basis | subject | value | window; allowed = required | grant; break;
    case Op::supervised_work:
    case Op::run_course: required = basis | subject | target | value | window; allowed = required | grant; break;
    case Op::evaluate_course: required = basis; allowed = required | grant; break;
    case Op::close_shortage: required = basis; allowed = required | value | grant; break;
    case Op::defer_secondary:
    case Op::redeploy_staff:
    case Op::emergency_coverage: required = basis | subject | target | window; allowed = required | grant; break;
    case Op::escalate_staff:
    case Op::contingency: required = basis | value; allowed = required | grant; break;
    }
    const unsigned present = (a.subject.is_valid() ? subject : 0) | (a.target.is_valid() ? target : 0) |
        (a.basis ? basis : 0) | (a.grant ? grant : 0) | (a.value ? value : 0) |
        (a.window.end || a.window.begin ? window : 0);
    return (required || a.operation == Op::audit_unit || a.operation == Op::audit_staff) &&
        (present & required) == required && !(present & ~allowed) &&
        (!(present & window) || (a.window.begin >= tick && a.window.begin < a.window.end));
}

Duty duty(const Timeline &t, U id) noexcept {
    const auto *r = t.find(id);
    const auto *a = act_of(r);
    if (!a) return {};
    if (a->operation == Op::review) return {EntityId{r->receipt.intervention}, id, a->window};
    if (a->operation == Op::decide_promotion) {
        const auto *application = t.find(a->basis);
        return {application->request.actor, id, a->window};
    }
    return {a->subject, id, a->window};
}
bool reciprocal(const WorldState &world, RelationKind kind, EntityId first, EntityId second) noexcept {
    return kind.is_valid() && world.has_relation({first, kind, second}) &&
        world.has_relation({second, kind, first});
}
bool qualified(const Timeline &t, const Organization &state, EntityId person, const Post &p, U tick) noexcept {
    if (!p.qualification) return true;
    const auto id = get(state.credentials, Organization::Certification{person, p.unit, p.qualification});
    const auto *certificate = accepted(t, id, Op::certify);
    return (certificate && (!certificate->window.end || during(certificate->window, tick))) ||
        (accepted(t, id, Op::evaluate_course) && t.find(id)->receipt.intervention == 1);
}
bool affiliated(const WorldState &world, const Rules &rules, const Organization &state,
                EntityId person, EntityId where) noexcept {
    const auto *node = unit(rules, where);
    for (unsigned i = 0; node && i < max_depth; ++i, node = unit(rules, node->parent)) {
        const auto *affiliation = state.affiliates.get({person, node->id});
        if (affiliation) return *affiliation != 0;
        if (node->steward == person || (rules.affiliation.is_valid() &&
            world.has_relation({person, rules.affiliation, node->id}))) return true;
    }
    return false;
}
} // namespace detail::organizational
using namespace detail::organizational;

void detail::describe_organizations(Bytes &out, const Policy &policy) {
    if (!policy.organization_rules) return;
    const auto &r = *policy.organization_rules;
    require(r.version && !r.manifest.empty() && r.manifest.size() <= 65536 && r.policy &&
        r.units.size() <= typed::StateLimits::max_entities && r.posts.size() <= typed::StateLimits::max_entities &&
        r.categories <= UINT32_MAX);
    put(out, r.version, 4);
    put(out, r.manifest.size(), 4);
    out.insert(out.end(), r.manifest.begin(), r.manifest.end());
    put(out, r.affiliation.value(), 8);
    put(out, r.relationship.value(), 8);
    put(out, r.categories, 4);
    put(out, r.relationship_types, 8);
    put(out, r.mutual_declaration, 1);
    put(out, r.avoid_supervision, 1);
    put(out, r.units.size(), 4);
    EntityId last;
    for (const auto &u : r.units) {
        require(last < u.id && u.steward.is_valid());
        last = u.id;
        EntityId cursor = u.parent;
        for (unsigned depth = 1; cursor.is_valid(); ++depth) {
            require(depth < max_depth && cursor != u.id);
            const auto *parent = unit(r, cursor);
            require(parent != nullptr);
            cursor = parent->parent;
        }
        put(out, u.id.value(), 8);
        put(out, u.parent.value(), 8);
        put(out, u.steward.value(), 8);
    }
    put(out, r.posts.size(), 4);
    last = {};
    for (const auto &p : r.posts) {
        require(last < p.id && !unit(r, p.id) && unit(r, p.unit) && !(p.powers & ~permissions) &&
            (!p.category || eligible_category(p.category, r.categories)) && p.capacity.size() <= 64 &&
            (p.capacity.empty() == (p.minimum_capacity == 0)) && p.minimum_capacity <= 1000 &&
            p.candidates.size() <= 64 && p.team_posts.size() < autonomy::max_candidates &&
            std::ranges::is_sorted(p.candidates) && std::ranges::is_sorted(p.team_posts) &&
            std::ranges::adjacent_find(p.candidates) == p.candidates.end() &&
            std::ranges::adjacent_find(p.team_posts) == p.team_posts.end());
        last = p.id;
        if (p.action) {
            require(policy.autonomy_rules.has_value());
            const auto &methods = policy.autonomy_rules->procedures;
            const auto method = std::ranges::find(methods, p.action, &autonomy::Procedure::action);
            require(method != methods.end() && p.team_posts.size() < method->participants &&
                (method->contact == autonomy::Contact::individual) == p.team_posts.empty());
        } else require(p.team_posts.empty());
        put(out, p.id.value(), 8);
        put(out, p.unit.value(), 8);
        put(out, p.qualification, 8);
        put(out, p.powers, 8);
        put(out, p.category, 4);
        put(out, p.action, 4);
        put(out, p.minimum_capacity, 2);
        put(out, p.credit_stages, 1);
        put(out, p.automatic_work, 1);
        put(out, p.automatic_promotion, 1);
        require((!p.automatic_work || p.action) && (!p.automatic_promotion || p.category));
        put(out, p.capacity.size(), 1);
        for (const auto ch : p.capacity) put(out, static_cast<unsigned char>(ch), 1);
        put(out, p.candidates.size(), 1);
        for (const auto id : p.candidates) {
            require(id.is_valid());
            put(out, id.value(), 8);
        }
        put(out, p.team_posts.size(), 1);
        for (const auto id : p.team_posts) {
            const auto *other = post(r, id);
            require(other && p.id != id && other->unit == p.unit);
            put(out, id.value(), 8);
        }
    }
    describe_continuity(out, policy);
}

bool Root::has_organization_authority(const Block &b, const Organization &state, EntityId actor,
                                      EntityId where, OrgPermission power, U grant, U tick, EntityId target,
                                      bool inherited) const {
    const auto &rules = *b.policy->organization_rules;
    // The seal records lifecycle at the cut. For earlier acts the pack
    // attests historical policy, and authority still follows the I3 prefix.
    if (!actor.is_valid() || !unit(rules, where) || (!inherited && !capable(actor))) return false;
    const auto mask = static_cast<U>(power);
    if (rules.avoid_supervision && target.is_valid() && actor != target &&
        (power == OrgPermission::command || power == OrgPermission::career)) {
        auto scope = unit(rules, where);
        for (unsigned depth = 0; scope && depth < max_depth; ++depth, scope = unit(rules, scope->parent))
            if (get(state.relationships, relationship(actor, target, scope->id))) return false;
    }
    for (unsigned depth = 0; grant && depth < max_depth; ++depth) {
        if (seal) {
            if (!ledger.owns(actor.value(), grant) || ledger.invalid.get(grant))
                return false;
            if (const auto* dependency = ledger.permissions.get(grant)) {
                const auto* live = ledger.live.get(dependency->key);
                if (!live || *live != dependency->interval ||
                    !ledger.capable(dependency->key.low) || !ledger.capable(dependency->key.high))
                    return false;
            }
        }
        const auto *entry = timeline.find(grant);
        const auto *a = accepted(timeline, grant, Op::delegate);
        if (!a || a->subject != actor || !inside(rules, where, a->scope) || !(a->value & mask) ||
            !during(a->window, tick) || get(state.closed, grant) || (a->target.is_valid() && a->target != target))
            return false;
        actor = entry->request.actor;
        if (!inherited && !capable(actor)) return false;
        grant = a->grant;
    }
    if (grant) return false;
    auto ancestor = unit(rules, where);
    for (unsigned depth = 0; ancestor && depth < max_depth; ++depth, ancestor = unit(rules, ancestor->parent))
        if (ancestor->steward == actor) return true;
    const auto current = duty(timeline, get(state.duties, actor));
    const auto *source = act_of(timeline.find(current.event));
    const auto *p = source ? post(rules, source->scope) : nullptr;
    return p && (p->powers & mask) && inside(rules, where, p->unit) && during(current.window, tick) &&
        get(state.coverage, p->id) == current.event && qualified(timeline, state, actor, *p, tick) &&
        !during(duty(timeline, get(state.absences, actor)).window, tick);
}

bool Root::organization_available(const Block &b, EntityId actor, const Post &p, U tick, bool check_busy) const {
    if (!active(world, actor) || !affiliated(world, *b.policy->organization_rules, organization, actor, p.unit) ||
        !qualified(timeline, organization, actor, p, tick) ||
        during(duty(timeline, get(organization.absences, actor)).window, tick) || (check_busy && busy(actor)))
        return false;
    if (!development_action_allowed(actor, p.action, tick)) return false;
    if (p.capacity.empty()) return true;
    const auto capacity = task_capacity(b, world, timeline, actor, p.capacity, tick, this, bool(adaptation));
    return capacity && capacity->score >= p.minimum_capacity;
}

std::optional<U> Root::organization_transition(const Block &b, Organization &state, const AgendaRequest &request,
                                                std::optional<U> replay, bool inherited, const Campaign *live) const {
    const auto &rules = *b.policy->organization_rules;
    const auto &a = std::get<Payload>(request.payload).act();
    const auto tick = request.key.due;
    const auto id = request.key.id;
    const auto actor = request.actor;
    const auto *position = post(rules, a.scope);
    const auto where = position ? position->unit : a.scope;
    const auto *defer = act_of(timeline.find(get(state.deferred_posts, a.scope)));
    if (!shape(a, tick) || !unit(rules, where) || unit(rules, actor) || post(rules, actor) ||
        (defer && during(defer->window, tick) &&
            (a.operation == Op::order || a.operation == Op::authorize || a.operation == Op::resume_work)) ||
        (!replay && (!active(world, actor) || !rules.policy(world, actor, a, tick))))
        return {};
    const auto can = [&](OrgPermission power, EntityId person = {}) {
        return has_organization_authority(b, organization, actor, where, power, a.grant, tick, person, inherited);
    };
    const auto known = [&](U event, Op op) -> const Act * {
        const auto *prior = timeline.find(event);
        return prior && prior->request.key < request.key ? accepted(timeline, event, op) : nullptr;
    };
    const auto close = [&](U prior) { state.closed.put(prior, id); };
    const auto enrolled = [&](EntityId person) {
        return !unit(rules, person) && !post(rules, person) &&
            (replay || (active(world, person) && affiliated(world, rules, state, person, where)));
    };
    const auto available = [&](EntityId person, const Post &p, U end, bool check_busy = false) {
        if (!person.is_valid() || !enrolled(person) || !qualified(timeline, state, person, p, end - 1) ||
            during(duty(timeline, get(state.absences, person)).window, tick) ||
            (!replay && ((check_busy && busy(person)) ||
                !organization_available(b, person, p, tick, false)))) return false;
        // Filter candidates before I3 ranks them. A credential is necessary
        // but cannot stand in for the entrant's own knowledge or permission.
        if (live && adaptation && p.automatic_work && p.team_posts.empty() &&
            (a.operation == Op::review || a.operation == Op::resume_work)) {
            const auto& ai = *b.policy->autonomy_rules;
            if (player_controlled(person)) return false;
            const auto job = get(state.jobs, get(state.orders, p.id));
            const auto* progress = timeline.commitment(job);
            const auto* prior = adapt::procedure(*b.policy, timeline.find(job));
            const auto permitted = [&](const autonomy::Procedure& candidate) {
                const auto view = live->project_decision(person, candidate.action);
                if (view.count != 1 || tick < view.candidates[0].begin || tick >= view.candidates[0].end)
                    return false;
                auto option = view.candidates[0];
                if (progress && progress->participant == person && a.operation == Op::review)
                    option.gates.commitments = true;
                if (!option.gates.allow() || !ai.permit(world, person, option.key, tick)) return false;
                const auto it = occupations.find(person);
                auto place = it == occupations.end() ? EntityId{} : it->second.location;
                if (!place.is_valid() && ai.initial_site) place = ai.initial_site(person);
                return !candidate.site.is_valid() || place == (candidate.transit ? candidate.origin : candidate.site);
            };
            const auto matches = [&](const autonomy::Procedure& candidate) {
                if (a.operation == Op::resume_work) return candidate.action == a.value && permitted(candidate);
                if (!prior || !progress || progress->state == CommitmentState::completed ||
                    progress->cursor < unsigned(bool(prior->transit))) return candidate.action == p.action && permitted(candidate);
                const auto offset = progress->cursor - unsigned(bool(prior->transit));
                return offset < prior->stages.size() && !candidate.transit && !candidate.automated &&
                    candidate.site == prior->site && candidate.equipment == prior->equipment &&
                    candidate.recipe_version == prior->recipe_version && candidate.pattern == prior->pattern &&
                    candidate.contact == prior->contact && candidate.participants == prior->participants &&
                    std::ranges::equal(candidate.stages, std::span{prior->stages}.subspan(offset)) && permitted(candidate);
            };
            if (!std::ranges::any_of(ai.procedures, matches)) return false;
        }
        const auto prior = duty(timeline, get(state.duties, person));
        const auto *source = act_of(timeline.find(prior.event));
        return !during(prior.window, tick) || !source || source->scope == p.id ||
            get(state.coverage, source->scope) != prior.event;
    };
    const auto appointment_available = [&](EntityId person, const Post &p, U end) {
        const auto existing = duty(timeline, get(state.nominal, person));
        const auto *held = act_of(timeline.find(existing.event));
        return available(person, p, end) && (!during(existing.window, tick) || !held ||
            held->scope == p.id || get(state.appointments, held->scope) != existing.event);
    };
    if (a.operation >= Op::request_production) {
        if (position || b.policy->production_manifest.empty()) return {};
        if (a.operation == Op::request_production) {
            if ((!enrolled(actor) && !can(OrgPermission::command)) || a.window.begin != tick) return {};
            const auto &methods = b.policy->autonomy_rules->procedures;
            const auto recipe = std::ranges::find(methods, a.value, &autonomy::Procedure::action);
            if (recipe == methods.end() || !recipe->automated || recipe->site != a.target ||
                !std::ranges::any_of(recipe->stages, [&](const auto &stage) {
                    return std::ranges::any_of(stage.materials, [&](const auto &line) {
                        return line.stock == a.subject && !line.input;
                    });
                })) return {};
            if (!replay) {
                if (!b.policy->visible(world, actor, a.subject, Purpose::inspection)) return {};
                const auto balance = timeline.stock(world, a.subject);
                if (!balance || (recipe->reorder_below && balance->available() >= recipe->reorder_below))
                    return {};
            }
            return 0;
        }
        if (a.operation == Op::authorize_production) {
            const auto *need = known(a.basis, Op::request_production);
            if (!need || need->scope != where || !can(OrgPermission::command, need->target) ||
                a.window.begin != tick || !during(need->window, tick) || a.window.end > need->window.end ||
                !std::ranges::any_of(request.causes, [&](const auto &cause) {
                    return cause.id == a.basis && cause.kind == CauseKind::requires_success;
                })) return {};
            return 0;
        }
        const auto *checkpoint = timeline.find(a.basis);
        const auto *step = checkpoint ? std::get_if<AgendaCommitmentStep>(&checkpoint->request.payload) : nullptr;
        if (!step || !step->batch() || !step->batch()->trial.measurement.is_valid() ||
            checkpoint->receipt.state != TimedState::accepted || checkpoint->request.key >= request.key ||
            get(state.closed, a.basis)) return {};
        const auto *proposal = timeline.find(step->operation.commitment);
        bool same_unit = std::ranges::any_of(proposal->request.causes, [&](const auto &cause) {
            const auto *order = act_of(timeline.find(cause.id));
            if (!order || cause.kind != CauseKind::requires_success) return false;
            if (order->operation == Op::authorize_production) return order->scope == where;
            if (order->operation != Op::order && order->operation != Op::authorize &&
                order->operation != Op::resume_work) return false;
            const auto *seat = post(rules, order->scope);
            return seat && seat->unit == where;
        });
        if (!same_unit && b.initiative_rules) {
            namespace i6 = corerpg::detail::i6;
            for (const auto& edge : proposal->request.causes) {
                const auto work = i6::work(timeline, timeline.find(edge.id));
                const auto* hypothesis = i6::get<i6::Hypothesis>(work.hypothesis);
                const auto* open = hypothesis ? i6::get<i6::Open>(timeline.find(hypothesis->project)) : nullptr;
                if (open && open->scope == where.value() &&
                    std::ranges::none_of(proposal->request.causes, [&](const auto& participant) {
                        return timeline.find(participant.id)->request.actor == actor;
                    })) same_unit = true;
            }
        }
        if (!same_unit || !can(OrgPermission::command, checkpoint->request.actor)) return {};
        close(a.basis);
        return checkpoint->receipt.intervention;
    }
    if (a.operation >= Op::audit_unit)
        return continuity_transition(b, state, request, replay, inherited);
    switch (a.operation) {
    case Op::affiliate:
        if (position || a.value > 2 || !can(OrgPermission::staffing, a.subject)) return {};
        state.affiliates.put({a.subject, where}, a.value == 1 ? id : 0);
        break;
    case Op::delegate: {
        if (position || a.subject == actor || (a.value & ~permissions)) return {};
        for (U bit = 1; bit <= permissions; bit <<= 1)
            if ((a.value & bit) && !can(static_cast<OrgPermission>(bit), a.target)) return {};
        // This walk also prevents delegating back to an ancestor in the grant chain.
        for (U grant = a.grant; grant;) {
            const auto *prior = known(grant, Op::delegate);
            if (!prior || timeline.find(grant)->request.actor == a.subject ||
                a.window.end > prior->window.end || (prior->target.is_valid() && prior->target != a.target)) return {};
            grant = prior->grant;
        }
        break;
    }
    case Op::revoke: {
        const auto *prior = known(a.basis, Op::delegate);
        if (!prior || prior->scope != where || get(state.closed, a.basis)) return {};
        if (timeline.find(a.basis)->request.actor != actor) {
            for (U bit = 1; bit <= permissions; bit <<= 1)
                if ((prior->value & bit) && !can(static_cast<OrgPermission>(bit), prior->target)) return {};
        }
        close(a.basis);
        break;
    }
    case Op::appoint: {
        const auto nominal = get(state.appointments, a.scope);
        if (!position || a.window.begin != tick || !can(OrgPermission::staffing, a.subject) ||
            (nominal && duty(timeline, nominal).window.end > tick) ||
            !appointment_available(a.subject, *position, a.window.end)) return {};
        state.appointments.put(a.scope, id);
        state.nominal.put(a.subject, id);
        const Organization::ScopeKey career{a.subject, where};
        if (!state.careers.get(career)) state.careers.put(career, Career{tick});
        break;
    }
    case Op::release:
        if (!position || get(state.appointments, a.scope) != a.basis ||
            !can(OrgPermission::staffing, duty(timeline, a.basis).person)) return {};
        state.appointments.erase(a.scope);
        state.coverage.erase(a.scope);
        break;
    case Op::review: {
        if (!position || a.window.begin != tick || !can(OrgPermission::staffing)) return {};
        const auto current = duty(timeline, get(state.coverage, a.scope));
        const auto titular = duty(timeline, get(state.appointments, a.scope));
        EntityId selected;
        const bool titular_eligible = during(titular.window, tick) && titular.window.end >= a.window.end &&
            available(titular.person, *position, a.window.end, true) &&
            (!continuity_for(rules, a.scope) || !absent_during(timeline, state, titular.person, a.window));
        const bool same = during(current.window, tick) && available(current.person, *position, a.window.end) &&
            (!continuity_for(rules, a.scope) || !absent_during(timeline, state, current.person, a.window)) &&
            (!titular_eligible || current.person == titular.person);
        if (!replay && same && !a.value) return {};
        if (replay) {
            selected = EntityId{*replay};
            if (selected.is_valid() && (!available(selected, *position, a.window.end) ||
                (selected != titular.person && !std::ranges::binary_search(position->candidates, selected)))) return {};
        } else if (same) selected = current.person;
        else if (titular_eligible) selected = titular.person;
        else {
            const auto *continuity = continuity_for(rules, a.scope);
            auto best = std::numeric_limits<std::int32_t>::min();
            for (const auto candidate : position->candidates) {
                if (!available(candidate, *position, a.window.end, true) ||
                    (continuity && (absent_during(timeline, state, candidate, a.window) ||
                     conflicting_duty(timeline, state, candidate, position->id, a.window)))) continue;
                if (!continuity) { selected = candidate; break; }
                const auto score = candidate_score(*this, actor, *position, *continuity, candidate, tick);
                if (!selected.is_valid() || score > best) { selected = candidate; best = score; }
            }
        }
        state.coverage.put(a.scope, id);
        if (selected.is_valid()) state.duties.put(selected, id);
        return selected.value();
    }
    case Op::absence:
        if (position || a.value > static_cast<U>(Absence::unexpected) || !enrolled(a.subject) ||
            (actor != a.subject && !can(OrgPermission::staffing, a.subject)) ||
            duty(timeline, get(state.absences, a.subject)).window.end > tick) return {};
        state.absences.put(a.subject, id);
        break;
    case Op::return_to_duty:
        if (position || get(state.absences, a.subject) != a.basis ||
            (actor != a.subject && !can(OrgPermission::staffing, a.subject))) return {};
        state.absences.erase(a.subject);
        break;
    case Op::resume_work: {
        const auto *prior = timeline.find(a.basis);
        const auto *warrant = act_of(prior);
        if (!position || !position->action || !warrant || prior->receipt.state != TimedState::accepted ||
            prior->request.key >= request.key || warrant->scope != a.scope ||
            get(state.closed, a.basis) || !can(OrgPermission::command, a.subject) ||
            a.window.begin != tick || !available(a.subject, *position, a.window.end) ||
            duty(timeline, get(state.coverage, a.scope)).person != a.subject) return {};
        const auto job = get(state.jobs, a.basis);
        const auto *prefix = job ? timeline.commitment(job) : nullptr;
        if (!prefix || prefix->state <= CommitmentState::completed ||
            timeline.find(prefix->continuation)->request.key >= request.key) return {};
        const auto &proposal = std::get<AgendaCommitmentStep>(timeline.find(job)->request.payload);
        const auto *method = detail::method(*b.policy, proposal.operation.provenance);
        const auto &methods = b.policy->autonomy_rules->procedures;
        const auto continuation = std::ranges::find(methods, a.value, &autonomy::Procedure::action);
        if (!method || continuation == methods.end() || continuation->transit ||
            continuation->recipe_version != method->recipe_version || continuation->pattern != method->pattern ||
            prefix->cursor < unsigned(method->transit != 0) || prefix->cursor >= prefix->stages ||
            continuation->site != method->site || continuation->equipment != method->equipment ||
            continuation->contact != method->contact || continuation->participants != method->participants ||
            !std::ranges::equal(continuation->stages,
                std::span{method->stages}.subspan(prefix->cursor - unsigned(method->transit != 0)))) return {};
        close(a.basis);
        state.orders.put(a.scope, id);
        break;
    }
    case Op::order:
    case Op::request:
    case Op::authorize: {
        const auto *instruction = a.operation == Op::authorize ? known(a.basis, Op::request) : &a;
        if (!position || !position->action || !instruction || instruction->scope != a.scope ||
            instruction->value != position->action || tick >= instruction->window.end ||
            (a.operation != Op::request && tick < instruction->window.begin) ||
            !available(instruction->subject, *position, instruction->window.end)) return {};
        if (a.operation == Op::request) {
            if (actor != instruction->subject) return {};
        } else {
            if (!can(OrgPermission::command, instruction->subject) ||
                duty(timeline, get(state.coverage, a.scope)).person != instruction->subject) return {};
            const auto *prior = act_of(timeline.find(get(state.orders, a.scope)));
            if (prior && prior->operation == Op::authorize)
                prior = accepted(timeline, prior->basis, Op::request);
            if (prior && tick < prior->window.end) return {};
            if (a.operation == Op::authorize) {
                if (get(state.closed, a.basis)) return {};
                close(a.basis);
            }
            state.orders.put(a.scope, id);
        }
        break;
    }
    case Op::assess: {
        const auto *event = timeline.find(a.basis);
        const auto *credit = b.receipts.get({a.basis, a.subject});
        if (position || !can(OrgPermission::credentials, a.subject) || !event || event->request.key >= request.key ||
            event->receipt.state != TimedState::accepted ||
            !std::ranges::binary_search(audience(event->request), a.subject) ||
            !credit || (credit->outcome != Outcome::applied && credit->outcome != Outcome::unchanged)) return {};
        const auto key = std::pair{a.basis, a.subject};
        const auto already = get(state.credentials, Organization::Certification{a.subject, {}, a.basis});
        if (already) return {};
        state.credentials.put({key.second, {}, key.first}, id);
        const Organization::ScopeKey career_key{a.subject, where};
        const auto *prior = state.careers.get(career_key);
        Career career = prior ? *prior : Career{};
        ++career.experience;
        career.evaluation = a.value;
        state.careers.put(career_key, career);
        break;
    }
    case Op::certify: {
        const auto *assessment = known(a.basis, Op::assess);
        if (position || !can(OrgPermission::credentials, a.subject) || !assessment ||
            assessment->subject != a.subject || assessment->scope != where)
            return {};
        state.credentials.put({a.subject, where, a.value}, id);
        break;
    }
    case Op::revoke_certificate: {
        const Organization::Certification key{a.subject, where, a.value};
        if (position || !can(OrgPermission::credentials, a.subject) || get(state.credentials, key) != a.basis) return {};
        state.credentials.erase(key);
        break;
    }
    case Op::seek_promotion:
        if (!position || position->category != a.value || !enrolled(actor)) return {};
        break;
    case Op::decide_promotion: {
        const auto *application = known(a.basis, Op::seek_promotion);
        if (!position || !application || application->scope != a.scope || get(state.closed, a.basis) || a.value > 2)
            return {};
        const auto person = timeline.find(a.basis)->request.actor;
        if (!can(OrgPermission::career, person)) return {};
        if (a.value == 1) {
            const Organization::ScopeKey key{person, where};
            const auto *prior = state.careers.get(key);
            const auto nominal = get(state.appointments, a.scope);
            if (!a.window.end || a.window.begin != tick || !prior || !prior->experience ||
                position->category <= prior->category || (nominal && duty(timeline, nominal).window.end > tick) ||
                !appointment_available(person, *position, a.window.end)) return {};
            auto updated = *prior;
            updated.category = position->category;
            if (!updated.since) updated.since = tick;
            state.careers.put(key, updated);
            state.appointments.put(a.scope, id);
            state.nominal.put(person, id);
        } else if (a.window.end) return {};
        close(a.basis);
        break;
    }
    case Op::require_declaration:
        if (position || !enrolled(a.subject) || !can(OrgPermission::registry, a.subject)) return {};
        break;
    case Op::declare_relationship:
        if (position || a.value > rules.relationship_types || actor == a.subject || !enrolled(actor) ||
            (!replay && !reciprocal(world, rules.relationship, actor, a.subject))) return {};
        if (a.basis) {
            const auto *requirement = known(a.basis, Op::require_declaration);
            if (!requirement || requirement->scope != where || requirement->subject != actor ||
                !during(requirement->window, tick) || get(state.closed, a.basis)) return {};
            close(a.basis);
        }
        break;
    case Op::consent: {
        const auto *declaration = known(a.basis, Op::declare_relationship);
        if (position || !declaration || declaration->scope != where || declaration->subject != actor ||
            a.value > 2 || get(state.closed, a.basis)) return {};
        state.consent.put(a.basis, a.value == 1 ? id : 0);
        break;
    }
    case Op::register_relationship: {
        const auto *declaration = known(a.basis, Op::declare_relationship);
        if (position || !declaration || declaration->scope != where || get(state.closed, a.basis) ||
            !can(OrgPermission::registry) || (rules.mutual_declaration && !get(state.consent, a.basis))) return {};
        const auto first = timeline.find(a.basis)->request.actor;
        const auto key = relationship(first, declaration->subject, where);
        if (get(state.relationships, key) ||
            (!replay && !reciprocal(world, rules.relationship, first, declaration->subject))) return {};
        state.relationships.put(key, id);
        // Keep history discoverable by its parties even after a later end.
        // Index only IDs, bounded by the validated unit ancestry.
        const auto expose = [&](EntityId reader) {
            Index<U, bool> ids;
            if (const auto* current = state.registry_documents.get(reader)) ids = *current;
            ids.put(id, true);
            state.registry_documents.put(reader, ids);
        };
        expose(first);
        expose(declaration->subject);
        for (auto scope = unit(rules, where); scope; scope = unit(rules, scope->parent)) {
            expose(scope->id);
            expose(scope->steward);
        }
        close(a.basis);
        break;
    }
    case Op::end_registration:
    case Op::resolve_conflict: {
        const auto *registration = known(a.basis, Op::register_relationship);
        const auto *declaration = registration ? known(registration->basis, Op::declare_relationship) : nullptr;
        if (!declaration) return {};
        const auto first = timeline.find(registration->basis)->request.actor;
        const auto second = declaration->subject;
        const auto key = relationship(first, second, registration->scope);
        if (get(state.relationships, key) != a.basis || !inside(rules, where, registration->scope)) return {};
        if (a.operation == Op::end_registration) {
            if (position || (actor != first && actor != second && !can(OrgPermission::registry))) return {};
            state.relationships.erase(key);
            close(a.basis);
        } else {
            if (!position || !rules.avoid_supervision || !can(OrgPermission::staffing, a.subject) ||
                (a.subject != first && a.subject != second) || (!position->powers && !position->action) ||
                duty(timeline, get(state.appointments, a.scope)).person != a.subject) return {};
            const auto other = a.subject == first ? second : first;
            if (!has_organization_authority(b, organization, other, where, OrgPermission::command, 0, tick,
                                            {}, inherited) &&
                !has_organization_authority(b, organization, a.subject, where, OrgPermission::command, 0, tick,
                                            {}, inherited)) return {};
            state.appointments.erase(a.scope);
            state.coverage.erase(a.scope);
        }
        break;
    }
    default: return {};
    }
    return 0;
}

std::optional<U> Root::prepare_organization(const Block &b, Organization &staged, bonds::Ledger &permissions,
                                            const AgendaRequest &request, std::optional<U> replay,
                                            bool inherited, const Campaign *live) const {
    // Authority is resolved against this root's prefix. In particular a
    // revocation can use the grant it is about to remove from the directory.
    const auto value = organization_transition(b, staged, request, replay, inherited, live);
    if (!value || (replay && *value != *replay) ||
        (seal && !registry(permissions, b, request, inherited, replay.has_value())))
        return {};
    return value;
}

void detail::Root::rebuild_organization(const Block &b, std::vector<const AgendaRecord*>* vital_prefixes) {
    if (!b.policy->organization_rules && !seal) return;
    if (b.policy->organization_rules) {
        const auto &rules = *b.policy->organization_rules;
        for (const auto &u : rules.units)
            require(typed::TypedState::entity(world, u.id).has_value() &&
                    typed::TypedState::entity(world, u.steward).has_value() &&
                    !unit(rules, u.steward) && !post(rules, u.steward));
        for (const auto &p : rules.posts) {
            require(typed::TypedState::entity(world, p.id).has_value());
            for (auto person : p.candidates)
                require(typed::TypedState::entity(world, person).has_value() &&
                        !unit(rules, person) && !post(rules, person));
        }
        for (const auto &c : rules.continuity) {
            for (auto actor : {c.supervisor, c.responsible, c.instructor})
                require(typed::TypedState::entity(world, actor).has_value());
            if (c.emergency_supervisor.is_valid())
                require(typed::TypedState::entity(world, c.emergency_supervisor).has_value());
        }
    }
    U ordinal{}, charged{}, admitted{}, last_control{};
    std::size_t next_cut{};
    const auto source_reserve_bytes = source_reserve();
    std::size_t direct_pos{};
    U replay_revision = seal ? seal->revision : 0, replay_tick = seal ? seal->tick : 0;
    U previous_entity = seal ? seal->entities : 0, previous_anchors = 0;
    U previous_group_end = replay_revision;
    U sealed_crossings = seal ? seal->vital_anchors.size() : 0;
    const auto account = [&](U through) {
        while (admitted < through) {
            const auto& request = timeline.find(++admitted)->request;
            charged += corerpg::detail::request_size(request) + 36;

            if (seal && request.key.id > seal->migration.activation_id)
                if (const auto* op = transfer(request); op && vital_kind(op->action_kind))
                    require(vital_action(request));
            if (vital_action(request)) {
                const auto origin = vital_intent(request);
                require(origin && vital_eligible(*origin));
                const auto subject = origin->subject.value();
                const bool direct = direct_pos < direct_origins.size() && direct_origins[direct_pos] == admitted;
                if (direct)
                    if (const auto* prior = ledger.vital_operations.get(subject)) {
                        const auto* pending = timeline.find(prior->id);
                        require(pending && pending->request.key > request.key &&
                                pending->receipt.state != TimedState::accepted);
                        ledger.finish_vital(subject, prior->id);
                    }
                ledger.start_vital(subject, admitted, origin->cause);
                if (direct) {
                    const auto* terminal = timeline.find(admitted);
                    require(origin->cause == 1 && vital_origin(*terminal) &&
                            request.causes.empty() && !request.lifecycle &&
                            ledger.source_reserves.get(origin->subject.value()));
                    ledger.spend_source(origin->subject.value());
                    ++direct_pos;
                }
            }
        }
    };
    if (seal)
        account(seal->migration.activation_id);
    const auto enroll_at = [&](U at, U bound_revision, U bound_tick) {
        while (next_cut < admission_cuts.size() && admission_cuts[next_cut].terminals == at) {
            const auto& cut = admission_cuts[next_cut++];
            require(cut.group_count && cut.group_index < cut.group_count && cut.group_index < next_cut &&
                    cut.group_count - cut.group_index <= admission_cuts.size() - next_cut + 1 &&
                    cut.entity > previous_entity);
            const auto& first = admission_cuts[next_cut - 1 - cut.group_index];
            if (cut.group_index == 0) {
                require(cut.before >= previous_group_end && cut.anchors >= previous_anchors);
            } else {
                const auto& prior = admission_cuts[next_cut - 2];
                require(prior.group_index + 1 == cut.group_index &&
                        cut.group_count == first.group_count &&
                        cut.tick == first.tick && cut.last == first.last && cut.terminals == first.terminals &&
                        cut.before == first.before && cut.after == first.after && cut.actor == first.actor &&
                        cut.request == first.request && cut.principal == first.principal &&
                        cut.authority == first.authority && cut.provenance == first.provenance &&
                        cut.action == first.action && cut.used == first.used &&
                        cut.ordinary == first.ordinary && cut.anchors == first.anchors &&
                        cut.crossings == first.crossings && cut.development == first.development);
            }
            if (next_cut > 1 && cut.group_index == 0) {
                const auto& prior = admission_cuts[next_cut - 2];
                require(prior.group_index + 1 == prior.group_count);
            }
            require(cut.anchors >= (seal ? seal->vital_anchors.size() : 0) &&
                    cut.anchors <= timeline.state_.anchors.size() &&
                    cut.crossings / corerpg::detail::crossing_charge >= sealed_crossings &&
                    (!seal || cut.anchors != seal->vital_anchors.size() ||
                        cut.crossings / corerpg::detail::crossing_charge == sealed_crossings) &&
                    cut.crossings % corerpg::detail::crossing_charge == 0 &&
                    cut.crossings / corerpg::detail::crossing_charge <= cut.anchors * 4 &&
                    cut.ordinary <= cut.used &&
                    cut.used - cut.ordinary >= cut.crossings &&
                    cut.used - cut.ordinary - cut.crossings == cut.anchors * corerpg::detail::temporal_anchor_bytes);
            require(domain_vital() && cut.last >= admitted && cut.last <= timeline.last_id_ &&
                    cut.tick >= replay_tick && cut.tick <= bound_tick && cut.after <= bound_revision &&
                    cut.before >= replay_revision && cut.after > cut.before &&
                    cut.entity > seal->entities && !ledger.lives.get(cut.entity) &&
                    cut.request && cut.principal && cut.authority && cut.provenance && cut.action);
            const auto* entity = state().entity(EntityId{cut.entity});
            require(entity && seal->authority->member(entity->id, entity->type) &&
                    supports_member(*seal->vital, state(), entity->id));
            account(cut.last);
            ledger.expire(cut.tick);
            require(capable(EntityId{cut.actor}));
            ledger.lives.put(cut.entity, bonds::Life::active);
            ledger.reserve(108, 1);
            ledger.reserve_source(cut.entity, source_reserve_bytes);
            require(cut.development <= cut.ordinary && (!cut.development || seal->development_checkpoint) &&
                    charged == cut.ordinary - cut.development && ledger.bytes == cut.bytes &&
                    ledger.slots == cut.slots && ledger.revisions == cut.revisions);
            if (!fits_bonds(ledger, cut.used, admitted, cut.after))
                throw CampaignArchiveStatus::limit_exceeded;
            replay_tick = cut.tick;
            previous_entity = cut.entity;
            previous_anchors = cut.anchors;
            if (cut.group_index + 1 == cut.group_count) {
                previous_group_end = cut.after;
                replay_revision = cut.after;
            }
        }
        if (next_cut) {
            const auto& last = admission_cuts[next_cut - 1];
            require(last.group_index + 1 == last.group_count);
        }
    };
    std::size_t source_pos = seal ? seal->terminals : 0;
    for (const auto id : timeline.event_ids_) {
        const auto &r = *timeline.find(id);
        const bool inherited = seal && ordinal++ < seal->terminals;
        if (seal) {
            const auto key = r.request.key;
            if (inherited)
                require(id <= seal->migration.activation_id && !seal->pending.contains(id) &&
                        key.due <= seal->tick && r.receipt.revision_after <= seal->revision);
            else {
                enroll_at(ordinal - 1, r.receipt.revision_before, key.due);
                require(key.due >= seal->tick && r.receipt.revision_before >= seal->revision);
                replay_revision = r.receipt.revision_after;
                replay_tick = key.due;
                if (seal->vital) {
                    const auto* proof = vital_pending_at(source_pos, ordinal - 1);
                    // P02 recovery consumes the very same authenticated proof
                    // (or absence) observed by P01 at this historical prefix.
                    if (vital_prefixes) vital_prefixes->push_back(proof);
                    const auto* fact = corerpg::detail::i6::get<bonds::Fact>(&r);
                    if (proof) {
                        const auto due = proof->request.key.due + 1;
                        require(key.due < due || (key.due == due && key.priority == AgendaClass::control));
                        if (fact)
                            require((*fact)->evidence == proof->request.key.id);
                    } else
                        require(!fact);
                }
                ledger.expire(key.due);
                account(id);
                if (vital_action(r.request)) {
                    const auto origin = vital_intent(r.request);
                    require(origin.has_value());
                    const auto* op = ledger.vital_operations.get(origin->subject.value());
                    if (r.receipt.state == TimedState::accepted) {
                        require(vital_origin(r) && op && op->id == id && vital_eligible(*origin));
                        if (domain_vital()) committed_origins = extend_origin(committed_origins, r);
                    }
                    else
                        ledger.finish_vital(origin->subject.value(), id);
                }
                if (r.receipt.state == TimedState::accepted && !capable(r.request.actor)) {
                    const auto* step = std::get_if<AgendaCommitmentStep>(&r.request.payload);
                    require((step && step->operation.operation == CommitmentOperation::expire) ||
                            std::holds_alternative<AgendaTemporalCrossing>(r.request.payload) ||
                            corerpg::detail::i6::get<corerpg::detail::i6::Close>(&r));
                }
                if (corerpg::detail::i6::get<bonds::Bond>(&r) ||
                    corerpg::detail::i6::get<bonds::Fact>(&r)) {
                    require(id > last_control && id == admitted &&
                            r.receipt.state == TimedState::accepted);
                    last_control = id;
                    auto delta = change(ledger, b, r.request, true);
                    require(r.receipt.revision_after - r.receipt.revision_before == delta.effects);
                }
            }
        }
        if (seal && !inherited && r.receipt.state == TimedState::accepted && vital_crossing(r)) {
            require(sealed_crossings != 0);
            --sealed_crossings;
        }
        if (act_of(&r) && r.receipt.state == TimedState::accepted) {
            require(b.policy->organization_rules.has_value());
            auto staged = organization;
            auto permissions = ledger;
            require(prepare_organization(b, staged, permissions, r.request, r.receipt.intervention,
                                         inherited).has_value());
            organization = std::move(staged);
            ledger = std::move(permissions);
        }
        if (seal) {
            if (!inherited || ordinal == seal->terminals) {
                if (!fits_bonds(ledger, charged, admitted, r.receipt.revision_after))
                    throw CampaignArchiveStatus::limit_exceeded;
            }
        }
    }
    if (seal) {
        enroll_at(timeline.event_ids_.size(), world.revision(), timeline.now());
        require(next_cut == admission_cuts.size());
        const auto* proof = vital_pending_at(source_pos, timeline.event_ids_.size());
        if (vital_prefixes) vital_prefixes->push_back(proof);
        if (proof) {
            const auto due = proof->request.key.due + 1;
            require(timeline.now() <= due &&
                    (!timeline.state_.frontier || timeline.state_.frontier->due < due ||
                     timeline.state_.frontier->priority == AgendaClass::control));
        }
        vital_cursor = source_pos;
        if (seal->vital && !seal->vital->rules.empty())
            account(timeline.last_id_);
        require(direct_pos == direct_origins.size() &&
                (!domain_vital() || committed_origins == seal->committed_origins));
        ledger.expire(timeline.now());
        timeline.charged_bytes_ += ledger.bytes;
    }
    for (const auto &[id, r] : timeline.pending_) {
        (void)id;
        if (const auto *a = act_of(&r)) {
            require(b.policy->organization_rules.has_value());
            const auto &rules = *b.policy->organization_rules;
            require(shape(*a, r.request.key.due) && (unit(rules, a->scope) || post(rules, a->scope)));
        }
    }
}

TimelineStatus Campaign::execute_organization(const AgendaRequest &request, AgendaReceipt &receipt) {
    if (!root->policy().organization_rules) return TimelineStatus::authorization_required;
    auto staged = root->organization;
    auto l=root->ledger;
    const auto value = root->prepare_organization(root->block(), staged, l, request, {}, false, this);
    if (value) {
        if (root->seal) {
            auto& t = root->timeline;
            const auto used = t.charged_bytes_ - root->ledger.bytes;
            if (!root->fits_bonds(l, used + t.reserved_crossings_, t.last_id_, revision())) {
                receipt.state = TimedState::rejected;
                receipt.rejection = ActionRejection::precondition_failed;
                return TimelineStatus::completed;
            }
            t.charged_bytes_ = used + l.bytes;
            root->ledger = std::move(l);
        }
        root->organization = std::move(staged);
        receipt.state = TimedState::accepted;
        receipt.intervention = *value;
    } else {
        receipt.state = TimedState::rejected;
        receipt.rejection = ActionRejection::precondition_failed;
    }
    return TimelineStatus::completed;
}

TimelineStatus Campaign::organize(U id, U due, EntityId actor, const Act &act, U cause) {
    return organize_internal(id, due, actor, act, cause, false);
}

TimelineStatus Campaign::organize_internal(U id, U due, EntityId actor, const Act &act, U cause, bool initiative, U context) {
    using enum TimelineStatus;
    if (!root || !root->policy().organization_rules || !shape(act, due)) return invalid_request;
    const auto &rules = *root->policy().organization_rules;
    if (!unit(rules, act.scope) && !post(rules, act.scope)) return invalid_request;
    if (act.operation >= Op::request_production && root->policy().production_manifest.empty()) return invalid_request;
    if (act.operation >= Op::audit_unit && rules.continuity.empty()) return invalid_request;
    if (act.operation == Op::consider_course || act.operation == Op::select_course ||
        act.operation == Op::run_course || act.operation == Op::evaluate_course ||
        act.operation == Op::supervised_work)
        return invalid_request;
    try {
        AgendaRequest request;
        request.key = {due, AgendaClass::control, id};
        request.actor = actor;
        request.payload.emplace<Payload>(act);
        if (cause) request.causes.push_back({cause, CauseKind::requires_success});
        if (context) {
            request.causes.push_back({context, CauseKind::association});
            std::ranges::sort(request.causes, {}, &AgendaCause::id);
        }
        if (root->seal && !root->timeline.find(id)) {
            if (!initiative && root->vital_due())
                return authorization_required;
            auto candidate = root->ledger;
            if (!root->capable(actor) || !rules.policy(root->world, actor, act, due) ||
                !root->registry(candidate, root->block(), request, false))
                return authorization_required;
        }
        if (!initiative && root->blocked() && !root->timeline.find(id)) return invalid_request;
        return root->timeline.schedule(root->world, request);
    } catch (const std::bad_alloc &) {
        return allocation_failure;
    }
}

TimelineStatus Campaign::dispatch_organization(const AgendaRecord &record) {
    using enum TimelineStatus;
    if (record.receipt.state != TimedState::accepted) return completed;
    const auto &a = *act_of(&record);
    if (a.operation >= Op::audit_unit && a.operation < Op::request_production)
        return dispatch_continuity(record);
    const auto &rules = *root->policy().organization_rules;
    auto &timeline = root->timeline;
    const auto id = record.request.key.id;
    const auto schedule_child = [&](U due, EntityId actor, const Act &act) {
        AgendaRequest next;
        next.key = {due, AgendaClass::control, timeline.last_agenda_id() + 1};
        next.actor = actor;
        next.payload.emplace<Payload>(act);
        next.causes.push_back({id, CauseKind::requires_success});
        return timeline.schedule(root->world, next);
    };
    if (a.operation == Op::request_production)
        return schedule_child(now(), unit(rules, a.scope)->steward,
                              {Op::authorize_production, a.scope, {}, {}, id, 0, 0, a.window});
    if (a.operation == Op::authorize_production) {
        const auto *need = accepted(timeline, a.basis, Op::request_production);
        const auto &methods = root->policy().autonomy_rules->procedures;
        const auto recipe = std::ranges::find(methods, need->value, &autonomy::Procedure::action);
        if (recipe->pattern.is_valid() && !active(root->world, recipe->pattern)) return completed;
        return admit_automatic(record, *recipe);
    }
    if (root->adaptation && a.operation == Op::release) {
        const auto* p = post(rules, a.scope);
        const auto assignment = duty(timeline, a.basis);
        if (p && p->automatic_work && assignment.window.end > now())
            return schedule_child(now(), unit(rules, p->unit)->steward,
                {Op::review, p->id, {}, {}, 0, 0, 0, {now(), assignment.window.end}});
    }
    if (a.operation == Op::absence || a.operation == Op::return_to_duty) {
        const auto existing = duty(timeline, get(root->organization.duties, a.subject));
        const auto *assignment = act_of(timeline.find(existing.event));
        if (!assignment || existing.window.end <= now()) return completed;
        const auto *p = post(rules, assignment->scope);
        if (!p) return completed;
        const U due = a.operation == Op::absence ? a.window.begin : now();
        if (due >= existing.window.end) return completed;
        return schedule_child(due, unit(rules, p->unit)->steward,
                              {Op::review, p->id, {}, {}, 0, 0, 0, {due, existing.window.end}});
    }
    if (a.operation == Op::review) {
        if (continuity_for(rules, a.scope) && !record.receipt.intervention)
            return dispatch_continuity(record);
        const auto *p = post(rules, a.scope);
        const auto steward = unit(rules, p->unit)->steward;
        auto next = a.value && a.value < a.window.end - now() ? now() + a.value : a.window.end;
        if (!record.request.causes.empty()) {
            const auto *absence = act_of(timeline.find(record.request.causes.front().id));
            if (absence && absence->operation == Op::absence && now() < absence->window.end)
                next = std::min(next, absence->window.end);
        }
        const auto first = timeline.last_agenda_id() + 1;
        const auto saved = timeline.state_.continuation;
        try {
            const auto job = get(root->organization.jobs, get(root->organization.orders, p->id));
            const auto *progress = timeline.commitment(job);
            const bool continuing = root->adaptation && job && (root->recovery.suspended.get(job) ||
                !progress || progress->state < CommitmentState::completed);
            if (p->automatic_work && !continuing && record.receipt.intervention && now() < a.window.end) {
                const auto person = EntityId{record.receipt.intervention};
                const auto status = schedule_child(now(), steward, {Op::order, p->id, person, {},
                    0, 0, p->action, {now(), next}});
                if (status != completed) return status;
            }
            if (next < a.window.end) {
                const auto status = schedule_child(next, steward,
                    {Op::review, a.scope, {}, {}, 0, 0, a.value, {next, a.window.end}});
                if (status != completed) {
                    timeline.discard_appended(first, saved);
                    return status;
                }
            }
        } catch (...) {
            timeline.discard_appended(first, saved);
            throw;
        }
        return completed;
    }
    if (a.operation == Op::seek_promotion) {
        const auto *p = post(rules, a.scope);
        if (!p->automatic_promotion || !a.window.end) return completed;
        return schedule_child(a.window.begin, unit(rules, p->unit)->steward,
                              {Op::decide_promotion, p->id, {}, {}, id, 0, 1, a.window});
    }
    if (a.operation != Op::order && a.operation != Op::authorize && a.operation != Op::resume_work) return completed;
    const auto &instruction = a.operation == Op::authorize ? *accepted(timeline, a.basis, Op::request) : a;
    const auto &p = *post(rules, instruction.scope);
    if (instruction.window.begin > now()) return completed;
    const auto current = duty(timeline, get(root->organization.coverage, p.id));
    if (current.person != instruction.subject || !during(current.window, now())) return completed;
    auto intent = current_intention(instruction.subject);
    if (root->adaptation && p.team_posts.empty() && !root->player_controlled(instruction.subject)) {
        if (const auto* link = adapt::link_of(timeline, record.request)) {
            const auto* grant = adapt::i6::get<adapt::Link>(link);
            if (grant->kind != adapt::Kind::resume || link->request.actor != instruction.subject ||
                get(root->recovery.latest, grant->origin) != link->request.key.id ||
                grant->cause != current.event || link->receipt.state != TimedState::accepted) return completed;
            const auto view = project_decision(instruction.subject, instruction.value);
            if (view.count != 1 || !view.candidates[0].gates.allow() || view.candidates[0].begin > now() ||
                !root->policy().autonomy_rules->permit(root->world, instruction.subject, view.candidates[0].key, now()))
                return completed;
            intent = autonomy::Intention{link->request.key.id, view.candidates[0].key,
                std::min(instruction.window.end, view.candidates[0].end), 0};
        } else if (a.operation == Op::order && p.automatic_work && !intent)
            return wake_after(instruction.subject, record, DecisionTrigger::opportunity);
    }
    if (!intent || intent->key.action != instruction.value) return completed;
    const auto &methods = root->policy().autonomy_rules->procedures;
    const auto &procedure = *std::ranges::find(methods, instruction.value, &autonomy::Procedure::action);
    U work = 1 + procedure.transit;
    for (const auto &stage : procedure.stages) work += stage.duration;
    if (now() >= UINT64_MAX - work || now() + work >= instruction.window.end) return completed;
    std::array<EntityId, autonomy::max_candidates> members{};
    members[0] = instruction.subject;
    std::size_t count = 1;
    std::array<U, autonomy::max_candidates - 1> staffing{};
    const auto ready = [&](EntityId person, const Post &seat) {
        const auto current_duty = duty(timeline, get(root->organization.coverage, seat.id));
        return current_duty.person == person && current_duty.window.end > now() + work &&
            root->organization_available(root->block(), person, seat, now(), true);
    };
    if (!ready(instruction.subject, p)) return completed;
    for (const auto seat : p.team_posts) {
        const auto substitute = duty(timeline, get(root->organization.coverage, seat));
        if (!ready(substitute.person, *post(rules, seat))) return completed;
        staffing[count - 1] = substitute.event;
        members[count++] = substitute.person;
    }
    auto cohort = std::span{members}.first(count);
    std::ranges::sort(cohort);
    if (std::ranges::adjacent_find(cohort) != cohort.end()) return completed;
    const auto status = admit_session(timeline.last_agenda_id() + 1, instruction.subject, cohort, *intent, nullptr, id,
                                      std::span{staffing}.first(count - 1));
    if (status == authorization_required || status == invalid_request) return completed;
    return status;
}

bool Campaign::professional_stage(const AgendaRequest &request) const {
    if (!root->policy().organization_rules) return true;
    const auto *payload = std::get_if<AgendaCommitmentStep>(&request.payload);
    if (!payload || (payload->operation.operation != CommitmentOperation::start &&
        payload->operation.operation != CommitmentOperation::checkpoint)) return true;
    const auto &timeline = root->timeline;
    const auto *proposal = timeline.find(payload->operation.commitment);
    if (!proposal) return false;
    const auto &rules = *root->policy().organization_rules;
    for (const auto &cause : proposal->request.causes) {
        const auto *order = timeline.find(cause.id);
        const auto *a = act_of(order);
        if (!a || a->operation == Op::review) continue;
        if (a->operation == Op::authorize_production) {
            const auto *need = accepted(timeline, a->basis, Op::request_production);
            return need && during(a->window, now()) && active(root->world, order->request.actor) &&
                root->has_organization_authority(root->block(), root->organization, order->request.actor,
                    a->scope, OrgPermission::command, a->grant, now(), need->target) &&
                rules.policy(root->world, order->request.actor, *a, now());
        }
        if (a->operation == Op::run_course || a->operation == Op::supervised_work) {
            const auto *seat = post(rules, a->scope);
            const bool available = a->operation == Op::run_course ? course_operational(*root, *a, now(), false) :
                seat && get(root->organization.coverage, a->scope) == a->basis &&
                supervised_available(*root, a->basis, *seat, now());
            if (!available || !seat ||
                !active(root->world, order->request.actor) ||
                !root->has_organization_authority(root->block(), root->organization, order->request.actor,
                    seat->unit, OrgPermission::command, a->grant, now(), a->subject))
                return false;
            continue;
        }
        const auto &instruction = a->operation == Op::authorize ? *accepted(timeline, a->basis, Op::request) : *a;
        const auto *p = post(rules, instruction.scope);
        const auto *defer = act_of(timeline.find(get(root->organization.deferred_posts, instruction.scope)));
        if (!p || (defer && during(defer->window, now())) ||
            !active(root->world, order->request.actor) || !during(instruction.window, now()) ||
            !root->has_organization_authority(root->block(), root->organization, order->request.actor,
                p->unit, OrgPermission::command, a->grant, now(), instruction.subject)) return false;
        const auto check = [&](const Post &seat, EntityId actor) {
            const auto assigned = duty(timeline, get(root->organization.coverage, seat.id));
            return assigned.person == actor && during(assigned.window, now()) &&
                root->organization_available(root->block(), actor, seat, now(), false) &&
                std::ranges::any_of(proposal->request.causes, [&](auto e) {
                    return e.kind == CauseKind::association && timeline.find(e.id)->request.actor == actor;
                });
        };
        if (!check(*p, instruction.subject)) return false;
        for (auto seat : p->team_posts) {
            const auto sub = duty(timeline, get(root->organization.coverage, seat));
            if (!check(*post(rules, seat), sub.person)) return false;
        }
    }
    return true;
}

std::optional<TimedState> Campaign::organization_result(EntityId principal, U id) const {
    if (!root || !root->policy().organization_rules || root->partial()) return {};
    const auto *r = root->timeline.find(id);
    return act_of(r) && r->request.actor == principal ? std::optional{r->receipt.state} : std::nullopt;
}

std::optional<production::Outcome> Campaign::experiment_result(EntityId principal, U review) const {
    if (organization_result(principal, review) != TimedState::accepted) return {};
    const auto *record = root->timeline.find(review);
    const auto *act = act_of(record);
    if (!act || act->operation != Op::review_experiment) return {};
    return static_cast<production::Outcome>(record->receipt.intervention);
}

std::optional<Coverage> Campaign::coverage(EntityId principal, EntityId seat) const {
    if (!root || !root->policy().organization_rules || root->partial()) return {};
    const auto &rules = *root->policy().organization_rules;
    const auto *p = post(rules, seat);
    if (!p || !principal.is_valid()) return {};
    const auto &ledger = root->organization;
    const auto titular = duty(root->timeline, get(ledger.appointments, seat));
    const auto assignment = duty(root->timeline, get(ledger.coverage, seat));
    if (principal != titular.person && principal != assignment.person &&
        !root->has_organization_authority(root->block(), ledger, principal, p->unit, OrgPermission::staffing, 0, now()))
        return {};
    // A replacement may reveal the titular's unavailability even when
    // the assignee and the supervisor are both readable.
    if (!root->development_read_allowed(principal, titular.person) ||
        !root->development_read_allowed(principal, assignment.person)) return {};
    // Selection may itself depend on private eligibility. Authorize the
    // policy's possible alternatives even when no replacement was selected.
    const auto *policy = continuity_for(rules, seat);
    if (root->development_state &&
        ((policy && !root->development_read_allowed(principal, policy->emergency_supervisor)) ||
         !std::ranges::all_of(p->candidates, [&](EntityId candidate) {
             return root->development_read_allowed(principal, candidate);
         }))) return {};
    // Preserve the check on the actual assignment's supervisor as well.
    if (const auto* emergency = accepted(root->timeline, assignment.event, Op::emergency_coverage);
        emergency && !root->development_read_allowed(principal, emergency->target)) return {};
    const bool present = during(assignment.window, now()) &&
        (root->organization_available(root->block(), assignment.person, *p, now(), false) ||
         supervised_available(*root, assignment.event, *p, now()));
    Coverage result;
    result.titular = during(titular.window, now()) ? titular.person : EntityId{};
    result.on_duty = present ? assignment.person : EntityId{};
    result.appointment = titular.event;
    result.substitution = present ? assignment.event : 0;
    result.required = during(assignment.window, now());
    result.required_qualification = p->qualification;
    result.authorized_qualification = present ? p->qualification : 0;
    if (const auto *emergency = accepted(root->timeline, result.substitution, Op::emergency_coverage)) {
        result.mode = CoverageMode::supervised;
        result.supervisor = emergency->target;
        result.restricted_action = policy->supervised_action;
        result.authorized_qualification = policy->provisional_qualification;
    } else if (accepted(root->timeline, result.substitution, Op::redeploy_staff))
        result.mode = CoverageMode::redeployed;
    else if (!present && result.required && get(ledger.contingencies, seat)) result.mode = CoverageMode::degraded;
    if (present && policy && (principal == assignment.person || root->has_organization_authority(
            root->block(), ledger, principal, p->unit, OrgPermission::staffing, 0, now(), assignment.person))) {
        const auto file = candidate_evidence(*root, *p, *policy, assignment.person, now());
        if (policy->competence_dimension) result.competence = file.competence;
        if (!p->capacity.empty()) {
            const auto capacity = task_capacity(root->block(), root->world, root->timeline,
                                                assignment.person, p->capacity, now(), root.get(), false, principal);
            if (capacity) result.effective_capacity = capacity->score;
        }
        if (rules.expected_performance) result.expected_performance = rules.expected_performance(seat, file);
    }
    return result;
}

std::optional<Career> Campaign::career(EntityId principal, EntityId person, EntityId where) const {
    if (!root || !root->policy().organization_rules || root->partial() || !principal.is_valid() ||
        !unit(*root->policy().organization_rules, where) ||
        (principal != person && !root->has_organization_authority(root->block(), root->organization, principal,
            where, OrgPermission::career, 0, now(), person))) return {};
    const auto *entry = root->organization.careers.get({person, where});
    return entry ? std::optional{*entry} : std::nullopt;
}

std::optional<CommitmentProgress> Campaign::organizational_work(EntityId principal, U order) const {
    if (!root || !root->policy().organization_rules || root->partial() || !principal.is_valid() || !root->capable(principal)) return {};
    const auto &timeline = root->timeline;
    const auto *request = timeline.find(order);
    const auto job = get(root->organization.jobs, order);
    const auto *proposal = timeline.find(job);
    if (!request || !proposal || (request->request.actor != principal &&
        !std::ranges::any_of(proposal->request.causes, [&](const auto &edge) {
            return edge.kind == CauseKind::association && timeline.find(edge.id)->request.actor == principal;
        }))) return {};
    const auto *progress = timeline.commitment(job);
    return progress ? std::optional{*progress} : std::nullopt;
}

std::optional<Registration> Campaign::registration(EntityId principal, U id, U grant) const {
    if (!root || !root->policy().organization_rules || root->partial() || !principal.is_valid() || !root->capable(principal)) return {};
    // Resolve the principal's possible audience before probing the global
    // timeline. A revoked delegate must not pay extra for a real document.
    const auto& state = root->organization;
    const auto& rules = *root->policy().organization_rules;
    const auto indexed = [&](EntityId reader) {
        const auto* ids = state.registry_documents.get(reader);
        return ids && ids->get(id);
    };
    if (!indexed(principal)) {
        if (grant) {
            if (root->seal && !root->ledger.owns(principal.value(),grant)) return {};
            const auto* delegation = accepted(root->timeline, grant, Op::delegate);
            if (!delegation || delegation->subject != principal || get(state.closed, grant) ||
                delegation->target.is_valid() ||
                !(delegation->value & static_cast<U>(OrgPermission::registry)) ||
                !during(delegation->window, now()) ||
                (root->seal && !root->has_organization_authority(
                                   root->block(), state, principal, delegation->scope,
                                   OrgPermission::registry, grant, now())) ||
                !indexed(delegation->scope))
                return {};
        } else {
            const auto current = duty(root->timeline, get(state.duties, principal));
            const auto* assignment = act_of(root->timeline.find(current.event));
            const auto* seat = assignment ? post(rules, assignment->scope) : nullptr;
            if (!seat || !(seat->powers & static_cast<U>(OrgPermission::registry)) ||
                !during(current.window, now()) || !root->has_organization_authority(root->block(), state,
                    principal, seat->unit, OrgPermission::registry, 0, now()) || !indexed(seat->unit)) return {};
        }
    }
    const auto *document = accepted(root->timeline, id, Op::register_relationship);
    if (!document) return {};
    const auto *declaration = accepted(root->timeline, document->basis, Op::declare_relationship);
    const auto first = root->timeline.find(document->basis)->request.actor;
    const auto second = declaration->subject;
    if (principal != first && principal != second && !root->has_organization_authority(root->block(),
        root->organization, principal, document->scope, OrgPermission::registry, grant, now())) return {};
    const auto end = get(root->organization.closed, id);
    return Registration{first, second, declaration->value, root->timeline.find(id)->request.key.due,
                        end ? root->timeline.find(end)->request.key.due : 0};
}
} // namespace corerpg::psych
