#include "fixtures/bonds.hpp"
#include "fixtures/initiative_evidence.hpp"
#include "initiative_agenda.hpp"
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
