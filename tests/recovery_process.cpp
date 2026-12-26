#include "fixtures/bonds.hpp"
#include "fixtures/initiative_evidence.hpp"
#include "agenda_internal.hpp"
#include "initiative_agenda.hpp"
#include "persistence_internal.hpp"
#include <filesystem>
#include <iostream>

namespace {
using namespace social_recovery;
using Path = std::filesystem::path;
enum class Run {
    encounter,
    refusal,
    interruption,
    relief,
    uncovered,
    study,
    shipment,
    reunion,
    household,
    silence,
    withdrawal
};
bool social_run(Run r) {
    return r <= Run::refusal || r >= Run::reunion;
}

void check(bool valid, const char* message) {
    if (!valid)
        throw std::runtime_error(message);
}

struct Scenario {
    Run run;
    Policy policy;
    initiative::Catalog spec;
    U cut;

    bool bonded;
    mutable bond_fixture::Fixture fixture;
    explicit Scenario(Run r, bool extended)
        : run{r}, policy{r == Run::silence     ? bond_fixture::unavailable()
                         : r == Run::household ? bond_fixture::household()
                         : social_run(r)       ? community()
                         : r == Run::study     ? study_policy(true)
                         : r == Run::shipment  ? project_policy()
                                               : workshop_policy(workshop())},
          spec{r == Run::household ? bond_fixture::obligations()
               : social_run(r)     ? invitation()
               : r == Run::study   ? study_catalog()
                                   : two_sessions()},
          cut{social_run(r) || r == Run::shipment         ? 0u
              : r == Run::study || r == Run::interruption ? 1u
                                                          : 4u},
          bonded(extended) {
        if (bonded) {
            fixture.p = policy;
            fixture.catalog = spec;
            fixture.cut = cut;
            fixture.authority->community = true;
        }
    }

