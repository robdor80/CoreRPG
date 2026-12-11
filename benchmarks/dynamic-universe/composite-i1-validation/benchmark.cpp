#include "fixtures/agenda_typed_fixture.hpp"
#include "validation_profile.hpp"

#include <charconv>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iostream>
#include <new>
#include <stdexcept>
#include <string>
#include <sys/resource.h>
#include <sched.h>

#ifdef PROFILE_COMPOSITE
namespace {
void* allocate(std::size_t size, std::size_t alignment = 0) {
    void* memory = nullptr;
    if (alignment == 0) memory = std::malloc(size ? size : 1);
    else if (posix_memalign(&memory, alignment, size ? size : 1) != 0) memory = nullptr;
    if (!memory) throw std::bad_alloc{};
    for (auto* measured : {composite_profile::current, validation_profile::batch, validation_profile::index_phase}) {
        if (measured) {
            ++measured->allocations;
            measured->requested_bytes += size;
        }
    }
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

struct Memory { std::uint64_t rss{}, high{}; };

Memory memory() {
    std::ifstream status{"/proc/self/status"};
    std::string line;
    Memory result;
    while (std::getline(status, line)) {
        auto* output = line.starts_with("VmRSS:") ? &result.rss
                     : line.starts_with("VmHWM:") ? &result.high : nullptr;
        if (!output) continue;
        const auto first_digit = line.find_first_of("0123456789");
        if (first_digit != std::string::npos)
            std::from_chars(line.data() + first_digit, line.data() + line.size(), *output);
    }
    return result;
}

std::uint64_t thread_cpu_ns() {
    timespec elapsed{};
    require(clock_gettime(CLOCK_THREAD_CPUTIME_ID, &elapsed) == 0, "thread clock");
    return elapsed.tv_sec * 1'000'000'000ULL + elapsed.tv_nsec;
}

void emit(std::size_t sample, std::string_view phase, std::size_t units,
          composite_profile::Measurement measurement = {}, std::uint64_t queries = 0,
          Memory usage = {}) {
    std::cout << sample << ',' << phase << ',' << units << ',' << measurement.ns << ','
              << queries << ',' << measurement.allocations << ',' << measurement.requested_bytes << ','
              << usage.rss << ',' << usage.high << '\n';
}

void linked_world(WorldState& world, RandomStreams& rng, Timeline& time, const Profile& config,
                  std::size_t enrolled, std::size_t dependents) {
    const std::array stock{InitialProperty{balance, amount(100)},
                           InitialProperty{condition, amount(0, other_units)},
                           InitialProperty{reserve, amount(0)}};
    const std::array linked_stock{stock[0], stock[1],
        InitialProperty{peer, ScalarValue{ReferenceValue{actor, item}}}, stock[2]};
    const std::array settings{InitialProperty{limit, amount(50, other_units)}};
    std::vector<EntityEnrollment> enrollments;
    enrollments.reserve(enrolled);
    for (std::size_t i = 1; i <= enrolled + 1; ++i) {
        const auto id = world.create_entity();
        require(id == EntityId{i}, "ID sequence");
        if (id == outsider) continue;
        if (id != actor) require(world.add_relation({id, edge, actor}) == RelationChange::applied, "relation");
        if (id == policy) enrollments.push_back({id, rules, Lifecycle::active, settings});
        else enrollments.push_back({id, item, Lifecycle::active, id > first && i - first.value() <= dependents
            ? std::span<const InitialProperty>{linked_stock} : std::span<const InitialProperty>{stock}});
    }
    require(TypedState::activate(world, time, config, enrollments) == StateStatus::ok, "activation");
    const auto snapshot = agenda_fixture::opt_in(world, rng, time);
    require(snapshot.snapshot && CampaignPersistence::restore_typed(*snapshot.snapshot, world, rng, time, config)
        == CampaignArchiveStatus::success, "agenda restore");
}

std::size_t variable_dependencies(EntityId anchor, const ValidationView& view, std::span<EntityId> output) {
    const auto count = dependencies(anchor, view, output);
    if (anchor == policy) return count;
    const auto target = number(view.property(anchor, condition));
    if (target == 0) return count;
    output[count] = EntityId{target};
    return count + 1;
}

#ifdef PROFILE_COMPOSITE
bool measured_domain(const CompositeValidation& validation) {
    if (!validation.transaction && validation.phase == ValidationPhase::candidate) ++validation_profile::anchors;
    return energy_domain(validation);
}
#endif

std::pair<EntityId, EntityId> endpoints(std::size_t id, std::size_t enrolled, bool distributed) {
    const auto pair_count = (enrolled - 2) / 2;
    const auto offset = ((id - 1) / 2 * 673) % pair_count;
    const auto left = distributed ? EntityId{first.value() + 2 * offset} : actor;
    const auto right = distributed ? EntityId{left.value() + 1} : first;
    return id % 2 ? std::pair{left, right} : std::pair{right, left};
}

void run(std::size_t enrolled, std::string_view route, std::string_view workload,
         std::size_t samples, const std::string& path, [[maybe_unused]] std::string_view mode) {
    const bool agenda = route == "agenda";
    const bool edit = workload == "edit";
    const bool distributed = workload == "distributed";
    const bool fanout = workload == "fanout";
    const bool valid_fanout = workload == "valid-fanout";
    const bool variable = workload == "variable";
    const bool retained = workload == "retained";
    const auto expected = fanout ? StateStatus::invalid_scope : StateStatus::ok;
    WorldState world;
    RandomStreams rng{seed};
    Timeline time;
    auto config = profile();
    if (variable) config.bootstrap_dependencies = variable_dependencies;
#ifdef DEPENDENCY_PROJECTION
    if (mode != "legacy") {
        config.bootstrap_dependencies = nullptr;
        config.dependency_projection = DependencyProjection{1, {{item, policy}, {item, peer}}, mode != "full"};
        if (variable) config.dependency_projection->rules.push_back({item, condition});
    }
#endif
#ifdef PROFILE_COMPOSITE
    config.composite_validator = measured_domain;
#endif
    emit(0, "baseline", enrolled, {}, 0, memory());
    if (fanout || valid_fanout || workload == "linked-transfer") {
        const auto dependents = fanout ? enrolled : valid_fanout ? StateLimits::max_read_dependencies - 1 : 0;
        linked_world(world, rng, time, config, enrolled, dependents);
    }
    else require(agenda_fixture::enable_typed(world, rng, time, config, {}, enrolled), "fixture");
    require(world.entity_count() == enrolled + 1, "typed and legacy counts");
    (void)rng.stream(5).next();
    const auto rng_before = rng.find_stream(5)->state();
    emit(0, "ready", enrolled, {}, 0, memory());
#ifdef PROFILE_COMPOSITE
    if (validation_profile::rebuilds != 0) {
        emit(0, "index_construction", enrolled, validation_profile::index_construction);
        emit(0, "index_restore", enrolled, validation_profile::index_reconstruction);
    }
#endif

    std::array<EntityId, StateLimits::max_read_dependencies> fanout_reads{};
    fanout_reads[0] = policy;
    for (std::size_t i = 1; i < fanout_reads.size(); ++i) fanout_reads[i] = EntityId{first.value() + i};
    const std::array variable_reads{policy, actor};
    const auto reads = fanout || valid_fanout ? std::span<const EntityId>{fanout_reads}
        : variable ? std::span<const EntityId>{variable_reads} : std::span<const EntityId>{read_policy};

    std::ofstream trace{path + ".trace"};
    trace.exceptions(std::ios::failbit | std::ios::badbit);
    const auto start_revision = world.revision();
    for (std::size_t sample = 0; sample < warmup + samples; ++sample) {
        composite_profile::Measurements phases{};
        composite_profile::Measurement total{};
        std::array<TransactionResult, batch_size> results{};
        std::array<std::size_t, batch_size> creation_counts{};
        const auto first_id = sample * batch_size + 1;
        const auto tick = sample + 1;
        std::optional<CampaignSnapshot> capture;
        if (retained) capture = CampaignPersistence::capture(world, rng, time).campaign;
        if (agenda) {
            for (std::size_t i = 0; i < batch_size; ++i) {
                const auto id = first_id + i;
                const auto [source, target] = endpoints(id, enrolled, distributed);
                auto request = agenda_fixture::transfer(id, AgendaClass::autonomous, config);
                request.key.due = tick;
                if (distributed) request.actor = source;
                auto& payload = std::get<AgendaTransfer>(request.payload);
                payload.source = source;
                payload.target = target;
                payload.credit = "balance";
                payload.magnitude = 1;
                require(time.schedule(world, request) == TimelineStatus::completed, "schedule");
            }
        }
        validation_profile::queries = 0;
        validation_profile::anchors = 0;
        validation_profile::index_update = {};
        validation_profile::batch = &total;
        composite_profile::measurements = &phases;
        rusage usage_before{}, usage_after{};
        const auto cpu_before = sched_getcpu();
        require(getrusage(RUSAGE_THREAD, &usage_before) == 0, "thread usage before batch");
        const auto cpu_start = thread_cpu_ns();
        const auto start = Clock::now();
        if (agenda) {
            require(time.advance(world, rng, tick, batch_size).processed == batch_size, "advance");
        } else {
            for (std::size_t i = 0; i < batch_size; ++i) {
                const auto id = first_id + i;
                const auto [source, target] = endpoints(id, enrolled, distributed);
                const auto initiator = distributed ? source : variable ? first : actor;
                const std::array<EntityTarget, 2> selection{initiator, distributed ? target : first};
                const std::array<CompositeEffect, 1> effects{edit || variable
                    ? CompositeEffect{EditEntity{initiator, AdjustProperty{condition, 1, id % 2 == 0}}}
                    : CompositeEffect{TransferProperty{source, balance, target, balance, 1}}};
                const auto result = TypedState::apply(world, CompositeTransaction{
                    1, config.campaign, id, 12, initiator, 7, 15, world.revision(), 3,
                    std::span{selection}.first(edit || variable ? 1 : 2), reads, effects});
                results[i] = result;
                creation_counts[i] = result.created().size();
            }
        }
        total.ns = nanos(Clock::now() - start);
        const auto cpu_ns = thread_cpu_ns() - cpu_start;
        composite_profile::measurements = nullptr;
        validation_profile::batch = nullptr;
        require(getrusage(RUSAGE_THREAD, &usage_after) == 0, "thread usage after batch");
        if (sample >= warmup) {
            emit(sample - warmup, "batch", batch_size, total, validation_profile::queries, memory());
            emit(sample - warmup, "thread_cpu", batch_size, {cpu_ns});
            emit(sample - warmup, "context_switches", usage_after.ru_nivcsw - usage_before.ru_nivcsw,
                 {}, usage_after.ru_nvcsw - usage_before.ru_nvcsw);
            emit(sample - warmup, "minor_faults", usage_after.ru_minflt - usage_before.ru_minflt);
            emit(sample - warmup, "cpu_affinity", cpu_before, {}, sched_getcpu());
#ifdef PROFILE_COMPOSITE
            emit(sample - warmup, "anchors_reevaluated", batch_size, {}, validation_profile::anchors);
            if (validation_profile::rebuilds != 0)
                emit(sample - warmup, "index_update", batch_size, validation_profile::index_update);
            for (std::size_t p = 0; p < phases.size(); ++p)
                emit(sample - warmup, composite_profile::names[p], batch_size, phases[p],
                     p == composite_profile::snapshot_validator ? validation_profile::queries : 0);
#endif
        }

        for (std::size_t i = 0; i < batch_size; ++i) {
            if (agenda) {
                const auto* entry = time.find(first_id + i);
                require(entry && entry->receipt.state == (fanout ? TimedState::rejected : TimedState::accepted),
                        "receipt state");
                const auto& receipt = entry->receipt;
                require(!receipt.roll, "unexpected RNG draw");
                results[i] = {receipt.typed_status, receipt.revision_before, receipt.revision_after};
                trace << entry->fingerprint() << ',' << static_cast<unsigned>(receipt.state) << ','
                      << static_cast<unsigned>(receipt.rejection) << ',';
            }
            const auto& entry = results[i];
            const auto revision = start_revision + (fanout ? 0 : first_id + i - 1);
            require(entry.status == expected && entry.revision_before == revision &&
                    entry.revision_after == revision + (fanout ? 0 : 1), "result and revision");
            require(creation_counts[i] == 0, "unexpected creation");
            trace << static_cast<unsigned>(entry.status) << ',' << entry.revision_before << ','
                  << entry.revision_after << ',' << creation_counts[i] << '\n';
            if (i % 2 == 1) {
                const auto [source, target] = endpoints(first_id + i, enrolled, distributed);
                require(number(TypedState::property(world, source, balance)) == 100 &&
                        number(TypedState::property(world, target, balance)) == 100, "conservation per pair");
            }
        }
        require(number(TypedState::property(world, actor, condition)) == 0, "net adjustment");
        if (variable) require(number(TypedState::property(world, first, condition)) == 0, "net variable dependency");
        if (capture) require(capture->revision == start_revision + first_id - 1, "retained revision");
    }

    require(rng.stream_count() == 1 && rng.find_stream(5)->state() == rng_before, "RNG changed");
    const auto original = bytes(world, rng, time);
    WorldState restored;
    RandomStreams restored_rng{0};
    Timeline restored_time;
    require(!original.empty() && CampaignPersistence::load_typed(original, restored, restored_rng, restored_time, config)
        == CampaignArchiveStatus::success && bytes(restored, restored_rng, restored_time) == original,
        "round trip");
    std::ofstream archive{path + ".bin", std::ios::binary};
    archive.exceptions(std::ios::failbit | std::ios::badbit);
    archive.write(reinterpret_cast<const char*>(original.data()), static_cast<std::streamsize>(original.size()));
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 6 && argc != 7) return 1;
    const auto enrolled = std::stoul(argv[1]);
    const std::string_view route{argv[2]}, workload{argv[3]};
    const auto samples = std::stoul(argv[4]);
    if (enrolled < 5 || enrolled > 30'000 || samples < 1 || (route != "direct" && route != "agenda") ||
        (workload != "transfer" && workload != "edit" && workload != "linked-transfer" &&
         workload != "distributed" && workload != "fanout" && workload != "valid-fanout" &&
         workload != "retained" && workload != "variable") ||
         (route == "agenda" && (workload == "edit" || workload == "valid-fanout" || workload == "variable"))) return 1;
    std::cout << "sample,phase,units,ns,queries,allocations,requested_bytes,rss_kib,hwm_kib\n";
    run(enrolled, route, workload, samples, argv[5], argc == 7 ? argv[6] : "");
}
