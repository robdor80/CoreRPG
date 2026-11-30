#include "../../tests/fixtures/composite_campaign_fixture.hpp"

#define NOMINMAX
#include <windows.h>
#include <psapi.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
using namespace composite_fixture;
constexpr std::size_t warmup = 5;
constexpr std::size_t samples = 30;
constexpr std::uint64_t seed = 0x5544303300000001ULL;
constexpr std::size_t batch = StateLimits::max_effects;
using Times = std::array<double, samples>;

void require(bool good, const char* message) {
    if (!good) throw std::runtime_error(message);
}

PROCESS_MEMORY_COUNTERS_EX memory() {
    PROCESS_MEMORY_COUNTERS_EX result{};
    result.cb = sizeof(result);
    require(GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&result),
                                 sizeof(result)) != 0, "memory counter failed");
    return result;
}

template<class Operation>
double milliseconds(Operation operation) {
    const auto start = std::chrono::steady_clock::now();
    operation();
    return std::chrono::duration<double, std::milli>{std::chrono::steady_clock::now() - start}.count();
}

void flush(const std::filesystem::path& path, std::span<const std::uint8_t> bytes) {
    require(bytes.size() <= std::numeric_limits<DWORD>::max(), "save too large");
    const auto length = static_cast<DWORD>(bytes.size());
    const auto file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                  FILE_ATTRIBUTE_NORMAL, nullptr);
    require(file != INVALID_HANDLE_VALUE, "create failed");
    DWORD written = 0;
    const bool ok = WriteFile(file, bytes.data(), length, &written, nullptr) && written == length &&
        FlushFileBuffers(file);
    const bool closed = CloseHandle(file) != 0;
    require(ok && closed, "write or flush failed");
}

void emit(const char* key, const Times& timings) {
    std::cout << ",\n  \"" << key << "\": [";
    std::string_view delimiter;
    for (const auto elapsed : timings) {
        std::cout << delimiter << elapsed;
        delimiter = ", ";
    }
    std::cout << ']';
}

void prepare(WorldState& world, Timeline& time, RandomStreams& rng, const Profile& config, std::uint64_t count) {
    const std::array stock{InitialProperty{balance, amount(1000)}, InitialProperty{condition, amount(0, other_units)},
                           InitialProperty{reserve, amount(0)}};
    const std::array setting{InitialProperty{limit, amount(50, other_units)}};
    std::vector<EntityEnrollment> enroll;
    enroll.reserve(static_cast<std::size_t>(count));
    for (std::uint64_t i = 1; i <= count + 1; ++i) {
        const auto id = world.create_entity();
        if (id == outsider) continue;
        if (id == policy) enroll.push_back({id, rules, Lifecycle::active, setting});
        else enroll.push_back({id, item, Lifecycle::active, stock});
    }
    require(time.advance(world, rng, 42).status == TimelineStatus::completed &&
            TypedState::activate(world, time, config, enroll) == StateStatus::ok, "activation failed");
}

