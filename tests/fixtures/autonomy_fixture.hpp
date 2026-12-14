#pragma once
#include "physiology/pack.hpp"
#include "social/domains.hpp"

namespace autonomy_fixture {
using namespace domains;
namespace ai = corerpg::psych::autonomy;
using enum TimelineStatus;

inline typed::Profile profile() {
    auto result = schema();
    result.save_budget.storage = ArchiveStorage::autonomy;
    result.save_budget.limits.max_bytes = archive_ceilings(ArchiveStorage::autonomy).root_bytes;
    return result;
}

inline AgendaConfig config() {
    AgendaConfig result;
    result.storage = ArchiveStorage::autonomy;
    result.entry_bytes = archive_ceilings(result.storage).agenda_bytes;
    result.limits = profile().save_budget.limits;
    return result;
}

inline Policy policy() {
    auto result = domain();
    result.body_rules = physiology_fixture::rules();
    auto &rules = result.autonomy_rules.emplace();
    rules.version = 1;
    rules.manifest = {'I', '1'};
    ai::Rule first;
    first.action = 1;
    first.version = 1;
    first.end = 25;
    auto choice = first;
    choice.action = 2;
    choice.remembered_kind = 30;
    choice.memory_access = Access::shared;
    choice.weights[static_cast<std::size_t>(ai::Signal::experience)] = 1;
    rules.catalog = {first, choice};
    rules.permit = [](const WorldState &, EntityId, const ai::Key &, U) noexcept { return true; };
    return result;
}
} // namespace autonomy_fixture
