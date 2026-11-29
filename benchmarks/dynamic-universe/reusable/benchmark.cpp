#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <psapi.h>

#include <corerpg/campaign_persistence.hpp>
#include <corerpg/content_catalog.hpp>
#include <corerpg/simulation.hpp>
#include <corerpg/visibility.hpp>

#if !defined(NDEBUG) || !defined(_M_X64)
#error The reusable benchmark requires an optimized x64 configuration.
#endif

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace corerpg;
using Clock = std::chrono::steady_clock;
using Bytes = std::vector<std::uint8_t>;
using U64 = std::uint64_t;
namespace fs = std::filesystem;

constexpr U64 seed = 0x5544303300000001;
constexpr U64 regions = 16;
constexpr U64 first_individual = regions + 2;
constexpr U64 latent_total = 1'000'000;
constexpr U64 warmup = 5;
constexpr U64 samples = 30;
constexpr U64 continuation_batches = 5;
constexpr U64 process_commit_limit = 4ULL * 1024 * 1024 * 1024;
constexpr U64 resident_query_repeats = 128;
constexpr U64 latent_query_repeats = 1024;
constexpr U64 timeline_profile_records = 4096;
constexpr EntityId group{1};
constexpr RelationKind contact{1}, collaboration{2}, temporary{3};

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

class ProcessJob final {
  public:
    explicit ProcessJob(U64 limit) {
        handle_ = CreateJobObjectW(nullptr, nullptr);
        require(handle_ != nullptr, "CreateJobObjectW");
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
        limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_PROCESS_MEMORY
            | JOB_OBJECT_LIMIT_ACTIVE_PROCESS;
        limits.BasicLimitInformation.ActiveProcessLimit = 1;
        limits.ProcessMemoryLimit = static_cast<SIZE_T>(limit);
        if (!SetInformationJobObject(handle_, JobObjectExtendedLimitInformation, &limits, sizeof(limits))
            || !AssignProcessToJobObject(handle_, GetCurrentProcess())) {
            const auto error = GetLastError();
            CloseHandle(handle_);
            throw std::runtime_error("Windows Job admission failed: " + std::to_string(error));
        }
    }
    ProcessJob(const ProcessJob&) = delete;
    ProcessJob& operator=(const ProcessJob&) = delete;
    ~ProcessJob() { CloseHandle(handle_); }

  private:
    HANDLE handle_{};
};

double timer_floor_ms() {
    // Measure back-to-back timer reads. The floor is a reporting heuristic.
    std::array<double, 256> deltas{};
    for (auto& delta : deltas) {
        const auto start = Clock::now();
        delta = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    }
    std::sort(deltas.begin(), deltas.end());
    return std::max(0.005, 50 * deltas[243]);
}

struct Sample {
    double ms;
    U64 operations;
    U64 logical_batches;
};

struct Memory {
    U64 working_set, private_bytes, peak_working_set, peak_commit;
};

Memory process_memory() {
    PROCESS_MEMORY_COUNTERS_EX data{};
    require(GetProcessMemoryInfo(GetCurrentProcess(),
        reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&data), sizeof(data)) != 0, "process memory");
    return {data.WorkingSetSize, data.PrivateUsage, data.PeakWorkingSetSize, data.PeakPagefileUsage};
}

struct Metrics {
    std::map<std::string, std::vector<Sample>> phases;
    std::vector<std::pair<std::string, Memory>> memory;
    U64 accepted{}, timeline_accepted{}, bytes{}, query_checksum{}, format{};
    double short_sample_floor_ms{timer_floor_ms()};

    template<class Operation>
    void time(const char* name, U64 operations, Operation operation, bool record = true, U64 logical_batches = 1) {
        const auto before = Clock::now();
        operation();
        const double ms = std::chrono::duration<double, std::milli>(Clock::now() - before).count();
        if (record) phases[name].push_back({ms, operations, logical_batches});
    }

    void mark(const char* name) { memory.emplace_back(name, process_memory()); }

