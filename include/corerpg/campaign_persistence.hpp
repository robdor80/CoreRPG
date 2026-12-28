#pragma once
#include <corerpg/persistence.hpp>
#include <corerpg/timeline.hpp>

namespace corerpg {
namespace psych { class Snapshot; namespace detail { struct Root; } }
/// CRPGTIME v1 carries SAVE v1-v3. Opt-in v2 and v3 carry SAVE v4 and v5,
/// respectively, with an empty agenda and the same tick policy.
enum class CampaignArchiveStatus : std::uint8_t {
    success, invalid_magic, unsupported_version, invalid_size, checksum_mismatch,
    limit_exceeded, invalid_timeline, core_rejected, profile_incompatible, allocation_failure
};
struct CampaignArchiveSnapshot final {
    CampaignSnapshot campaign;
    TimelineSnapshot timeline;
};
struct CampaignArchiveBytes final {
    CampaignArchiveStatus status{CampaignArchiveStatus::success};
    std::vector<std::uint8_t> bytes = std::vector<std::uint8_t>(0);
    CampaignArchiveBytes() = default;
    CampaignArchiveBytes(const CampaignArchiveBytes&) = default;
    CampaignArchiveBytes& operator=(const CampaignArchiveBytes&) = default;
    CampaignArchiveBytes& operator=(CampaignArchiveBytes&&) = default;
    CampaignArchiveBytes(CampaignArchiveBytes&& other) : status{other.status} { bytes.swap(other.bytes); }
};
struct DecodedCampaignArchive final {
    CampaignArchiveStatus status{CampaignArchiveStatus::success};
    std::optional<CampaignArchiveSnapshot> snapshot;
};
class CampaignPersistence final {
public:
    /// Convert a detached snapshot explicitly. The source remains available for rollback.
    [[nodiscard]] static DecodedCampaignArchive extended_copy(const CampaignArchiveSnapshot&, const AgendaConfig&);
    /// Explicit CRPGTIME v4 to v5 migration on a detached copy.
    [[nodiscard]] static DecodedCampaignArchive lifecycle_copy(const CampaignArchiveSnapshot&);
    /// Explicit CRPGTIME v5 to v6 migration of a copy. Enrollments are opt-in.
    [[nodiscard]] static DecodedCampaignArchive temporal_copy(const CampaignArchiveSnapshot&);
    /// Explicit CRPGTIME v6 to v7 migration of a validated copy.
    [[nodiscard]] static DecodedCampaignArchive commitment_copy(const CampaignArchiveSnapshot&);
    [[nodiscard]] static CampaignArchiveSnapshot capture(const WorldState&,const RandomStreams&,const Timeline&);
    [[nodiscard]] static CampaignArchiveStatus validate(const CampaignArchiveSnapshot&,PersistenceLimits = {});
    [[nodiscard]] static CampaignArchiveBytes serialize(const CampaignArchiveSnapshot&,PersistenceLimits = {});
    [[nodiscard]] static DecodedCampaignArchive deserialize(std::span<const std::uint8_t>,PersistenceLimits = {});
    [[nodiscard]] static DecodedCampaignArchive deserialize_typed(std::span<const std::uint8_t>,
                                                                   const typed::Profile&, PersistenceLimits = {});
    /// Allocation/validation failure preserves all three live destinations together.
    [[nodiscard]] static CampaignArchiveStatus restore(const CampaignArchiveSnapshot&,WorldState&,RandomStreams&,
                                                       Timeline&,PersistenceLimits = {},const ContentCatalog* = nullptr);
    [[nodiscard]] static CampaignArchiveStatus load(std::span<const std::uint8_t>,WorldState&,RandomStreams&,
                                                    Timeline&,PersistenceLimits = {},const ContentCatalog* = nullptr);
    [[nodiscard]] static CampaignArchiveStatus restore_typed(const CampaignArchiveSnapshot&,WorldState&,
        RandomStreams&,Timeline&,const typed::Profile&,PersistenceLimits = {},const ContentCatalog* = nullptr);
    [[nodiscard]] static CampaignArchiveStatus load_typed(std::span<const std::uint8_t>,WorldState&,
        RandomStreams&,Timeline&,const typed::Profile&,PersistenceLimits = {},const ContentCatalog* = nullptr);
    [[nodiscard]] static CampaignArchiveStatus restore_typed(const CampaignArchiveSnapshot&,WorldState&,
        RandomStreams&,Timeline&,const typed::Profile&,const typed::AdmissionCatalog&,PersistenceLimits = {});
    [[nodiscard]] static CampaignArchiveStatus load_typed(std::span<const std::uint8_t>,WorldState&,
        RandomStreams&,Timeline&,const typed::Profile&,const typed::AdmissionCatalog&,PersistenceLimits = {});
private:
    friend class psych::Snapshot;
    friend class psych::Campaign;
    friend struct psych::detail::Root;
    static CampaignArchiveBytes serialize_profiled(const CampaignArchiveSnapshot&, PersistenceLimits,
                                                    std::vector<std::uint8_t>* scratch = nullptr,
                                                    std::size_t extra_capacity = 0,
                                                    const Timeline* live_records = nullptr, bool initiative = false);
    static CampaignArchiveBytes serialize_versioned(const CampaignArchiveSnapshot&, PersistenceLimits,
        std::vector<std::uint8_t>*, std::size_t, const Timeline*, bool initiative, bool adaptation);
    static CampaignArchiveBytes encode_frame(const CampaignArchiveSnapshot&, PersistenceLimits,
        std::vector<std::uint8_t>*, std::size_t, const Timeline*, bool initiative, bool adaptation,
        std::span<const std::uint8_t> expected);
    static DecodedCampaignArchive decode(std::span<const std::uint8_t>, PersistenceLimits,
                                          const typed::Profile*, bool profiled = false,
                                          std::span<const std::uint8_t>* personal = nullptr,
                                          Timeline* decoded_nodes = nullptr, bool initiative = false);
    static CampaignArchiveStatus validate_records(const CampaignArchiveSnapshot&, PersistenceLimits,
                                                   const Timeline* record_nodes, bool initiative = false);
    static CampaignArchiveStatus restore_checked(const CampaignArchiveSnapshot&,WorldState&,RandomStreams&,
        Timeline&,PersistenceLimits,const ContentCatalog*,const typed::Profile*,const typed::AdmissionCatalog* = nullptr,
        Timeline* decoded_nodes = nullptr, bool initiative = false);
};
} // namespace corerpg
