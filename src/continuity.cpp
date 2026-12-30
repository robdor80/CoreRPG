#include "organization_internal.hpp"

#include <algorithm>
#include <array>
#include <limits>

namespace corerpg::psych {
using namespace detail;
using namespace organizational;
namespace {
using Op = organization::Operation;
using Power = organization::Permission;
constexpr U issues_mask = 255;

U issue(StaffingIssue v) noexcept { return static_cast<U>(v); }
bool overlaps(CommitmentWindow a, CommitmentWindow b) noexcept {
    return a.begin < b.end && b.begin < a.end;
}
bool absent(const Timeline &t, const Organization &s, EntityId actor, CommitmentWindow window) {
    return overlaps(duty(t, get(s.absences, actor)).window, window);
}
bool encumbered(const Timeline &t, const Organization &s, EntityId actor, EntityId seat, CommitmentWindow window) {
    const auto current = duty(t, get(s.duties, actor));
    const auto *source = act_of(t.find(current.event));
    if (source && source->scope != seat && get(s.coverage, source->scope) == current.event &&
        overlaps(current.window, window)) return true;
    const auto appointed = duty(t, get(s.nominal, actor));
    const auto *entry = act_of(t.find(appointed.event));
    return entry && entry->scope != seat && get(s.appointments, entry->scope) == appointed.event &&
        overlaps(appointed.window, window);
}
bool listed(const Post &p, EntityId person) {
    return std::ranges::binary_search(p.candidates, person);
}
bool past(const AgendaRecord *r, const AgendaRequest &next) noexcept {
    return r && r->request.key < next.key;
}
U training_call_id(const Timeline &t, const Act &selection) noexcept {
    const auto *resolution = accepted(t, selection.basis, Op::resolve_course);
    return resolution ? resolution->basis : 0;
}
U audit_value(std::uint16_t credentials, std::uint16_t available, U flags) noexcept {
    return credentials | (U{available} << 8) | (flags << 16);
}
bool shortage(U value, const Continuity &c) noexcept {
    return (value & 255) < c.minimum_qualified || ((value >> 8) & 255) < c.minimum_available ||
        ((value >> 16) & issue(StaffingIssue::vacant));
}
bool eligible(const Root &root, const Block &block, const Post &p, EntityId actor, U tick) {
    return listed(p, actor) && active(root.world, actor) && block.row(actor) &&
        affiliated(root.world, *block.policy->organization_rules, root.organization, actor, p.unit) &&
        !qualified(root.timeline, root.organization, actor, p, tick);
}
bool course_ready(const Root &root, const Continuity &c, const Post &p, EntityId candidate,
                  CommitmentWindow window) {
    const auto &s = root.organization;
    const auto &t = root.timeline;
    return eligible(root, root.block(), p, candidate, window.begin) && candidate != c.instructor &&
        root.development_action_allowed(candidate, c.training_action) &&
        !absent(t, s, candidate, window) && !encumbered(t, s, candidate, {}, window) &&
        !get(s.trainee_busy, candidate);
}
bool relationship_visible(const Root &root, EntityId principal, const Post &p, EntityId issuer, U grant) {
    return active(root.world, principal) && (principal == issuer ||
        root.has_organization_authority(root.block(), root.organization, principal, p.unit,
                                       Power::staffing, grant, root.timeline.now()) ||
        (listed(p, principal) && affiliated(root.world, *root.policy().organization_rules,
                                             root.organization, principal, p.unit)));
}

// Capture the changing part of the authorization set from the same
// staged prefix as staffing_snapshot. Candidates and configured emergency
// supervisors are bound by the policy. Do not select by eligibility, matching
// outcome or presence of a development row, including during archive replay.
Organization::StaffingEvent staffing_event(U id, const Timeline &t, const Organization &s,
                                           const Rules &rules, const Post &p, const Continuity &c) {
    std::vector<EntityId> extra;
    const auto collect = [&](const Post &seat) {
        const auto nominal = duty(t, get(s.appointments, seat.id)).person;
        const auto assigned = duty(t, get(s.coverage, seat.id)).person;
        if (nominal.is_valid() && !listed(seat, nominal)) extra.push_back(nominal);
        if (assigned.is_valid() && assigned != nominal && !listed(seat, assigned)) extra.push_back(assigned);
    };
    collect(p);
    for (auto peer : c.competing_posts) collect(*post(rules, peer));
    if (extra.empty()) return {id, {}};
    return {id, std::make_shared<const std::vector<EntityId>>(std::move(extra))};
}

U staffing_snapshot(const Root &root, const Block &b, const Organization &s, const Post &p,
                    const Continuity &c, U tick) {
    const auto &t = root.timeline;
    const auto titular = duty(t, get(s.appointments, p.id));
    const auto &rules = *b.policy->organization_rules;
    std::array<EntityId, 65> roster{};
    auto end = std::ranges::copy(p.candidates, roster.begin()).out;
    if (titular.person.is_valid() && !listed(p, titular.person)) *end++ = titular.person;
    std::uint16_t count = 0, available = 65;
    U flags = 0;
    if (!during(titular.window, tick) || !active(root.world, titular.person)) flags |= issue(StaffingIssue::vacant);
    auto at = [&](CommitmentWindow shift) {
        const auto cap = [tick](U offset) { return tick + std::min(offset, UINT64_MAX - tick); };
        const CommitmentWindow window{cap(shift.begin), cap(shift.end)};
        const auto eligible_for = [&](const Post &seat, EntityId person, bool report) {
            if (!active(root.world, person) || !affiliated(root.world, rules, s, person, seat.unit) ||
                !qualified(t, s, person, seat, tick)) return false;
            if (!qualified(t, s, person, seat, window.end ? window.end - 1 : tick)) {
                if (report) flags |= issue(StaffingIssue::certificate_expiry);
                return false;
            }
            if (absent(t, s, person, window)) {
                if (report) flags |= issue(StaffingIssue::planned_absence);
                return false;
            }
            const auto occupied = root.occupations.find(person);
            const auto assigned_work = get(s.jobs, get(s.orders, seat.id));
            const bool doing_assigned_work = assigned_work && occupied != root.occupations.end() &&
                occupied->second.proposal == assigned_work;
            if (encumbered(t, s, person, seat.id, window) ||
                (shift.begin == 0 && root.busy(person) && !doing_assigned_work)) {
                if (report) flags |= issue(StaffingIssue::conflicting_duty);
                return false;
            }
            if (!root.development_action_allowed(person, seat.action, tick)) return false;
            if (!seat.capacity.empty()) {
                const auto capacity = task_capacity(b, root.world, t, person, seat.capacity, tick, &root);
                if (!capacity || capacity->score < seat.minimum_capacity) return false;
            }
            return true;
        };
        std::array<EntityId, 65> ready{};
        std::size_t filled = 0;
        for (auto it = roster.begin(); it != end; ++it)
            if (eligible_for(p, *it, true)) ready[filled++] = *it;

        // Reserve one distinct person per overlapping competing seat. Augmenting
        // paths preserve alternatives instead of treating each roster independently.
        std::array<EntityId, 16> assigned{};
        const auto pool = std::span{ready}.first(filled);
        const auto in_pool = [&](EntityId person) {
            return std::ranges::find(pool, person) != pool.end();
        };
        const auto match = [&](const auto &self, std::size_t seat_index, unsigned &seen) -> bool {
            if (seen & (1U << seat_index)) return false;
            seen |= 1U << seat_index;
            const auto &seat = *post(rules, c.competing_posts[seat_index]);
            const auto assign = [&](EntityId person, bool shared) {
                if (in_pool(person) != shared || !eligible_for(seat, person, false)) return false;
                const auto old = std::ranges::find(assigned, person);
                if (old != assigned.end() && !self(self, static_cast<std::size_t>(old - assigned.begin()), seen))
                    return false;
                assigned[seat_index] = person;
                return true;
            };
            const auto nominal = duty(t, get(s.appointments, seat.id)).person;
            for (const bool shared : {false, true}) {
                if (nominal.is_valid() && assign(nominal, shared)) return true;
                for (auto person : seat.candidates)
                    if (assign(person, shared)) return true;
            }
            return false;
        };
        for (std::size_t i = 0; i < c.competing_posts.size(); ++i) {
            const auto *peer = continuity_for(rules, c.competing_posts[i]);
            if (peer && ((!peer->shifts.empty() && std::ranges::none_of(peer->shifts, [&](auto other) {
                    return overlaps(other, shift);
                })) || (peer->shifts.empty() && shift.begin >= peer->forecast))) continue;
            unsigned visited = 0;
            if (!match(match, i, visited)) flags |= issue(StaffingIssue::conflicting_duty);
        }
        const auto occupied = static_cast<std::size_t>(std::ranges::count_if(assigned, [&](auto person) {
            return person.is_valid() && in_pool(person);
        }));
        if (occupied) flags |= issue(StaffingIssue::conflicting_duty);
        available = std::min(available, static_cast<std::uint16_t>(filled - occupied));
    };
    for (auto it = roster.begin(); it != end; ++it)
        if (active(root.world, *it) && affiliated(root.world, rules, s, *it, p.unit) &&
            qualified(t, s, *it, p, tick)) ++count;
    if (c.shifts.empty()) at({0, c.forecast});
    else for (const auto shift : c.shifts) at(shift);
    if (count == 1) flags |= issue(StaffingIssue::lone_specialist);
    if (count < c.minimum_qualified) flags |= issue(StaffingIssue::qualifications);
    if (available < c.minimum_available) flags |= issue(StaffingIssue::availability);
    return audit_value(count, available, flags);
}

U mix(U value) noexcept {
    value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
    return value ^ (value >> 31);
}
CandidateEvidence evidence(const Root &root, const Post &p, const Continuity &c, EntityId person, U now) noexcept {
    CandidateEvidence out{person};
    if (const auto *career = root.organization.careers.get({person, p.unit})) {
        out.experience = career->experience;
        out.merit = career->evaluation;
        if (career->since <= now) out.seniority = now - career->since;
    }
    out.last_designation = get(root.organization.designations, person);
    if (const auto *row = root.block().row(person)) {
        const auto value = [&](std::uint16_t ordinal, Family family) -> std::int16_t {
            const auto &profile = root.block().profile(row->profile);
            if (!ordinal || ordinal > profile.dimensions.size() || profile.dimensions[ordinal - 1].family != family)
                return 0;
            const auto entry = std::ranges::find(row->values, DimensionId{ordinal}, &Value::id);
            return entry == row->values.end() ? 0 : entry->effective();
        };
        out.competence = value(c.competence_dimension, Family::aptitude);
        out.aptitude = value(c.aptitude_dimension, Family::aptitude);
    }
    return out;
}
U procedure_ticks(const Policy &p, U action) {
    const auto &methods = p.autonomy_rules->procedures;
    const auto m = std::ranges::find(methods, action, &autonomy::Procedure::action);
    require(m != methods.end());
    U ticks = m->transit;
    for (const auto &stage : m->stages) ticks += stage.duration;
    return ticks;
}
bool enabled(const Rules &rules) noexcept { return !rules.continuity.empty(); }
}

const Continuity *detail::organizational::continuity_for(const Rules &rules, EntityId seat) noexcept {
    const auto row = std::ranges::lower_bound(rules.continuity, seat, {}, &Continuity::post);
    return row != rules.continuity.end() && row->post == seat ? &*row : nullptr;
}

bool detail::organizational::absent_during(const Timeline &t, const Organization &s, EntityId actor,
                                           CommitmentWindow window) {
    return absent(t, s, actor, window);
}
bool detail::organizational::conflicting_duty(const Timeline &t, const Organization &s, EntityId actor,
                                             EntityId seat, CommitmentWindow window) {
    return encumbered(t, s, actor, seat, window);
}
CandidateEvidence detail::organizational::candidate_evidence(const Root &root, const Post &p,
    const Continuity &c, EntityId person, U tick) noexcept {
    return evidence(root, p, c, person, tick);
}

std::int32_t detail::organizational::candidate_score(const Root &root, EntityId assessor, const Post &p,
                                                     const Continuity &c, EntityId candidate, U tick) {
    return root.policy().organization_rules->suitability(assessor, p.id, evidence(root, p, c, candidate, tick));
}

void detail::organizational::describe_continuity(Bytes &out, const Policy &policy) {
    const auto &rules = *policy.organization_rules;
    if (!enabled(rules)) return;
    require(policy.autonomy_rules && rules.suitability && rules.training_pass &&
            rules.continuity.size() <= typed::StateLimits::max_entities);
    put(out, rules.continuity.size(), 4);
    EntityId previous;
    const auto &options = policy.autonomy_rules->catalog;
    const auto &methods = policy.autonomy_rules->procedures;
    for (const auto &c : rules.continuity) {
        const auto *p = post(rules, c.post);
        require(previous < c.post && p && c.supervisor.is_valid() && c.responsible.is_valid() &&
                c.instructor.is_valid() && c.minimum_qualified && c.minimum_qualified <= 65 &&
                c.minimum_available && c.minimum_available <= c.minimum_qualified && c.forecast &&
                c.application_ticks && c.correction_ticks > c.application_ticks && c.priority &&
                c.criteria <= SelectionCriteria::combined && c.shifts.size() <= 16 &&
                c.competing_posts.size() <= 16 && std::ranges::is_sorted(c.competing_posts) &&
                std::ranges::adjacent_find(c.competing_posts) == c.competing_posts.end());
        previous = c.post;
        require(c.secondary_post == EntityId{} || (post(rules, c.secondary_post) && c.secondary_post != p->id &&
                post(rules, c.secondary_post)->unit == p->unit));
        for (auto peer : c.competing_posts)
            require(peer != p->id && post(rules, peer) && post(rules, peer)->unit == p->unit);
        if (c.provisional_qualification) {
            require(c.emergency_ticks && c.emergency_supervisor.is_valid() && c.supervised_action &&
                std::ranges::find(methods, c.supervised_action, &autonomy::Procedure::action) != methods.end());
        } else require(!c.emergency_ticks && !c.emergency_supervisor.is_valid() && !c.supervised_action);
        require(p->qualification && std::ranges::find(options, c.application_action, &autonomy::Rule::action) != options.end());
        const auto training = std::ranges::find(methods, c.training_action, &autonomy::Procedure::action);
        require(training != methods.end() && training->participants >= 2 &&
            training->contact != autonomy::Contact::individual && c.training_action != c.application_action &&
            c.correction_ticks > c.application_ticks + procedure_ticks(policy, c.training_action) + 2);
        for (const auto actor : {c.supervisor, c.responsible, c.instructor, c.emergency_supervisor})
            require(!actor.is_valid() || (!unit(rules, actor) && !post(rules, actor)));
        for (const auto id : {c.post, c.supervisor, c.responsible, c.instructor, c.emergency_supervisor, c.secondary_post})
            put(out, id.value(), 8);
        for (const auto n : {c.application_action, c.training_action, c.forecast, c.application_ticks,
                              c.correction_ticks, c.audit_interval, c.emergency_ticks, c.supervised_action})
            put(out, n, 4);
        put(out, c.minimum_qualified, 2);
        put(out, c.minimum_available, 2);
        put(out, c.priority, 2);
        put(out, c.competence_dimension, 2);
        put(out, c.aptitude_dimension, 2);
        put(out, c.instructor_qualification, 8);
        put(out, c.competing_posts.size(), 1);
        for (auto peer : c.competing_posts) put(out, peer.value(), 8);
        put(out, static_cast<U>(c.criteria), 1);
        put(out, c.mandatory, 1);
        put(out, c.automatic, 1);
        put(out, c.critical, 1);
        put(out, c.exceptional_closure, 1);
        put(out, c.provisional_qualification, 8);
        put(out, c.shifts.size(), 1);
        CommitmentWindow previous_shift{};
        for (const auto shift : c.shifts) {
            require(shift.begin >= previous_shift.end && shift.begin < shift.end && shift.end <= c.forecast);
            put(out, shift.begin, 8);
            put(out, shift.end, 8);
            previous_shift = shift;
        }
    }
}

bool detail::organizational::course_operational(const Root &root, const Act &a, U tick, bool check_busy) {
    const auto &rules = *root.policy().organization_rules;
    const auto *seat = post(rules, a.scope);
    if (!seat || a.subject == a.target) return false;
    for (const auto actor : {a.subject, a.target})
        if (!active(root.world, actor) || !affiliated(root.world, rules, root.organization, actor, seat->unit) ||
            absent(root.timeline, root.organization, actor, {tick, a.window.end}) ||
            encumbered(root.timeline, root.organization, actor, {}, {tick, a.window.end}) ||
            (check_busy && root.busy(actor))) return false;
    const auto *c = continuity_for(rules, a.scope);
    if (!c || a.target != c->instructor ||
        !root.development_action_allowed(a.subject, c->training_action, tick) ||
        !root.development_action_allowed(a.target, c->training_action, tick)) return false;
    Post instructor;
    instructor.unit = seat->unit;
    instructor.qualification = c->instructor_qualification;
    return qualified(root.timeline, root.organization, a.target, instructor, a.window.end - 1);
}

bool detail::organizational::supervised_available(const Root &root, U assignment, const Post &p, U tick) {
    const auto *record = accepted(root.timeline, assignment, Op::emergency_coverage);
    if (!record || record->scope != p.id || !during(record->window, tick)) return false;
    const auto &rules = *root.policy().organization_rules;
    const auto *c = continuity_for(rules, p.id);
    if (!c || !c->provisional_qualification || record->target != c->emergency_supervisor) return false;
    Post partial;
    partial.id = p.id;
    partial.unit = p.unit;
    partial.qualification = c->provisional_qualification;
    partial.capacity = p.capacity;
    partial.minimum_capacity = p.minimum_capacity;
    const auto committed = get(root.organization.jobs, get(root.organization.closed, assignment));
    const auto occupation = root.occupations.find(record->target);
    const bool own_work = committed && occupation != root.occupations.end() && occupation->second.proposal == committed;
    return (!root.busy(record->target) || own_work) &&
        !encumbered(root.timeline, root.organization, record->target, p.id, {tick, record->window.end}) &&
        root.organization_available(root.block(), record->subject, partial, tick, false) &&
        root.organization_available(root.block(), record->target, p, tick, false);
}

std::optional<U> Root::continuity_transition(const Block &b, Organization &state,
    const AgendaRequest &r, std::optional<U> replay, bool inherited) const {
    const auto &rules = *b.policy->organization_rules;
    const auto &a = std::get<Payload>(r.payload).act();
    const auto actor = r.actor;
    const auto tick = r.key.due;
    const auto id = r.key.id;
    const auto *p = post(rules, a.scope);
    const auto *config = continuity_for(rules, a.scope);
    const auto can = [&](EntityId where, Power power, EntityId target = {}) {
        return has_organization_authority(b, organization, actor, where, power, a.grant, tick, target, inherited);
    };
    const auto known = [&](U event, Op op) {
        return past(timeline.find(event), r) ? accepted(timeline, event, op) : nullptr;
    };
    if (a.operation == Op::audit_unit) {
        if (!enabled(rules) || !unit(rules, a.scope) || !can(a.scope, Power::staffing) ||
            a.value >= rules.continuity.size()) return {};
        return 0;
    }
    if (!p || !config) return {};
    const auto &c = *config;
    const auto *finding_event = state.audits.get(p->id);
    const auto *order_event = state.corrections.get(p->id);
    const auto audit = finding_event ? finding_event->id : 0;
    const auto correction = order_event ? order_event->id : 0;
    switch (a.operation) {
    case Op::audit_staff: {
        if (!can(p->unit, Power::staffing)) return {};
        auto count = replay ? *replay : staffing_snapshot(*this, b, state, *p, c, tick);
        if (!replay && std::ranges::any_of(r.causes, [&](const auto &edge) {
                return accepted(timeline, edge.id, Op::revoke_certificate) != nullptr;
            })) count |= issue(StaffingIssue::revoked_credential) << 16;
        if ((count >> 16) > issues_mask || (count & 255) > p->candidates.size() + 1 ||
            ((count >> 8) & 255) > (count & 255)) return {};
        state.audits.put(p->id, staffing_event(id, timeline, state, rules, *p, c));
        return count;
    }
    case Op::correct_staff: {
        const auto *finding = known(a.basis, Op::audit_staff);
        const auto measured = finding ? timeline.find(a.basis)->receipt.intervention & 255 : 0;
        const auto needed = measured < c.minimum_qualified ? c.minimum_qualified - measured : 1;
        if (!finding || finding->scope != p->id || !finding_event || audit != a.basis || a.value != (needed << 16 | c.priority) ||
            a.subject != c.responsible || !can(p->unit, Power::staffing, a.subject) ||
            !shortage(timeline.find(a.basis)->receipt.intervention, c) ||
            (correction && !get(state.closed, correction))) return {};
        // The requested headcount derives from this specific finding.
        state.corrections.put(p->id, {id, finding_event->unlisted});
        break;
    }
    case Op::publish_course: {
        const auto *order = known(a.basis, Op::correct_staff);
        if (!order || order->scope != a.scope || correction != a.basis || get(state.closed, a.basis) ||
            order->subject != actor || !can(p->unit, Power::command) || a.window.begin != tick ||
            !during(order->window, tick) ||
            a.window.end - tick != c.application_ticks || a.window.end >= order->window.end ||
            a.value > c.minimum_qualified) return {};
        const auto previous = get(state.current_course, correction);
        if (const auto *course = state.courses.get(previous); course &&
            (!course->resolution || course->selected > course->passed + course->failed)) return {};
        const auto *finding = timeline.find(audit);
        if (!finding || !shortage(finding->receipt.intervention, c)) return {};
        const auto qualified = finding->receipt.intervention & 255;
        const auto remaining = qualified >= c.minimum_qualified ? U{1} : c.minimum_qualified - qualified;
        if (a.value != remaining) return {};
        state.courses.put(id, {});
        state.current_course.put(correction, id);
        break;
    }
    case Op::consider_course:
    case Op::apply_course: {
        const auto *notice = known(a.basis, Op::publish_course);
        const auto *prior = state.courses.get(a.basis);
        if (!notice || !prior || notice->scope != a.scope || !during(notice->window, tick) ||
            get(state.closed, notice->basis) || !listed(*p, actor) || get(state.applications, Pair{a.basis, actor}) ||
            (!replay && (!eligible(*this, b, *p, actor, tick) ||
                !development_action_allowed(actor, c.application_action, tick) ||
                absent(timeline, state, actor, notice->window)))) return {};
        if (a.operation == Op::apply_course) {
            auto updated = *prior;
            ++updated.applications;
            state.courses.put(a.basis, updated);
            state.applications.put({a.basis, actor}, id);
        }
        break;
    }
    case Op::resolve_course: {
        const auto *notice = known(a.basis, Op::publish_course);
        const auto *prior = state.courses.get(a.basis);
        if (!notice || !prior || notice->scope != a.scope || prior->resolution || actor != c.responsible ||
            tick < notice->window.end || !can(p->unit, Power::command)) return {};
        auto updated = *prior;
        updated.resolution = id;
        state.courses.put(a.basis, updated);
        break;
    }
    case Op::select_course: {
        const auto *decision = known(a.basis, Op::resolve_course);
        const auto *notice = decision ? known(decision->basis, Op::publish_course) : nullptr;
        const auto *prior = decision ? state.courses.get(decision->basis) : nullptr;
        const auto *order = notice ? known(notice->basis, Op::correct_staff) : nullptr;
        if (!notice || !order || !prior || notice->scope != a.scope || actor != c.responsible ||
            !can(p->unit, Power::command, a.subject) || a.value > static_cast<U>(SelectionMode::mandatory) ||
            prior->selected >= notice->value || get(state.selections, Pair{decision->basis, a.subject}) ||
            !listed(*p, a.subject) || a.subject == c.instructor || a.window.end >= order->window.end ||
            get(state.trainee_busy, a.subject) || (!replay && !course_ready(*this, c, *p, a.subject, a.window)))
            return {};
        const auto application = get(state.applications, Pair{decision->basis, a.subject});
        if ((a.value == static_cast<U>(SelectionMode::voluntary) && !application) ||
            (a.value == static_cast<U>(SelectionMode::mandatory) && (!c.mandatory || application))) return {};
        auto updated = *prior;
        ++updated.selected;
        if (application) ++updated.voluntary;
        else state.designations.put(a.subject, id);
        state.courses.put(decision->basis, updated);
        state.selections.put({decision->basis, a.subject}, id);
        state.trainee_busy.put(a.subject, id);
        break;
    }
    case Op::run_course: {
        const auto *selection = known(a.basis, Op::select_course);
        if (!selection || selection->scope != a.scope || selection->subject != a.subject ||
            selection->window != a.window || a.target != c.instructor || a.value != c.training_action ||
            actor != c.responsible || !can(p->unit, Power::command, a.subject) ||
            get(state.training_runs, a.basis) || get(state.training_results, a.basis) ||
            (!replay && !course_operational(*this, a, tick, true))) return {};
        state.training_runs.put(a.basis, id);
        break;
    }
    case Op::evaluate_course: {
        const auto *selection = known(a.basis, Op::select_course);
        const auto call = selection ? training_call_id(timeline, *selection) : 0;
        const auto *course = state.courses.get(call);
        if (!selection || !course || selection->scope != a.scope || actor != c.responsible ||
            !can(p->unit, Power::credentials, selection->subject) || tick < selection->window.end ||
            get(state.training_results, a.basis)) return {};
        const auto run = get(state.training_runs, a.basis);
        const auto *progress = timeline.commitment(get(state.jobs, run));
        const auto *credit = progress ? b.receipts.get({progress->checkpoint, selection->subject}) : nullptr;
        const bool finished = progress && progress->state == CommitmentState::completed &&
            past(timeline.find(progress->continuation), r) && credit &&
            (credit->outcome == Outcome::applied || credit->outcome == Outcome::unchanged);
        const bool passed = finished && rules.training_pass(actor, selection->subject, c.training_action, *progress);
        if (replay && *replay != (passed ? 1U : 2U)) return {};
        auto updated = *course;
        if (passed) {
            ++updated.passed;
            const auto key = Organization::Certification{selection->subject, p->unit, p->qualification};
            state.credentials.put(key, id);
            const Organization::Certification contribution{selection->subject, {}, progress->checkpoint};
            if (!get(state.credentials, contribution)) {
                const Organization::ScopeKey owner{selection->subject, p->unit};
                const auto *old = state.careers.get(owner);
                auto career = old ? *old : organization::Career{};
                ++career.experience;
                state.careers.put(owner, career);
                state.credentials.put(contribution, id);
            }
        } else ++updated.failed;
        state.courses.put(call, updated);
        state.training_results.put(a.basis, id);
        state.trainee_busy.erase(selection->subject);
        return passed ? 1 : 2;
    }
    case Op::close_shortage: {
        const auto *order = known(a.basis, Op::correct_staff);
        if (!order || order->scope != a.scope || correction != a.basis || get(state.closed, a.basis) ||
            !can(p->unit, Power::staffing) || !audit) return {};
        const auto *finding = timeline.find(audit);
        if (a.value && !c.exceptional_closure) return {};
        if ((shortage(finding->receipt.intervention, c) ||
             (!replay && shortage(staffing_snapshot(*this, b, state, *p, c, tick), c))) && !a.value)
            return {};
        state.closed.put(a.basis, id);
        break;
    }
    case Op::defer_secondary: {
        const auto *review = known(a.basis, Op::review);
        const auto spare = duty(timeline, get(state.coverage, a.target));
        const auto *pause = act_of(timeline.find(get(state.deferred_posts, a.target)));
        if (!review || review->scope != p->id || timeline.find(a.basis)->receipt.intervention ||
            c.secondary_post != a.target || spare.person != a.subject || !during(spare.window, tick) ||
            !listed(*p, a.subject) || a.window != review->window || (pause && during(pause->window, tick)) ||
            !can(p->unit, Power::staffing, a.subject) || !qualified(timeline, state, a.subject, *p, a.window.end - 1))
            return {};
        state.deferred_posts.put(a.target, id);
        break;
    }
    case Op::redeploy_staff: {
        const auto *review = known(a.basis, Op::review);
        const auto spare = duty(timeline, get(state.coverage, a.target));
        if (!review || review->scope != p->id || timeline.find(a.basis)->receipt.intervention ||
            c.secondary_post != a.target || spare.person != a.subject || !during(spare.window, tick) ||
            !listed(*p, a.subject) || a.window != review->window || get(state.coverage, p->id) != a.basis ||
            !can(p->unit, Power::staffing, a.subject) || !qualified(timeline, state, a.subject, *p, a.window.end - 1) ||
            (!replay && !organization_available(b, a.subject, *p, tick, true))) return {};
        state.coverage.erase(a.target);
        state.coverage.put(p->id, id);
        state.duties.put(a.subject, id);
        break;
    }
    case Op::emergency_coverage: {
        const auto *review = known(a.basis, Op::review);
        if (!review || review->scope != p->id || timeline.find(a.basis)->receipt.intervention ||
            !c.provisional_qualification || !can(p->unit, Power::staffing, a.subject) ||
            a.target != c.emergency_supervisor || a.subject == a.target || !listed(*p, a.subject) ||
            a.window.begin != tick || a.window.end > review->window.end ||
            a.window.end - tick > c.emergency_ticks || get(state.coverage, p->id) != a.basis ||
            encumbered(timeline, state, a.subject, p->id, a.window)) return {};
        auto alternative = *p;
        alternative.qualification = c.provisional_qualification;
        if (!qualified(timeline, state, a.subject, alternative, tick) ||
            !qualified(timeline, state, a.target, *p, a.window.end - 1) ||
            !qualified(timeline, state, a.subject, alternative, a.window.end - 1) ||
            absent(timeline, state, a.target, a.window) || absent(timeline, state, a.subject, a.window) ||
            (!replay && (!organization_available(b, a.subject, alternative, tick, true) ||
                         !organization_available(b, a.target, *p, tick, true)))) return {};
        state.coverage.put(p->id, id);
        state.duties.put(a.subject, id);
        break;
    }
    case Op::supervised_work: {
        const auto *coverage = known(a.basis, Op::emergency_coverage);
        if (!coverage || coverage->scope != a.scope || coverage->subject != a.subject || coverage->target != a.target ||
            coverage->window != a.window || a.value != c.supervised_action ||
            !can(p->unit, Power::command, a.subject) || get(state.coverage, p->id) != a.basis ||
            get(state.closed, a.basis) || (!replay && (!supervised_available(*this, a.basis, *p, tick) ||
                                                     busy(a.subject) || busy(a.target)))) return {};
        state.closed.put(a.basis, id);
        break;
    }
    case Op::escalate_staff:
    case Op::contingency: {
        const auto *basis = timeline.find(a.basis);
        const auto *notice = act_of(basis);
        if (!past(basis, r) || !notice || notice->scope != a.scope || basis->receipt.state != TimedState::accepted ||
            !can(p->unit, Power::staffing) ||
            (notice->operation != Op::review && notice->operation != Op::resolve_course &&
             notice->operation != Op::audit_staff && notice->operation != Op::escalate_staff)) return {};
        if (a.operation == Op::escalate_staff && notice->operation == Op::review &&
            get(state.coverage, p->id) != a.basis) return {};
        state.contingencies.put(p->id, id);
        break;
    }
    default: return {};
    }
    return 0;
}

TimelineStatus Campaign::dispatch_continuity(const AgendaRecord &record) {
    using enum TimelineStatus;
    auto &t = root->timeline;
    const auto &s = root->organization;
    const auto &rules = *root->policy().organization_rules;
    const auto &a = *act_of(&record);
    const auto id = record.request.key.id;
    const auto actor = record.request.actor;
    const auto tick = now();
    const auto later = [tick](U delta) { return tick + std::min(delta, UINT64_MAX - tick); };
    const auto emit = [&](U due, EntityId responsible, Act act) {
        AgendaRequest next;
        next.key = {due, AgendaClass::control, t.last_agenda_id() + 1};
        next.actor = responsible;
        next.payload.emplace<Payload>(act);
        next.causes.push_back({id, CauseKind::requires_success});
        const auto status = t.schedule(root->world, next);
        if (status != completed) throw status;
    };
    const auto first = t.last_agenda_id() + 1;
    const auto previous = t.state_.continuation;
    try {
        if (a.operation == Op::audit_unit) {
            for (std::size_t n = static_cast<std::size_t>(a.value); n < rules.continuity.size(); ++n) {
                if (n == a.value + 16) {
                    emit(tick, actor, {Op::audit_unit, a.scope, {}, {}, 0, a.grant, n, {}});
                    break;
                }
                const auto &c = rules.continuity[n];
                if (inside(rules, post(rules, c.post)->unit, a.scope))
                    emit(tick, actor, {Op::audit_staff, c.post, {}, {}, 0, a.grant, 1, {}});
            }
            return completed;
        }
        const auto *p = post(rules, a.scope);
        const auto *config = continuity_for(rules, a.scope);
        if (!p || !config) return completed;
        const auto &c = *config;
        const auto send_audit = [&](U due, U cadence = 0) {
            emit(due, c.supervisor, {Op::audit_staff, p->id, {}, {}, 0, 0, cadence, {}});
        };
        switch (a.operation) {
        case Op::review: {
            if (tick >= a.window.end || record.receipt.intervention) break;
            bool available = false;
            U response_delay = 1;
            if (c.secondary_post.is_valid()) {
                const auto *secondary = post(rules, c.secondary_post);
                const auto occupied = duty(t, get(s.coverage, secondary->id));
                if (listed(*p, occupied.person) && during(occupied.window, tick) &&
                    root->organization_available(root->block(), occupied.person, *p, tick, false) &&
                    qualified(t, s, occupied.person, *p, a.window.end - 1)) {
                    if (!root->busy(occupied.person)) {
                        emit(tick, c.responsible, {Op::redeploy_staff, p->id, occupied.person, secondary->id,
                                                  id, 0, 0, a.window});
                        available = true;
                    } else if (a.window.end - tick > 2) {
                        const auto job = get(s.jobs, get(s.orders, secondary->id));
                        const auto *progress = t.commitment(job);
                        const auto *pause = act_of(t.find(get(s.deferred_posts, secondary->id)));
                        if (progress && progress->state < CommitmentState::completed &&
                            (!pause || !during(pause->window, tick))) {
                            emit(tick, c.responsible, {Op::defer_secondary, p->id, occupied.person, secondary->id,
                                                      id, 0, 0, a.window});
                            available = true;
                            response_delay = 3;
                        }
                    }
                }
            }
            if (!available && c.provisional_qualification) {
                const U end = std::min(a.window.end, later(c.emergency_ticks));
                auto partial = *p;
                partial.qualification = c.provisional_qualification;
                for (auto person : p->candidates) {
                    if (person == c.emergency_supervisor || encumbered(t, s, person, p->id, {tick, end}) ||
                        !root->organization_available(root->block(), person, partial, tick, true) ||
                        !qualified(t, s, person, partial, end - 1) ||
                        !root->organization_available(root->block(), c.emergency_supervisor, *p, tick, true) ||
                        absent(t, s, c.emergency_supervisor, {tick, end})) continue;
                    emit(tick, c.responsible, {Op::emergency_coverage, p->id, person, c.emergency_supervisor,
                                              id, 0, 0, {tick, end}});
                    available = true;
                    break;
                }
            }
            if (c.critical && (!available || response_delay < a.window.end - tick))
                emit(available ? later(response_delay) : tick, c.supervisor,
                     {Op::escalate_staff, p->id, {}, {}, id, 0, 1, {}});
            if (!record.request.causes.empty()) {
                const auto *leave = act_of(t.find(record.request.causes.front().id));
                if (leave && leave->operation == Op::absence && tick < leave->window.end &&
                    leave->window.end < a.window.end)
                    emit(leave->window.end, c.responsible, {Op::review, p->id, {}, {}, 0, 0, 0,
                        {leave->window.end, a.window.end}});
            }
            send_audit(tick);
            break;
        }
        case Op::emergency_coverage: {
            if (c.supervised_action && procedure_ticks(root->policy(), c.supervised_action) + 1 < a.window.end - tick)
                emit(tick, c.responsible, {Op::supervised_work, p->id, a.subject, a.target, id, 0,
                                         c.supervised_action, a.window});
            const auto prior = accepted(t, a.basis, Op::review);
            if (prior && a.window.end < prior->window.end)
                emit(a.window.end, c.responsible, {Op::review, p->id, {}, {}, 0, 0, 0,
                     {a.window.end, prior->window.end}});
            break;
        }
        case Op::defer_secondary: {
            const auto job = get(s.jobs, get(s.orders, a.target));
            const auto *planned = t.find(job);
            if (planned && std::ranges::any_of(planned->request.causes, [&](const auto &edge) {
                    return edge.kind == CauseKind::association && t.find(edge.id)->request.actor == a.subject;
                })) {
                const auto &origin = std::get<AgendaCommitmentStep>(planned->request.payload).operation;
                AgendaRequest cancel;
                cancel.actor = a.subject;
                cancel.key = {later(1), AgendaClass::control, t.last_agenda_id() + 1};
                auto &step = cancel.payload.emplace<AgendaCommitmentStep>().operation;
                step.operation = CommitmentOperation::cancel;
                step.commitment = job;
                step.principal = origin.principal;
                step.authority = origin.authority;
                step.provenance = origin.provenance;
                cancel.causes.push_back({job, CauseKind::association});
                cancel.causes.push_back({id, CauseKind::requires_success});
                const auto status = t.schedule(root->world, cancel);
                if (status != completed) throw status;
            }
            emit(later(2), c.responsible, {Op::review, p->id, {}, {}, 0, 0, 0, {later(2), a.window.end}});
            break;
        }
        case Op::redeploy_staff:
            send_audit(tick);
            break;
        case Op::audit_staff: {
            if (a.value == 1 && c.audit_interval && later(c.audit_interval) != UINT64_MAX)
                emit(later(c.audit_interval), actor, {Op::audit_staff, p->id, {}, {}, 0, a.grant, 1, {}});
            const auto *current = s.corrections.get(p->id);
            const auto correction = current ? current->id : 0;
            if (!c.automatic || actor != c.supervisor) break;
            if (!shortage(record.receipt.intervention, c)) {
                if (correction && !get(s.closed, correction))
                    emit(tick, actor, {Op::close_shortage, p->id, {}, {}, correction, 0, 0, {}});
            } else if (!correction || get(s.closed, correction)) {
                const auto trained = record.receipt.intervention & 255;
                const auto additional = trained < c.minimum_qualified ? c.minimum_qualified - trained : 1;
                if (later(c.correction_ticks) != UINT64_MAX)
                    emit(tick, actor, {Op::correct_staff, p->id, c.responsible, {}, id, a.grant,
                                       additional << 16 | c.priority, {tick, later(c.correction_ticks)}});
            } else if (a.value == 2) {
                const auto *order = accepted(t, correction, Op::correct_staff);
                const auto needed = U{c.application_ticks} + procedure_ticks(root->policy(), c.training_action) + 4;
                if (order && later(needed) < order->window.end) {
                    const auto count = record.receipt.intervention & 255;
                    const auto missing = count < c.minimum_qualified ? c.minimum_qualified - count : 1;
                    emit(tick, c.responsible, {Op::publish_course, p->id, {}, {}, correction, 0, missing,
                                              {tick, later(c.application_ticks)}});
                } else emit(tick, actor, {Op::escalate_staff, p->id, {}, {}, id, 0, 2, {}});
            }
            break;
        }
        case Op::correct_staff: {
            const auto count = t.find(a.basis)->receipt.intervention & 255;
            const auto missing = count < c.minimum_qualified ? c.minimum_qualified - count : 1;
            if (c.automatic && later(c.application_ticks) < a.window.end) {
                emit(tick, c.responsible, {Op::publish_course, p->id, {}, {}, id, 0, missing,
                                          {tick, later(c.application_ticks)}});
                send_audit(a.window.end, 2);
            }
            break;
        }
        case Op::publish_course:
            for (auto candidate : p->candidates)
                if (candidate != c.instructor && eligible(*root, root->block(), *p, candidate, tick) &&
                    !absent(t, s, candidate, a.window))
                    emit(tick, candidate, {Op::consider_course, p->id, {}, {}, id, 0, 0, {}});
            emit(a.window.end, actor, {Op::resolve_course, p->id, {}, {}, id, a.grant, 0, {}});
            break;
        case Op::consider_course: {
            auto view = project_decision(actor);
            const auto selected = autonomy::select(view.options(), tick);
            if (selected.choice && selected.choice->key.action == c.application_action)
                emit(tick, actor, {Op::apply_course, p->id, {}, {}, a.basis, 0, 0, {}});
            break;
        }
        case Op::resolve_course: {
            const auto *notice = accepted(t, a.basis, Op::publish_course);
            const auto *correction = accepted(t, notice->basis, Op::correct_staff);
            struct Ranked {
                EntityId person;
                bool volunteer{};
                std::int32_t score{};
                CandidateEvidence file;
                U lot{};
            };
            std::vector<Ranked> candidates(0);
            for (auto person : p->candidates) {
                if (person == c.instructor || !eligible(*root, root->block(), *p, person, tick)) continue;
                const auto volunteer = get(s.applications, Pair{a.basis, person}) != 0;
                if (!volunteer && !c.mandatory) continue;
                const auto file = evidence(*root, *p, c, person, tick);
                const auto score = rules.suitability(actor, p->id, file);
                if (score >= 0) candidates.push_back({person, volunteer, score, file, mix(a.basis ^ mix(person.value()))});
            }
            std::ranges::sort(candidates, [&](const Ranked &x, const Ranked &y) {
                if (x.volunteer != y.volunteer) return x.volunteer;
                switch (c.criteria) {
                case SelectionCriteria::lottery:
                    if (x.lot != y.lot) return x.lot < y.lot;
                    break;
                case SelectionCriteria::rotation:
                    if (x.file.last_designation != y.file.last_designation)
                        return x.file.last_designation < y.file.last_designation;
                    break;
                case SelectionCriteria::merit:
                    if (x.file.merit != y.file.merit) return x.file.merit > y.file.merit;
                    if (x.file.experience != y.file.experience) return x.file.experience > y.file.experience;
                    break;
                default:
                    if (x.score != y.score) return x.score > y.score;
                    if (c.criteria == SelectionCriteria::combined && x.file.experience != y.file.experience)
                        return x.file.experience > y.file.experience;
                    break;
                }
                if (x.file.aptitude != y.file.aptitude) return x.file.aptitude > y.file.aptitude;
                if (x.file.seniority != y.file.seniority) return x.file.seniority > y.file.seniority;
                return x.person < y.person;
            });
            U next = later(1);
            const U span = procedure_ticks(root->policy(), c.training_action) + 2;
            U selected = 0;
            for (const auto &candidate : candidates) {
                if (selected == notice->value || correction->window.end <= next ||
                    span + 1 >= correction->window.end - next) break;
                const CommitmentWindow window{next, next + span};
                if (!course_ready(*root, c, *p, candidate.person, window) ||
                    !root->has_organization_authority(root->block(), s, actor, p->unit, Power::command,
                                                      a.grant, tick, candidate.person)) continue;
                emit(tick, actor, {Op::select_course, p->id, candidate.person, {}, id, a.grant,
                    static_cast<U>(candidate.volunteer ? SelectionMode::voluntary : SelectionMode::mandatory), window});
                ++selected;
                next = window.end + 1;
            }
            if (!selected) emit(tick, c.supervisor, {Op::escalate_staff, p->id, {}, {}, id, 0, 2, {}});
            break;
        }
        case Op::select_course:
            emit(a.window.begin, actor, {Op::run_course, p->id, a.subject, c.instructor, id, a.grant,
                                          c.training_action, a.window});
            emit(a.window.end, actor, {Op::evaluate_course, p->id, {}, {}, id, a.grant, 0, {}});
            break;
        case Op::supervised_work:
        case Op::run_course: {
            const auto view = project_decision(a.subject, static_cast<std::uint32_t>(a.value));
            if (view.count != 1) return completed;
            const auto &candidate = view.candidates[0];
            const autonomy::Intention intent{id, candidate.key, std::min(candidate.end, a.window.end), 0};
            const std::array members{std::min(a.subject, a.target), std::max(a.subject, a.target)};
            const auto result = admit_session(first, a.subject, members, intent, nullptr, id);
            return result == authorization_required || result == invalid_request ? completed : result;
        }
        case Op::evaluate_course: {
            const auto *selection = accepted(t, a.basis, Op::select_course);
            const auto call = training_call_id(t, *selection);
            const auto *course = s.courses.get(call);
            if (course->passed + course->failed == course->selected) send_audit(later(1), 2);
            break;
        }
        case Op::escalate_staff:
            emit(tick, c.supervisor, {Op::contingency, p->id, {}, {}, id, 0, a.value, {}});
            break;
        default: break;
        }
    } catch (TimelineStatus error) {
        t.discard_appended(first, previous);
        return error;
    } catch (...) {
        t.discard_appended(first, previous);
        throw;
    }
    return completed;
}

std::optional<StaffingReport> Campaign::staffing_report(EntityId principal, EntityId seat, U grant) const {
    if (!root || root->partial() || !root->policy().organization_rules || !active(root->world, principal))
        return {};
    const auto &rules = *root->policy().organization_rules;
    const auto *p = post(rules, seat);
    const auto &s = root->organization;
    if (!p || !root->has_organization_authority(root->block(), s, principal, p->unit,
                                                Power::staffing, grant, now())) return {};
    const auto *finding = s.audits.get(seat);
    if (!finding) return {};
    const auto *instruction = s.corrections.get(seat);
    // Authorize both historical projections and the live roster. Public
    // acceptance of an act does not publish its derived staffing figures.
    if (root->development_state) {
        const auto readable = [&](const Organization::StaffingEvent &event) {
            return !event.unlisted || std::ranges::all_of(*event.unlisted, [&](EntityId owner) {
                return root->development_read_allowed(principal, owner);
            });
        };
        if (!readable(*finding) || (instruction && !readable(*instruction))) return {};
        const auto permitted = [&](const Post& post) {
            const auto titular = duty(root->timeline, get(s.appointments, post.id)).person;
            const auto assignment = duty(root->timeline, get(s.coverage, post.id));
            const auto* emergency = accepted(root->timeline, assignment.event, Op::emergency_coverage);
            const auto* continuity = continuity_for(rules, post.id);
            return root->development_read_allowed(principal, titular) &&
                root->development_read_allowed(principal, assignment.person) &&
                (!emergency || root->development_read_allowed(principal, emergency->target)) &&
                (!continuity || root->development_read_allowed(principal, continuity->emergency_supervisor)) &&
                std::ranges::all_of(post.candidates, [&](EntityId e) { return root->development_read_allowed(principal, e); });
        };
        if (!permitted(*p)) return {};
        if (const auto* c = continuity_for(rules, seat))
            for (const auto peer : c->competing_posts)
                if (!permitted(*post(rules, peer))) return {};
    }
    const auto audit = finding->id;
    const auto *r = root->timeline.find(audit);
    const auto value = r->receipt.intervention;
    const auto correction = instruction ? instruction->id : 0;
    const auto *order = accepted(root->timeline, correction, Op::correct_staff);
    return StaffingReport{audit, r->request.key.due, correction, get(s.current_course, correction),
        get(s.closed, correction), get(s.contingencies, seat), seat, r->request.actor,
        static_cast<std::uint16_t>(value & 255), static_cast<std::uint16_t>((value >> 8) & 255),
        static_cast<std::uint16_t>(value >> 16), order ? order->subject : EntityId{},
        order ? order->window.end : 0, static_cast<std::uint16_t>(order ? order->value >> 16 : 0),
        static_cast<std::uint16_t>(order ? order->value & 0xffff : 0)};
}

std::optional<CourseNotice> Campaign::course_notice(EntityId principal, U call, U grant) const {
    if (!root || root->partial() || !root->policy().organization_rules) return {};
    const auto *notice = accepted(root->timeline, call, Op::publish_course);
    if (!notice) return {};
    const auto *p = post(*root->policy().organization_rules, notice->scope);
    const auto *r = root->timeline.find(call);
    if (!p || !relationship_visible(*root, principal, *p, r->request.actor, grant)) return {};
    const auto *c = continuity_for(*root->policy().organization_rules, p->id);
    const auto *progress = root->organization.courses.get(call);
    return CourseNotice{call, notice->basis, r->request.key.due, notice->window.end, progress->resolution,
        r->request.actor, p->unit, p->id, c->instructor, p->qualification, c->training_action, c->application_action,
        static_cast<std::uint16_t>(notice->value), progress->applications, progress->selected,
        progress->passed, progress->failed, c->criteria, c->mandatory};
}

std::vector<CourseNotice> Campaign::course_notices(EntityId principal, EntityId scope, U after, U grant) const {
    std::vector<CourseNotice> notices(0);
    if (!root || root->partial() || !root->policy().organization_rules || !active(root->world, principal))
        return notices;
    const auto &rules = *root->policy().organization_rules;
    if (!unit(rules, scope)) return notices;
    root->organization.courses.each([&](U id, const Organization::Course &) {
        if (id <= after || notices.size() == 64) return;
        const auto *seat = post(rules, accepted(root->timeline, id, Op::publish_course)->scope);
        if (inside(rules, seat->unit, scope))
            if (const auto visible = course_notice(principal, id, grant)) notices.push_back(*visible);
    });
    return notices;
}

std::optional<TrainingRecord> Campaign::training_record(EntityId principal, U call, EntityId trainee, U grant) const {
    const auto visible = course_notice(principal, call, grant);
    if (!visible || (principal != trainee && principal != visible->issuer &&
        !root->has_organization_authority(root->block(), root->organization, principal,
                                         visible->unit, Power::credentials, grant, now(), trainee))) return {};
    const auto &s = root->organization;
    const auto selection = get(s.selections, Pair{call, trainee});
    if (!selection) return {};
    const auto *selected = accepted(root->timeline, selection, Op::select_course);
    const auto result = get(s.training_results, selection);
    const auto outcome = !result ? CourseOutcome::pending :
        root->timeline.find(result)->receipt.intervention == 1 ? CourseOutcome::passed : CourseOutcome::failed;
    return TrainingRecord{selection, get(s.jobs, get(s.training_runs, selection)), result, visible->instructor,
                          static_cast<SelectionMode>(selected->value), outcome};
}

TimelineStatus Campaign::staffing_changes(const AgendaRecord &event) {
    using enum TimelineStatus;
    const auto &rules = *root->policy().organization_rules;
    if (rules.continuity.empty()) return completed;
    if (event.receipt.state != TimedState::accepted) return completed;
    const auto &a = *act_of(&event);
    if (a.operation != Op::absence && a.operation != Op::return_to_duty && a.operation != Op::revoke_certificate &&
        a.operation != Op::certify && a.operation != Op::affiliate && a.operation != Op::appoint &&
        a.operation != Op::release) return completed;
    auto &t = root->timeline;
    for (const auto &c : rules.continuity) {
        if (!root->organization.audits.get(c.post)) continue;
        const auto *seat = post(rules, c.post);
        const auto titular = duty(t, get(root->organization.appointments, seat->id)).person;
        if (a.scope != seat->id && !(inside(rules, seat->unit, a.scope) &&
            (a.subject == titular || listed(*seat, a.subject)))) continue;
        AgendaRequest next;
        next.key = {now(), AgendaClass::control, t.last_agenda_id() + 1};
        next.actor = c.supervisor;
        next.payload.emplace<Payload>(Act{Op::audit_staff, seat->id, {}, {}, 0, 0, 0, {}});
        next.causes.push_back({event.request.key.id, CauseKind::requires_success});
        const auto status = t.schedule(root->world, next);
        if (status != completed) return status;
    }
    return completed;
}
} // namespace corerpg::psych