    void write(const fs::path& path) const {
        std::ofstream out(path);
        out << std::setprecision(12) << "{\n\"pid\":" << GetCurrentProcessId()
            << ",\"compiler_full\":" << _MSC_FULL_VER << ",\"seed\":\"0x" << std::hex << seed
            << std::dec << "\",\"snapshot_bytes\":" << bytes << ",\"core_save_version\":" << format
            << ",\"simulation_accepted\":" << accepted << ",\"timeline_accepted\":" << timeline_accepted
            << ",\"query_checksum\":" << query_checksum
            << ",\"core_sha\":\"" << BENCH_CORE_SHA << "\",\"source_sha256\":\"" << BENCH_SOURCE_SHA
            << "\",\"short_sample_floor_ms\":" << short_sample_floor_ms << ",\"metrics\":{";
        bool comma = false;
        for (const auto& [name, entries] : phases) {
            if (comma) out << ',';
            comma = true;
            std::vector<double> sorted;
            double total_ms{};
            U64 total_operations{};
            U64 low_precision_samples{};
            const auto logical_batches = entries.front().logical_batches;
            for (const auto& row : entries) {
                require(row.logical_batches == logical_batches, "mixed timing blocks");
                if (row.ms < short_sample_floor_ms) ++low_precision_samples;
                sorted.push_back(row.ms);
                total_ms += row.ms;
                total_operations += row.operations;
            }
            std::sort(sorted.begin(), sorted.end());
            const auto rank = [&](std::size_t percent) { return sorted[(percent * sorted.size() + 99) / 100 - 1]; };
            out << "\n\"" << name << "\":{\"samples\":" << entries.size()
                << ",\"operations\":" << total_operations << ",\"total_ms\":" << total_ms
                << ",\"p50_ms\":" << rank(50) << ",\"p95_ms\":" << rank(95)
                << ",\"p99_ms\":" << rank(99) << ",\"max_ms\":" << sorted.back()
                << ",\"ops_s\":" << (total_ms > 0.0 ? total_operations * 1000.0 / total_ms : 0.0)
                << ",\"logical_batches_per_sample\":" << logical_batches
                << ",\"p50_ms_per_logical_batch\":" << rank(50) / logical_batches
                << ",\"p95_ms_per_logical_batch\":" << rank(95) / logical_batches
                << ",\"p99_ms_per_logical_batch\":" << rank(99) / logical_batches
                << ",\"low_precision_samples\":" << low_precision_samples
                << ",\"raw\":[";
            for (std::size_t i = 0; i < entries.size(); ++i) {
                if (i) out << ',';
                out << '[' << entries[i].ms << ',' << entries[i].operations << ']';
            }
            out << "]}";
        }
        out << "\n},\"memory\":{";
        const auto baseline = memory.front().second;
        for (std::size_t i = 0; i < memory.size(); ++i) {
            if (i) out << ',';
            const auto& [name, m] = memory[i];
            out << "\n\"" << name << "\":{\"working_set_bytes\":" << m.working_set
                << ",\"working_set_delta_bytes\":" << static_cast<std::int64_t>(m.working_set) -
                    static_cast<std::int64_t>(baseline.working_set)
                << ",\"private_bytes\":" << m.private_bytes
                << ",\"private_delta_bytes\":" << static_cast<std::int64_t>(m.private_bytes) -
                    static_cast<std::int64_t>(baseline.private_bytes)
                << ",\"peak_working_set_bytes\":" << m.peak_working_set
                << ",\"peak_commit_bytes\":" << m.peak_commit << '}';
        }
        out << "\n}}\n";
        out.close();
        require(bool(out), "write metrics");
    }
};

struct File {
    HANDLE handle;
    explicit File(HANDLE value) : handle(value) { require(handle != INVALID_HANDLE_VALUE, "open snapshot"); }
    File(const File&) = delete;
    File& operator=(const File&) = delete;
    ~File() { if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle); }

    void close() {
        const auto value = handle;
        handle = INVALID_HANDLE_VALUE;
        require(CloseHandle(value) != 0, "close snapshot");
    }
};

void write_bytes(const fs::path& path, const Bytes& bytes) {
    require(bytes.size() <= std::numeric_limits<DWORD>::max(), "write size");
    File file{CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr)};
    DWORD written{};
    require(WriteFile(file.handle, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr)
        && written == bytes.size(), "write snapshot");
    require(FlushFileBuffers(file.handle) != 0, "flush snapshot");
    file.close();
}