    U horizon() const {
        return run == Run::household ? 182 : run == Run::reunion ? 98 : 51;
    }
    Case workshop() const {
        return run == Run::relief      ? Case::shift
               : run == Run::uncovered ? Case::uncovered
                                       : Case::after;
    }
    void open(Campaign& c, const Bytes& image) const {
        if (bonded) {
            check(fixture.restore(c, image) == ok, "restore TIME19");
            check(c.serialize_once() == image && c.capture().serialize() == image,
                  "reexport TIME19");
            return;
        }
        check(c.restore_adaptation(image, inventory_profile(), policy, spec, branch, pack, cut,
                                   config().limits) == ok,
              "restore");
        check(c.serialize_once() == image && c.capture().serialize() == image, "reexport");
    }
    void seed(Campaign& c) const {
        if (!bonded) {
            previous(c);
            return;
        }
        Campaign legacy;
        previous(legacy);
        check(fixture.activate(c, legacy.serialize_once()) == ok, "TIME19 copy");
    }
    void previous(Campaign& c) const {
        if (social_run(run)) {
            check(social_recovery::begin(c, policy, run == Run::refusal, spec), "encounter");
            if (run == Run::withdrawal)
                check(bond_fixture::incident(c) == completed, "new incident");
            if (run == Run::reunion || run == Run::household) {
                using List = std::vector<std::pair<unsigned, unsigned>>;
                const auto stimuli = run == Run::reunion
                                         ? List{{43, 2}, {46, 4}, {48, 3}}
                                         : List{{43, 2}, {48, 5}, {90, 6}, {132, 7}};
                for (auto [at, kind] : stimuli) {
                    auto r =
                        personal_fixture::gift(c.last_agenda_id() + 1, at, kind, seller, false);
                    auto& t = std::get<AgendaTransfer>(r.payload);
                    r.actor = t.source = buyer;
                    t.provenance = 97;
                    r.lifecycle->expires_at.reset();
                    r.lifecycle->recipients = {kind == 2 || kind == 4 ? seller : buyer};
                    check(c.schedule(r) == completed, "stimulus");
                }
            }
        } else if (run == Run::study) {
            check(study_start(c, policy, 2), "study");
        } else if (run == Run::shipment) {
            // Isolated I5 protocol. The test only supplies authorized orders.
            Campaign base, legacy;
            Migration report{};
            check(seed_inventory(base, policy), "inventory");
            check(legacy.enable_initiative(base.serialize_once(), inventory_profile(), policy, spec,
                                           branch, report, config().limits) == ok,
                  "initiative");
            check(c.enable_adaptation(legacy.serialize_once(), inventory_profile(), policy, spec,
                                      branch, pack, report, config().limits) == ok &&
                      report.activation_id == cut,
                  "activation");
            auto order = operation(freight::Operation::reserve);
            order.scope = market;
            order.terms = 1;
            order.peer = carrier;
            order.expires = 20;
            order.lines = {{origin, destination, cargo, 6}};
            order.route = {{enterprise, support_unit, 5}};
            check(c.provision(1, 1, seller, order) == completed, "reserve");
            check(c.provision(c.last_agenda_id() + 1, 2, carrier,
                              operation(freight::Operation::load, 1, 1)) == completed,
                  "load");
        } else
            check(adaptation_fixture::start(c, policy, workshop()), "workshop");
    }
    void audit(const Campaign& c) const {
        check(!c.pending() && c.now() == horizon(), "pending");
        check(InitiativeEvidence::custodian(c, cargo) == carrier && !c.inventory(outsider, cargo),
              "custody");
        if (social_run(run)) {
            if (bonded) {
                using namespace bond_fixture;
                const auto& root = Engine::inspect(c);
                const auto history = root.page(seller, b::Plane::shared, seller, 0, 10);
                if (run >= Run::silence) {
                    check(history && history->count == 2 && history->rows[0].operation == 1 &&
                              history->rows[1].operation == (run == Run::silence ? 2 : 4),
                          "silent or withdrawn");
                    check(!root.ledger.live.get({1, 3, 5}) && root.ledger.bytes == 5 * 108,
                          "released");
                    check(!root.page(outsider, b::Plane::shared, seller, 0, 1), "hidden vote");
                    for (U id = 1; id <= c.last_agenda_id(); ++id)
                        check(bool(c.project_contribution(buyer, id)) ==
                                  bool(c.project_contribution(seller, id)),
                              "roles");
                    return;
                }
                check(history && history->count == (run == Run::household   ? 5u
                                                    : run == Run::reunion   ? 9u
                                                    : run == Run::encounter ? 4u
                                                                            : 3u),
                      "interval history");
                check(history->rows[0].operation == 1 && history->rows[1].operation == 2 &&
                          history->rows[2].operation == (run != Run::refusal ? 2 : 3),
                      "new responses");
                check(bool(root.ledger.live.get({1, 3, 5})) ==
                          (run == Run::encounter || run == Run::reunion),
                      "reciprocity");
                if (run == Run::reunion) {
                    constexpr unsigned ops[] = {1, 2, 2, 5, 6, 1, 2, 2, 5};
                    for (unsigned i = 0; i < 9; ++i)
                        check(history->rows[i].operation == ops[i], "fresh consent");
                    U interval{}, end{}, proposal{};
                    for (U id = 1; id <= c.last_agenda_id(); ++id) {
                        auto* row = root.timeline.find(id);
                        const auto* act = corerpg::detail::i6::get<Bond>(row);
                        if (!act)
                            continue;
                        if (act->verb == Verb::end) {
                            check(row->request.actor == seller && act->interval == interval,
                                  "unilateral end");
                            end = id;
                        }
                        if (act->verb == Verb::offer) {
                            check(act->base == end, "reconciliation");
                            proposal = id;
                        }
                        if (act->verb == Verb::open) {
                            check(act->base == proposal && act->x > proposal && act->y > proposal,
                                  "stale vote");
                            interval = id;
                        }
                    }
                    check(interval > end && end != 0, "new interval");
                }
                check(!root.page(outsider, b::Plane::shared, seller, 0, 1), "hidden proposals");
            }
            if (run == Run::household) {
                using enum initiative::ProjectState;
                std::vector<initiative::ProjectState> outcomes;
                unsigned individual{}, joint{};
                for (U id = 1; id <= c.last_agenda_id(); ++id) {
                    if (auto project = c.project(buyer, id))
                        outcomes.push_back(project->state);
                    if (c.project_contribution(buyer, id)) {
                        if (c.project_contribution(seller, id))
                            ++joint;
                        else
                            ++individual;
                    }
                }
                check(outcomes == std::vector{achieved, rejected, achieved, achieved},
                      "independent obligations");
                check(individual == 2 && joint == 4, "care and individual credits");
                return;
            }
            unsigned projects{}, contributions{};
            for (U id = 1; id <= c.last_agenda_id(); ++id) {
                if (const auto view = c.project(buyer, id)) {
                    ++projects;
                    check(view->state == (run != Run::refusal ? initiative::ProjectState::achieved
                                                              : initiative::ProjectState::rejected),
                          "personal outcome");
                }
                const auto a = c.project_contribution(buyer, id);
                const auto b = c.project_contribution(seller, id);
                check(bool(a) == bool(b) &&
                          (!a || (a->role == 1 && b->role == 1 && a->project == b->project &&
                                  a->checkpoint == id && b->checkpoint == id)),
                      "role");
                contributions += unsigned(bool(a));
            }
            check(projects == (run == Run::reunion ? 2u : 1u) &&
                      contributions == (run == Run::refusal ? 0u : 2 * projects),
                  "credits");
        } else if (run == Run::shipment) {
            const auto leg = c.logistics_progress(carrier, 1);
            const auto stock = c.stock(seller, origin);
            check(leg && stock && leg->cargo == std::vector<U>{6} && stock->remaining == 4 &&
                      leg->location == support_unit && leg->custodian == carrier &&
                      !stock->reserved,
                  "shipment");
        } else {
            const auto input = c.stock(buyer, destination);
            const auto product = c.stock(buyer, second_source);
            check(input && product && !input->reserved && !product->reserved &&
                      input->remaining == (run == Run::uncovered ? 4u : 3u) &&
                      product->remaining == (run == Run::study       ? 3u
                                             : run == Run::uncovered ? 0u
                                                                     : 1u),
                  "balance");
        }
    }
};

void save(const Path& path, const Bytes& bytes) {
    check(!bytes.empty(), "empty image");
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()),
              static_cast<std::streamsize>(bytes.size()));
    out.close();
    check(bool(out), "write");
}
Bytes load(const Path& path) {
    std::ifstream in(path, std::ios::binary);
    Bytes bytes(std::istreambuf_iterator<char>{in}, {});
    check(!bytes.empty() && !in.bad(), "read");
    return bytes;
}

