#include <corerpg/world_state.hpp>

#include "world_state_internal.hpp"

namespace corerpg {

WorldState::WorldState(WorldState&& other)
    : containment_(0), definitions_(0), relations_(0), populations_(0),
      population_memberships_(0), knowledge_(0) {
    swap_state(other);
    other.activation_blocked_ = true;
}

WorldState& WorldState::operator=(const WorldState& other) {
    if (this != &other && !typed_profile_active()) {
        WorldState replacement{other};
        swap_state(replacement);
    }
    return *this;
}

WorldState& WorldState::operator=(WorldState&& other) noexcept {
    if (this != &other && !typed_profile_active()) {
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
    return detail::place_entity(containment_, last_entity_id_, revision_, entity, container);
}

ContainmentChange WorldState::remove_containment(EntityId entity) noexcept {
    if (typed_profile_active()) return ContainmentChange::profile_requires_transaction;
    return detail::remove_containment(containment_, last_entity_id_, revision_, entity);
}

} // namespace corerpg