Bytes read_bytes(const fs::path& path) {
    File file{CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL, nullptr)};
    LARGE_INTEGER size{};
    require(GetFileSizeEx(file.handle, &size) && size.QuadPart > 0 &&
        static_cast<U64>(size.QuadPart) <= PersistenceLimits{}.max_bytes, "read size");
    Bytes bytes(static_cast<std::size_t>(size.QuadPart));
    DWORD read{};
    require(ReadFile(file.handle, bytes.data(), static_cast<DWORD>(bytes.size()), &read, nullptr)
        && read == bytes.size(), "read snapshot");
    file.close();
    return bytes;
}

CatalogBuildResult create_catalog() {
    const auto pack = *PackId::parse("bench.ud03");
    const auto version = *SemanticVersion::parse("0.1.0");
    std::vector<ContentDefinitionInput> definitions;
    for (const auto text : {"bench.ud03:person-a", "bench.ud03:person-b",
                            "bench.ud03:region", "bench.ud03:reserve"}) {
        definitions.emplace_back(ResourceDefinition{
            *DefinitionId::parse(text), *ResourceKind::parse("structural")});
    }
    return ContentCatalog::create({ContentPackInput{
        ContentManifest{pack, version, version, version}, std::move(definitions)}});
}

struct Session {
    WorldState world;
    RandomStreams random{seed};
    Timeline timeline;
    CatalogBuildResult catalog{create_catalog()};
    std::array<DefinitionId, 4> definitions{
        *DefinitionId::parse("bench.ud03:person-a"), *DefinitionId::parse("bench.ud03:person-b"),
        *DefinitionId::parse("bench.ud03:region"), *DefinitionId::parse("bench.ud03:reserve")
    };

    Session() { require(catalog.catalog() != nullptr, "catalog"); }

    void bind(EntityId entity, U64 definition) {
        require(world.bind_definition(entity, *catalog.catalog(), definitions[definition])
            == DefinitionBindingChange::applied, "bind definition");
    }
};

EntityId person(U64 i) { return EntityId{first_individual + i}; }
EntityId region(U64 i) { return EntityId{2 + i % regions}; }

U64 mix(U64 value) {
    value += 0x9e3779b97f4a7c15ULL;
    value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
    return value ^ (value >> 31);
}

U64 definition_for(U64 i) { return mix(seed + i) % 2; }
U64 neighbor(U64 i, U64 count) { return (i + 17) % count; }
U64 collaborator(U64 i, U64 count) { return (i + 61) % count; }

void make_base(Session& s, U64 reserve) {
    require(s.world.create_entity() == group, "reserve id");
    s.bind(group, 3);
    require(s.world.declare_population(group, reserve) == PopulationChange::applied, "declare reserve");
}

template<class Function>
void chunks(Metrics& m, const char* name, U64 count, U64 size, U64 ops_each, Function function) {
    for (U64 first = 0; first < count; first += size) {
        const auto amount = std::min(size, count - first);
        m.time(name, amount * ops_each, [&] {
            for (U64 i = first; i < first + amount; ++i) function(i);
        });
    }
}

void build_individuals(Session& s, U64 count, Metrics& m) {
    make_base(s, count / 2);
    for (U64 i = 0; i < regions; ++i) {
        const auto id = s.world.create_entity();
        require(id == region(i), "region id");
        s.bind(id, 2);
        require(s.world.place_entity(id, group) == ContainmentChange::applied, "place region");
    }
    chunks(m, "create_ids", count / 2, 256, 1, [&](U64 i) {
        require(s.world.create_entity() == person(i), "issued id");
    });
    for (U64 first = count / 2; first < count; first += 32) {
        const auto size = std::min<U64>(32, count - first);
        m.time("materialize_members", size, [&] {
            const auto result = s.world.materialize_population(group, size);
            require(result.status == MaterializationStatus::applied && result.count == size &&
                result.first == person(first), "materialize resident");
        });
    }
    chunks(m, "structure_bind_place", count, 64, 2, [&](U64 i) {
        s.bind(person(i), definition_for(i));
        require(s.world.place_entity(person(i), region(i)) == ContainmentChange::applied,
            "place individual");
    });
    chunks(m, "relation_insert", count, 64, 2, [&](U64 i) {
        require(s.world.add_relation({person(i), contact, person(neighbor(i, count))})
            == RelationChange::applied, "contact");
        require(s.world.add_relation({person(i), collaboration, person(collaborator(i, count))})
            == RelationChange::applied, "collaboration");
    });
    chunks(m, "knowledge_learn", count, 64, 3, [&](U64 i) {
        const auto target = person(neighbor(i, count));
        for (const auto kind : {FactKind::existence, FactKind::definition, FactKind::population}) {
            require(s.world.learn_fact(person(i), {target, kind}) == KnowledgeChange::applied, "learn");
        }
    });
}

