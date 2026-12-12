#ifdef AGENDA_LIFECYCLE
#include "fixtures/agenda_i2_fixture.hpp"
#else
#include "fixtures/agenda_typed_fixture.hpp"
#endif
#include "allocation_metrics.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <ctime>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using namespace agenda_fixture;
using composite_profile::Clock;
using composite_profile::nanos;

constexpr std::size_t batch = 64;
constexpr std::size_t warmup = 4;
constexpr std::uint64_t seed = 3401;

void require(bool result, std::string_view message) {
    if (!result) throw std::runtime_error(std::string(message));
}

struct Memory { std::uint64_t rss{}, high{}; };

Memory memory() {
    std::ifstream status{"/proc/self/status"};
    std::string line;
    Memory result;
    while (std::getline(status, line)) {
        auto* output = line.starts_with("VmRSS:") ? &result.rss
                     : line.starts_with("VmHWM:") ? &result.high : nullptr;
        if (!output) continue;
        const auto digit = line.find_first_of("0123456789");
        if (digit != std::string::npos) std::from_chars(line.data() + digit, line.data() + line.size(), *output);
    }
    return result;
}

std::uint64_t thread_cpu_ns() {
    timespec elapsed{};
    require(clock_gettime(CLOCK_THREAD_CPUTIME_ID, &elapsed) == 0, "thread clock");
    return static_cast<std::uint64_t>(elapsed.tv_sec) * 1'000'000'000ULL + elapsed.tv_nsec;
}

struct Sample {
    composite_profile::Measurement measurement;
    std::uint64_t thread_ns{};
};

template<class Run>
Sample measure(const Run& run) {
    Sample sample;
    validation_profile::batch = &sample.measurement;
    const auto cpu_start = thread_cpu_ns();
    const auto start = Clock::now();
    run();
    sample.measurement.ns = nanos(Clock::now() - start);
    sample.thread_ns = thread_cpu_ns() - cpu_start;
    validation_profile::batch = nullptr;
    return sample;
}

void emit(std::size_t sample, std::string_view phase, const Sample& value,
          std::size_t units, std::size_t pending, std::size_t bytes = 0) {
    const auto usage = memory();
    std::cout << sample << ',' << phase << ',' << units << ',' << value.measurement.ns << ','
              << value.measurement.allocations << ',' << value.measurement.requested_bytes << ',' << usage.rss << ','
              << usage.high << ',' << pending << ',' << bytes << ',' << value.thread_ns << '\n';
}

struct Digest {
    std::uint64_t value{14695981039346656037ULL};
    void add(std::uint64_t word) {
        for (unsigned i = 0; i != 8; ++i) {
            value ^= word & 255U;
            value *= 1099511628211ULL;
            word >>= 8U;
        }
    }
};