namespace authority {
using namespace bond_fixture;
using Life = typed::Lifecycle;
constexpr U staffing = static_cast<U>(org::Permission::staffing);
constexpr U registry = static_cast<U>(org::Permission::registry);

void time18(Fixture& f, Campaign& source) {
    Campaign base, old;
    Migration report{};
    check(seed_inventory(base, f.p), "I3 seed");
    check(old.enable_initiative(base.serialize_once(), f.profile, f.p, f.catalog, branch, report,
                                config().limits) == ok, "TIME17");
    check(source.enable_adaptation(old.serialize_once(), f.profile, f.p, f.catalog, branch, pack,
                                   report, config().limits) == ok, "TIME18");
}

void result(const Campaign& c, EntityId actor, U id, TimedState expected) {
    const auto* row = Engine::inspect(c).timeline.find(id);
    check(row && c.organization_result(actor, id) == expected, "I3 receipt state");
    check(row->receipt.revision_before == row->receipt.revision_after &&
              row->receipt.rejection == (expected == denied ? ActionRejection::precondition_failed
                                                            : ActionRejection::none),
          "I3 receipt revision or reason");
}

void reopen(const Fixture& f, Campaign& c, const Path& file) {
    const auto image = load(file);
    if (f.restore(c, image) != ok)
        throw std::runtime_error("I3 restore " + file.filename().string());
    check(c.serialize_once() == image && c.capture().serialize() == image, "I3 image equality");
}

void reject_forged_acceptance(const Fixture& f, Campaign& c, U id) {
    const auto image = c.serialize_once();
    auto fake = image;
    auto row = *Engine::inspect(c).timeline.find(id);
    Bytes denied_bytes, accepted_bytes;
    corerpg::detail::append_identity(denied_bytes, row, false);
    row.receipt.state = on;
    row.receipt.rejection = ActionRejection::none;
    corerpg::detail::append_identity(accepted_bytes, row, false);
    const auto match = std::ranges::search(fake, denied_bytes);
    check(!match.empty() && denied_bytes.size() == accepted_bytes.size(), "locate rejected I3 record");
    std::ranges::copy(accepted_bytes, match.begin());
    const auto crc = corerpg::detail::save_checksum(std::span{fake}.first(fake.size() - 4));
    for (unsigned byte = 0; byte != 4; ++byte)
        fake[fake.size() - 4 + byte] = static_cast<std::uint8_t>(crc >> (8 * byte));
    check(f.restore(c, fake) == CampaignArchiveStatus::core_rejected && c.serialize_once() == image,
          "accepted receipt with an inactive grant chain rejected on restore");
}

void history(const Path& dir, Life at_cut, bool writing) {
    const auto source_file = dir / "source";
    Fixture f;
    Campaign source, c;
    // The unexecuted request was admitted in TIME18. Its execution will
    // require both grantors to be active in the effective TIME19 prefix.
    const Act affiliate{Op::affiliate, market, helper, {}, 0, 2, 1};
    if (writing) {
        std::filesystem::create_directories(dir);
        time18(f, source);
        queue(source, 1, buyer, {Op::delegate, market, stranger, {}, 0, 0, staffing, {1, 50}});
        queue(source, 1, stranger, {Op::delegate, market, learner, {}, 0, 1, staffing, {1, 50}});
        queue(source, 1, learner, affiliate);
        until(source, 1);
        result(source, buyer, 1, on);
        result(source, stranger, 2, on);
        result(source, learner, 3, on);
        queue(source, 8, learner, affiliate);
        if (at_cut != Life::active) {
            const std::array<typed::EntityTarget, 3> scope{helper, stranger, buyer};
            const std::array<typed::CompositeEffect, 2> effects{
                typed::EditEntity{stranger, typed::TransitionLifecycle{at_cut}},
                typed::EditEntity{buyer, typed::TransitionLifecycle{at_cut}}};
            check(source.apply({1, personal_fixture::campaign, 103, 12, helper, 7, 15,
                                source.revision(), 8, scope, {}, effects}).status ==
                      typed::StateStatus::ok, "TIME18 lifecycle edit");
        }
        save(source_file, source.serialize_once());
    }

    const auto original = load(source_file);
    check(f.activate(c, original) == ok, "migration with historical I3 authority");
    const auto migrated = c.serialize_once();
    const auto& cut = Engine::inspect(c).ledger;
    check(c.last_agenda_id() == 4 && c.revision() == f.seal->revision &&
              cut.lives.get(buyer.value()) && *cut.lives.get(buyer.value()) == at_cut &&
              cut.lives.get(stranger.value()) && *cut.lives.get(stranger.value()) == at_cut &&
              !cut.sources.get(109), "original cut lifecycle and no invented event");
    if (writing) {
        check(source.serialize_once() == original, "unchanged TIME18 input");
        save(dir / "migrated", migrated);
        f.authority->denied_historical_act = 2;
        check(f.restore(c, migrated) == CampaignArchiveStatus::core_rejected &&
                  c.serialize_once() == migrated, "historical authority denial is atomic");
        f.authority->denied_historical_act = 0;
        if (at_cut == Life::active) {
            queue(c, 2, learner, affiliate);
            until(c, 6);
            result(c, learner, 5, on);
            check(issue(c, market.value(), f.authority->add(6, 109, {stranger.value(), buyer.value()}, 2)).status ==
                      completed,
                  "effective lifecycle transition");
        }
        const auto before = c.serialize_once();
        check(c.organize(c.last_agenda_id() + 1, c.now(), buyer,
                         {Op::affiliate, market, helper, {}, 0, 0, 1}) ==
                  authorization_required && c.serialize_once() == before,
              "inactive issuer cannot admit a contemporary act");
        until(c, 8);
        save(dir / "final", c.serialize_once());
    } else {
        check(migrated == load(dir / "migrated"), "same activation in a second process");
        if (at_cut == Life::active)
            f.authority->add(6, 109, {stranger.value(), buyer.value()}, 2);
        reopen(f, c, dir / "final");
    }
    result(c, buyer, 1, on);
    result(c, stranger, 2, on);
    result(c, learner, 3, on);
    result(c, learner, 4, denied);
    if (at_cut == Life::active) {
        result(c, learner, 5, on);
        reject_forged_acceptance(f, c, 4);
    }
    std::cout << "H01 " << dir.filename().string()
              << " historical issuer and chain accepted, pending use denied"
              << (at_cut == Life::active ? ", post-cut use before inactivity accepted, forged receipt rejected" : "")
              << (writing ? ", external historical denial verified" : ", identical images") << '\n';
}

void revocation(const Path& dir, bool writing) {
    const auto source_file = dir / "source";
    Fixture f;
    Campaign source, c;
    if (writing) {
        std::filesystem::create_directories(dir);
        time18(f, source);
        const std::array<typed::EntityTarget, 2> scope{helper, learner};
        const std::array<typed::CompositeEffect, 2> effects{
            typed::ChangeRelation{helper, RelationKind{51}, learner, typed::StructuralChange::add},
            typed::ChangeRelation{learner, RelationKind{51}, helper, typed::StructuralChange::add}};
        check(source.apply({1, personal_fixture::campaign, 103, 12, learner, 7, 15,
                            source.revision(), 8, scope, {}, effects}).status == typed::StateStatus::ok,
              "TIME18 relation");
        queue(source, 1, buyer, {Op::affiliate, market, learner, {}, 0, 0, 1});
        const auto claim = queue(source, 1, learner, {Op::declare_relationship, market, helper, {}, 0, 0, 1});
        queue(source, 1, helper, {Op::consent, market, {}, {}, claim, 0, 1});
        queue(source, 1, buyer, {Op::register_relationship, market, {}, {}, claim});
        until(source, 1);
        save(source_file, source.serialize_once());
    }
    check(f.activate(c, load(source_file)) == ok, "registry activation");
    const auto seat = c.last_agenda_id();
    const U parent = seat + 1, extinguished = seat + 2, child = seat + 3;
    const auto page = [&](EntityId actor, U grant, const b::Cursor* cursor = nullptr) {
        return Engine::inspect(c).page(actor, b::Plane::registry, market, grant, 1, cursor);
    };
    const auto visible = [&](EntityId actor, U grant) {
        return page(actor, grant) && c.registration(actor, seat, grant);
    };
    const auto use = [&](U grant, U tick) {
        return Act{Op::require_declaration, market, learner, {}, 0, grant, 0, {tick, 50}};
    };
    if (writing) {
        queue(c, 2, buyer, {Op::delegate, market, stranger, {}, 0, 0, registry, {2, 50}});
        queue(c, 2, buyer, {Op::delegate, market, stranger, {}, 0, 0, registry, {2, 50}});
        queue(c, 2, stranger, {Op::delegate, market, candidate, {}, 0, parent, registry, {2, 50}});
        until(c, 2);
        save(dir / "before", c.serialize_once());
    } else {
        reopen(f, c, dir / "before");
    }
    check(visible(stranger, parent) && visible(stranger, extinguished) && visible(candidate, child),
          "registry, parent and interval-dependent permissions before revocation");
    const auto first = page(candidate, child);
    check(first && first->next && page(candidate, child, &*first->next), "private continuation before revoke");
    if (writing) {
        const Act revoke{Op::revoke, market, {}, {}, parent, parent};
        queue(c, 3, outsider, revoke);
        until(c, 3);
        result(c, outsider, child + 1, denied);
        check(visible(stranger, parent) && visible(candidate, child) &&
                  page(candidate, child, &*first->next), "denied revoke preserves both projections");
        queue(c, 4, stranger, revoke);
        queue(c, 4, candidate, use(child, 4));
        until(c, 4);
        save(dir / "revoked", c.serialize_once());
    } else {
        reopen(f, c, dir / "revoked");
    }
    result(c, outsider, child + 1, denied);
    result(c, stranger, child + 2, on);
    result(c, candidate, child + 3, denied);
    check(!page(stranger, parent) && !c.registration(stranger, seat, parent) &&
              !page(candidate, child) && !c.registration(candidate, seat, child) &&
              !page(candidate, child, &*first->next) && visible(stranger, extinguished) &&
              visible(buyer, 0), "revocation closes inherited access and preserves authorized privacy");
    if (writing) {
        const auto end = issue(c, learner.value(), Bond{Verb::end, 1, ab});
        check(end.status == completed && Engine::inspect(c).ledger.invalid.get(extinguished) &&
                  !visible(stranger, extinguished),
              "interval end extinguishes the remaining permission");
        const auto proposal = issue(c, learner.value(), Bond{Verb::offer, 0, ab, 1, 20, 0, end.id});
        const auto low = issue(c, helper.value(), Bond{Verb::yes, 0, ab, 0, 0, 0, proposal.id});
        const auto high = issue(c, learner.value(), Bond{Verb::yes, 0, ab, 0, 0, 0, proposal.id});
        check(proposal.status == completed && low.status == completed && high.status == completed &&
                  issue(c, learner.value(),
                        Bond{Verb::open, 0, ab, 0, 0, 0, proposal.id, low.id, high.id}).status == completed,
              "new interval after reconciliation");
        const auto rejected = queue(c, 5, stranger, use(extinguished, 5));
        until(c, 5);
        result(c, stranger, rejected, denied);
        save(dir / "reconciled", c.serialize_once());
    } else {
        reopen(f, c, dir / "reconciled");
    }
    result(c, stranger, c.last_agenda_id(), denied);
    check(!page(stranger, extinguished) && !c.registration(stranger, seat, extinguished) &&
              !page(stranger, parent) && !page(candidate, child) && visible(buyer, 0),
          "reconciliation revives neither a revoked nor an extinguished permission");
    std::cout << "H02 ordinary revoke authorized and unauthorized, dependent use and privacy denied, "
              << "no reactivation after reconciliation" << (writing ? "" : ", identical images") << '\n';
}
} // namespace authority