void verify_individuals(const Session& s, U64 count) {
    const auto& w = s.world;
    require(w.entity_count() == regions + count + 1 && w.populations().size() == 1
        && w.population_of(group) == PopulationRecord{group, count / 2, 0}
        && w.population_memberships().size() == count / 2 && w.relations().size() == count * 2,
        "resident totals");
    require(w.definition_of(group) && *w.definition_of(group) == s.definitions[3], "reserve definition");
    for (U64 i = 0; i < regions; ++i) {
        const auto id = region(i);
        require(w.definition_of(id) && *w.definition_of(id) == s.definitions[2]
            && w.container_of(id).container == group, "region structure");
    }
    EntityId cursor = region(regions - 1);
    for (U64 i = 0; i < count; ++i) {
        const auto id = person(i);
        const auto target = person(neighbor(i, count));
        const auto next = w.next_entity_id(cursor);
        require(next == id, "resident enumeration");
        cursor = id;
        require(w.definition_of(id) && *w.definition_of(id) == s.definitions[definition_for(i)]
            && w.container_of(id).container == region(i), "resident structure");
        const auto origin = i < count / 2 ? std::optional<EntityId>{} : group;
        require(w.population_origin(id) == origin, "resident origin");
        const auto edges = w.relations_from(id);
        require(edges.size() == 2 && edges[0] == EntityRelation{id, contact, target}
            && edges[1] == EntityRelation{id, collaboration, person(collaborator(i, count))},
            "resident edges");
        const auto known = w.knowledge_of(id);
        require(known.size() == 3 && known[0].fact.key == FactKey{target, FactKind::existence}
            && known[0].fact.present && known[1].fact.key == FactKey{target, FactKind::definition}
            && known[1].fact.present
            && known[1].fact.definition_id() == s.definitions[definition_for(neighbor(i, count))].value()
            && known[2].fact.key == FactKey{target, FactKind::population} && !known[2].fact.present,
            "resident memories");
    }
    require(!w.next_entity_id(cursor), "resident enumeration end");
}

void query_individuals(const Session& s, U64 count, Metrics& m) {
    const auto& w = s.world;
    for (U64 batch = 0; batch < warmup + samples; ++batch) {
        std::array<U64, 64> indices{};
        for (U64 k = 0; k < indices.size(); ++k) indices[k] = mix(seed + batch * 64 + k) % count;
        const auto measured = batch >= warmup;
        m.time("query_structure", 64 * 4 * resident_query_repeats, [&] {
            for (U64 block = 0; block < resident_query_repeats; ++block) {
                for (U64 i : indices) {
                    const auto id = person(i);
                    require(w.contains(id) && w.definition_of(id)
                        && w.container_of(id).container == region(i), "query structure");
                    m.query_checksum += w.population_origin(id).value_or(EntityId{}).value();
                }
            }
        }, measured, resident_query_repeats);
        m.time("query_relations", 64 * 2 * resident_query_repeats, [&] {
            for (U64 block = 0; block < resident_query_repeats; ++block) {
                for (U64 i : indices) {
                    const auto id = person(i);
                    require(w.has_relation({id, contact, person(neighbor(i, count))}), "query exact edge");
                    m.query_checksum += w.relations_from(id).size();
                }
            }
        }, measured, resident_query_repeats);
        m.time("query_knowledge_project_find", 64 * resident_query_repeats, [&] {
            for (U64 block = 0; block < resident_query_repeats; ++block) {
                for (U64 i : indices) {
                    const auto view = Visibility::project(w, person(i));
                    const auto target = person(neighbor(i, count));
                    const auto* absent = view.find({target, FactKind::population});
                    require(absent && !absent->present && !view.knows(person(collaborator(i, count)))
                        && view.knows(target), "query observer isolation");
                    m.query_checksum += view.facts().size();
                }
            }
        }, measured, resident_query_repeats);
    }
}


using Trace = std::vector<ActionResult>;