void run(std::size_t enrolled, bool indexed, std::string_view scenario, std::size_t samples, bool evolved) {
    using namespace composite_fixture;
    WorldState world;
    RandomStreams rng{seed};
    Timeline time;
    auto config = profile();
    config.bootstrap_dependencies = nullptr;
    config.dependency_projection = DependencyProjection{1, {{item, policy}, {item, peer}}, indexed};
    emit(0, "baseline", {}, 0, 0);
    require(enable_typed(world, rng, time, config, {}, enrolled), "fixture");
#ifdef AGENDA_LIFECYCLE
    if (evolved) require(enable_lifecycle(world, rng, time, &config), "lifecycle migration");
#else
    require(!evolved, "v5 is unavailable in I1");
    require(scenario == "ordinary" || scenario == "simultaneous" || scenario == "partial" ||
        scenario == "restore", "select an I1 scenario");
#endif
    emit(0, "ready", {}, enrolled, 0);
    std::uint64_t id = 0;
    for (std::size_t sample = 0; sample < samples + warmup; ++sample) {
        const auto start = time.now() + 1;
        const auto first_id = id + 1;
        auto horizon = scenario == "ordinary" ? start + batch - 1 : start;
        const auto advance = [&](std::uint64_t through, std::size_t limit) {
#ifdef AGENDA_LIFECYCLE
            if (evolved) return time.advance(world, rng, through, AgendaWorkBudget{limit, limit, limit}, allow);
#endif
            return time.advance(world, rng, through, limit);
        };
        const auto insert = [&](std::uint64_t sequence, std::uint64_t due) {
            auto action = transfer(++id, AgendaClass::autonomous, config);
            action.key.due = due;
            auto& payload = std::get<AgendaTransfer>(action.payload);
            payload.credit = "balance";
            payload.magnitude = 1;
            if (sequence % 2 == 0) std::swap(payload.source, payload.target);
#ifdef AGENDA_LIFECYCLE
            if (scenario == "revocation") payload.principal = sample + 1;
            if (scenario == "interruption" && sequence >= 2)
                action.causes = {{first_id, CauseKind::requires_success}};
            if (scenario == "fanout") {
                auto& audience = action.lifecycle.emplace().recipients;
                for (std::size_t member = 1; member <= batch; ++member) audience.emplace_back(member);
            }
#endif
            require(time.schedule(world, action) == TimelineStatus::completed, "schedule");
        };
        std::size_t scheduled = batch;
        const auto scheduled_work = measure([&] {
#ifdef AGENDA_LIFECYCLE
            if (scenario == "cancellation" || scenario == "interruption" || scenario == "revocation") {
                const bool interruption = scenario == "interruption";
                const bool revocation = scenario == "revocation";
                const auto trials = revocation ? batch - 1 : batch / 2;
                if (interruption) {
                    insert(1, start);
                    require(advance(start, 1).processed == 1, "interruption checkpoint");
                    horizon = start + 2;
                }
                for (std::size_t i = interruption ? 1 : 0; i < trials; ++i)
                    insert(i + 1, horizon);
                const auto controls = revocation ? 1 : batch - trials;
                for (std::size_t i = 0; i < controls; ++i) {
                    const auto kind = interruption ? AgendaControlKind::interrupt_after
                        : revocation ? AgendaControlKind::revoke : AgendaControlKind::cancel;
                    const auto target = first_id + (interruption ? 1 + i % (trials - 1) : i);
                    const auto request = control(++id, interruption ? start + 1 : start, actor, kind,
                                                 target, interruption ? first_id : 0);
                    require(time.schedule(world, request) == TimelineStatus::completed, "schedule control");
                }
                scheduled = time.pending_count();
                return;
            }
#endif
            for (std::size_t i = 0; i < batch; ++i)
                insert(i + 1, scenario == "ordinary" ? start + i : start);
        });
        if (sample >= warmup) emit(sample - warmup, "schedule", scheduled_work, batch, scheduled);
        std::size_t processed = 0;
        if (scenario == "restore") {
            const auto part = measure([&] { processed = advance(horizon, batch / 2).processed; });
            require(processed == batch / 2, "restore prefix");
            if (sample >= warmup) emit(sample - warmup, "prefix", part, processed, time.pending_count());
            CampaignArchiveBytes bytes;
            const auto save_cost = measure([&] { bytes = save(world, rng, time); });
            require(bytes.status == CampaignArchiveStatus::success, "serialize");
            const auto restore_cost = measure([&] {
                require(CampaignPersistence::load_typed(bytes.bytes, world, rng, time, config)
                    == CampaignArchiveStatus::success, "restore");
            });
            if (sample >= warmup) {
                emit(sample - warmup, "save", save_cost, 1, time.pending_count(), bytes.bytes.size());
                emit(sample - warmup, "restore", restore_cost, 1, time.pending_count(), bytes.bytes.size());
            }
        }

        const auto advance_cost = measure([&] {
            while (processed < scheduled) {
                const auto result = advance(horizon, scenario == "partial" ? batch / 4 : batch);
                require(result.processed > 0, "advance progress");
                processed += result.processed;
                require(result.more ? time.now() <= horizon : time.now() == horizon, "watermark");
            }
        });
        require(processed == scheduled && !time.pending_count(), "advance completion");
        if (sample >= warmup) emit(sample - warmup, "advance", advance_cost,
                                   scenario == "restore" ? processed - batch / 2 : processed, time.pending_count());
#ifdef AGENDA_LIFECYCLE
        if (evolved) {
            std::size_t examined = 0, received = 0;
            const auto deliver_cost = measure([&] {
                auto step = time.poll_propagation(1);
                for (;;) {
                    examined += step.examined;
                    if (step.delivery) {
                        ++received;
                        require(time.ack_propagation(*step.delivery) == TimelineStatus::completed, "ACK");
                    }
                    if (!step.more) break;
                    step = time.poll_propagation(1);
                }
            });
            require(received == (scenario == "fanout" ? batch * batch : 0), "delivery count");
            if (sample >= warmup) emit(sample - warmup, "propagation", deliver_cost, examined, 0);
        }
#endif
    }
    Digest digest;
    const auto core = Persistence::serialize(Persistence::capture(world, rng));
    require(core.status == PersistenceStatus::success, "canonical core");
    for (const auto byte : core.bytes) digest.add(byte);
    digest.add(time.now());
    for (std::uint64_t i = 1; i <= id; ++i) {
        const auto* record = time.find(i);
        require(record, "missing receipt");
        digest.add(record->request.key.due);
        digest.add(static_cast<unsigned>(record->receipt.state));
        digest.add(record->receipt.revision_before);
        digest.add(record->receipt.revision_after);
        digest.add(static_cast<unsigned>(record->receipt.typed_status));
        digest.add(record->receipt.roll.value_or(0));
    }
    const auto archive = save(world, rng, time);
    require(archive.status == CampaignArchiveStatus::success, "final archive");
    emit(0, "archive", {}, 1, time.pending_count(), archive.bytes.size());
    std::cerr << "canonical_digest=" << std::hex << digest.value << '\n';
}
} // namespace

int main(int argc, char** argv) {
    try {
        if (argc != 6) return 2;
        std::cout << "sample,phase,units,ns,allocations,requested_bytes,rss_kib,hwm_kib,pending,archive_bytes,thread_cpu_ns\n";
        run(std::stoul(argv[1]), std::string_view(argv[2]) == "indexed", argv[3],
            std::stoul(argv[4]), std::string_view(argv[5]) == "v5");
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
