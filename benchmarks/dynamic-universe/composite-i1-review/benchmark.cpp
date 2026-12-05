#include "fixtures/agenda_typed_fixture.hpp"
#include "profile.hpp"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <new>
#include <stdexcept>
#include <string>

#ifdef PROFILE_COMPOSITE
namespace {

// This Linux probe counts the requested payload of C++ allocations. The timer
// around the allocator is a subset of the enclosing phase.
void* allocate(std::size_t size, std::size_t alignment = 0) {
    using namespace composite_profile;
    const auto start = current ? Clock::now() : Clock::time_point{};
    void* memory = nullptr;
    if (alignment == 0) memory = std::malloc(size ? size : 1);
    else if (posix_memalign(&memory, alignment, size ? size : 1) != 0) memory = nullptr;
    if (current) {
        current->allocation_ns += nanos(Clock::now() - start);
        current->allocations += 1;
        current->requested_bytes += size;
    }
    if (!memory) throw std::bad_alloc{};
    return memory;
}

} // namespace

void* operator new(std::size_t size) { return allocate(size); }
void* operator new[](std::size_t size) { return allocate(size); }
void* operator new(std::size_t size, std::align_val_t align) { return allocate(size, static_cast<std::size_t>(align)); }
void* operator new[](std::size_t size, std::align_val_t align) { return allocate(size, static_cast<std::size_t>(align)); }
void operator delete(void* pointer) noexcept { std::free(pointer); }
void operator delete[](void* pointer) noexcept { std::free(pointer); }
void operator delete(void* pointer, std::size_t) noexcept { std::free(pointer); }
void operator delete[](void* pointer, std::size_t) noexcept { std::free(pointer); }
void operator delete(void* pointer, std::align_val_t) noexcept { std::free(pointer); }
void operator delete[](void* pointer, std::align_val_t) noexcept { std::free(pointer); }
void operator delete(void* pointer, std::size_t, std::align_val_t) noexcept { std::free(pointer); }
void operator delete[](void* pointer, std::size_t, std::align_val_t) noexcept { std::free(pointer); }
#endif