void write(const Scenario& s, const Path& dir) {
    std::filesystem::create_directories(dir);
    Campaign control, c;
    s.seed(control);
    s.seed(c);
    if (s.bonded) {
        Campaign source;
        s.previous(source);
        save(dir / "source", source.serialize_once());
    }
    until(control, s.horizon());
    s.audit(control);
    const auto expected = control.serialize_once();
    save(dir / "control", expected);
    std::ofstream trace(dir / "trace");
    unsigned n{}, deferred{};
    for (;;) {
        check(n < 1024, "unbounded");
        const auto image = c.serialize_once();
        const auto held = c.capture();
        const auto pending = c.pending();
        const auto usage = c.usage();
        trace << n << ' ' << c.now() << ' ' << c.last_agenda_id() << ' ' << usage.receipts << ' '
              << (pending ? pending->terminal.request.key.id : 0) << ' '
              << (pending ? pending->recipient.value() : 0) << ' ' << image.size() << '\n';
        save(dir / std::to_string(n++), image);
        if (pending) {
            const auto result = c.receive(*pending, c.revision(), true);
            check(result.status == completed && result.receipt && c.pending(), "credit");
            const auto owed = c.capture().serialize();
            check(c.receive(*pending, 0, true).status == no_change && c.serialize_once() == owed,
                  "retry");
            save(dir / ("ack" + std::to_string(deferred++)), owed);
        }
        const auto r = c.advance(s.horizon(), {1, 64, 1, 1});
        check(held.serialize() == image && r.processed <= 1 && r.decisions <= 1 &&
                  r.effects <= 64 && r.events <= 1,
              "snapshot or budget");
        if (!r.more && r.status == completed)
            break;
        check(r.status == action_limit || r.status == event_limit, "single step");
    }
    s.audit(c);
    check(c.serialize_once() == expected &&
              InitiativeEvidence::random(c) == InitiativeEvidence::random(control),
          "partition");
    trace.close();
    check(bool(trace), "trace");
    std::ofstream counts(dir / "counts");
    counts << n << ' ' << deferred << '\n';
    counts.close();
    check(bool(counts), "counts");
    std::cout << dir.filename() << " prefixes=" << n << " deferred=" << deferred << '\n';
}

