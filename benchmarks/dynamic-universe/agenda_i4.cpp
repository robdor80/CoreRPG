#include "fixtures/agenda_i4_fixture.hpp"

#include <chrono>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iostream>
#include <new>
#include <stdexcept>
#include <string>

namespace {
struct Allocations { std::size_t count{}, bytes{}; };
thread_local Allocations* counted{};
}

void* operator new(std::size_t size) {
    if (counted) {
        ++counted->count;
        counted->bytes += size;
    }
    if (auto* memory = std::malloc(size ? size : 1)) return memory;
    throw std::bad_alloc{};
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete[](void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }
void operator delete[](void* memory, std::size_t) noexcept { std::free(memory); }
void* operator new(std::size_t size, const std::nothrow_t&) noexcept {
    try { return ::operator new(size); } catch (const std::bad_alloc&) { return nullptr; }
}
void* operator new[](std::size_t size, const std::nothrow_t& tag) noexcept {
    return ::operator new(size, tag);
}
void operator delete(void* memory, const std::nothrow_t&) noexcept { std::free(memory); }
void operator delete[](void* memory, const std::nothrow_t&) noexcept { std::free(memory); }

namespace {
using namespace agenda_fixture;
using enum CommitmentOperation;
using Clock = std::chrono::steady_clock;
constexpr std::size_t batch = 64;
constexpr std::size_t samples = 32;
constexpr std::size_t warmup = 4;

void require(bool ok) {
    if (!ok) throw std::runtime_error("I4 workload invariant");
}

struct Memory {
    std::size_t rss{}, peak{};
};

Memory memory() {
    std::ifstream status{"/proc/self/status"};
    Memory result;
    for (std::string line; std::getline(status, line);) {
        if (line.starts_with("VmRSS:")) result.rss = std::stoull(line.substr(6));
        if (line.starts_with("VmHWM:")) result.peak = std::stoull(line.substr(6));
    }
    return result;
}

struct Bank {
    std::size_t residents, baseline;
    std::string_view scenario;
    WorldState world;
    RandomStreams rng{3404};
    Timeline time;
    const typed::Profile* profile{};

    void measure(std::string_view phase, std::size_t sample, std::size_t units, const auto& operation) {
        const auto cpu_start = std::clock();
        const auto start = Clock::now();
        Allocations allocation;
        struct StopCounting { ~StopCounting() { counted = nullptr; } };
        std::size_t archive_bytes{};
        {
            StopCounting stop;
            counted = &allocation;
            archive_bytes = operation();
        }
        const auto end = Clock::now();
        const auto cpu_ns = (std::clock() - cpu_start) * (1e9 / CLOCKS_PER_SEC);
        if (sample >= warmup) {
            const auto usage = memory();
            std::cout << residents << ',' << scenario << ',' << phase << ',' << sample - warmup << ',' << units
                      << ',' << std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count()
                      << ',' << static_cast<std::uint64_t>(cpu_ns) << ',' << allocation.count << ',' << allocation.bytes
                      << ',' << usage.rss << ',' << (usage.rss >= baseline ? usage.rss - baseline : 0)
                      << ',' << (usage.peak >= baseline ? usage.peak - baseline : 0) << ',' << archive_bytes
                      << ',' << time.pending_count() << ',' << time.terminal_count() << '\n';
        }
    }

    void put(std::uint64_t tick, EntityId actor, AgendaCommitment command,
             std::initializer_list<std::uint64_t> parents = {}) {
        const auto request = commitment_request(time.last_agenda_id() + 1, tick, actor, command, parents);
        require(time.schedule(world, request) == TimelineStatus::completed);
    }

    void advance(std::uint64_t tick, std::size_t count, std::size_t limit = batch) {
        require(time.advance(world, rng, tick, AgendaWorkBudget{limit, limit, limit}, allow).processed == count);
    }

    void archives() {
        for (std::size_t sample = 0; sample < warmup + samples; ++sample) {
            std::optional<CampaignArchiveSnapshot> snapshot;
            measure("capture", sample, time.terminal_count(), [&] {
                snapshot.emplace(CampaignPersistence::capture(world, rng, time));
                return std::size_t{};
            });
            CampaignArchiveBytes bytes;
            measure("save", sample, time.terminal_count(), [&] {
                bytes = CampaignPersistence::serialize(*snapshot);
                require(bytes.status == CampaignArchiveStatus::success);
                return bytes.bytes.size();
            });
            WorldState restored;
            RandomStreams restored_rng{0};
            Timeline restored_time;
            measure("restore", sample, time.terminal_count(), [&] {
                const auto status = profile
                    ? CampaignPersistence::load_typed(bytes.bytes, restored, restored_rng, restored_time, *profile)
                    : CampaignPersistence::load(bytes.bytes, restored, restored_rng, restored_time);
                require(status == CampaignArchiveStatus::success);
                require(restored_time.terminal_count() == time.terminal_count());
                return bytes.bytes.size();
            });
        }
    }

    void mixed(bool shared) {
        const auto initial = time.last_agenda_id();
        const EntityId pool{1};
        for (std::uint64_t i = 0; i < (shared ? 1 : batch); ++i)
            put(0, pool, {.operation = register_resource, .resource = EntityId{i + 1}, .quantity = shared ? 32U : 1U});
        advance(0, shared ? 1 : batch);
        const auto final_deadline = (warmup + samples) * 10 + 3;
        for (std::size_t sample = 0; sample < warmup + samples; ++sample) {
            const auto tick = sample * 10 + 1;
            const auto first = time.last_agenda_id() + 1;
            measure("admit", sample, batch, [&] {
                for (std::size_t i = 0; i < batch; ++i) {
                    const EntityId worker{batch + 1 + (sample * batch + i) % (residents - batch)};
                    const auto id = time.last_agenda_id() + 1;
                    put(tick, worker, {.operation = propose, .participant = worker,
                        .window = {tick + 1, final_deadline}, .cursor = 1});
                    put(final_deadline, worker, {.operation = expire, .commitment = id});
                    put(tick, worker, {.operation = accept, .commitment = id});
                    put(tick, worker, {.operation = schedule, .commitment = id}, {id + 2});
                    put(tick + 1, worker, {.operation = reserve, .commitment = id,
                        .resource = EntityId{shared ? 1 : i + 1}, .quantity = 1},
                        {initial + (shared ? 1 : i + 1), id + 3});
                }
                return std::size_t{};
            });
            for (std::size_t i = 0; i != 3; ++i) advance(tick, batch);
            measure("reserve", sample, batch, [&] { advance(tick + 1, batch); return std::size_t{}; });
            for (std::size_t i = 0; i < batch; ++i) {
                const auto root = first + i * 5;
                const auto worker = time.find(root)->request.actor;
                require(time.find(root + 4)->receipt.state == (!shared || i < 32 ? TimedState::accepted : TimedState::rejected));
                put(tick + 2, worker, {.operation = start, .commitment = root}, {root + 3});
                put(tick + 3, worker, {.operation = interrupt, .commitment = root, .generation = 1});
                const auto continuation = time.last_agenda_id() + 1;
                EntityId active = worker;
                if (i % 2 == 0) {
                    active = EntityId{worker.value() == residents ? batch + 1 : worker.value() + 1};
                    put(tick + 4, active, {.operation = handoff, .commitment = root,
                        .participant = active, .generation = 1});
                } else put(tick + 4, worker, {.operation = recover, .commitment = root, .generation = 1});
                put(tick + 5, active, {.operation = checkpoint, .commitment = root, .generation = 2}, {continuation});
                const auto historical = agenda_fixture::legacy(time.last_agenda_id() + 1, tick + 5, worker,
                    StreamRollAction{1, 0, UINT64_MAX});
                require(time.schedule(world, historical) == TimelineStatus::completed);
                put(tick + 6, worker, {.operation = release, .commitment = root, .reservation = root + 4}, {root + 4});
            }
            advance(tick + 2, batch);
            measure("interrupt", sample, batch, [&] { advance(tick + 3, batch); return std::size_t{}; });
            measure("continue", sample, batch, [&] { advance(tick + 4, batch); return std::size_t{}; });
            measure("legacy-prefix", sample, batch, [&] { advance(tick + 5, batch); return std::size_t{}; });
            measure("checkpoint", sample, batch, [&] { advance(tick + 5, batch); return std::size_t{}; });
            measure("release", sample, batch, [&] { advance(tick + 6, batch); return std::size_t{}; });
        }
        for (std::size_t sample = 0; sample < warmup + samples; ++sample)
            measure("deadline", sample, batch, [&] { advance(final_deadline, batch); return std::size_t{}; });
        require(time.pending_count() == 0);
        archives();
    }

    void typed_checkpoints() {
        using composite_fixture::first;
        using composite_fixture::policy;
        const auto initial = time.last_agenda_id();
        for (std::size_t i = 0; i < batch; ++i) {
            const EntityId worker{first.value() + 1 + i};
            put(0, worker, {.operation = register_resource, .resource = worker, .quantity = warmup + samples});
        }
        advance(0, batch);
        for (std::size_t sample = 0; sample < warmup + samples; ++sample) {
            const auto tick = sample * 4 + 1;
            const auto starting_id = time.last_agenda_id() + 1;
            for (std::size_t i = 0; i < batch; ++i) {
                const EntityId worker{first.value() + 1 + i};
                const auto root = time.last_agenda_id() + 1;
                put(tick, worker, {.operation = propose, .participant = worker,
                    .window = {tick, tick + 3}, .cursor = 1});
                put(tick + 3, worker, {.operation = expire, .commitment = root});
                put(tick, worker, {.operation = accept, .commitment = root});
                put(tick, worker, {.operation = schedule, .commitment = root}, {root + 2});
                put(tick, worker, {.operation = reserve, .commitment = root, .resource = worker, .quantity = 1},
                    {initial + i + 1, root + 3});
                put(tick, worker, {.operation = start, .commitment = root}, {root + 3});
                auto request = commitment_request(root + 6, tick + 1, worker, {.operation = checkpoint,
                    .commitment = root, .reservation = root + 4, .generation = 1}, {root + 4, root + 5});
                std::get<AgendaCommitmentStep>(request.payload).set_effect(
                    AgendaTransfer{profile->campaign, 12, 7, 15, 3, {}, worker, first, policy, "balance", "reserve", 1});
                require(time.schedule(world, request) == TimelineStatus::completed);
            }
            for (int i = 0; i != 5; ++i) advance(tick, batch);
            measure("checkpoint-typed", sample, batch, [&] { advance(tick + 1, batch); return std::size_t{}; });
            for (std::size_t i = 0; i < batch; ++i) {
                const auto root = starting_id + i * 7;
                require(time.find(root + 6)->receipt.state == TimedState::accepted &&
                        time.reservation(root + 4)->state == ReservationState::consumed);
            }
            advance(tick + 3, batch);
        }
        archives();
    }

    void latent() {
        for (std::size_t sample = 0; sample < warmup + samples; ++sample)
            measure("population-query", sample, batch, [&] {
                for (std::size_t i = 0; i < batch; ++i)
                    require(world.population_of(EntityId{1})->latent == 1'000'000);
                return std::size_t{};
            });
        require(world.entity_count() == 1 && time.pending_count() == 0);
        archives();
    }

    void legacy(std::size_t count, bool temporal) {
        const EntityId roller{1};
        if (temporal)
            require(time.enroll_temporal(world, temporal_row(roller, 1, 0, 3, 0, 100, {22}), allow_enrollment) ==
                    TimelineStatus::completed);
        for (std::size_t i = 0; i < count; i += batch) {
            const auto units = std::min(batch, count - i);
            const auto tick = i / batch + 1;
            for (std::size_t j = 0; j < units; ++j)
                require(time.schedule(world, agenda_fixture::legacy(time.last_agenda_id() + 1, tick, roller,
                        StreamRollAction{1, 0, UINT64_MAX})) == TimelineStatus::completed);
            const auto work = units + (temporal && tick == 8 ? 1 : 0);
            measure("advance", i / batch, work, [&] { advance(tick, work, work); return std::size_t{}; });
        }
        archives();
    }
};
}

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    const auto residents = std::stoull(argv[1]);
    const std::string_view mode = argv[2];
    if (mode == "latent" ? residents != 1 : residents <= batch) return 2;
    try {
        Bank bank{static_cast<std::size_t>(residents), memory().rss, mode};
        auto profile = composite_fixture::profile();
        if (mode == "typed-indexed" || mode == "typed-full") {
            if (residents < composite_fixture::first.value() + batch) return 2;
            profile.bootstrap_dependencies = nullptr;
            profile.dependency_projection = typed::DependencyProjection{1,
                {{composite_fixture::item, composite_fixture::policy},
                 {composite_fixture::item, composite_fixture::peer}}, mode == "typed-indexed"};
            bank.profile = &profile;
            require(enable_typed(bank.world, bank.rng, bank.time, profile, {}, residents));
            require(enable_commitments(bank.world, bank.rng, bank.time, &profile));
        } else {
            for (std::size_t i = 0; i < residents; ++i) require(bank.world.create_entity().is_valid());
            if (mode == "latent")
                require(bank.world.declare_population(EntityId{1}, 1'000'000) == PopulationChange::applied);
            require(enable(bank.world, bank.rng, bank.time));
            if (mode == "legacy-v5") require(enable_lifecycle(bank.world, bank.rng, bank.time));
            else if (mode == "legacy-v6") require(enable_temporal(bank.world, bank.rng, bank.time));
            else require(enable_commitments(bank.world, bank.rng, bank.time));
        }
        std::cout << "residents,scenario,phase,sample,units,wall_ns,cpu_ns,allocations,allocated_bytes,"
                     "rss_kib,rss_delta_kib,rss_peak_delta_kib,archive_bytes,pending,terminal\n";
        if (bank.profile) bank.typed_checkpoints();
        else if (mode == "latent") bank.latent();
        else if (mode == "independent" || mode == "shared") bank.mixed(mode == "shared");
        else if (mode == "legacy-100k") bank.legacy(100'000, false);
        else if (mode == "legacy-v5" || mode == "legacy-v6" || mode == "legacy-v7")
            bank.legacy(10'000, mode != "legacy-v5");
        else return 2;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
