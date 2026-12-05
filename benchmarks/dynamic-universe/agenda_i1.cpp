#include "fixtures/agenda_typed_fixture.hpp"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using namespace agenda_fixture;
using Clock = std::chrono::steady_clock;
constexpr std::size_t batch = 64;
constexpr std::size_t samples = 32;
constexpr std::size_t warmup = 4;
constexpr std::uint64_t seed = 3401;

struct Memory {
    std::uint64_t rss{}, high{};
};

Memory memory() {
    // Linux Cloud measurements. Zero denotes an unavailable metric.
    std::ifstream status{"/proc/self/status"};
    std::string line;
    Memory result;
    while (std::getline(status, line)) {
        const auto read = [&] {
            auto start = line.find_first_of("0123456789");
            std::uint64_t value = 0;
            if (start != std::string::npos) std::from_chars(line.data() + start, line.data() + line.size(), value);
            return value;
        };
        if (line.starts_with("VmRSS:")) result.rss = read();
        if (line.starts_with("VmHWM:")) result.high = read();
    }
    return result;
}

void emit(std::size_t terminal, std::string_view operation, std::size_t sample, std::size_t units,
          Clock::duration duration, std::size_t bytes = 0) {
    const auto m = memory();
    std::cout << terminal << ',' << operation << ',' << sample << ',' << units << ','
              << std::chrono::duration_cast<std::chrono::nanoseconds>(duration).count() << ','
              << bytes << ',' << m.rss << ',' << m.high << '\n';
}

void check(bool success) {
    if (!success) throw std::runtime_error("agenda benchmark invariant");
}

void run(std::size_t target, std::size_t residents, std::string_view mode) {
    WorldState world;
    RandomStreams rng{seed};
    Timeline time;
    const bool typed = mode == "typed";
    const bool backlog = mode == "backlog";
    const auto profile = composite_fixture::profile();
    emit(0, "baseline", 0, residents, {});
    EntityId actor;
    if (typed) {
        check(enable_typed(world, rng, time, profile, {}, residents));
        actor = composite_fixture::actor;
    } else {
        actor = world.create_entity();
        for (std::size_t i = 1; i < residents; ++i) check(world.create_entity().is_valid());
        if (mode != "legacy") check(enable(world, rng, time));
    }
    emit(0, "ready", 0, residents, {});

    const auto insert = [&](std::size_t issued, std::uint64_t tick) {
        if (typed) {
            auto request = transfer(issued, AgendaClass::autonomous, profile);
            request.key.due = tick;
            auto& payload = std::get<AgendaTransfer>(request.payload);
            payload.credit = "balance";
            payload.magnitude = 1;
            if (issued % 2 == 0) std::swap(payload.source, payload.target);
            check(time.schedule(world, request) == TimelineStatus::completed);
        } else if (mode == "legacy") {
            check(time.schedule(world, {issued, tick, issued > 1 ? 1U : 0U, actor,
                                        StreamRollAction{1, 0, UINT64_MAX}}) == TimelineStatus::completed);
        } else {
            auto request = legacy(issued, tick, actor, StreamRollAction{1, 0, UINT64_MAX});
            if (issued > 2) request.causes = {{1, CauseKind::requires_success}, {2, CauseKind::association}};
            check(time.schedule(world, request) == TimelineStatus::completed);
        }
    };
    if (backlog) {
        for (std::size_t offset = 0; offset < target; offset += batch) {
            const auto units = std::min(batch, target - offset);
            const auto start = Clock::now();
            for (std::size_t i = 1; i <= units; ++i) insert(offset + i, 1);
            const auto elapsed = Clock::now() - start;
            if (offset / batch >= warmup) emit(0, "insert", offset / batch, units, elapsed);
        }
        emit(0, "saturated", 0, target, {});
    }
    for (std::size_t offset = 0; offset < target; offset += batch) {
        const auto units = std::min(batch, target - offset);
        const auto tick = backlog ? 1 : offset / batch + 1;
        const auto start = Clock::now();
        if (!backlog) {
            for (std::size_t i = 1; i <= units; ++i) insert(offset + i, tick);
        }
        const auto scheduled = Clock::now();
        check(time.advance(world, rng, tick, batch).processed == units);
        const auto advanced = Clock::now();
        if (typed) check(time.find(offset + units)->receipt.state == TimedState::accepted);
        const auto sample = offset / batch;
        if (sample >= warmup) {
            if (!backlog) emit(offset + units, "insert", sample, units, scheduled - start);
            emit(offset + units, "advance", sample, units, advanced - scheduled);
        }
    }
    emit(target, "terminal", 0, target, {});

    // Capture and cleanup occur outside the validation timing.
    const auto snapshot = CampaignPersistence::capture(world, rng, time);
    for (std::size_t i = 0; i < warmup + samples; ++i) {
        const auto start = Clock::now();
        check(CampaignPersistence::validate(snapshot) == CampaignArchiveStatus::success);
        const auto validated = Clock::now();
        const auto bytes = save(world, rng, time);
        const auto saved = Clock::now();
        check(bytes.status == CampaignArchiveStatus::success);
        WorldState restored;
        RandomStreams restored_rng{0};
        Timeline restored_time;
        const auto restored_status = typed
            ? CampaignPersistence::load_typed(bytes.bytes, restored, restored_rng, restored_time, profile)
            : CampaignPersistence::load(bytes.bytes, restored, restored_rng, restored_time);
        check(restored_status == CampaignArchiveStatus::success);
        const auto loaded = Clock::now();
        check(restored_time.now() == time.now());
        if (i >= warmup) {
            emit(target, "validate", i - warmup, target, validated - start, bytes.bytes.size());
            emit(target, "save", i - warmup, target, saved - validated, bytes.bytes.size());
            emit(target, "restore", i - warmup, target, loaded - saved, bytes.bytes.size());
        }
    }
}

