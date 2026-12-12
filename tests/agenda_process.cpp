#include "fixtures/agenda_i4_fixture.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>

namespace {
using namespace agenda_fixture;

bool write_bytes(const std::filesystem::path& path, const CampaignArchiveBytes& archive) {
    if (archive.status != CampaignArchiveStatus::success) return false;
    std::ofstream file{path, std::ios::binary | std::ios::trunc};
    file.write(reinterpret_cast<const char*>(archive.bytes.data()), static_cast<std::streamsize>(archive.bytes.size()));
    file.close();
    return file.good();
}

std::vector<std::uint8_t> read_bytes(const std::filesystem::path& path) {
    std::ifstream file{path, std::ios::binary};
    return {std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
}

bool stage(WorldState& world, RandomStreams& rng, Timeline& time, const typed::Profile* profile, bool evolved, bool temporal) {
    if (profile) {
        if (!enable_typed(world, rng, time, *profile)) return false;
    } else {
        const auto actor = world.create_entity();
        if (!actor.is_valid() || !enable(world, rng, time)) return false;
    }
    if (temporal) {
        if (!enable_temporal(world, rng, time, profile) ||
            time.enroll_temporal(world, temporal_row(EntityId{1}, 1, 0, 3, 0, 100, {13, 14}, {71}), allow_enrollment) !=
                TimelineStatus::completed) return false;
    } else if (evolved && !enable_lifecycle(world, rng, time, profile)) return false;
    for (std::uint64_t id = 1; id <= 11; ++id) {
        auto action = profile ? transfer(id, AgendaClass::autonomous, *profile)
                              : legacy(id, 5, EntityId{1}, StreamRollAction{5, 0, UINT64_MAX});
        if (evolved) action.lifecycle.emplace().recipients = {EntityId{1}};
        if (id > 3) action.causes = {{1, CauseKind::requires_success}, {3, CauseKind::association}};
        if (time.schedule(world, action) != TimelineStatus::completed) return false;
    }
    return true;
}
bool stage_commitment(WorldState& world, RandomStreams& rng, Timeline& time) {
    using enum CommitmentOperation;
    const auto actor = world.create_entity();
    if (!actor.is_valid() || !enable(world, rng, time) || !enable_commitments(world, rng, time)) return false;
    const std::array requests{
        commitment_request(1, 0, actor, {.operation = propose, .participant = actor, .window = {1, 10}, .cursor = 1}),
        commitment_request(2, 10, actor, {.operation = expire, .commitment = 1}),
        commitment_request(3, 0, actor, {.operation = accept, .commitment = 1}),
        commitment_request(4, 0, actor, {.operation = schedule, .commitment = 1}, {3}),
        commitment_request(5, 1, actor, {.operation = start, .commitment = 1}, {4}),
        commitment_request(6, 4, actor, {.operation = checkpoint, .commitment = 1, .generation = 1}, {5})};
    return std::ranges::all_of(requests, [&](const auto& request) {
        return time.schedule(world, request) == TimelineStatus::completed;
    });
}
bool drain(Timeline& time, std::uint64_t first, std::uint64_t last) {
    for (auto id = first; id <= last; ++id) {
        const auto next = time.poll_propagation(1).delivery;
        if (!next || next->event != id || time.ack_propagation(*next) != TimelineStatus::completed) return false;
    }
    return true;
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 4) return 1;
    const std::string_view mode{argv[1]}, kind{argv[2]};
    const std::filesystem::path checkpoint{argv[3]};
    auto final = checkpoint;
    final += ".final";
    const auto typed = composite_fixture::profile();
    const bool temporal = kind.ends_with("-i3");
    const bool evolved = temporal || kind.ends_with("-i2");
    const auto* profile = kind.starts_with("typed") ? &typed : nullptr;
    WorldState world;
    RandomStreams rng{17};
    Timeline time;
    const auto advance = [&](std::size_t budget) {
        return time.advance(world, rng, 10, AgendaWorkBudget{budget, budget, budget}, allow);
    };
    if (kind == "legacy-i4") {
        if (mode == "write") {
            if (!stage_commitment(world, rng, time) || advance(5).processed != 5 ||
                !write_bytes(checkpoint, save(world, rng, time))) return 11;
            if (advance(64).processed != 1 || !write_bytes(final, save(world, rng, time))) return 12;
            return 0;
        }
        const auto bytes = read_bytes(checkpoint);
        if (mode != "read" || CampaignPersistence::load(bytes, world, rng, time) != CampaignArchiveStatus::success ||
            save(world, rng, time).bytes != bytes) return 13;
        const auto* progress = time.commitment(1);
        if (!progress || progress->cursor != 1 || progress->confirmed_ticks != 3 ||
            progress->state != CommitmentState::active || advance(1).processed != 1 ||
            progress->state != CommitmentState::expired) return 14;
        return save(world, rng, time).bytes == read_bytes(final) ? 0 : 15;
    }
    if (mode == "write") {
        if (!stage(world, rng, time, profile, evolved, temporal)) return 2;
        if (temporal) {
            const auto first = advance(12);
            if (!first.more || first.processed != 12 || first.reached_tick != 5 || !drain(time, 1, 2) ||
                !write_bytes(checkpoint, save(world, rng, time))) return 3;
            if (advance(64).processed != 1 || !drain(time, 3, 11) ||
                !write_bytes(final, save(world, rng, time))) return 4;
            return 0;
        }
        const auto first = advance(4);
        if (!first.more || first.processed != 4 || first.reached_tick != 5 || (evolved && !drain(time, 1, 2)) ||
            !write_bytes(checkpoint, save(world, rng, time))) return 3;
        if (advance(64).processed != 7 || (evolved && !drain(time, 3, 11)) ||
            !write_bytes(final, save(world, rng, time))) return 4;
        return 0;
    }
    if (mode != "read") return 5;
    const auto bytes = read_bytes(checkpoint);
    const auto status = profile ? CampaignPersistence::load_typed(bytes, world, rng, time, *profile)
                                : CampaignPersistence::load(bytes, world, rng, time);
    if (status != CampaignArchiveStatus::success || save(world, rng, time).bytes != bytes) return 6;
    const auto continuation = time.continuation();
    if (temporal) {
        if (!continuation || continuation->horizon != 10 ||
            continuation->next != AgendaKey{5, AgendaClass::temporal_crossing, 1} ||
            time.terminal_count() != 12 || time.pending_count() != 1 ||
            time.temporal_subscription_count() != 1) return 7;
        if (advance(1).processed != 1 || !drain(time, 3, 11)) return 8;
        return save(world, rng, time).bytes == read_bytes(final) ? 0 : 10;
    }
    if (!continuation || continuation->horizon != 10 || continuation->next.id != 5 ||
        time.terminal_count() != 4 || time.pending_count() != 7) return 7;
    for (std::uint64_t id = 5; id != 12; ++id)
        if (advance(1).processed != 1) return 8;
    if (advance(64).processed || time.now() != 10 || (evolved && !drain(time, 3, 11))) return 9;
    return save(world, rng, time).bytes == read_bytes(final) ? 0 : 10;
}