void run_actions(Session& s, U64 count, U64 first_batch, U64 batches, Metrics& m,
                 bool benchmark, Trace& trace) {
    for (U64 batch = first_batch; batch < first_batch + batches; ++batch) {
        std::array<ActionRequest, 64> requests{};
        std::array<ActionResult, 64> results{};
        for (U64 k = 0; k < 12; ++k) {
            const auto i = mix(seed + batch * 12 + k) % count;
            const auto id = person(i);
            const EntityRelation edge{id, temporary, person(collaborator(i, count))};
            requests[k * 5] = {id, RemoveContainmentAction{id}};
            requests[k * 5 + 1] = {id, PlaceEntityAction{id, region(i)}};
            requests[k * 5 + 2] = {id, AddRelationAction{edge}};
            requests[k * 5 + 3] = {id, RemoveRelationAction{edge}};
            requests[k * 5 + 4] = {id, StreamRollAction{k + 1, 1, 1000}};
        }
        for (U64 k = 60; k < 64; ++k) {
            requests[k] = {person(0), StreamRollAction{k - 47, 1, 1000}};
        }
        SimulationResult step;
        m.time(benchmark ? "simulation_batch_64" : "simulation_continue_batch_64", 64,
               [&] { step = Simulation::step(s.world, s.random, requests, results); },
               !benchmark || batch >= warmup);
        require(step.status == SimulationStatus::completed && step.processed == results.size(),
            "simulation completed");
        for (std::size_t k = 0; k < results.size(); ++k) {
            const auto& result = results[k];
            require(result.outcome == ActionOutcome::accepted && result.rejection == ActionRejection::none,
                "accepted simulation action");
            if (const auto* roll = std::get_if<StreamRollAction>(&requests[k].operation)) {
                const auto* effect = std::get_if<RollConsequence>(&result.consequence);
                require(effect && effect->stream_id == roll->stream_id && effect->consumed_random
                    && effect->value >= roll->minimum && effect->value <= roll->maximum
                    && result.revision_before == result.revision_after, "roll consequence");
            } else {
                require(result.revision_after == result.revision_before + 1, "structural consequence revision");
            }
        }
        m.accepted += step.processed;
        trace.insert(trace.end(), results.begin(), results.end());
    }
}

void write_trace(const fs::path& path, const Trace& trace) {
    std::ofstream out(path, std::ios::binary);
    for (const auto& result : trace) {
        out << result.revision_before << ' ' << result.revision_after;
        if (const auto* c = std::get_if<ContainmentConsequence>(&result.consequence)) {
            out << " containment " << c->entity.value() << ' ' << c->previous_container.value()
                << ' ' << c->container.value();
        } else if (const auto* r = std::get_if<RelationConsequence>(&result.consequence)) {
            out << " relation " << r->relation.source.value() << ' ' << r->relation.kind.value()
                << ' ' << r->relation.target.value() << ' ' << r->present;
        } else {
            const auto& roll = std::get<RollConsequence>(result.consequence);
            out << " roll " << roll.stream_id << ' ' << roll.value << ' ' << roll.consumed_random;
        }
        out << '\n';
    }
    out.close();
    require(bool(out), "write action trace");
}

constexpr U64 timeline_checkpoint = warmup + samples;
constexpr U64 timeline_batches = timeline_profile_records / 64;

TimedAction timed(U64 id) {
    const U64 zero = id - 1;
    return {id, 1 + zero / 64, (zero % 64) ? id - 1 : 0, group,
        StreamRollAction{zero % 13 + 1, 1, 1000}};
}

void verify_timeline(const Session& s, U64 batches) {
    require(s.world.entity_count() == 1 && s.world.revision() == 1
        && s.timeline.records().size() == timeline_profile_records
        && s.timeline.now() == batches, "timeline count and tick");
    RandomStreams expected{seed};
    WorldState oracle_world;
    require(oracle_world.create_entity() == group, "timeline oracle actor");
    for (const auto& record : s.timeline.records()) {
        const auto request = timed(record.action.id);
        const auto& operation = std::get<StreamRollAction>(record.action.operation);
        const auto expected_operation = std::get<StreamRollAction>(request.operation);
        require(record.action.due == request.due && record.action.parent == request.parent
            && record.action.actor == request.actor && operation.stream_id == expected_operation.stream_id
            && operation.minimum == 1 && operation.maximum == 1000, "timeline request");
        const bool done = record.action.id <= batches * 64;
        require(record.state == (done ? TimedState::accepted : TimedState::pending)
            && record.rejection == ActionRejection::none && record.has_roll == done
            && record.revision_before == (done ? 1U : 0U)
            && record.revision_after == record.revision_before, "timeline receipt");
        if (done) {
            const auto replay = ActionEngine::process(oracle_world, expected,
                {group, expected_operation});
            require(std::get<RollConsequence>(replay.consequence).value == record.roll, "timeline roll order");
        }
    }
    require(Persistence::capture(s.world, expected) == Persistence::capture(s.world, s.random),
        "timeline rng state");
}