void read(const Scenario& s, const Path& dir) {
    if (s.bonded) {
        Campaign trusted;
        s.seed(trusted);
        check(trusted.serialize_once() == load(dir / "0"), "trusted activation");
    }
    unsigned n{}, deferred{};
    std::ifstream counts(dir / "counts");
    check(bool(counts >> n >> deferred) && n > 1 && n <= 1024 && deferred <= n, "counts");
    const auto expected = load(dir / "control");
    constexpr std::array batches{7u, 1u, 64u, 3u};
    for (unsigned k = 0; k < n + deferred; ++k) {
        const auto image = load(dir / (k < n ? std::to_string(k) : "ack" + std::to_string(k - n)));
        Campaign c;
        try {
            s.open(c, image);
            if (k >= n)
                check(c.pending().has_value(), "lost ACK");
            for (unsigned step = 0;; ++step) {
                check(step < 1024, "reader stalled");
                check(!c.social_proposals(outsider).total && !c.social_view(outsider, buyer) &&
                          !c.recall(outsider, buyer) && !c.registration(outsider, 1),
                      "observer");
                const auto size = batches[(k + step) % batches.size()];
                const auto r = c.advance(s.horizon(), {size, 64, 64, step ? size : 0u});
                check(r.processed <= size && r.decisions <= (step ? size : 0u), "reader budget");
                if (!r.more && r.status == completed)
                    break;
                check(r.status == action_limit, "reader advance");
            }
            s.audit(c);
            check(c.serialize_once() == expected, "different final image");
        } catch (...) {
            std::cerr << "prefix " << k << " of " << n << " + " << deferred << '\n';
            throw;
        }
    }
    std::cout << dir.filename() << " reopened=" << n + deferred << '\n';
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 3)
        return 1;
    const auto mode = std::string_view{argv[1]};
    if (mode.starts_with("authority-")) {
        const auto dir = Path{argv[2]};
        const bool writing = mode.ends_with("write");
        try {
            if (mode.starts_with("authority-history-")) {
                authority::history(dir / "inactive-at-cut", authority::Life::inactive, writing);
                authority::history(dir / "deceased-at-cut", authority::Life::deceased, writing);
                authority::history(dir / "inactive-after-cut", authority::Life::active, writing);
            } else {
                authority::revocation(dir / "revocation", writing);
            }
        } catch (const std::exception& e) {
            std::cerr << dir << " " << e.what() << '\n';
            return 2;
        }
        return 0;
    }
    const bool extended = mode.starts_with("bond-");
    for (auto run :
         {Run::encounter, Run::refusal, Run::interruption, Run::relief, Run::uncovered, Run::study,
          Run::shipment, Run::reunion, Run::household, Run::silence, Run::withdrawal}) {
        if (!extended && run >= Run::reunion)
            continue;
        const auto dir = Path{argv[2]} / std::to_string(static_cast<unsigned>(run));
        try {
            if (mode.ends_with("write"))
                write(Scenario{run, extended}, dir);
            else
                read(Scenario{run, extended}, dir);
        } catch (const std::exception& e) {
            std::cerr << dir << " " << e.what() << '\n';
            return 2;
        }
    }
}