void run_direct(std::size_t target, std::size_t residents) {
    using namespace composite_fixture;
    WorldState world;
    RandomStreams rng{seed};
    Timeline time;
    const auto config = profile();
    emit(0, "baseline", 0, residents, {});
    check(enable_typed(world, rng, time, config, {}, residents));
    emit(0, "ready", 0, residents, {});
    const std::array<EntityTarget, 2> participants{actor, first};
    for (std::size_t offset = 0; offset < target; offset += batch) {
        const auto units = std::min(batch, target - offset);
        const auto start = Clock::now();
        for (std::size_t i = 1; i <= units; ++i) {
            const auto id = offset + i;
            const auto source = id % 2 ? actor : first;
            const auto destination = id % 2 ? first : actor;
            const std::array<CompositeEffect, 1> effects{TransferProperty{
                source, balance, destination, balance, 1}};
            const auto result = TypedState::apply(world, CompositeTransaction{
                1, config.campaign, id, 12, actor, 7, 15, world.revision(), 3, participants, read_policy, effects});
            check(result.status == StateStatus::ok);
        }
        const auto elapsed = Clock::now() - start;
        if (offset / batch >= warmup) emit(offset + units, "advance", offset / batch, units, elapsed);
    }
    emit(target, "executed", 0, target, {});
}

std::size_t number(const char* input) {
    const std::string_view text{input};
    std::size_t result = 0;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), result);
    if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size()) throw std::runtime_error("invalid count");
    return result;
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 4) return 1;
    const std::string_view mode{argv[1]};
    if (mode != "legacy" && mode != "extended" && mode != "backlog" &&
        mode != "typed" && mode != "typed-direct") return 1;
    const auto terminal = number(argv[2]), residents = number(argv[3]);
    if (terminal == 0 || terminal > 100'000 || (mode == "legacy" && terminal > Timeline::max_records) ||
        (mode == "backlog" && terminal > AgendaConfig::max_pending_entries) ||
        ((mode == "typed" || mode == "typed-direct") && residents < 3) || residents == 0 || residents > 30'000) return 1;
    std::cout << "terminal,operation,sample,units,ns,archive_bytes,rss_kib,hwm_kib\n";
    if (mode == "typed-direct") run_direct(terminal, residents);
    else run(terminal, residents, mode);
}