void setup_timeline(Session& s, Metrics& m) {
    require(Timeline::max_records >= timeline_profile_records, "Timeline record budget below benchmark profile");
    require(s.world.create_entity() == group, "timeline actor");
    for (U64 batch = 0; batch < timeline_batches; ++batch) {
        m.time("timeline_schedule_64", 64, [&] {
            for (U64 offset = 1; offset <= 64; ++offset) {
                require(s.timeline.schedule(s.world, timed(batch * 64 + offset)) == TimelineStatus::completed,
                    "schedule timeline");
            }
        }, batch >= warmup);
    }
    if (Timeline::max_records == timeline_profile_records) {
        require(s.timeline.schedule(s.world, timed(timeline_profile_records + 1)) ==
            TimelineStatus::limit_exceeded, "timeline pending cap");
    }
}

void advance_timeline(Session& s, U64 first_batch, U64 end, Metrics& m) {
    for (U64 batch = first_batch; batch < end; ++batch) {
        TimelineResult result;
        m.time("timeline_advance_64", 64, [&] {
            result = s.timeline.advance(s.world, s.random, timeline_batches);
        }, batch >= warmup);
        require(result.processed == 64 && result.status ==
            (batch + 1 == timeline_batches ? TimelineStatus::completed : TimelineStatus::action_limit)
            && s.timeline.now() == batch + 1, "timeline bounded advance");
        m.timeline_accepted += result.processed;
    }
}

void verify_timeline_cap(Session& s) {
    if (Timeline::max_records == timeline_profile_records) {
        require(s.timeline.schedule(s.world, timed(timeline_profile_records + 1)) ==
            TimelineStatus::limit_exceeded, "timeline terminal cap");
    }
    require(s.timeline.schedule(s.world, timed(1)) == TimelineStatus::no_change, "timeline terminal retry");
    const auto result = s.timeline.advance(s.world, s.random, timeline_batches);
    require(result.status == TimelineStatus::completed && result.processed == 0, "timeline no duplicate effects");
}

void verify_latent(const Session& s, U64 materialized) {
    require(s.world.entity_count() == 1 + materialized && s.world.populations().size() == 1
        && s.world.population_of(group) == PopulationRecord{group, latent_total, latent_total - materialized}
        && s.world.population_memberships().size() == materialized && s.world.relations().empty()
        && s.world.definition_of(group) && *s.world.definition_of(group) == s.definitions[3],
        "latent reserve conservation");
    for (U64 i = 2; i < 2 + materialized; ++i) {
        require(s.world.population_origin(EntityId{i}) == group, "latent origin");
    }
}

void continue_latent(Session& s, Metrics& m) {
    m.time("latent_materialize_probe", 256, [&] {
        const auto result = s.world.materialize_population(group, 256);
        require(result.status == MaterializationStatus::applied && result.first == EntityId{2}
            && result.count == 256, "latent materialization probe");
    });
    const auto draw = ActionEngine::process(s.world, s.random, {group, StreamRollAction{1, 1, 1000}});
    require(draw.outcome == ActionOutcome::accepted, "latent continued roll");
    verify_latent(s, 256);
}

CampaignArchiveSnapshot capture(const Session& s, bool timed_archive) {
    if (timed_archive) return CampaignPersistence::capture(s.world, s.random, s.timeline);
    return {Persistence::capture(s.world, s.random), {}};
}

Bytes serialize(const CampaignArchiveSnapshot& snapshot, bool timed_archive) {
    if (timed_archive) {
        auto result = CampaignPersistence::serialize(snapshot);
        require(result.status == CampaignArchiveStatus::success, "serialize CRPGTIME");
        return std::move(result.bytes);
    }
    auto result = Persistence::serialize(snapshot.campaign);
    require(result.status == PersistenceStatus::success, "serialize CRPGSAVE");
    return std::move(result.bytes);
}

