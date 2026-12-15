#include "fixtures/continuity_fixture.hpp"
#include "fixtures/social/domains.hpp"
#include "fixtures/physiology/pack.hpp"
#include <iostream>

namespace {
using namespace domains;
struct Controls {
    EntityId owner;
    U tick, seed;
    ProfileId profile;
    std::vector<Visible> fields;
    std::vector<so::Aim> goals;
    std::vector<so::Item> contacts;
    Access access{Access::shared};
    Use use{Use::owner};
    std::array<EntityId, 2> options{learner, helper};
    std::array<bool, 2> eligible{true, true};
    unsigned context{1};
    bool operator==(const Controls &) const = default;
};
struct Decision {
    char choice;
    int a, b;
    std::optional<std::pair<EntityId, U>> reason;
    bool operator==(const Decision &) const = default;
};
// G5 fixture. No campaign, raw image, Inspector or test case selector in scope.
Decision choose(const Controls &fixed, std::span<const Recollection> evidence) {
    Decision result{'A', 0, 0, {}};
    for (const auto &e : evidence) {
        if (!e.withdrawn && !e.stale && e.kind == 30 && e.participant == fixed.options[1] &&
            e.channel == Channel::participation && e.claim == Claim{90, 30, 1, Meaning::number, 1}) {
            ++result.b;
            result.reason = std::pair{e.participant, e.learned};
            break;
        }
    }
    if (fixed.eligible[1] && (!fixed.eligible[0] || result.b > result.a))
        result.choice = 'B';
    return result;
}
} // namespace
int main(int argc, char **argv) {
    if (argc == 4 && std::string_view(argv[3]) == "continuity") {
        namespace cf = continuity_fixture;
        const auto policy = cf::training();
        const auto path = std::string(argv[2]);
        const bool write = std::string_view(argv[1]) == "write";
        Campaign c;
        if (write) {
            cf::seed(c, policy);
            cf::queue(c, 4, cf::reporter, {cf::Op::audit_staff, cf::lead_post});
            cf::until(c, 10);
            const auto before = save(c);
            std::ofstream out(path, std::ios::binary);
            out.write(reinterpret_cast<const char *>(before.data()), static_cast<std::streamsize>(before.size()));
            if (!out) return 71;
            cf::until(c, 25);
        } else {
            std::ifstream in(path, std::ios::binary);
            const Bytes before{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
            if (c.restore(before, cf::profile(), policy, branch, cf::config().limits) != ok ||
                save(c) != before) return 73;
            for (U tick = 11; tick <= 25; ++tick) cf::until(c, tick, 1 + (tick % 7));
        }
        const auto report = c.staffing_report(reporter, cf::lead_post);
        if (!report || report->qualified != 3 || !report->closure) return 75;
        const auto after = save(c);
        if (write) {
            std::ofstream out(path + ".expected", std::ios::binary);
            out.write(reinterpret_cast<const char *>(after.data()), static_cast<std::streamsize>(after.size()));
            return out ? 0 : 76;
        }
        std::ifstream in(path + ".expected", std::ios::binary);
        const Bytes reference{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
        return reference == after ? 0 : 77;
    }
    if (argc == 4 && std::string_view(argv[3]) == "organization") {
        namespace of = organization_fixture;
        const auto policy = of::cooperative();
        const auto path = std::string(argv[2]);
        const bool write = std::string_view(argv[1]) == "write";
        Campaign c;
        if (write) {
            of::coverage_pending(c, policy);
            const auto before = save(c);
            std::ofstream out(path, std::ios::binary);
            out.write(reinterpret_cast<const char *>(before.data()), static_cast<std::streamsize>(before.size()));
            if (!out) return 61;
            if (c.advance(6).status != TimelineStatus::completed) return 62;
        } else {
            std::ifstream in(path, std::ios::binary);
            const Bytes before{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
            if (c.restore(before, of::profile(), policy, branch, of::config().limits) != ok ||
                save(c) != before) return 63;
            for (std::size_t i = 0; i < 80; ++i) {
                const auto result = c.advance(6, {1 + i % 7, 64, 64});
                if (!result.more && result.status == TimelineStatus::completed) break;
                if (result.status != TimelineStatus::action_limit) return 64;
            }
        }
        const auto coverage = c.coverage(reporter, of::support_post);
        if (!coverage || coverage->titular != helper || coverage->on_duty != stranger) return 65;
        const auto after = save(c);
        if (write) {
            std::ofstream out(path + ".expected", std::ios::binary);
            out.write(reinterpret_cast<const char *>(after.data()), static_cast<std::streamsize>(after.size()));
            return out ? 0 : 66;
        }
        std::ifstream in(path + ".expected", std::ios::binary);
        const Bytes reference{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
        return reference == after ? 0 : 67;
    }
    if (argc == 4 && std::string_view(argv[3]) == "activity") {
        namespace af = activity_fixture;
        const auto p = af::workshop();
        Campaign live;
        af::prepare(live, p);
        af::start(live);
        if (live.advance(7).status != TimelineStatus::completed) return 51;
        const auto before = save(live);
        if (before.empty()) return 52;
        if (std::string_view(argv[1]) == "write") {
            std::ofstream out(argv[2], std::ios::binary);
            out.write(reinterpret_cast<const char *>(before.data()), static_cast<std::streamsize>(before.size()));
            out.close();
            return out ? 0 : 53;
        }
        std::ifstream in(argv[2], std::ios::binary);
        Bytes disk{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
        Campaign restored;
        if (before != disk || restored.restore(disk, af::profile(), p, branch, af::config().limits) != ok)
            return 54;
        if (live.advance(12).status != TimelineStatus::completed) return 55;
        for (unsigned i = 0; i < 80; ++i) {
            auto result = restored.advance(12, {1 + i % 7, 64, 64});
            if (!result.more) break;
            if (result.status != TimelineStatus::action_limit) return 56;
        }
        const auto choice = restored.intention(learner, learner);
        return choice && choice->key.action == 2 && save(live) == save(restored) ? 0 : 57;
    }
    if (argc == 4 && std::string_view(argv[3]) == "autonomy") {
        const auto profile = autonomy_fixture::profile();
        const auto policy = autonomy_fixture::policy();
        const auto config = autonomy_fixture::config();
        const bool write = std::string_view(argv[1]) == "write";
        for (auto k : {32U, 30U, 31U}) {
            const auto path = std::string(argv[2]) + std::to_string(k);
            Campaign world;
            if (write) {
                if (world.create(initial(), config, profile, policy, branch) != ok) return 20;
                send(world, 1, 1);
                send(world, 2, k);
                if (world.wake(learner, 3, 3, DecisionTrigger::opportunity) != TimelineStatus::completed ||
                    !world.advance(3, {64, 64, 64, 0}).more) return 21;
                const auto before = save(world);
                std::ofstream out(path, std::ios::binary);
                out.write(reinterpret_cast<const char *>(before.data()), static_cast<std::streamsize>(before.size()));
                out.close();
                if (!out) return 22;
            } else {
                std::ifstream in(path, std::ios::binary);
                Bytes before{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
                if (world.restore(before, profile, policy, branch, config.limits) != ok ||
                    save(world) != before) return 23;
            }
            if (world.advance(3).decisions != 1) return 24;
            const auto intent = world.intention(learner, learner);
            Search hidden;
            hidden.access = Access::restricted;
            hidden.kind = 30;
            if (!intent || intent->key.action != (k == 30 ? 2 : 1) ||
                world.intention(reporter, learner) ||
                world.recall(learner, learner, hidden).has_value() != (k == 31)) {
                std::cerr << "Unexpected I1 choice for evidence kind " << k << ", action "
                          << (intent ? intent->key.action : 0) << '\n';
                return 25;
            }
            const auto after = save(world);
            if (write) {
                std::ofstream out(path + ".expected", std::ios::binary);
                out.write(reinterpret_cast<const char *>(after.data()), static_cast<std::streamsize>(after.size()));
                out.close();
                if (!out) return 26;
            } else {
                std::ifstream in(path + ".expected", std::ios::binary);
                const Bytes reference{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
                if (reference != after) return 27;
            }
        }
        return 0;
    }
    const bool body_mode = argc == 4 && std::string_view(argv[3]) == "body";
    if (!body_mode && argc != 3)
        return 1;
    const bool write = std::string_view(argv[1]) == "write";
    std::optional<Controls> baseline;
    const Decision a{'A', 0, 0, {}}, b{'B', 0, 1, std::pair{helper, U{2}}};
    for (unsigned k : {32U, 30U, 31U}) {
        Campaign w;
        auto policy = domain();
        if (body_mode)
            policy.body_rules = physiology_fixture::rules();
        const auto path = std::string(argv[2]) + std::to_string(k);
        if (write) {
            if (w.create(initial(), {}, schema(), policy, branch) != ok)
                return 2;
            send(w, 1, 1);
            send(w, 2, k);
            const auto bytes = save(w);
            std::ofstream out(path, std::ios::binary);
            out.write(reinterpret_cast<const char *>(bytes.data()),
                      static_cast<std::streamsize>(bytes.size()));
            out.close();
            if (!out)
                return 3;
        } else {
            std::ifstream in(path, std::ios::binary);
            Bytes bytes{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
            if (w.restore(bytes, schema(), policy, branch) != ok || save(w) != bytes)
                return 4;
        }
        if (body_mode && w.condition(learner, learner, physiology_fixture::food).value().value != 101)
            return 10;
        const auto before = save(w);
        auto profile = w.query(learner, learner, Purpose::self).value();
        auto view = w.social_view(learner, learner).value();
        std::array<so::Item, 8> buffer;
        auto emitted = ContextBuilder::build_social(view, buffer);
        Controls controls{learner,
                          w.now(),
                          42,
                          profile.profile,
                          profile.fields,
                          aims(w),
                          {buffer.begin(), buffer.begin() + static_cast<std::ptrdiff_t>(emitted.emitted)}};
        if (!baseline)
            baseline = controls;
        if (controls != *baseline || controls.goals.size() != 1 || controls.goals.front().priority != 10 ||
            controls.contacts.size() != 1 || controls.tick != 2 || emitted.status != ContextStatus::complete)
            return 5;
        Search search;
        search.access = controls.access;
        search.use = controls.use;
        search.kind = 30;
        search.current_only = true;
        const auto learned = w.recall(controls.owner, controls.owner, search).value_or(Results{});
        const auto decision = choose(controls, learned.items);
        if (decision != (k == 30 ? b : a) || choose(controls, {}) != a)
            return 6;
        if (w.recall(stranger, learner, search) || w.social_view(stranger, learner) ||
            w.query(stranger, learner, Purpose::self))
            return 7;
        search.access = Access::restricted;
        auto secret = w.recall(learner, learner, search);
        if ((k == 31) != secret.has_value() || (secret && choose(controls, secret->items) != b))
            return 8;
        if (save(w) != before || w.pending())
            return 9;
        std::cout << k << " " << decision.choice << " scores " << decision.a << " " << decision.b;
        if (decision.reason)
            std::cout << " visible participant " << decision.reason->first.value() << " learned "
                      << decision.reason->second;
        std::cout << '\n';
    }
}
