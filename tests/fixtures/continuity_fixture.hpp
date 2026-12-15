#pragma once
#include "organization_fixture.hpp"

namespace continuity_fixture {
using namespace organization_fixture;
constexpr EntityId candidate{12}, outsider{13}, reserve_supervisor{14};
constexpr U qualification = 71, provisional = 72;
constexpr unsigned course_action = 4;
constexpr U authority_mask = 1 | 2 | 4;
enum class Applicants { one, none, many };
template<Applicants volunteers> bool outlook(const Input &in, Proposal &q) noexcept {
    const auto *effect = transfer(in.terminal.request);
    if (!effect) return true;
    if (effect->action_kind == 1) {
        if (!personal_fixture::propose(in, q)) return false;
        const bool interested = volunteers == Applicants::many ||
            (volunteers == Applicants::one && in.recipient == learner);
        q.interests[0].amount = interested ? 32 : -20;
    } else if (in.training_mode) {
        q.values[q.count++] = {{6}, 1};
        q.interests[q.scores++] = {{1}, *in.training_mode == org::SelectionMode::voluntary ? 3 : -3};
    }
    return true;
}

inline Policy training(Applicants applicants = Applicants::one, bool failures = false, bool emergency = false) {
    auto p = cooperative();
    p.descriptor.rules_manifest.push_back(static_cast<unsigned char>(applicants));
    p.propose = applicants == Applicants::one ? outlook<Applicants::one> :
        applicants == Applicants::none ? outlook<Applicants::none> : outlook<Applicants::many>;
    auto &rules = *p.organization_rules;
    rules.manifest.push_back(static_cast<unsigned char>(failures));
    rules.units[1].steward = witness;
    rules.posts[0].qualification = qualification;
    rules.posts[0].candidates = {helper, learner, stranger, candidate};
    rules.posts[0].automatic_work = false;
    auto &config = rules.continuity.emplace_back();
    config.post = lead_post;
    config.supervisor = reporter;
    config.responsible = witness;
    config.instructor = witness;
    config.minimum_qualified = 3;
    config.application_action = 3;
    config.training_action = course_action;
    config.forecast = 9;
    config.application_ticks = 3;
    config.correction_ticks = 96;
    config.priority = 6;
    config.mandatory = config.automatic = config.critical = true;
    rules.suitability = [](EntityId, EntityId, const org::CandidateEvidence &file) noexcept {
        if (file.person == candidate) return std::int32_t{-1};
        return file.person == helper ? 900 : file.person == learner ? 600 : 400;
    };
    rules.expected_performance = [](EntityId, const org::CandidateEvidence &file) noexcept {
        return file.person == helper ? 90 : 60;
    };
    rules.training_pass = failures ?
        +[](EntityId, EntityId person, std::uint32_t, const CommitmentProgress &) noexcept { return person != stranger; } :
        +[](EntityId, EntityId, std::uint32_t, const CommitmentProgress &) noexcept { return true; };
    auto &autonomy = *p.autonomy_rules;
    ai::Rule regular;
    regular.action = 1;
    regular.version = 1;
    regular.end = 180;
    auto application = regular;
    application.action = 3;
    application.interest = 1;
    application.weights[static_cast<std::size_t>(ai::Signal::interest)] = 9;
    auto lesson = regular;
    lesson.action = course_action;
    lesson.cost = 1;
    autonomy.catalog = {regular, application, lesson};
    ai::Procedure seminar{course_action, 12, 7, 17, ai::Contact::cooperation, 2, {}, reporter, {}, 0, 1,
        {{1, 2, witness, 1, "stock", "stock"}, {2, 2, witness, 1, "stock", "stock"}}};
    auto ordinary = seminar;
    ordinary.action = 1;
    ordinary.provenance = 15;
    ordinary.stages = {{1, 2, witness, 1, "stock", "stock"}};
    autonomy.procedures = {ordinary, seminar};
    autonomy.consent = [](EntityId, EntityId, ai::Contact, const ai::Candidate &) noexcept { return true; };
    p.authorize = [](const WorldState &world, const AgendaRequest &request, const AgendaRecord *prior) noexcept {
        const auto *effect = transfer(request);
        return (effect && effect->provenance == 17 && effect->authority == 7 && effect->principal == 12 &&
            effect->debit == "stock" && effect->credit == "stock") || personal_fixture::authorize(world, request, prior);
    };
    if (emergency) {
        config.provisional_qualification = provisional;
        config.emergency_supervisor = reserve_supervisor;
        config.emergency_ticks = 6;
        config.supervised_action = 5;
        auto supervised_rule = lesson;
        supervised_rule.action = 5;
        autonomy.catalog.push_back(supervised_rule);
        auto supervised = ordinary;
        supervised.action = 5;
        supervised.provenance = 18;
        autonomy.procedures.push_back(supervised);
        p.authorize = [](const WorldState &world, const AgendaRequest &request, const AgendaRecord *prior) noexcept {
            const auto *effect = transfer(request);
            return (effect && (effect->provenance == 17 || effect->provenance == 18) &&
                effect->authority == 7 && effect->principal == 12 && effect->debit == "stock" &&
                effect->credit == "stock") || personal_fixture::authorize(world, request, prior);
        };
    }
    return p;
}

inline U queue(Campaign &world, U tick, EntityId actor, const Act &act) {
    const auto id = world.last_agenda_id() + 1;
    if (world.organize(id, tick, actor, act) != completed)
        throw std::runtime_error("organization admission " + std::to_string(id));
    return id;
}
inline void until(Campaign &world, U tick, std::size_t batch = 64) {
    for (unsigned loops = 0; loops < 512; ++loops) {
        auto result = world.advance(tick, {batch, 64, 64, 64});
        if (!result.more && result.status == completed) return;
        if (result.status != TimelineStatus::action_limit && result.status != TimelineStatus::effect_limit &&
            result.status != TimelineStatus::event_limit)
            throw std::runtime_error("advance " + std::to_string(static_cast<unsigned>(result.status)));
    }
    throw std::runtime_error("organization did not drain");
}

inline void seed(Campaign &world, const Policy &p, bool has_instructor = true, bool legacy = false,
          bool extra = false) {
    WorldState w;
    Timeline timeline;
    RandomStreams rng{42};
    std::vector<typed::EntityEnrollment> people;
    const std::array props{typed::InitialProperty{stock, amount(1000)}};
    for (int i = 0; i < 14; ++i)
        people.push_back({w.create_entity(), person, typed::Lifecycle::active, props});
    const std::array actors{helper, learner, stranger, witness, candidate, reserve_supervisor};
    for (const auto a : actors) {
        for (const auto b : actors)
            if (a != b) (void)w.learn_fact(a, FactKey{b});
        (void)w.learn_fact(a, FactKey{reporter});
    }
    if (typed::TypedState::activate(w, timeline, schema(), people) != typed::StateStatus::ok)
        throw std::runtime_error("activate");
    auto catalog = p;
    if (legacy) catalog.organization_rules->continuity.clear();
    if (world.create(Persistence::capture(w, rng), config(), profile(), catalog, branch) != ok)
        throw std::runtime_error("create continuity");
    const auto enroll = [&](EntityId person) {
        const auto id = world.last_agenda_id() + 1;
        auto event = gift(id, 1, 1, person, id == 1);
        if (world.schedule(event) != completed) throw std::runtime_error("enrollment schedule");
        return id;
    };
    (void)enroll(learner);
    (void)enroll(stranger);
    (void)enroll(witness);
    (void)enroll(candidate);
    const auto reserve_evidence = enroll(reserve_supervisor);
    until(world, 1);
    AgendaRequest r;
    r.key = {2, AgendaClass::autonomous, world.last_agenda_id() + 1};
    r.actor = helper;
    auto &op = r.payload.emplace<AgendaCommitmentStep>().operation;
    op.operation = CommitmentOperation::register_resource;
    op.resource = reporter;
    op.quantity = 2;
    op.principal = 12;
    op.authority = 7;
    op.provenance = 90;
    if (world.schedule(r) != completed) throw std::runtime_error("course installation");
    for (auto actor : actors)
        queue(world, 3, reporter, {Op::affiliate, workshop_unit, actor, {}, 0, 0, 1});
    auto assess = queue(world, 3, reporter, {Op::assess, workshop_unit, helper, {}, 1, 0, 9});
    queue(world, 3, reporter, {Op::certify, workshop_unit, helper, {}, assess, 0, qualification});
    if (extra) {
        assess = queue(world, 3, reporter, {Op::assess, workshop_unit, learner, {}, 1, 0, 6});
        queue(world, 3, reporter, {Op::certify, workshop_unit, learner, {}, assess, 0, provisional});
        assess = queue(world, 3, reporter, {Op::assess, workshop_unit, reserve_supervisor, {}, reserve_evidence, 0, 8});
        queue(world, 3, reporter, {Op::certify, workshop_unit, reserve_supervisor, {}, assess, 0, qualification});
    }
    queue(world, 3, reporter, {Op::appoint, lead_post, helper, {}, 0, 0, 0, {3, 150}});
    queue(world, 3, reporter, {Op::review, lead_post, {}, {}, 0, 0, 0, {3, 150}});
    if (!has_instructor)
        queue(world, 3, witness, {Op::absence, workshop_unit, witness, {}, 0, 0, 9, {3, 145}});
    until(world, 3);
}
} // namespace continuity_fixture