void save_checkpoint(const fs::path& path, const Session& s, bool timed_archive, Metrics& m) {
    CampaignArchiveSnapshot snap;
    Bytes bytes;
    m.time("snapshot_capture", 1, [&] { snap = capture(s, timed_archive); });
    m.mark("captured");
    m.time("snapshot_serialize", 1, [&] { bytes = serialize(snap, timed_archive); });
    m.mark("serialized");
    m.time("file_write_flush", 1, [&] { write_bytes(path, bytes); });
    m.bytes = bytes.size();
    m.format = snap.campaign.format_version;
}

void load_checkpoint(const fs::path& path, Session& s, bool timed_archive, Metrics& m) {
    Bytes bytes;
    m.time("file_read", 1, [&] { bytes = read_bytes(path); });
    m.mark("read");
    m.bytes = bytes.size();
    if (timed_archive) {
        DecodedCampaignArchive decoded;
        m.time("snapshot_deserialize", 1, [&] { decoded = CampaignPersistence::deserialize(bytes); });
        require(decoded.status == CampaignArchiveStatus::success && decoded.snapshot, "decode CRPGTIME");
        m.mark("deserialized");
        m.format = decoded.snapshot->campaign.format_version;
        CampaignArchiveStatus status;
        m.time("snapshot_restore", 1, [&] {
            status = CampaignPersistence::restore(*decoded.snapshot, s.world, s.random, s.timeline,
                {}, s.catalog.catalog());
        });
        require(status == CampaignArchiveStatus::success, "restore CRPGTIME");
    } else {
        DecodedSnapshot decoded;
        m.time("snapshot_deserialize", 1, [&] { decoded = Persistence::deserialize(bytes); });
        require(decoded.status == PersistenceStatus::success && decoded.snapshot, "decode CRPGSAVE");
        m.mark("deserialized");
        m.format = decoded.snapshot->format_version;
        PersistenceStatus status;
        m.time("snapshot_restore", 1, [&] {
            status = Persistence::restore(*decoded.snapshot, s.world, s.random, {}, s.catalog.catalog());
        });
        require(status == PersistenceStatus::success, "restore CRPGSAVE");
    }
    m.mark("restored");
    const auto try_load = [&](std::span<const std::uint8_t> input, CampaignArchiveStatus time_status,
                              PersistenceStatus save_status) {
        if (timed_archive) {
            require(CampaignPersistence::load(input, s.world, s.random, s.timeline, {}, s.catalog.catalog())
                == time_status, "negative CRPGTIME load");
        } else {
            require(Persistence::load(input, s.world, s.random, {}, s.catalog.catalog()) == save_status,
                "negative CRPGSAVE load");
        }
    };
    bytes.back() ^= 1;
    try_load(bytes, CampaignArchiveStatus::checksum_mismatch, PersistenceStatus::checksum_mismatch);
    bytes.back() ^= 1;
    try_load(std::span<const std::uint8_t>{bytes}.first(bytes.size() - 1),
        CampaignArchiveStatus::invalid_size, PersistenceStatus::checksum_mismatch);
    try_load(std::span<const std::uint8_t>{bytes}.first(8),
        CampaignArchiveStatus::invalid_size, PersistenceStatus::invalid_size);
    const auto version = bytes[8];
    bytes[8] = 255;
    try_load(bytes, CampaignArchiveStatus::unsupported_version, PersistenceStatus::unsupported_version);
    bytes[8] = version;
    require(serialize(capture(s, timed_archive), timed_archive) == bytes,
        "restored canonical bytes including after rejected loads");
}

U64 resident_count(std::wstring_view scenario) {
    if (scenario == L"resident-1000") return 1000;
    if (scenario == L"resident-10000") return 10000;
    if (scenario == L"resident-100000") return 100000;
    require(scenario == L"latent-1000000" || scenario == L"timeline-4096", "scenario");
    return 0;
}

