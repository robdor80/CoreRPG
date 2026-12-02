#include "fixtures/procedural_admission_fixture.hpp"
#ifdef CORERPG_BENCH_I3
#include "fixtures/procedural_composition_fixture.hpp"
#endif

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>
#include <source_location>
#include <sys/resource.h>

using namespace admission_fixture;
using Clock = std::chrono::steady_clock;

struct Batch {
    std::vector<ProceduralKey> keys;
    std::vector<AdmissionCandidate> candidates;

    Batch(const Fixture& run, std::size_t first, std::size_t count, [[maybe_unused]] bool reserves) {
        keys.reserve(count);
        candidates.reserve(count);
        for (std::size_t i = first; i < first + count; ++i) {
            keys.push_back(*ProceduralKey::parse("test.pack", "region/bench", "sites",
                                                  std::to_string(100000 + i)));
            candidates.push_back({keys.back(), run.site_recipe, OriginKind::procedural, run.outpost,
                                  site_type, Lifecycle::active, {}, {}, {}});
#ifdef CORERPG_BENCH_I3
            if (reserves) candidates.back().population_origin = AdmissionTarget{&run.site};
#endif
        }
    }
};

AdmissionResult submit(Fixture& run, const Batch& batch, std::uint64_t token = 7) {
    const std::array scope{site_id};
    auto req = run.request(batch.candidates, site_id, scope);
    req.authority = token;
    const auto result = TypedState::admit(run.world, req, run.trusted());
    if (result.status != StateStatus::ok && result.status != StateStatus::domain_rejected)
        std::cerr << static_cast<int>(result.status) << "\n";
    return result;
}

void require(bool condition, std::source_location location = std::source_location::current()) {
    if (!condition) {
        std::cerr << location.line() << "\n";
        std::abort();
    }
}

void measure(const char* operation, auto&& work, std::size_t sample) {
    const auto start = Clock::now();
    const auto ok = work();
    const auto end = Clock::now();
    require(ok);
    if (sample) std::cout << operation << ',' << sample << ','
                          << std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count() << '\n';
}

void admission(std::size_t size, std::size_t samples, bool reserves) {
    Fixture run;
    run.profile.admission->validator = [](const AdmissionValidation& validation) {
        return validation.request ? validation.request->authority == 7 :
                                    validation.after.contains(validation.anchor);
    };
#ifdef CORERPG_BENCH_I3
    if (reserves) run.batch[1].declared_population_total = size + AdmissionLimits::max_candidates;
#endif
    require(run.bootstrap().status == StateStatus::ok);
    for (std::size_t i = 2; i < size; i += AdmissionLimits::max_candidates) {
        const Batch batch{run, i, std::min(size - i, AdmissionLimits::max_candidates), reserves};
        require(submit(run, batch).status == StateStatus::ok);
    }
    const auto base = run.save();
    require(base.status == CampaignArchiveStatus::success);
    const Batch batch{run, size, AdmissionLimits::max_candidates, reserves};
    for (std::size_t i = 0; i <= samples; ++i) {
        measure("reject", [&] { return submit(run, batch, 6).status == StateStatus::domain_rejected; }, i);
        measure("admit", [&] { return submit(run, batch).status == StateStatus::ok; }, i);
        const auto revision = run.world.revision();
        measure("retry", [&] {
            auto result = submit(run, batch);
            return result.status == StateStatus::ok && result.revision_after == revision;
        }, i);
        if (i == 1) {
            const auto admitted = run.save();
            require(admitted.status == CampaignArchiveStatus::success);
            std::cout << "save_bytes,0," << admitted.bytes.size() << '\n';
            if (reserves) require(run.world.population_of(site_id)->latent == 2);
        }
        measure("restore", [&] {
            return CampaignPersistence::load_typed(base.bytes, run.world, run.rng, run.timeline,
                run.profile, run.trusted()) == CampaignArchiveStatus::success;
        }, i);
        require(run.world.entity_count() == size);
    }
}

#ifdef CORERPG_BENCH_I3
void composition(std::size_t samples, bool scarce) {
    using namespace composition_fixture;
    for (std::size_t i = 0; i <= samples; ++i) {
        std::optional<Plan> plan;
        measure("plan", [&] { plan.emplace(scarce); return order(*plan).has_value(); }, i);
        CompositionRun run{scarce};
        measure("admit", [&] { return run.publish(*plan) == StateStatus::ok; }, i);
        measure("retry", [&] { return run.publish(*plan) == StateStatus::ok; }, i);
        const auto archive = run.core.save();
        require(archive.status == CampaignArchiveStatus::success);
        if (i == 1) std::cout << "save_bytes,0," << archive.bytes.size() << '\n';
        CompositionRun target{scarce};
        measure("restore", [&] { return target.restore(archive.bytes); }, i);
        require(verify_prefix(*plan, target.core.world).has_value());
    }
}
#endif

int main(int argc, char** argv) {
    if (argc != 4) return 1;
    const auto samples = std::stoul(argv[3]);
    const std::string_view mode = argv[1];
    if (!samples) return 1;
    if (mode == "ordinary" || mode == "reserves") {
#ifndef CORERPG_BENCH_I3
        if (mode == "reserves") return 1;
#endif
        admission(std::stoul(argv[2]), samples, mode == "reserves");
#ifdef CORERPG_BENCH_I3
    } else if (mode == "plan") {
        composition(samples, std::string_view{argv[2]} == "scarce");
#endif
    } else {
        return 1;
    }
    rusage usage{};
    require(getrusage(RUSAGE_SELF, &usage) == 0);
    std::cout << "peak_rss_kib,0," << usage.ru_maxrss << '\n';
}
