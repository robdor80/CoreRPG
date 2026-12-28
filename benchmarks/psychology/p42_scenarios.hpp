#pragma once

// Included by the cumulative bank after its shared fixture definitions.
namespace p42 {
namespace ai = corerpg::psych::autonomy;
namespace i6 = corerpg::detail::i6;
namespace i7 = corerpg::detail::i7;
using Op = org::Operation;
constexpr U frontier = training_tick + 6;
constexpr U begin = training_tick - 3;
constexpr EntityId routine_permit{85}, care_permit{86}, leisure_permit{87}, study_permit{88},
    duty_permit{90}, meeting_room{91}, shift_priority{92}, delivery{93};
constexpr std::array permits{routine_permit, care_permit, leisure_permit, study_permit,
    duty_permit, meeting_room, shift_priority, delivery};
constexpr std::array<std::uint8_t, 4> manifest{'P', '4', '2', 'B'};
constexpr U evidence_kind = 4;
constexpr std::uint32_t method = 34, alternate = 35, duty = 37, meeting = 22;

// Two conflicts per group, with one autonomous initiative per participant.
// Use the observation's room as the I6 scope for both directions.
constexpr std::array rooms{meeting_room, EntityId{94}, EntityId{95}};
EntityId room(U group, bool congested = false) {
    return congested ? meeting_room : rooms.at(group / (initiatives::max_open_scope / 4));
}

EntityId resident_in(U group, U scenario) { return resident(1000 * group + 901 + 3 * scenario); }
EntityId peer_in(U group, U scenario) { return EntityId{resident_in(group, scenario).value() + 101}; }
EntityId post(U group, U scenario) { return EntityId{resident_in(group, scenario).value() - 3}; }

void seed(WorldState& world, std::vector<typed::EntityEnrollment>& people,
          std::span<const typed::InitialProperty> properties, U population, bool congested) {
    for (auto entity : permits)
        people.push_back({entity, person, typed::Lifecycle::active, properties});
    for (U group = 0; group < population / 1000; ++group) {
        if (group && room(group, congested) != room(group - 1, congested))
            people.push_back({room(group, congested), person, typed::Lifecycle::active, properties});
        for (U scenario = 0; scenario < 10; ++scenario) {
            const auto actor = resident_in(group, scenario);
            const auto peer = peer_in(group, scenario);
            const auto credential = permits[std::min<U>(scenario, 3)];
            if (scenario < 5) (void)world.learn_fact(actor, FactKey{credential});
            if (scenario < 3) (void)world.learn_fact(actor, FactKey{shift_priority});
            if (scenario == 4) (void)world.learn_fact(actor, FactKey{delivery});
            if (scenario >= 5 && scenario < 8) {
                people.push_back({post(group, scenario), person, typed::Lifecycle::active, properties});
                for (auto member : {actor, peer}) {
                    if (member == actor || scenario != 7) {
                        if (!world.has_relation({member, organizational_affiliation, operations}))
                            check(world.add_relation({member, organizational_affiliation, operations}) ==
                                  RelationChange::applied);
                    }
                }
            }
            if (scenario >= 8) {
                (void)world.learn_fact(actor, FactKey{peer});
                (void)world.learn_fact(peer, FactKey{actor});
                (void)world.learn_fact(actor, FactKey{room(group, congested)});
                (void)world.learn_fact(peer, FactKey{room(group, congested)});
                (void)world.learn_fact(actor, FactKey{initiative_scope(2)});
                (void)world.learn_fact(peer, FactKey{initiative_scope(2)});
            }
        }
    }
}

void posts(org::Rules& organization, U population) {
    for (U group = 0; group < population / 1000; ++group)
        for (U scenario = 5; scenario < 8; ++scenario) {
            auto& seat = organization.posts.emplace_back();
            seat.id = post(group, scenario);
            seat.unit = operations;
            seat.action = duty;
            seat.automatic_work = true;
            seat.candidates = {resident_in(group, scenario)};
            if (scenario != 7) seat.candidates.push_back(peer_in(group, scenario));
        }
    std::ranges::sort(organization.posts, {}, &org::Post::id);
}

bool consent(EntityId actor, EntityId initiator, ai::Contact,
             const ai::Candidate& option) noexcept {
    if (option.key.action == meeting)
        return option.gates.allow() && option.signals[static_cast<std::size_t>(ai::Signal::memory)] >= 0;
    if (option.key.action >= 20)
        return option.gates.allow() && (option.key.action != 24 || actor == initiator);
    return option.gates.allow() &&
        option.signals[static_cast<std::size_t>(ai::Signal::interest)] >= -100;
}

void configure(Policy& policy, initiatives::Catalog& initiatives) {
    auto& ai_rules = *policy.autonomy_rules;
    ai_rules.consent = consent;
    ai_rules.manifest.insert(ai_rules.manifest.end(), manifest.begin(), manifest.end());
    const auto add = [&](std::uint32_t action, EntityId credential, U start, U end, int cost,
                         std::initializer_list<ai::Stage> stages) {
        auto& rule = ai_rules.catalog.emplace_back();
        rule.action = action;
        rule.version = 1;
        rule.credential = FactKey{credential};
        rule.begin = start;
        rule.end = end;
        rule.cost = static_cast<std::int16_t>(cost);
        rule.weights[static_cast<std::size_t>(ai::Signal::cost)] = -10;
        ai_rules.procedures.push_back({action, 12, 7, 200 + action, ai::Contact::individual,
            1, {}, {}, {}, 0, 1, stages});
    };
    for (std::uint32_t action = 30; action < 33; ++action)
        add(action, permits[action - 30], begin, training_tick + 38, 2, {{2, 2}, {13, 2}});
    add(33, shift_priority, training_tick + 2, training_tick + 12, -30, {{2, 2}});
    add(method, study_permit, begin, training_tick + 38, 2, {{2, 2}, {13, 2}});
    add(alternate, study_permit, begin, training_tick + 38, 3, {{2, 2}, {8, 2}});
    ai_rules.catalog.back().remembered_kind = evidence_kind;
    ai_rules.catalog.back().weights[static_cast<std::size_t>(ai::Signal::memory)] = 2;
    add(duty, duty_permit, begin, training_tick + 42, 2, {{2, 2}, {5, 2}, {10, 2}});
    add(38, duty_permit, training_tick + 2, training_tick + 42, 2, {{5, 2}, {10, 2}});
    add(39, duty_permit, training_tick + 9, training_tick + 42, 2, {{10, 2}});
    ai_rules.permit = [](const WorldState& world, EntityId actor, const ai::Key& key, U tick) noexcept {
        if ((key.action != method && key.action != alternate) ||
            !corerpg::detail::known_entity(world.knowledge_of(actor), delivery)) return true;
        if (key.action == alternate) return false;
        if (tick < training_tick + 2) return true;
        const auto result = typed::TypedState::property(world, delivery, stock);
        const auto* scalar = result.value ? std::get_if<typed::ScalarValue>(&*result.value) : nullptr;
        const auto* quantity = scalar ? std::get_if<typed::UnsignedValue>(scalar) : nullptr;
        return quantity && quantity->amount.value() > 200000;
    };
    initiatives.manifest.insert(initiatives.manifest.end(), manifest.begin(), manifest.end());
    initiatives.rules.push_back({11, 1, method, 1, study_permit, {}, initiatives::Trigger::memory,
        evidence_kind, 15, 20, 35, 8});
    initiatives.rules.push_back({12, 1, meeting, 1, {}, {}, initiatives::Trigger::memory,
        evidence_kind, 16, 20, 35, 8});
    using Domain = initiatives::Domain;
    initiatives.tasks.insert(initiatives.tasks.end(), {
        {13, 1, Domain::activity, method, 1},
        {14, 1, Domain::activity, alternate, 1},
        {15, 1, Domain::compound},
        {16, 1, Domain::activity, meeting, 1, true}});
    initiatives.methods.push_back({3, 1, 15, 0, {{13, 0}}});
    initiatives.methods.push_back({4, 1, 15, 1, {{14, 0}}});
}

struct Scenario {
    U group{}, scenario{}, first{}, signal{}, delivery_id{};
    EntityId actor, peer, seat;
};

std::vector<Scenario> populate(Campaign& campaign, U population, bool congested) {
    std::vector<Scenario> cases;
    cases.reserve(population / 100);
    const auto next = [&] { return campaign.last_agenda_id() + 1; };
    const auto arrange = [&](U tick, EntityId actor, const org::Act& act) {
        const auto id = next();
        check(campaign.organize(id, tick, actor, act) == completed);
        return id;
    };
    const auto wake = [&](EntityId actor, U tick, DecisionTrigger trigger, U cause = 0) {
        const auto id = next();
        check(campaign.wake(actor, id, tick, trigger, cause) == completed);
        return id;
    };
    const auto stimulus = [&](EntityId actor, EntityId source, EntityId target, U tick, U quantity,
                              EntityId scope, bool owner_only) {
        const auto id = next();
        auto event = gift(id, tick, evidence_kind, target, false);
        event.actor = actor;
        auto& transfer = std::get<AgendaTransfer>(event.payload);
        transfer.source = source;
        transfer.magnitude = quantity;
        transfer.read_dependency = scope;
        event.lifecycle->expires_at.reset();
        event.lifecycle->recipients = owner_only ? std::vector{actor} : std::vector{source, target};
        std::ranges::sort(event.lifecycle->recipients);
        check(campaign.schedule(event) == completed);
        return id;
    };
    const auto brief = [&](EntityId member) {
        const std::array<typed::EntityTarget, 1> principals{member};
        const std::array dependencies{duty_permit};
        const std::array<typed::CompositeEffect, 1> observations{typed::ChangeObservation{
            member, duty_permit, FactKind::existence, {}, {}, typed::StructuralChange::add}};
        const auto revision = campaign.revision();
        check(campaign.apply({1, personal_fixture::campaign, revision + 100, 12, member, 7,
            105, revision, 2, principals, dependencies, observations}).status == typed::StateStatus::ok);
    };
    for (U group = 0; group < population / 1000; ++group) {
        for (U scenario = 0; scenario < 10; ++scenario) {
            auto& entry = cases.emplace_back(Scenario{group, scenario, 0, 0, 0,
                resident_in(group, scenario), peer_in(group, scenario), post(group, scenario)});
            const auto actor = entry.actor;
            if (scenario < 5) {
                entry.first = wake(actor, begin, DecisionTrigger::opportunity);
                if (scenario == 3) {
                    const auto observation = stimulus(actor, actor, entry.peer, training_tick + 1,
                        3, {}, true);
                    entry.signal = wake(actor, training_tick + 2, DecisionTrigger::need, observation);
                } else {
                    entry.signal = wake(actor, training_tick + 2, DecisionTrigger::need);
                }
                if (scenario == 4)
                    entry.delivery_id = stimulus(donor, donor, delivery, training_tick + 8, 1, {}, true);
            } else if (scenario < 8) {
                brief(actor);
                if (scenario != 7) brief(entry.peer);
                const auto appointment = arrange(begin, donor, {Op::appoint, entry.seat, actor,
                    {}, 0, 0, 0, {begin, training_tick + 42}});
                entry.first = arrange(begin, donor, {Op::review, entry.seat, {}, {}, 0, 0, 0,
                    {begin, training_tick + 42}});
                if (scenario == 6) {
                    arrange(training_tick + 2, donor, {Op::affiliate, operations, actor, {}, 0, 0, 2});
                    entry.signal = arrange(training_tick + 2, donor, {Op::release, entry.seat,
                        {}, {}, appointment});
                } else {
                    const auto end = training_tick + (scenario == 5 ? 11 : 55);
                    entry.signal = arrange(training_tick + 2, actor, {Op::absence, operations, actor,
                        {}, 0, 0, static_cast<U>(org::Absence::unexpected), {training_tick + 2, end}});
                }
            } else {
                entry.first = stimulus(actor, actor, entry.peer, training_tick + 4, 1, room(group, congested), true);
                entry.signal = stimulus(entry.peer, entry.peer, actor, training_tick + 4,
                    scenario == 8 ? 1 : 2, room(group, congested), true);
            }
        }
    }
    return cases;
}

void verify_saturation(const Campaign& campaign, U first) {
    const auto& timeline = BondRoot::inspect(campaign).timeline;
    U accepted{}, rejected{};
    for (U id = first; id <= campaign.last_agenda_id(); ++id) {
        const auto* record = timeline.find(id);
        const auto* opening = i6::get<i6::Open>(record);
        if (!opening || opening->rule != 12) continue;
        check(opening->scope == meeting_room.value());
        const auto expected = accepted < initiatives::max_open_scope ? TimedState::accepted : TimedState::rejected;
        std::cerr << "R4_SCOPE " << id << ' ' << record->request.actor.value() << ' ' << opening->scope
                  << ' ' << opening->episode << ' ' << unsigned(record->receipt.state) << '\n';
        check(record->receipt.state == expected);
        if (expected == TimedState::accepted) {
            check(campaign.project(record->request.actor, id).has_value());
            ++accepted;
        } else {
            check(!campaign.project(record->request.actor, id));
            ++rejected;
        }
    }
    check(accepted == 16 && rejected == 24);
}

void trace(const Campaign& campaign, const std::vector<Scenario>& cases, U first,
           std::string_view stage, int sample) {
    const auto& root = BondRoot::inspect(campaign);
    for (const auto& entry : cases) {
        const auto active = campaign.activity(entry.actor, entry.actor);
        const auto partner = campaign.activity(entry.peer, entry.peer);
        const auto coverage = entry.scenario >= 5 && entry.scenario < 8 ?
            campaign.coverage(donor, entry.seat) : std::optional<org::Coverage>{};
        unsigned admissions = 0;
        U suspended{}, resumed{}, abandoned{}, review{}, checkpoint{}, project{}, offer{}, accept{}, decline{}, opened{};
        for (auto id = first; id <= campaign.last_agenda_id(); ++id) {
            const auto* record = root.timeline.find(id);
            if (!record || (record->request.actor != entry.actor && record->request.actor != entry.peer)) continue;
            const auto state = record->receipt.state;
            if (const auto* link = i6::get<i7::Link>(record)) {
                if (link->kind == i7::Kind::suspend) suspended = id;
                if (link->kind == i7::Kind::resume) resumed = id;
                if (link->kind == i7::Kind::abandon) abandoned = id;
                if (link->kind == i7::Kind::review) review = id;
            }
            if (const auto* step = std::get_if<AgendaCommitmentStep>(&record->request.payload);
                step && step->operation.provenance >= 230 && step->operation.provenance <= 240 &&
                step->operation.operation == CommitmentOperation::checkpoint && state == TimedState::accepted)
                checkpoint = id;
            if (const auto* opening = i6::get<i6::Open>(record); opening && opening->rule == 12) {
                check(state == TimedState::accepted && opening->scope == room(entry.group).value());
                ++admissions;
                project = id;
                if (stage == "frontier")
                    std::cerr << "P42_OPEN " << entry.group << ' ' << entry.scenario << ' ' << id << ' '
                              << record->request.actor.value() << ' ' << opening->object << ' ' << opening->scope
                              << ' ' << opening->episode << ' ' << opening->end << ' ' << unsigned(state) << '\n';
            }
            if (const auto* bond = i6::get<bonds::Bond>(record); bond && state == TimedState::accepted) {
                if (bond->verb == bonds::Verb::offer) offer = id;
                if (bond->verb == bonds::Verb::yes) accept = id;
                if (bond->verb == bonds::Verb::no) decline = id;
                if (bond->verb == bonds::Verb::open) opened = id;
            }
            if (stage == "drain" && sample == 120 &&
                (i6::get<i7::Link>(record) || i6::get<bonds::Bond>(record) || id == checkpoint)) {
                std::cerr << "P42_EVENT " << entry.group << ' ' << entry.scenario << ' ' << id << ' '
                          << record->request.key.due << ' ' << record->request.actor.value() << ' '
                          << static_cast<unsigned>(state);
                if (const auto* link = i6::get<i7::Link>(record))
                    std::cerr << " link " << static_cast<unsigned>(link->kind) << ' '
                              << static_cast<unsigned>(link->reason) << ' ' << link->origin << ' '
                              << link->segment << ' ' << link->cause << ' ' << link->cursor << ' ' << link->end;
                if (const auto* step = std::get_if<AgendaCommitmentStep>(&record->request.payload))
                    std::cerr << " checkpoint " << step->operation.provenance << ' ' << step->operation.commitment
                              << ' ' << step->operation.cursor << ' ' << step->operation.generation;
                if (const auto* bond = i6::get<bonds::Bond>(record))
                    std::cerr << " bond " << static_cast<unsigned>(bond->verb) << ' ' << bond->base;
                std::cerr << '\n';
            }
        }
        const auto quantity = [&](EntityId person) {
            const auto value = typed::TypedState::property(root.world, person, stock);
            check(value.value.has_value());
            return std::get<typed::UnsignedValue>(std::get<typed::ScalarValue>(*value.value)).amount.value();
        };
        check(!campaign.activity(donor, entry.actor));
        check(!campaign.recall(entry.peer, entry.actor));
        if (entry.scenario >= 8) check(admissions == 2);
        const auto initial = root.timeline.find(entry.first);
        const auto stimulus = root.timeline.find(entry.signal);
        check(initial && stimulus);
        if (stage != "drain") {
            check(campaign.now() == frontier);
            check(initial->receipt.state == (entry.scenario < 5 ? TimedState::no_change : TimedState::accepted));
            check(stimulus->receipt.state == (entry.scenario < 5 ? TimedState::no_change : TimedState::accepted));
            check(entry.scenario >= 8 ? project != 0 : checkpoint != 0);
        }
        std::cerr << "P42_CASE " << stage << ' ' << sample << ' ' << campaign.now() << ' '
                  << entry.group << ' ' << entry.scenario << ' ' << entry.actor.value() << ' '
                  << entry.peer.value() << ' ' << entry.first << ' ' << entry.signal << ' '
                  << entry.delivery_id << ' ' << (active ? 1 + static_cast<unsigned>(active->state) : 0) << ' '
                  << (partner ? 1 + static_cast<unsigned>(partner->state) : 0) << ' '
                  << (coverage ? coverage->on_duty.value() : 0) << ' ' << suspended << ' ' << review << ' '
                  << resumed << ' ' << abandoned << ' ' << checkpoint << ' ' << project << ' ' << offer << ' '
                  << accept << ' ' << decline << ' ' << opened << ' '
                  << quantity(entry.actor) << ' ' << quantity(entry.peer) << '\n';
    }
    const auto balance = typed::TypedState::property(root.world, delivery, stock);
    check(balance.value.has_value());
    std::cerr << "P42_SUPPLY " << stage << ' ' << sample << ' '
              << std::get<typed::UnsignedValue>(std::get<typed::ScalarValue>(*balance.value)).amount.value()
              << '\n';
}

void compare_archive(std::FILE* file, const Bytes& encoded, U size) {
    check(encoded.size() == size && !std::fseek(file, 0, SEEK_SET));
    std::array<std::uint8_t, 16384> chunk;
    auto remaining = std::span{encoded};
    while (!remaining.empty()) {
        const auto count = std::min(chunk.size(), remaining.size());
        check(std::fread(chunk.data(), 1, count, file) == count);
        check(std::ranges::equal(std::span{chunk}.first(count), remaining.first(count)));
        remaining = remaining.subspan(count);
    }
    check(std::fgetc(file) == EOF && std::feof(file) && !std::ferror(file));
}

// Diagnostic only. Keep the extra images and traces out of the C07 process.
bool partitions(const Bytes& image, const bonds::Config& settings,
                const std::shared_ptr<const bonds::Seal>& seal,
                const std::vector<Scenario>& cases, U first, bool observe) {
    constexpr std::array<std::size_t, 6> irregular{3, 17, 1, 64, 7, 29};
    Bytes reference, at_offer;
    bool valid = true;
    for (unsigned variant : {0, 1, 2, 3, 4}) {
        if (!observe && variant == 4) break;
        const auto batch = std::array<unsigned, 5>{64, 1, 7, 0, 64}[variant];
        const bool queries = observe && variant != 0;
        U observations = 0, deliveries = 0, budget_stops = 0;
        Campaign state;
        check(BondRoot::restore_bonds(state, image, settings, seal) == ok);
        check(state.serialize_once() == image);
        std::size_t step = 0;
        for (U offset : {8, 10, 11, 12, 16, 22, 38, 55, 120}) {
            for (;;) {
                const auto limit = batch ? batch : irregular[step % irregular.size()];
                if (queries) {
                    const auto& sample = cases[step % cases.size()];
                    const auto watcher = step % 2 ? sample.actor : donor;
                    if (watcher == donor) check(!state.activity(watcher, sample.actor));
                    else (void)state.activity(watcher, sample.actor);
                    (void)state.recall(watcher, watcher);
                    (void)state.coverage(watcher, sample.seat);
                    ++observations;
                }
                const auto result = state.advance(training_tick + offset, {limit, 64, 64, limit});
                if (observe) {
                    if (const auto pending = state.pending()) {
                        ++deliveries;
                        std::cerr << "R4_RECEIPT " << variant << ' ' << step << ' '
                                  << pending->terminal.request.key.id << ' ' << pending->cursor.recipient
                                  << ' ' << pending->recipient.value() << '\n';
                    }
                    budget_stops += result.more;
                }
                ++step;
                std::cerr << "STEP " << batch << ' ' << limit << ' ' << state.now() << ' '
                          << state.last_agenda_id() << ' ' << result.processed << ' ' << result.decisions
                          << ' ' << result.effects << ' ' << result.events << ' ' << unsigned(result.status)
                          << ' ' << result.more << '\n';
                check(result.processed <= limit && result.decisions <= limit &&
                      result.events <= 64 && result.effects <= 64);
                if (!result.more) {
                    check(result.status == completed);
                    break;
                }
                check((result.status == action_limit || result.status == effect_limit ||
                       result.status == event_limit) && (result.processed || result.effects || result.events));
            }
            if (offset == 11) {
                auto pending = state.serialize_once();
                if (variant == 0) at_offer = pending;
                valid &= pending == at_offer;
                print_digest("offer", pending);
                if (variant != 0) {
                    check(BondRoot::restore_bonds(state, pending, settings, seal) == ok);
                    check(state.serialize_once() == pending);
                }
            }
        }
        auto final = state.serialize_once();
        if (variant == 0) reference = final;
        valid &= final == reference;
        print_digest("terminal", final);
        std::cerr << "PARTITION " << batch << ' ' << step << ' ' << (final == reference) << '\n';
        trace(state, cases, first, "drain", 120);
        if (observe) {
            check(!state.pending());
            std::cerr << "R4_VARIANT " << variant << ' ' << batch << ' ' << observations << ' ' << deliveries
                      << ' ' << budget_stops << ' ' << (final == reference) << '\n';
            if (variant == 4) check(observations && budget_stops);
        }
    }
    return valid;
}

} // namespace p42
