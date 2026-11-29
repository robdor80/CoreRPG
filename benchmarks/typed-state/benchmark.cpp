#include <corerpg/campaign_persistence.hpp>
#include <corerpg/typed_state.hpp>

#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>

#define NOMINMAX
#include <windows.h>
#include <psapi.h>

namespace {
using namespace corerpg;
using namespace corerpg::typed;

constexpr auto sample_count = 30U;
constexpr auto warmup = 5U;
constexpr auto batch_size = 64U;
constexpr auto kind = TypeId{"device"};
constexpr auto energy = PropertyId{"energy"};
constexpr auto temperature = PropertyId{"temperature"};
constexpr auto previous = PropertyId{"previous"};

void require(bool good, const char* message) {
    if (!good) throw std::runtime_error(message);
}

bool domain(const DomainValidation& validation) {
    return validation.phase != ValidationPhase::apply || validation.transaction->authority == 1;
}

Profile configuration() {
    const std::array properties{
        PropertySpec{energy, ScalarSpec{UnsignedSpec{UnsignedInteger{0U}, UnsignedInteger{1000U}, {}}},
                     Presence::required, Mutability::effect_mutable},
        PropertySpec{previous, ScalarSpec{ReferenceSpec{kind}}, Presence::required},
        PropertySpec{temperature, ScalarSpec{FixedSpec{SignedInteger{-1000}, SignedInteger{1000},
                     DecimalScale{2}, {}}}, Presence::required, Mutability::effect_mutable},
    };
    const std::array types{TypeSpec{kind, properties}};
    const auto result = SchemaRegistry::build({NamespaceId{"bench.typed"}, 1, types, {}});
    require(result.registry.has_value(), "invalid benchmark schema");
    return {{2}, *result.registry, 1, 1, domain};
}

PROCESS_MEMORY_COUNTERS memory() {
    PROCESS_MEMORY_COUNTERS result{};
    result.cb = sizeof(result);
    require(GetProcessMemoryInfo(GetCurrentProcess(), &result, sizeof(result)) != 0, "memory counter failed");
    return result;
}

template <class Fn>
double milliseconds(Fn&& fn) {
    const auto start = std::chrono::steady_clock::now();
    fn();
    return std::chrono::duration<double, std::milli>{std::chrono::steady_clock::now() - start}.count();
}

void write(const std::filesystem::path& path, std::span<const std::uint8_t> bytes) {
    require(bytes.size() <= std::numeric_limits<DWORD>::max(), "snapshot too large for WriteFile");
    const auto count = static_cast<DWORD>(bytes.size());
    auto handle = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    require(handle != INVALID_HANDLE_VALUE, "cannot open output");
    DWORD written = 0;
    const bool ok = WriteFile(handle, bytes.data(), count, &written, nullptr) &&
                    written == count && FlushFileBuffers(handle);
    const bool closed = CloseHandle(handle) != 0;
    require(ok && closed, "snapshot flush failed");
}

void read(const std::filesystem::path& path, std::span<std::uint8_t> bytes) {
    std::ifstream file(path, std::ios::binary);
    file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    require(bool(file) && file.peek() == std::char_traits<char>::eof(), "snapshot read failed");
}

using Samples = std::array<double, sample_count>;
void emit(const char* key, const Samples& samples) {
    std::cout << ",\n  \"" << key << "\": [";
    bool comma = false;
    for (const auto sample : samples) {
        if (comma) std::cout << ", ";
        std::cout << sample;
        comma = true;
    }
    std::cout << ']';
}

void run(std::uint64_t count, const std::filesystem::path& path) {
    const auto baseline = memory();
    const auto profile = configuration();
    WorldState world;
    Timeline time;
    RandomStreams rng{0x5544303300000001ULL};
    std::vector<std::array<InitialProperty, 3>> values;
    std::vector<EntityEnrollment> enrollment;
    values.reserve(static_cast<std::size_t>(count));
    enrollment.reserve(static_cast<std::size_t>(count));
    for (std::uint64_t i = 1; i <= count; ++i) {
        const auto id = world.create_entity();
        require(id.value() == i, "unexpected identity");
        values.push_back({InitialProperty{energy, ScalarValue{UnsignedValue{UnsignedInteger{500U}, {}}}},
                          InitialProperty{previous, ScalarValue{ReferenceValue{EntityId{i > 1 ? i - 1 : i}, kind}}},
                          InitialProperty{temperature, ScalarValue{FixedValue{SignedInteger{0}, DecimalScale{2}, {}}}}});
        enrollment.push_back({id, kind, Lifecycle::active, values.back()});
    }
    require(TypedState::activate(world, time, profile, enrollment) == StateStatus::ok, "activation failed");
    // Setup is outside the measurement. Release the transient input buffers.
    decltype(enrollment){}.swap(enrollment);
    decltype(values){}.swap(values);
    const auto ready = memory();
    Samples transactions{}, staged_reject{}, save{}, load{};
    std::size_t bytes = 0;
    std::uint64_t sample_revision = world.revision();
    for (std::size_t step = 0; step < warmup + sample_count; ++step) {
        std::array<Effect, batch_size> effects;
        for (std::size_t i = 0; i < effects.size(); ++i) {
            const EntityId id{(step * 13U + i * 17U) % count + 1U};
            effects[i] = {id, AdjustProperty{energy, 1, false}};
        }
        const auto original = world.revision();
        Transaction tx{1, profile.campaign, step + 1U, 1, EntityId{1}, 2, 1, original, effects};
        auto result = TransactionResult{};
        const auto rejected = milliseconds([&] { result = TypedState::apply(world, tx); });
        require(result.status == StateStatus::domain_rejected && world.revision() == original, "stage rejection failed");
        tx.authority = 1;
        const auto accepted = milliseconds([&] { result = TypedState::apply(world, tx); });
        require(result.status == StateStatus::ok && result.revision_after == original + 1, "batch commit failed");
        auto captured = CampaignArchiveBytes{};
        const auto saved = milliseconds([&] {
            captured = CampaignPersistence::serialize(CampaignPersistence::capture(world, rng, time));
            require(captured.status == CampaignArchiveStatus::success, "SAVE v4 encoding failed");
            write(path, captured.bytes);
        });
        bytes = captured.bytes.size();
        std::vector<std::uint8_t> input(bytes);
        WorldState restored;
        RandomStreams restored_rng{0};
        Timeline restored_time;
        const auto loaded = milliseconds([&] {
            read(path, input);
            require(CampaignPersistence::load_typed(input, restored, restored_rng, restored_time, profile) ==
                    CampaignArchiveStatus::success, "SAVE v4 restore failed");
        });
        require(input == captured.bytes && Persistence::capture(restored, restored_rng) == Persistence::capture(world, rng),
                "typed round trip mismatch");
        sample_revision = restored.revision();
        if (step < warmup) continue;
        const auto index = step - warmup;
        transactions[index] = accepted;
        staged_reject[index] = rejected;
        save[index] = saved;
        load[index] = loaded;
    }
    const auto final = memory();
    std::cout.precision(9);
    std::cout << "{\n  \"core_sha\": \"" << I2_CORE_SHA << "\",\n  \"entities\": " << count
              << ",\n  \"effects_per_batch\": " << batch_size << ",\n  \"warmup\": " << warmup
              << ",\n  \"snapshot_bytes\": " << bytes << ",\n  \"final_revision\": " << sample_revision
              << ",\n  \"rss_baseline_bytes\": " << baseline.WorkingSetSize
              << ",\n  \"rss_world_ready_bytes\": " << ready.WorkingSetSize
              << ",\n  \"rss_peak_bytes\": " << final.PeakWorkingSetSize;
    emit("transactions_ms", transactions);
    emit("staged_reject_ms", staged_reject);
    emit("save_ms", save);
    emit("load_ms", load);
    std::cout << "\n}\n";
}
} // namespace

int wmain(int argc, wchar_t* argv[]) {
    if (argc != 3) return 1;
    try {
        const std::wstring_view size = argv[1];
        require(size == L"1000" || size == L"10000", "expected 1000 or 10000 entities");
        run(size == L"1000" ? 1000 : 10000, argv[2]);
        return 0;
    } catch (const std::exception& exception) {
        std::cerr << exception.what() << '\n';
        return 2;
    }
}
