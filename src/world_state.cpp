#include <corerpg/world_state.hpp>

#include "world_state_internal.hpp"
#include "persistence_internal.hpp"
#include <stdexcept>

namespace corerpg {

WorldState::WorldState(WorldState&& other)
    : containment_(0), definitions_(0), relations_(0), populations_(0),
      population_memberships_(0), knowledge_(0) {
    swap_state(other);
    other.activation_blocked_ = true;
}

WorldState& WorldState::operator=(const WorldState& other) {
    if (this != &other && !typed_profile_active() && !agenda_limits_) {
        WorldState replacement{other};
        swap_state(replacement);
    }
    return *this;
}

WorldState& WorldState::operator=(WorldState&& other) noexcept {
    if (this != &other && !typed_profile_active() && !agenda_limits_) {
        // Assignment is allocation-free, including on checked-iterator builds.
        swap_state(other);
        other.activation_blocked_ = true;
    }
    return *this;
}

EntityId WorldState::create_entity() noexcept {
    if (typed_profile_active()) return {};
    return detail::advance_entity_creation(last_entity_id_, revision_);
}

void WorldState::require_save_growth(SaveTable table, std::uint64_t count, std::size_t old_text,
                                     std::size_t new_text) const {
    if (!agenda_limits_) return;
    const auto limits = *agenda_limits_;
    const auto additions = [table, count](SaveTable candidate) { return table == candidate ? count : 0U; };
    const auto links = containment_.size() + additions(SaveTable::links);
    const auto definitions = definitions_.size() + additions(SaveTable::definitions);
    const auto relations = relations_.size() + additions(SaveTable::relations);
    const auto populations = populations_.size() + additions(SaveTable::populations);
    const auto memberships = population_memberships_.size() + additions(SaveTable::memberships);
    const auto knowledge = knowledge_.size() + additions(SaveTable::knowledge);
    auto size = knowledge ? detail::save_v3_minimum_size_for(links, 0, definitions, relations,
        populations, memberships, knowledge, limits) : definitions || relations || populations || memberships
        ? detail::save_v2_minimum_size_for(links, 0, definitions, relations, populations, memberships, limits)
        : detail::save_size(links, 0, limits);
    const auto capacity_error = [] { throw std::length_error("campaign save budget"); };
    if (!size) capacity_error();
    const auto remaining = limits.max_bytes - *size;
    const auto retained_text = agenda_text_bytes_ - old_text;
    if (new_text > limits.max_definition_bytes || new_text > UINT32_MAX ||
        retained_text > remaining || new_text > remaining - retained_text) capacity_error();
}

ContainmentResult WorldState::container_of(EntityId entity) const noexcept {
    if (!contains(entity)) {
        return {};
    }
    const auto link = detail::find_containment(containment_, entity);
    if (link == containment_.end() || link->first != entity) {
        return {ContainmentStatus::uncontained, EntityId{}};
    }
    return {ContainmentStatus::contained, link->second};
}

ContainmentChange WorldState::place_entity(EntityId entity, EntityId container) {
    if (typed_profile_active()) return ContainmentChange::profile_requires_transaction;
    return detail::place_entity(containment_, last_entity_id_, revision_, entity, container, [&] {
        require_save_growth(SaveTable::links, 1);
    });
}

ContainmentChange WorldState::remove_containment(EntityId entity) noexcept {
    if (typed_profile_active()) return ContainmentChange::profile_requires_transaction;
    return detail::remove_containment(containment_, last_entity_id_, revision_, entity);
}

} // namespace corerpg
