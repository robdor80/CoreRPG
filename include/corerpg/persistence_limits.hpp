#pragma once
#include <cstdint>

namespace corerpg {
enum class ArchiveStorage : std::uint8_t { historical, autonomy };

// A versioned format ceiling. Callers may impose smaller resource limits.
struct ArchiveCeilings {
    std::uint64_t typed_bytes, agenda_bytes, origin_bytes, root_bytes;
};
[[nodiscard]] constexpr ArchiveCeilings archive_ceilings(ArchiveStorage storage) noexcept {
    constexpr std::uint64_t MiB = 1024 * 1024;
    return storage == ArchiveStorage::autonomy
        ? ArchiveCeilings{64 * MiB, 64 * MiB, 32 * MiB, 256 * MiB}
        : ArchiveCeilings{16 * MiB, 16 * MiB, 32 * MiB, 64 * MiB};
}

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