namespace {
using namespace composite_fixture;
using composite_profile::Clock;
using composite_profile::nanos;

constexpr std::size_t batch_size = 64;
constexpr std::size_t warmup = 4;
constexpr std::uint64_t seed = 3401;

void require(bool valid, std::string_view message) {
    if (!valid) throw std::runtime_error(std::string{message});
}

void linked_world(WorldState& world, RandomStreams& rng, Timeline& time, const Profile& config,
                  std::size_t enrolled) {
    // All the links are to a pre-existing actor and no relation is in the transaction's write set.
    const std::array stock{InitialProperty{balance, amount(100)},
                           InitialProperty{condition, amount(0, other_units)},
                           InitialProperty{reserve, amount(0)}};
    const std::array settings{InitialProperty{limit, amount(50, other_units)}};
    std::vector<EntityEnrollment> enrollments;
    enrollments.reserve(enrolled);
    for (std::size_t i = 1; i <= enrolled + 1; ++i) {
        const auto id = world.create_entity();
        require(id == EntityId{i}, "ID sequence");
        if (id == outsider) continue;
        if (id != actor) require(world.add_relation({id, edge, actor}) == RelationChange::applied, "relation");
        if (id == policy) enrollments.push_back({id, rules, Lifecycle::active, settings});
        else enrollments.push_back({id, item, Lifecycle::active, stock});
    }
    require(TypedState::activate(world, time, config, enrollments) == StateStatus::ok, "activation");
    const auto snapshot = agenda_fixture::opt_in(world, rng, time);
    require(snapshot.snapshot && CampaignPersistence::restore_typed(*snapshot.snapshot, world, rng, time, config)
        == CampaignArchiveStatus::success, "agenda restore");
}

void emit(std::size_t sample, std::string_view phase, std::size_t units, std::uint64_t ns,
          std::size_t bytes = 0, composite_profile::Measurement measured = {}) {
    std::cout << sample << ',' << phase << ',' << units << ',' << ns << ',' << bytes << ','
              << measured.allocations << ',' << measured.requested_bytes << ',' << measured.allocation_ns << '\n';
}

struct TraceEntry {
    StateStatus status;
    std::uint64_t before;
    std::uint64_t after;
    std::size_t creations;
};

void run(std::size_t enrolled, std::string_view workload, std::size_t samples, const std::string& path) {
    WorldState world;
    RandomStreams rng{seed};
    Timeline time;
    const auto config = profile();
    if (workload == "linked-transfer") linked_world(world, rng, time, config, enrolled);
    else require(agenda_fixture::enable_typed(world, rng, time, config, {}, enrolled), "fixture");
    require(world.entity_count() == enrolled + 1, "typed and legacy counts");
    (void)rng.stream(5).next();
    const auto rng_before = rng.find_stream(5)->state();
    constexpr std::array<EntityTarget, 2> transfer_participants{actor, first};
    constexpr std::array<EntityTarget, 1> edit_participants{actor};
    const std::span<const EntityTarget> participants = workload == "edit"
        ? std::span<const EntityTarget>{edit_participants} : std::span<const EntityTarget>{transfer_participants};
    std::ofstream trace{path + ".trace"};
    trace.exceptions(std::ios::failbit | std::ios::badbit);
    const auto start_revision = world.revision();
    for (std::size_t sample = 0; sample < warmup + samples; ++sample) {
        composite_profile::Measurements phases{};
        std::array<TraceEntry, batch_size> entries{};
        const auto start = Clock::now();
        composite_profile::measurements = &phases;
        for (std::size_t i = 0; i < batch_size; ++i) {
            const auto request_id = sample * batch_size + i + 1;
            const auto source = request_id % 2 ? actor : first;
            const auto target = request_id % 2 ? first : actor;
            const std::array<CompositeEffect, 1> effects{workload == "edit"
                ? CompositeEffect{EditEntity{actor, AdjustProperty{condition, 1, request_id % 2 == 0}}}
                : CompositeEffect{TransferProperty{source, balance, target, balance, 1}}};
            const auto result = TypedState::apply(world, CompositeTransaction{
                1, config.campaign, request_id, 12, actor, 7, 15, world.revision(), 3, participants, read_policy, effects});
            entries[i] = {result.status, result.revision_before, result.revision_after, result.created().size()};
        }
        composite_profile::measurements = nullptr;
        const auto elapsed = nanos(Clock::now() - start);
        for (std::size_t i = 0; i < entries.size(); ++i) {
            const auto& entry = entries[i];
            require(entry.status == StateStatus::ok && entry.creations == 0 &&
                    entry.before == start_revision + sample * batch_size + i && entry.after == entry.before + 1,
                    "transaction status or revision");
            trace << static_cast<unsigned>(entry.status) << ',' << entry.before << ',' << entry.after
                  << ',' << entry.creations << '\n';
        }
        require(number(TypedState::property(world, actor, balance)) == 100 &&
                number(TypedState::property(world, first, balance)) == 100 &&
                number(TypedState::property(world, actor, condition)) == 0, "balances after batch");
        if (sample < warmup) continue;
        emit(sample - warmup, "apply_batch", batch_size, elapsed);
#ifdef PROFILE_COMPOSITE
        for (std::size_t p = 0; p < phases.size(); ++p)
            emit(sample - warmup, composite_profile::names[p], batch_size, phases[p].ns, 0, phases[p]);
#endif
    }
    require(rng.stream_count() == 1 && rng.find_stream(5) && rng.find_stream(5)->state() == rng_before,
            "RNG changed");
    const auto unchanged = bytes(world, rng, time);
    require(!unchanged.empty(), "save failed");
    for (std::size_t sample = 0; sample < warmup + samples; ++sample) {
        const auto start = Clock::now();
        const auto snapshot = CampaignPersistence::capture(world, rng, time);
        const auto captured = Clock::now();
        const auto valid = CampaignPersistence::validate(snapshot);
        const auto validated = Clock::now();
        const auto archive = CampaignPersistence::serialize(snapshot);
        const auto serialized = Clock::now();
        const auto decoded = CampaignPersistence::deserialize_typed(archive.bytes, config);
        const auto deserialized = Clock::now();
        require(decoded.snapshot.has_value(), "deserialize");
        WorldState restored;
        RandomStreams restored_rng{0};
        Timeline restored_time;
        const auto restored_status = CampaignPersistence::restore_typed(
            *decoded.snapshot, restored, restored_rng, restored_time, config);
        const auto restored_at = Clock::now();
        require(valid == CampaignArchiveStatus::success && archive.status == CampaignArchiveStatus::success &&
            decoded.status == CampaignArchiveStatus::success && restored_status == CampaignArchiveStatus::success &&
            archive.bytes == unchanged && bytes(restored, restored_rng, restored_time) == unchanged,
            "persistence result or round trip");
        if (sample < warmup) continue;
        emit(sample - warmup, "capture", 1, nanos(captured - start), archive.bytes.size());
        emit(sample - warmup, "validate", 1, nanos(validated - captured), archive.bytes.size());
        emit(sample - warmup, "serialize", 1, nanos(serialized - validated), archive.bytes.size());
        emit(sample - warmup, "deserialize", 1, nanos(deserialized - serialized), archive.bytes.size());
        emit(sample - warmup, "restore", 1, nanos(restored_at - deserialized), archive.bytes.size());
    }
    std::ofstream archive{path + ".bin", std::ios::binary};
    archive.exceptions(std::ios::failbit | std::ios::badbit);
    archive.write(reinterpret_cast<const char*>(unchanged.data()), static_cast<std::streamsize>(unchanged.size()));
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 5) return 1;
    const auto enrolled = std::stoul(argv[1]);
    const std::string_view workload{argv[2]};
    const auto samples = std::stoul(argv[3]);
    if (enrolled < 3 || enrolled > 30'000 || samples < 1 ||
        (workload != "transfer" && workload != "edit" && workload != "linked-transfer")) return 1;
    std::cout << "sample,phase,units,ns,archive_bytes,allocations,requested_bytes,allocation_ns\n";
    run(enrolled, workload, samples, argv[4]);
}