void run(std::uint64_t count, std::string_view scenario, const std::filesystem::path& path) {
    const auto baseline = memory();
    const auto config = profile();
    RandomStreams rng{seed};
    Timeline time;
    WorldState base;
    prepare(base, time, rng, config, count);
    const auto ready = memory();
    const auto original = bytes(base, rng, time);
    const Mixed mixed;
    const auto id_of = [count](std::size_t i) { return EntityId{4 + i * (count - 3) / (2 * batch)}; };
    std::array<CompositeEffect, batch> effects;
    std::array<std::array<CompositeScalar, 1>, batch> references;
    std::array<std::array<CompositeProperty, 4>, batch> properties;
    std::vector<EntityTarget> participants{actor};
    if (scenario == "transfer") {
        for (std::size_t i = 0; i < batch; ++i) {
            const auto source = id_of(2 * i), target = id_of(2 * i + 1);
            effects[i] = TransferProperty{source, balance, target, balance, 1};
            participants.push_back(source);
            participants.push_back(target);
        }
    } else if (scenario == "creation") {
        for (std::size_t i = 0; i < batch; ++i) {
            const LocalEntity local{static_cast<std::uint32_t>(i + 1)};
            const LocalEntity next{static_cast<std::uint32_t>((i + 1) % batch + 1)};
            references[i] = {LocalReference{next, item}};
            properties[i] = {{{balance, CompositeScalar{amount(0)}},
                              {condition, CompositeScalar{amount(0, other_units)}},
                              {peers, std::span{references[i]}}, {reserve, CompositeScalar{amount(0)}}}};
            effects[i] = CreateEntity{local, item, Lifecycle::active, properties[i]};
            participants.push_back(local);
        }
    } else {
        require(scenario == "mixed" || scenario == "late-reject", "unknown scenario");
        std::ranges::copy(mixed.effects, effects.begin());
        participants.push_back(left);
        participants.push_back(right);
        for (std::size_t i = mixed.effects.size(); i < batch; ++i) {
            const auto recipient = id_of(i);
            effects[i] = TransferProperty{actor, balance, recipient, reserve, 2};
            participants.push_back(recipient);
        }
    }
    const bool rejected = scenario == "late-reject";
    Times apply{}, save{}, restore{};
    std::size_t saved_size = 0;
    for (std::size_t i = 0; i < warmup + samples; ++i) {
        WorldState world{base};
        auto tx = request(world, config, effects, participants);
        if (rejected) tx.authority = 8;
        CompositeResult result{};
        const auto apply_ms = milliseconds([&] { result = TypedState::apply(world, tx); });
        require(result.status == (rejected ? StateStatus::domain_rejected : StateStatus::ok), "unexpected apply result");
        if (rejected)
            require(result.created().empty() && bytes(world, rng, time) == original, "rejection changed bytes");
        CampaignArchiveBytes data;
        const auto save_ms = milliseconds([&] {
            data = CampaignPersistence::serialize(CampaignPersistence::capture(world, rng, time));
            require(data.status == CampaignArchiveStatus::success, "serialization failed");
            flush(path, data.bytes);
        });
        saved_size = data.bytes.size();
        WorldState restored;
        RandomStreams restored_rng{0};
        Timeline restored_time;
        std::vector<std::uint8_t> input(saved_size);
        const auto restore_ms = milliseconds([&] {
            std::ifstream file{path, std::ios::binary};
            file.read(reinterpret_cast<char*>(input.data()), static_cast<std::streamsize>(input.size()));
            require(static_cast<bool>(file), "read failed");
            require(CampaignPersistence::load_typed(input, restored, restored_rng, restored_time, config) ==
                    CampaignArchiveStatus::success, "restore failed");
        });
        require(input == data.bytes && bytes(restored, restored_rng, restored_time) == input, "roundtrip mismatch");
        if (i < warmup) continue;
        apply[i - warmup] = apply_ms;
        save[i - warmup] = save_ms;
        restore[i - warmup] = restore_ms;
    }
    const auto peak = memory();
    std::cout.precision(12);
    std::cout << "{\n  \"core_sha\": \"" << COMPOSITE_CORE_SHA << "\",\n  \"seed\": " << seed
              << ",\n  \"entities\": " << count << ",\n  \"scenario\": \"" << scenario
              << "\",\n  \"effects_per_batch\": " << batch << ",\n  \"warmup\": " << warmup
              << ",\n  \"snapshot_bytes\": " << saved_size
              << ",\n  \"rss_baseline_bytes\": " << baseline.WorkingSetSize
              << ",\n  \"rss_world_ready_bytes\": " << ready.WorkingSetSize
              << ",\n  \"rss_peak_bytes\": " << peak.PeakWorkingSetSize
              << ",\n  \"private_final_bytes\": " << peak.PrivateUsage;
    emit("apply_ms", apply);
    emit("save_ms", save);
    emit("restore_ms", restore);
    std::cout << "\n}\n";
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 4) return 1;
    try {
        const auto count = std::stoull(argv[1]);
        require(count == 1000 || count == 10000, "unsupported entity count");
        run(count, argv[2], argv[3]);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 2;
    }
}
