#include <corerpg/commitment.hpp>

#include <algorithm>
#include <utility>

namespace corerpg::detail {
namespace {
bool terminal(CommitmentState state) noexcept {
    return state >= CommitmentState::completed;
}
}

void CommitmentLedger::swap(CommitmentLedger& other) noexcept {
    commitments.swap(other.commitments);
    reservations.swap(other.reservations);
    resources.swap(other.resources);
    held_stock.swap(other.held_stock);
    held_receiving.swap(other.held_receiving);
    active_participants.swap(other.active_participants);
}

bool CommitmentLedger::apply(const AgendaCommitment& op, std::uint64_t id, std::uint64_t tick,
                             EntityId actor, bool publish_effect, std::span<const production::Movement> movements,
                             std::uint64_t stock) {
    using enum CommitmentOperation;
    if (op.operation == propose) {
        CommitmentProgress initial;
        initial.participant = op.participant;
        initial.window = op.window;
        initial.stages = op.cursor;
        initial.continuation = id;
        return commitments.try_emplace(id, initial).second;
    }
    if (op.operation == register_resource)
        return resources.try_emplace(op.resource, ReservationCapacity{op.quantity, 0}).second;

    const auto found = commitments.find(op.commitment);
    if (found == commitments.end()) return false;
    if (op.operation == compensate) {
        const auto row = reservations.find(op.reservation);
        if (row == reservations.end() || row->second.commitment != op.commitment ||
            row->second.state != ReservationState::consumed || row->second.material) return false;
        if (publish_effect) {
            auto& reservation = row->second;
            resources.find(reservation.resource)->second.remaining += reservation.quantity;
            reservation.state = ReservationState::compensated;
        }
        return true;
    }
    auto& progress = found->second;
    const auto in_window = tick >= progress.window.begin && tick < progress.window.end;
    if (terminal(progress.state) || (op.operation != expire && tick >= progress.window.end)) return false;

    if (op.required_reservation) {
        const auto required = reservations.find(op.required_reservation);
        if (required == reservations.end() || required->second.commitment != op.commitment ||
            required->second.state != ReservationState::held) return false;
    }

    const auto drop = [&](ReservationProgress& reservation, ReservationState state) noexcept {
        if (reservation.material) {
            const auto held = held_stock.find(reservation.resource);
            held->second -= reservation.quantity;
            if (!held->second) held_stock.erase(held);
        } else {
            auto& balance = resources.find(reservation.resource)->second;
            balance.reserved -= reservation.quantity;
            if (state == ReservationState::consumed) balance.remaining -= reservation.quantity;
        }
        reservation.state = state;
    };
    const auto release_participant = [&]() noexcept {
        auto slot = active_participants.find(progress.participant);
        if (!--slot->second) active_participants.erase(slot);
    };
    const auto close = [&](CommitmentState state) noexcept {
        if (progress.state == CommitmentState::active) release_participant();
        while (progress.held) {
            const auto key = progress.reservations[--progress.held];
            drop(reservations.find(key)->second, state == CommitmentState::expired ?
                 ReservationState::expired : ReservationState::released);
            progress.reservations[progress.held] = 0;
        }
        progress.state = state;
    };
    const auto pause = [&]() noexcept {
        release_participant();
        progress.uncredited += tick - progress.active_since;
        progress.state = CommitmentState::interrupted;
    };
    const auto release_one = [&](std::uint64_t key, ReservationState state) noexcept {
        const auto row = reservations.find(key);
        if (row == reservations.end() || row->second.commitment != op.commitment ||
            row->second.state != ReservationState::held) return false;
        const auto last = progress.reservations.begin() + progress.held;
        const auto slot = std::find(progress.reservations.begin(), last, key);
        drop(row->second, state);
        *slot = progress.reservations[--progress.held];
        progress.reservations[progress.held] = 0;
        return true;
    };
    const auto matches = op.cursor == progress.cursor && op.generation == progress.generation;
    switch (op.operation) {
    case accept:
        if (progress.state != CommitmentState::proposed) return false;
        progress.state = CommitmentState::accepted;
        break;
    case schedule:
        if (progress.state != CommitmentState::accepted) return false;
        progress.state = CommitmentState::scheduled;
        break;
    case start:
        if (progress.state != CommitmentState::scheduled || !in_window || actor != progress.participant)
            return false;
        ++active_participants.try_emplace(actor, 0).first->second;
        progress.state = CommitmentState::active;
        progress.generation = 1;
        progress.generation_cause = id;
        progress.active_since = tick;
        progress.active_reservation = op.required_reservation;
        break;
    case interrupt:
        if (progress.state != CommitmentState::active || !matches) return false;
        pause();
        break;
    case recover:
    case handoff:
        if (progress.state != CommitmentState::interrupted || !in_window || !matches ||
            progress.generation == UINT32_MAX ||
            (progress.active_reservation && !op.required_reservation)) return false;
        if (op.operation == handoff) {
            if (op.participant == progress.participant || actor != op.participant) return false;
        } else if (actor != progress.participant) return false;
        ++active_participants.try_emplace(actor, 0).first->second;
        progress.participant = actor;
        ++progress.generation;
        progress.generation_cause = id;
        progress.active_since = tick;
        progress.active_reservation = op.required_reservation;
        progress.state = CommitmentState::active;
        break;
    case checkpoint:
        if (progress.state != CommitmentState::active || !in_window || actor != progress.participant ||
            !matches || progress.cursor == progress.stages ||
            (progress.active_reservation && progress.active_reservation != op.required_reservation)) return false;
        if (op.reservation) {
            const auto reservation = reservations.find(op.reservation);
            if (reservation == reservations.end() || reservation->second.commitment != op.commitment ||
                reservation->second.state != ReservationState::held || reservation->second.material) return false;
        }
        for (const auto& movement : movements) {
            if (!movement.reservation) continue;
            const auto row = reservations.find(movement.reservation);
            if (row == reservations.end() || row->second.commitment != op.commitment ||
                !row->second.material || row->second.state != ReservationState::held ||
                row->second.resource != movement.stock || row->second.quantity != movement.quantity)
                return false;
        }
        if (!publish_effect) return true;
        for (const auto& movement : movements) {
            if (!movement.reservation) continue;
            release_one(movement.reservation, ReservationState::consumed);
            reservations.find(movement.reservation)->second.consumption = id;
        }
        if (op.reservation) {
            release_one(op.reservation, ReservationState::consumed);
            reservations.find(op.reservation)->second.consumption = id;
        }
        progress.confirmed_ticks += progress.uncredited + (tick - progress.active_since);
        progress.uncredited = 0;
        progress.active_since = tick;
        ++progress.cursor;
        progress.checkpoint = id;
        break;
    case complete:
        if (progress.state != CommitmentState::active || actor != progress.participant ||
            !matches || progress.cursor != progress.stages) return false;
        close(CommitmentState::completed);
        break;
    case cancel:
        close(CommitmentState::cancelled);
        break;
    case fail:
        if (progress.state != CommitmentState::active && progress.state != CommitmentState::interrupted) return false;
        close(CommitmentState::failed);
        break;
    case expire:
        if (tick != progress.window.end) return false;
        close(CommitmentState::expired);
        break;
    case reserve_stock: {
        if (progress.state == CommitmentState::proposed || progress.held == progress.reservations.size())
            return false;
        const auto existing = held_stock.find(op.resource);
        const auto reserved = existing == held_stock.end() ? 0 : existing->second;
        if (reserved > stock || op.quantity > stock - reserved) return false;
        auto [balance, added] = held_stock.try_emplace(op.resource, reserved);
        try {
            if (!reservations.try_emplace(id, ReservationProgress{op.commitment, op.resource, op.quantity,
                    ReservationState::held, true}).second) {
                if (added) held_stock.erase(balance);
                return false;
            }
        } catch (...) {
            if (added) held_stock.erase(balance);
            throw;
        }
        balance->second += op.quantity;
        progress.reservations[progress.held++] = id;
        break;
    }
    case reserve: {
        const auto resource = resources.find(op.resource);
        if (progress.state == CommitmentState::proposed || progress.held == progress.reservations.size() ||
            resource == resources.end() || resource->second.available() < op.quantity) return false;
        if (!reservations.try_emplace(id, ReservationProgress{op.commitment, op.resource, op.quantity}).second)
            return false;
        progress.reservations[progress.held++] = id;
        resource->second.reserved += op.quantity;
        break;
    }
    case release:
    case revoke_reservation:
        if (!release_one(op.reservation, op.operation == release ? ReservationState::released : ReservationState::revoked))
            return false;
        if (progress.state == CommitmentState::active && progress.active_reservation == op.reservation) pause();
        break;
    default:
        return false;
    }
    progress.continuation = id;
    return true;
}

} // namespace corerpg::detail
