#pragma once

#include "profile.hpp"

namespace validation_profile {
inline thread_local std::uint64_t queries{};
inline thread_local composite_profile::Measurement* batch{};
}
