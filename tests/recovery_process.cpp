#include "fixtures/social_recovery.hpp"
#include "fixtures/initiative_evidence.hpp"
#include <filesystem>
#include <iostream>

namespace {
using namespace social_recovery;
using Path = std::filesystem::path;
enum class Run { encounter, refusal, interruption, relief, uncovered, study, shipment };

void check(bool valid, const char* message) {
    if (!valid) throw std::runtime_error(message);
}

struct Scenario {
    Run run;
    Policy policy;
    initiative::Catalog spec;
    U cut;

    explicit Scenario(Run r) : run{r},
        policy{r <= Run::refusal ? community() : r == Run::study ? study_policy(true) :
            r == Run::shipment ? project_policy() : workshop_policy(workshop())},
        spec{r <= Run::refusal ? invitation() : r == Run::study ? study_catalog() : two_sessions()},
        cut{r <= Run::refusal || r == Run::shipment ? 0u : r == Run::study || r == Run::interruption ? 1u : 4u} {}

    Case workshop() const {
        return run == Run::relief ? Case::shift : run == Run::uncovered ? Case::uncovered : Case::after;
    }
    void open(Campaign& c, const Bytes& image) const {
        check(c.restore_adaptation(image, inventory_profile(), policy, spec, branch, pack, cut,
            config().limits) == ok, "restore");
        check(c.serialize_once() == image && c.capture().serialize() == image, "reexport");
    }
    void seed(Campaign& c) const {
        if (run <= Run::refusal) {
            check(social_recovery::begin(c, policy, run == Run::refusal, spec), "encounter");
        } else if (run == Run::study) {
            check(study_start(c, policy, 2), "study");
        } else if (run == Run::shipment) {
            // Isolated I5 protocol. The test only supplies authorized orders.
            Campaign base, legacy;
            Migration report{};
            check(seed_inventory(base, policy), "inventory");
            check(legacy.enable_initiative(base.serialize_once(), inventory_profile(), policy,
                spec, branch, report, config().limits) == ok, "initiative");
            check(c.enable_adaptation(legacy.serialize_once(), inventory_profile(), policy, spec,
                branch, pack, report, config().limits) == ok && report.activation_id == cut, "activation");
            auto order = operation(freight::Operation::reserve);
            order.scope = market;
            order.terms = 1;
            order.peer = carrier;
            order.expires = 20;
            order.lines = {{origin, destination, cargo, 6}};
            order.route = {{enterprise, support_unit, 5}};
            check(c.provision(1, 1, seller, order) == completed, "reserve");
            check(c.provision(c.last_agenda_id() + 1, 2, carrier,
                operation(freight::Operation::load, 1, 1)) == completed, "load");
        } else check(adaptation_fixture::start(c, policy, workshop()), "workshop");
    }
    void audit(const Campaign& c) const {
        check(!c.pending() && c.now() == 51, "pending");
        check(InitiativeEvidence::custodian(c, cargo) == carrier && !c.inventory(outsider, cargo), "custody");
        if (run <= Run::refusal) {
            unsigned projects{}, contributions{};
            for (U id = 1; id <= c.last_agenda_id(); ++id) {
                if (const auto view = c.project(buyer, id)) {
                    ++projects;
                    check(view->state == (run == Run::encounter ? initiative::ProjectState::achieved :
                        initiative::ProjectState::rejected), "personal outcome");
                }
                const auto a = c.project_contribution(buyer, id);
                const auto b = c.project_contribution(seller, id);
                check(bool(a) == bool(b) && (!a || (a->role == 1 && b->role == 1 && a->project == b->project &&
                    a->checkpoint == id && b->checkpoint == id)), "role");
                contributions += unsigned(bool(a));
            }
            check(projects == 1 && contributions == (run == Run::encounter ? 2u : 0u), "credits");
        } else if (run == Run::shipment) {
            const auto leg = c.logistics_progress(carrier, 1);
            const auto stock = c.stock(seller, origin);
            check(leg && stock && leg->cargo == std::vector<U>{6} && stock->remaining == 4 &&
                leg->location == support_unit && leg->custodian == carrier && !stock->reserved, "shipment");
        } else {
            const auto input = c.stock(buyer, destination);
            const auto product = c.stock(buyer, second_source);
            check(input && product && !input->reserved && !product->reserved &&
                input->remaining == (run == Run::uncovered ? 4u : 3u) &&
                product->remaining == (run == Run::study ? 3u : run == Run::uncovered ? 0u : 1u), "balance");
        }
    }
};

void save(const Path& path, const Bytes& bytes) {
    check(!bytes.empty(), "empty image");
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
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
    until(control, 51);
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
            check(c.receive(*pending, 0, true).status == no_change && c.serialize_once() == owed, "retry");
            save(dir / ("ack" + std::to_string(deferred++)), owed);
        }
        const auto r = c.advance(51, {1, 64, 1, 1});
        check(held.serialize() == image && r.processed <= 1 && r.decisions <= 1 &&
            r.effects <= 64 && r.events <= 1, "snapshot or budget");
        if (!r.more && r.status == completed) break;
        check(r.status == action_limit || r.status == event_limit, "single step");
    }
    s.audit(c);
    check(c.serialize_once() == expected && InitiativeEvidence::random(c) == InitiativeEvidence::random(control),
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
            if (k >= n) check(c.pending().has_value(), "lost ACK");
            for (unsigned step = 0;; ++step) {
                check(step < 1024, "reader stalled");
                check(!c.social_proposals(outsider).total && !c.social_view(outsider, buyer) &&
                    !c.recall(outsider, buyer) && !c.registration(outsider, 1), "observer");
                const auto size = batches[(k + step) % batches.size()];
                const auto r = c.advance(51, {size, 64, 64, step ? size : 0u});
                check(r.processed <= size && r.decisions <= (step ? size : 0u), "reader budget");
                if (!r.more && r.status == completed) break;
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
    if (argc != 3) return 1;
    for (auto run : {Run::encounter, Run::refusal, Run::interruption, Run::relief, Run::uncovered,
                     Run::study, Run::shipment}) {
        const auto dir = Path{argv[2]} / std::to_string(static_cast<unsigned>(run));
        try {
            if (std::string_view{argv[1]} == "write") write(Scenario{run}, dir);
            else read(Scenario{run}, dir);
        } catch (const std::exception& e) {
            std::cerr << dir << " " << e.what() << '\n';
            return 2;
        }
    }
}
