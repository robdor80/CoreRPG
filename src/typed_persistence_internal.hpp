#pragma once

#include <corerpg/persistence.hpp>

#include "typed_state_internal.hpp"

namespace corerpg::typed::detail {

inline constexpr std::size_t typed_header_size = 48;
inline constexpr std::size_t max_typed_bytes = 16U * 1024U * 1024U;

[[nodiscard]] std::size_t encoded_state_size(const State&) noexcept;
[[nodiscard]] std::size_t encoded_property_size(const StoredValue&) noexcept;
[[nodiscard]] bool fits_save_budget(const State&) noexcept;
void append_state(std::vector<std::uint8_t>&, const State&);

struct DecodedState {
    PersistenceStatus status;
    // Mutable only until the decoder has finished preparing the private candidate.
    std::shared_ptr<State> state;
};

[[nodiscard]] DecodedState decode_state(std::span<const std::uint8_t>, std::uint64_t issued,
                                        const Profile&);
[[nodiscard]] bool same_profile(const State&, const Profile&);

} // namespace corerpg::typed::detail