void run(std::wstring_view mode, std::wstring_view scenario, const fs::path& output) {
    const bool producer = mode == L"write";
    require(producer || mode == L"read", "mode");
    const bool timeline = scenario == L"timeline-4096";
    const U64 count = resident_count(scenario);
    Metrics m;
    m.mark("baseline");
    Session s;
    Trace continuation;
    const auto checkpoint = output / "checkpoint.bin";
    if (producer) {
        if (count) {
            build_individuals(s, count, m);
            m.mark("world_ready");
            verify_individuals(s, count);
            query_individuals(s, count, m);
            run_actions(s, count, 0, warmup + samples, m, true, continuation);
            verify_individuals(s, count);
            write_trace(output / "benchmark-trace.txt", continuation);
            continuation.clear();
        } else if (timeline) {
            setup_timeline(s, m);
            m.mark("world_ready");
            advance_timeline(s, 0, timeline_checkpoint, m);
            verify_timeline(s, timeline_checkpoint);
        } else {
            m.time("latent_create_declare_bind", 1, [&] { make_base(s, latent_total); });
            m.mark("world_ready");
            verify_latent(s, 0);
            for (U64 batch = 0; batch < warmup + samples; ++batch) {
                m.time("query_latent", 64 * latent_query_repeats, [&] {
                    for (U64 block = 0; block < latent_query_repeats; ++block) {
                        for (U64 k = 0; k < 64; ++k) {
                            m.query_checksum += s.world.population_of(EntityId{1 + (mix(seed + batch * 64 + k) % 2)})
                                .value_or(PopulationRecord{}).latent;
                        }
                    }
                }, batch >= warmup, latent_query_repeats);
            }
            require(ActionEngine::process(s.world, s.random, {group, StreamRollAction{1, 1, 1000}})
                .outcome == ActionOutcome::accepted, "latent initial roll");
        }
        m.mark("before_save");
        save_checkpoint(checkpoint, s, timeline, m);
    } else {
        load_checkpoint(checkpoint, s, timeline, m);
        if (count) verify_individuals(s, count);
        else if (timeline) verify_timeline(s, timeline_checkpoint);
        else verify_latent(s, 0);
    }

    if (count) {
        run_actions(s, count, warmup + samples, continuation_batches, m, false, continuation);
        verify_individuals(s, count);
        write_trace(output / (producer ? "writer-trace.txt" : "reader-trace.txt"), continuation);
    } else if (timeline) {
        if (producer) {
            advance_timeline(s, timeline_checkpoint, timeline_batches, m);
        } else {
            constexpr auto remaining = (timeline_batches - timeline_checkpoint) * 64;
            TimelineResult result;
            m.time("timeline_continue_one_call", remaining, [&] {
                result = s.timeline.advance(s.world, s.random, timeline_batches, remaining);
            });
            require(result.status == TimelineStatus::completed && result.processed == remaining,
                "timeline continuation");
            m.timeline_accepted += result.processed;
        }
        verify_timeline(s, timeline_batches);
        verify_timeline_cap(s);
    } else {
        continue_latent(s, m);
    }
    write_bytes(output / (producer ? "writer-final.bin" : "reader-final.bin"),
        serialize(capture(s, timeline), timeline));
    m.mark("final");
    m.write(output / (producer ? "writer.json" : "reader.json"));
}
} // namespace

int wmain(int argc, wchar_t** argv) {
    try {
        if (argc == 2 && std::wstring_view{argv[1]} == L"--identity") {
            std::cout << "{\"core_sha\":\"" << BENCH_CORE_SHA << "\",\"source_sha256\":\"" << BENCH_SOURCE_SHA
                << "\",\"msvc\":\"" << BENCH_COMPILER_VERSION << "\",\"compiler_full\":" << _MSC_FULL_VER
                << ",\"configuration\":\"Release\",\"architecture\":\"x64\",\"job_commit_limit_bytes\":"
                << process_commit_limit << ",\"timeline_api_limit\":" << Timeline::max_records << "}\n";
            return 0;
        }
        if (argc == 2 && std::wstring_view{argv[1]} == L"--verify-job") {
            constexpr U64 limit = 64ULL * 1024 * 1024;
            ProcessJob job{limit};
            if (void* allocation = VirtualAlloc(nullptr, limit + 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE)) {
                VirtualFree(allocation, 0, MEM_RELEASE);
                require(false, "Job memory limit failed");
            }
            std::cout << "Windows Job rejected an allocation greater than the 64 MiB test cap\n";
            return 0;
        }
        require(argc == 4, "usage: ud_bench write|read SCENARIO OUTPUT_DIRECTORY");
        ProcessJob job{process_commit_limit};
        run(argv[1], argv[2], argv[3]);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
