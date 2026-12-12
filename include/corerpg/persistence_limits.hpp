#pragma once
#include <cstdint>

namespace corerpg {
/// Resource policy, not gameplay limits. Applied before allocating decoded records.
struct PersistenceLimits final {
    std::uint64_t max_bytes{64ULL * 1024ULL * 1024ULL};
    std::uint64_t max_links{1'000'000};
    std::uint64_t max_streams{1'000'000};
    std::uint64_t max_definitions{1'000'000};
    std::uint64_t max_relations{1'000'000};
    std::uint64_t max_populations{1'000'000};
    std::uint64_t max_memberships{1'000'000};
    std::uint64_t max_definition_bytes{4096};
    std::uint64_t max_knowledge{1'000'000};
    bool operator==(const PersistenceLimits&) const = default;
};

} // namespace corerpg
