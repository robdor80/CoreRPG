#pragma once

// Included by the shared admission harness only for the I4 checkout.
#include "fixtures/procedural_universes_fixture.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <unordered_map>
#include <cerrno>

#ifndef _WIN32
#include <fcntl.h>
#include <unistd.h>
#endif

namespace scale_benchmark {

using namespace universes_fixture;

struct Workload {
    Universe run;
    std::vector<std::size_t> people;
    std::size_t infrastructure{1};
    std::size_t organizations{};
    std::size_t root{};

    Workload(std::size_t count, bool reserves) : run{packs[reserves ? 1 : 2], count + 32} {
        // Keep only the hub and reserve. Populate the scale scenario with
        // typed organizations, physical sites and individually admitted people.
        run.nodes.erase(run.nodes.begin() + 1, run.nodes.end());
        if (run.pack.initial_stock) run.nodes.front().properties.front().value =
            AdmissionScalar{number(run.pack.initial_stock)};
        const auto add = [&](TypeId type, std::size_t ordinal) {
            return run.add("scale", type, std::to_string(10'000 + ordinal));
        };
        std::vector<std::size_t> employers, homes;
        for (std::size_t i = 0; i < count / 20; ++i) {
            employers.push_back(add(run.pack.organization, i));
            run.refer(employers.back(), regional_authority, root);
            ++organizations;
            homes.push_back(add(run.pack.housing, i));
            run.scalar(homes.back(), capacity, 64);
            ++infrastructure;
        }
        // Housing references name local service sites in this workload. They
        // deliberately do not add SetContainment effects to the 32/64 batch.
        for (std::size_t i = run.nodes.size(); i < count + 32; ++i) {
            const auto person = add(run.pack.person, i);
            run.scalar(person, aptitude, static_cast<unsigned>(i % 4));
            run.scalar(person, training, static_cast<unsigned>(i % 4));
            run.scalar(person, profession, static_cast<unsigned>(i % 3));
            run.refer(person, home, homes[i % homes.size()]);
            run.refer(person, membership, employers[i % employers.size()]);
            if (i < count) people.push_back(person);
        }
    }

    void seed(std::size_t count) {
        run.bootstrap();
        // Keep each reference target in a published batch before people refer to it.
        const auto publish = [&](std::size_t start, std::size_t end) {
            for (auto i = start; i < end; i += AdmissionLimits::max_candidates) {
                std::vector<std::size_t> ids(std::min(end - i, AdmissionLimits::max_candidates));
                std::iota(ids.begin(), ids.end(), i);
                const auto status = run.admit(ids).status;
                if (status != StateStatus::ok)
                    throw std::runtime_error("scale seed admission at " + std::to_string(i) + ": " +
                                             std::to_string(static_cast<unsigned>(status)));
            }
        };
        publish(1, people.front());
        publish(people.front(), count);
    }

    void seed_without_origin(std::size_t count) {
        run.profile.admission.reset();
        std::vector<std::vector<InitialProperty>> properties(count);
        std::unordered_map<const ProceduralKey*, EntityId> resolved;
        std::vector<EntityEnrollment> enrollments;
        enrollments.reserve(count);
        resolved.reserve(count);
        for (std::size_t i = 0; i < count; ++i) {
            const auto& node = run.nodes[i];
            const auto id = run.world.create_entity();
            require(id.is_valid(), "control entity");
            resolved.emplace(&node.identity, id);
            require(run.world.bind_definition(id, *run.catalog.catalog(), node.definition) ==
                    DefinitionBindingChange::applied, "control definition");
            for (const auto& property : node.properties) {
                const auto& input = std::get<AdmissionScalar>(property.value);
                if (const auto* ref = std::get_if<AdmissionReference>(&input))
                    properties[i].push_back({property.id, ScalarValue{
                        ReferenceValue{resolved.at(std::get<const ProceduralKey*>(ref->target)), ref->type}}});
                else
                    properties[i].push_back({property.id, std::get<ScalarValue>(input)});
            }
            std::ranges::sort(properties[i], {}, &InitialProperty::id);
            enrollments.push_back({id, node.type, Lifecycle::active, properties[i]});
        }
        require(TypedState::activate(run.world, run.timeline, run.profile, enrollments) == StateStatus::ok,
                "control enrollment");
    }

    CampaignArchiveStatus load(std::span<const std::uint8_t> bytes) {
        if (run.profile.admission) return run.restore(bytes);
        return CampaignPersistence::load_typed(bytes, run.world, run.rng, run.timeline,
                                               run.profile, {}, run.catalog.catalog());
    }

    void edit(bool procedural, std::uint64_t authority_value) {
        std::array<CompositeEffect, StateLimits::max_effects> effects;
        std::array<EntityTarget, 1 + StateLimits::max_effects> scope;
        scope[0] = EntityId{1};
        for (std::size_t i = 0; i < effects.size(); ++i) {
            const auto person = people[i * people.size() / effects.size()];
            const auto id = procedural ? run.id(person) : EntityId{person + 1};
            scope[i + 1] = id;
            effects[i] = EditEntity{id, CompositeProperty{training, CompositeScalar{number(4)}}};
        }
        const auto before = run.world.revision();
        const auto result = TypedState::apply(run.world, CompositeTransaction{1, campaign, 21, 15, EntityId{1},
            authority_value, 9, before, 12, scope, {}, effects});
        require(result.status == (authority_value == 7 ? StateStatus::ok : StateStatus::domain_rejected), "64 typed edits");
        require(run.world.revision() == before + (authority_value == 7 ? 1 : 0), "edit revision");
    }
};

inline void durable_write(const std::filesystem::path& path, std::span<const std::uint8_t> bytes) {
#ifdef _WIN32
    require(bytes.size() <= std::numeric_limits<DWORD>::max(), "save too large");
    const auto file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                  FILE_ATTRIBUTE_NORMAL, nullptr);
    require(file != INVALID_HANDLE_VALUE, "open save");
    DWORD written = 0;
    const auto size = static_cast<DWORD>(bytes.size());
    const bool saved = WriteFile(file, bytes.data(), size, &written, nullptr) && written == size &&
                       FlushFileBuffers(file);
    const bool closed = CloseHandle(file) != 0;
#else
    const auto file = open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    require(file >= 0, "open save");
    std::size_t written = 0;
    while (written < bytes.size()) {
        const auto count = write(file, bytes.data() + written, bytes.size() - written);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) break;
        written += static_cast<std::size_t>(count);
    }
    const bool saved = written == bytes.size() && fsync(file) == 0;
    const bool closed = close(file) == 0;
#endif
    require(saved && closed, "flush save");
}

inline std::vector<std::uint8_t> read_file(const std::filesystem::path& path) {
    std::ifstream input{path, std::ios::binary};
    require(static_cast<bool>(input), "open saved checkpoint");
    return {std::istreambuf_iterator<char>{input}, {}};
}

inline void counters(const Workload& run, std::span<const std::uint8_t> bytes, std::size_t residents,
                     bool procedural) {
    std::uint64_t payload_bytes = 0, key_bytes = 0, records = 0;
    if (procedural) {
        for (const auto& node : run.run.nodes) {
            const auto origin = TypedState::origin(run.run.world, node.identity);
            if (!origin) continue;
            ++records;
            payload_bytes += origin->payload.size();
            key_bytes += node.identity.pack().value().size() + node.identity.region().size() +
                         node.identity.entity_class().size() + node.identity.local_key().size();
        }
    }
    // CRPGTIME header (44 bytes) plus the SAVE v3 common header (96 bytes).
    // Only the two section directory lengths are inspected here, after the
    // regular codec has already validated and round-tripped the archive.
    constexpr std::size_t section_directory = 44 + 96;
    const auto length = [&](std::size_t offset) {
        std::uint64_t size = 0;
        for (std::size_t i = 0; i < 8; ++i) size |= std::uint64_t{bytes[offset + i]} << (8 * i);
        return size;
    };
    require(bytes.size() > section_directory + 16, "archive section directory");
    const auto typed_bytes = length(section_directory);
    const auto origin_bytes = procedural ? length(section_directory + 8) : 0;
    require(typed_bytes <= bytes.size() && origin_bytes <= bytes.size() - typed_bytes, "section size");
    std::cout << "save_bytes,0," << bytes.size()
              << "\ntyped_section_bytes,0," << typed_bytes << "\norigin_section_bytes,0," << origin_bytes << "\norigin_payload_bytes,0," << payload_bytes
              << "\norigin_key_bytes,0," << key_bytes << "\norigin_records,0," << records
              << "\npeople_count,0," << residents << "\ninfrastructure_count,0," << run.infrastructure
              << "\norganizations_count,0," << run.organizations << '\n';
}

inline bool load_archive(Universe& run, bool procedural, std::span<const std::uint8_t> bytes) {
    if (procedural) return run.restore(bytes) == CampaignArchiveStatus::success;
    return CampaignPersistence::load_typed(bytes, run.world, run.rng, run.timeline,
                                          run.profile, {}, run.catalog.catalog()) == CampaignArchiveStatus::success;
}

inline void composition(std::string_view pack_name, std::size_t samples) {
    const auto config = std::ranges::find(packs, pack_name, &Pack::name);
    require(config != packs.end(), "unknown composition profile");
    for (std::size_t sample = 0; sample <= samples; ++sample) {
        std::optional<Universe> run;
        measure("preview", [&] { run.emplace(*config); return true; }, sample);
        measure("compose", [&] {
            run->bootstrap();
            run->publish_region(0);
            run->publish_region(1);
            return run->world.entity_count() == run->nodes.size();
        }, sample);
        require(run->save().size() > 0, "compose archive");
        if (sample == 1) {
            std::cout << "people_count,0," << 2 * config->population << '\n'
                      << "coherent_unit_count,0,5\n";
        }
    }
}

inline void run(std::size_t size, std::size_t samples, std::string_view mode, const std::filesystem::path& path) {
    const bool procedural = mode != "scale-control";
    Workload workload{size, mode == "scale-reserve"};
    if (procedural) workload.seed(size);
    else workload.seed_without_origin(size);
#ifdef _WIN32
    const auto ready = memory();
    std::cout << "ready_ws_bytes,0," << ready.WorkingSetSize << '\n'
              << "ready_private_bytes,0," << ready.PrivateUsage << '\n';
#endif
    const auto baseline = workload.run.save();
    std::array<std::size_t, AdmissionLimits::max_candidates> pending;
    std::iota(pending.begin(), pending.end(), size);
    for (std::size_t sample = 0; sample <= samples; ++sample) {
        measure("typed_reject", [&] { workload.edit(procedural, 6); return true; }, sample);
        require(workload.run.save() == baseline, "late typed rejection changed archive");
        measure("typed_64", [&] { workload.edit(procedural, 7); return true; }, sample);
        if (procedural) {
            const auto before = workload.run.save();
            measure("reject", [&] { return workload.run.admit(pending, 6).status == StateStatus::domain_rejected; },
                    sample);
            require(workload.run.save() == before, "late admission changed archive");
            measure("admit", [&] { return workload.run.admit(pending).status == StateStatus::ok; }, sample);
            const auto revision = workload.run.world.revision();
            measure("retry", [&] { return workload.run.admit(pending).revision_after == revision; }, sample);
            require(workload.run.world.entity_count() == size + pending.size(), "admission resident count");
        }
        std::vector<std::uint8_t> bytes;
        measure("serialize", [&] { bytes = workload.run.save(); return true; }, sample);
        measure("disk_write_flush", [&] { durable_write(path, bytes); return true; }, sample);
        Universe restored{workload.run.pack};
        if (!procedural) restored.profile.admission.reset();
        measure("disk_read_restore", [&] {
            const auto input = read_file(path);
            return load_archive(restored, procedural, input);
        }, sample);
        require(restored.save() == bytes, "disk restore changed archive");
        // This second decode diagnoses acquisition and publication separately.
        // The end-to-end read above is the first read of each measured save.
        DecodedCampaignArchive decoded;
        measure("decode_validate", [&] {
            decoded = CampaignPersistence::deserialize_typed(bytes, restored.profile);
            return decoded.status == CampaignArchiveStatus::success;
        }, sample);
        measure("stage_publish", [&] {
            const auto outcome = procedural
                ? CampaignPersistence::restore_typed(*decoded.snapshot, restored.world, restored.rng,
                                                     restored.timeline, restored.profile, restored.trusted())
                : CampaignPersistence::restore_typed(*decoded.snapshot, restored.world, restored.rng,
                                                     restored.timeline, restored.profile, {}, restored.catalog.catalog());
            return outcome == CampaignArchiveStatus::success;
        }, sample);
        if (sample == 1) counters(workload, bytes, workload.people.size() + (procedural ? pending.size() : 0), procedural);
        require(workload.load(baseline) == CampaignArchiveStatus::success, "restore sized baseline");
    }
}

inline void read(std::size_t size, const std::filesystem::path& path, std::string_view mode) {
    const bool procedural = mode != "scale-control";
    Universe target{packs[mode == "scale-reserve" ? 1 : 2]};
    if (!procedural) target.profile.admission.reset();
    std::vector<std::uint8_t> bytes;
    measure("fresh_process_read_restore", [&] {
        bytes = read_file(path);
        return load_archive(target, procedural, bytes);
    }, 1);
    require(target.world.entity_count() == size + (procedural ? AdmissionLimits::max_candidates : 0) &&
            target.save() == bytes, "independent scale restore");
}
} // namespace scale_benchmark
