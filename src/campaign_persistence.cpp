#include "initiative_wire.hpp"
#include <corerpg/campaign_persistence.hpp>
#include <corerpg/typed_state.hpp>
#include "persistence_internal.hpp"
#include "agenda_internal.hpp"
#include "typed_persistence_internal.hpp"
#include "timeline_internal.hpp"
#include <algorithm>
#include <array>
#include <limits>
#include <new>
#include <ranges>

namespace corerpg {
namespace {
constexpr std::array<std::uint8_t,8> magic{'C','R','P','G','T','I','M','E'};
constexpr std::size_t header=detail::campaign_archive_header_size, record_size=112,
    overhead=detail::campaign_archive_overhead;
bool fits(std::uint64_t core,std::uint64_t count,PersistenceLimits limits) noexcept {
    const auto maximum=std::min(limits.max_bytes,static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max()));
    return maximum>=overhead && core<=maximum-overhead && count<=Timeline::max_records &&
        count<=(maximum-overhead-core)/record_size;
}
void configure_agenda_profile(typed::Profile& profile, const AgendaConfig& config, bool evolved, bool temporal) noexcept {
    profile.save_budget = {config.limits, config.reserved_streams,
                           detail::archive_overhead(evolved, temporal) - overhead + config.entry_bytes, config.storage};
}

}
CampaignArchiveSnapshot CampaignPersistence::capture(const WorldState& w,const RandomStreams& r,const Timeline& t) {
    return {Persistence::capture(w,r),t.snapshot()};
}
DecodedCampaignArchive CampaignPersistence::extended_copy(const CampaignArchiveSnapshot& original,
                                                             const AgendaConfig& config) {
    try {
        if (original.timeline.agenda) return {CampaignArchiveStatus::invalid_timeline, {}};
        if (const auto status = validate(original, config.limits); status != CampaignArchiveStatus::success)
            return {status, {}};
        DecodedCampaignArchive result{CampaignArchiveStatus::success, std::optional<CampaignArchiveSnapshot>{
            std::in_place}};
        auto& extended = *result.snapshot;
        extended.campaign = original.campaign;
        auto& timeline = extended.timeline;
        timeline.now = original.timeline.now;
        timeline.agenda = config;
        const auto terminal_count = std::ranges::count_if(original.timeline.records, [](const TimedRecord& record) {
            return record.state != TimedState::pending;
        });
        timeline.terminal.reserve(static_cast<std::size_t>(terminal_count));
        timeline.pending.reserve(original.timeline.records.size() - static_cast<std::size_t>(terminal_count));
        for (const auto& record : original.timeline.records) {
            const auto& action = record.action;
            const AgendaKey key{action.due, AgendaClass::legacy, action.id};
            auto& destination = record.state == TimedState::pending ? timeline.pending : timeline.terminal;
            auto& converted = destination.emplace_back();
            converted.request.key = key;
            converted.request.actor = action.actor;
            converted.request.payload = action.operation;
            if (action.parent) converted.request.causes.push_back({action.parent, CauseKind::requires_success});
            converted.receipt = {record.state, record.revision_before, record.revision_after, record.rejection,
                                 typed::StateStatus::ok, record.has_roll ? std::optional{record.roll} : std::nullopt};
            if (record.state != TimedState::pending && (!timeline.frontier || key > *timeline.frontier))
                timeline.frontier = key;
        }
        const auto status = validate(extended, config.limits);
        if (status != CampaignArchiveStatus::success) return {status, {}};
        return result;
    } catch (const std::bad_alloc&) {
        return {CampaignArchiveStatus::allocation_failure, {}};
    }
}

DecodedCampaignArchive CampaignPersistence::lifecycle_copy(const CampaignArchiveSnapshot& original) {
    try {
        if (!original.timeline.agenda || original.timeline.evolution)
            return {CampaignArchiveStatus::invalid_timeline, {}};
        const auto limits = original.timeline.agenda->limits;
        const auto status = validate(original, limits);
        if (status != CampaignArchiveStatus::success) return {status, {}};
        DecodedCampaignArchive candidate{CampaignArchiveStatus::success, original};
        candidate.snapshot->timeline.evolution = AgendaEvolution{original.timeline.terminal.size(), {}};
        const auto evolved_status = validate(*candidate.snapshot, limits);
        if (evolved_status != CampaignArchiveStatus::success) return {evolved_status, {}};
        return candidate;
    } catch (const std::bad_alloc&) {
        return {CampaignArchiveStatus::allocation_failure, {}};
    }
}

DecodedCampaignArchive CampaignPersistence::temporal_copy(const CampaignArchiveSnapshot& original) {
    try {
        if (!original.timeline.agenda || !original.timeline.evolution || original.timeline.temporal_version)
            return {CampaignArchiveStatus::invalid_timeline, {}};
        const auto limits = original.timeline.agenda->limits;
        const auto status = validate(original, limits);
        if (status != CampaignArchiveStatus::success) return {status, {}};
        DecodedCampaignArchive candidate{CampaignArchiveStatus::success, original};
        candidate.snapshot->timeline.temporal_version = 1;
        const auto migrated = validate(*candidate.snapshot, limits);
        if (migrated != CampaignArchiveStatus::success) return {migrated, {}};
        return candidate;
    } catch (const std::bad_alloc&) {
        return {CampaignArchiveStatus::allocation_failure, {}};
    }
}

DecodedCampaignArchive CampaignPersistence::commitment_copy(const CampaignArchiveSnapshot& original) {
    try {
        if (!original.timeline.agenda || original.timeline.temporal_version != 1 || original.timeline.commitments)
            return {CampaignArchiveStatus::invalid_timeline, {}};
        const auto limits = original.timeline.agenda->limits;
        const auto status = validate(original, limits);
        if (status != CampaignArchiveStatus::success) return {status, {}};
        DecodedCampaignArchive candidate{CampaignArchiveStatus::success, original};
        candidate.snapshot->timeline.commitments = true;
        const auto migrated = validate(*candidate.snapshot, limits);
        if (migrated != CampaignArchiveStatus::success) return {migrated, {}};
        return candidate;
    } catch (const std::bad_alloc&) {
        return {CampaignArchiveStatus::allocation_failure, {}};
    }
}

CampaignArchiveStatus CampaignPersistence::validate(const CampaignArchiveSnapshot& s,PersistenceLimits limits) {
    if (s.timeline.independent_vital) return CampaignArchiveStatus::profile_incompatible;
    return validate_records(s, limits, nullptr);
}
CampaignArchiveStatus CampaignPersistence::validate_records(const CampaignArchiveSnapshot& s, PersistenceLimits limits,
                                                             const Timeline* record_nodes, bool initiative) {
    if (!record_nodes && (s.timeline.development_charge || !s.timeline.development_frozen.empty()))
        return CampaignArchiveStatus::invalid_timeline;
    if (s.timeline.agenda) {
        if (record_nodes && (!s.timeline.pending.empty() || !s.timeline.terminal.empty()))
            return CampaignArchiveStatus::invalid_timeline;
        const auto& config = *s.timeline.agenda;
        const bool typed = s.campaign.has_typed_profile();
        auto core_limits = detail::agenda_core_limits(config, s.timeline.evolution.has_value(), s.timeline.temporal_version != 0);
        if (!core_limits || !detail::within_limits(config.limits, limits) || s.campaign.streams.size() > config.reserved_streams)
            return CampaignArchiveStatus::limit_exceeded;
        const auto unused_streams = config.reserved_streams - s.campaign.streams.size();
        if (unused_streams > core_limits->max_bytes / 16) return CampaignArchiveStatus::limit_exceeded;
        core_limits->max_bytes -= unused_streams * 16;
        if (!Persistence::encoded_size(s.campaign, *core_limits, config.storage))
            return CampaignArchiveStatus::limit_exceeded;
        if (Persistence::validate_profiled(s.campaign, *core_limits, config.storage) != PersistenceStatus::success)
            return CampaignArchiveStatus::core_rejected;
        const auto* pending = record_nodes ? &record_nodes->pending_ : nullptr;
        const auto* terminal = record_nodes ? &record_nodes->terminal_ : nullptr;
        if (!detail::validate_agenda(s.timeline, s.campaign.last_entity_id, s.campaign.revision, typed, pending, terminal, initiative))
            return CampaignArchiveStatus::invalid_timeline;
        if (typed) {
            const auto wrong_campaign = [&](const AgendaRecord& record) {
                const auto* transfer = std::get_if<AgendaTransfer>(&record.request.payload);
                const auto* step = std::get_if<AgendaCommitmentStep>(&record.request.payload);
                if (step && step->effect()) transfer = step->effect();
                return transfer && transfer->campaign != s.campaign.typed_->profile.campaign;
            };
            const bool mismatch = record_nodes
                ? std::ranges::any_of(std::views::values(*pending), wrong_campaign) ||
                  std::ranges::any_of(std::views::values(*terminal), wrong_campaign)
                : std::ranges::any_of(s.timeline.pending, wrong_campaign) ||
                  std::ranges::any_of(s.timeline.terminal, wrong_campaign);
            if (mismatch)
                return CampaignArchiveStatus::invalid_timeline;
        }
        return CampaignArchiveStatus::success;
    }
    if (initiative || s.timeline.independent_vital || s.timeline.logistics || s.timeline.production || s.timeline.organizations || s.timeline.commitments || s.timeline.evolution || s.timeline.temporal_version || !s.timeline.anchors.empty() || !s.timeline.pending.empty() || !s.timeline.terminal.empty() || s.timeline.frontier || s.timeline.continuation)
        return CampaignArchiveStatus::invalid_timeline;
    if (Persistence::validate(s.campaign,limits)!=PersistenceStatus::success) return CampaignArchiveStatus::core_rejected;
    if (s.campaign.has_typed_profile() && !s.timeline.records.empty()) return CampaignArchiveStatus::invalid_timeline;
    if (!Timeline::validate(s.timeline,s.campaign.last_entity_id,s.campaign.revision)) return CampaignArchiveStatus::invalid_timeline;
    const auto size=Persistence::encoded_size(s.campaign,limits);
    return size && fits(*size,s.timeline.records.size(),limits) ? CampaignArchiveStatus::success : CampaignArchiveStatus::limit_exceeded;
}
CampaignArchiveBytes CampaignPersistence::serialize(const CampaignArchiveSnapshot& s,PersistenceLimits limits) {
    if (s.timeline.independent_vital || (s.timeline.agenda && s.timeline.agenda->storage != ArchiveStorage::historical)) {
        CampaignArchiveBytes rejected;
        rejected.status = CampaignArchiveStatus::profile_incompatible;
        return rejected;
    }
    return serialize_profiled(s, limits);
}
CampaignArchiveBytes CampaignPersistence::serialize_profiled(const CampaignArchiveSnapshot& s,
                                                               PersistenceLimits limits,
                                                               std::vector<std::uint8_t>* scratch, std::size_t extra_capacity,
                                                               const Timeline* live_records, bool initiative) {
    return serialize_versioned(s, limits, scratch, extra_capacity, live_records, initiative, false);
}
CampaignArchiveBytes CampaignPersistence::serialize_versioned(const CampaignArchiveSnapshot& s,
        PersistenceLimits limits, std::vector<std::uint8_t>* scratch, std::size_t extra_capacity,
        const Timeline* live_records, bool initiative, bool adaptation) {
    return encode_frame(s, limits, scratch, extra_capacity, live_records, initiative, adaptation, {});
}
CampaignArchiveBytes CampaignPersistence::encode_frame(const CampaignArchiveSnapshot& s,
        PersistenceLimits limits, std::vector<std::uint8_t>* scratch, std::size_t extra_capacity,
        const Timeline* live_records, bool initiative, bool adaptation, std::span<const std::uint8_t> expected) {
    CampaignArchiveBytes result;
    result.status = validate_records(s, limits, live_records, initiative);
    if (result.status!=CampaignArchiveStatus::success) return result;
    const auto storage = s.timeline.agenda ? s.timeline.agenda->storage : ArchiveStorage::historical;
    const auto core_size = Persistence::encoded_size(s.campaign, limits, storage);
    if (!core_size) { result.status=CampaignArchiveStatus::core_rejected; return result; }
    auto& bytes=result.bytes;
    if (s.timeline.agenda) {
        const bool evolved = s.timeline.evolution.has_value();
        const bool temporal = s.timeline.temporal_version != 0;
        auto size = detail::archive_overhead(evolved, temporal) + *core_size +
            s.timeline.anchors.size() * detail::temporal_anchor_bytes;
        const auto* pending = live_records ? &live_records->pending_ : nullptr;
        const auto* terminal = live_records ? &live_records->terminal_ : nullptr;
        const auto charge = [&](const auto& records, std::size_t receipt) {
            for (const auto& record : records) size += detail::request_size(record.request) + receipt;
        };
        const auto receipt = detail::agenda_receipt_size(evolved);
        if (live_records) {
            charge(std::views::values(*pending), 0);
            charge(std::views::values(*terminal), receipt);
        } else {
            charge(s.timeline.pending, 0);
            charge(s.timeline.terminal, receipt);
        }
        const auto root_limit = std::min(limits.max_bytes, archive_ceilings(storage).root_bytes);
        if (extra_capacity && (size > root_limit || extra_capacity > root_limit - size)) {
            result.status=CampaignArchiveStatus::limit_exceeded;
            return result;
        }
        if (scratch) {
            if (scratch->capacity() >= size + extra_capacity) {
                bytes.swap(*scratch);
                bytes.clear();
            } else std::vector<std::uint8_t>().swap(*scratch);
        }
        // When comparing, encode the agenda into a byte comparator. Only the
        // header and structural SAVE frame need contiguous storage.
        const auto prefix = detail::archive_overhead(evolved, temporal) + *core_size;
        // SAVE4 needs an origins length and core length. SAVE5 already has the former.
        bytes.reserve(expected.empty() ? size + extra_capacity : prefix + 16);
        bytes.insert(bytes.end(), magic.begin(), magic.end());
        detail::append_agenda_header(bytes, s.timeline, *core_size,
            pending ? pending->size() : s.timeline.pending.size(),
            terminal ? terminal->size() : s.timeline.terminal.size(), initiative, adaptation);
        Persistence::append_validated(bytes, s.campaign);
        if (expected.empty()) {
            detail::append_agenda_tail(bytes, s.timeline, pending, terminal);
        } else {
            const auto tail = size - prefix;
            if (expected.size() != size + extra_capacity ||
                !detail::matches_agenda_tail(expected.last(tail + 4).first(tail), s.timeline, pending, terminal))
                result.status = CampaignArchiveStatus::core_rejected;
            bytes.resize(bytes.size() + 4); // slot for the final outer CRC
        }
        return result;
    }
    bytes.reserve(overhead+*core_size+record_size*s.timeline.records.size());
    bytes.insert(bytes.end(),magic.begin(),magic.end());
    const auto put=[&](auto v,unsigned width=8) { detail::append_integer(bytes,static_cast<std::uint64_t>(v),width); };
    put(s.campaign.format_version == save_format_version_v5 ? 3U
        : s.campaign.has_typed_profile() ? 2U : 1U,4);
    put(*core_size); put(s.timeline.now); put(s.timeline.records.size()); put(1); // tick policy 1: opaque uint64
    Persistence::append_validated(bytes, s.campaign);
    for (const auto& r:s.timeline.records) {
        put(r.action.id); put(r.action.due); put(r.action.parent); put(r.action.actor.value());
        for (auto v:detail::timed_operation(r.action.operation)) put(v);
        put(r.state); put(r.revision_before); put(r.revision_after); put(r.roll); put(r.rejection); put(r.has_roll);
    }
    put(detail::save_checksum(bytes),4);
    return result;
}
DecodedCampaignArchive CampaignPersistence::deserialize(std::span<const std::uint8_t> bytes,PersistenceLimits limits) {
    if (bytes.size() < 12 || (bytes[8] < 4 || bytes[8] > 7) || bytes[9] || bytes[10] || bytes[11])
        return decode(bytes, limits, nullptr);
    try {
        return decode(bytes, limits, nullptr);
    } catch (const std::bad_alloc&) {
        return {CampaignArchiveStatus::allocation_failure, {}};
    }
}
DecodedCampaignArchive CampaignPersistence::deserialize_typed(std::span<const std::uint8_t> bytes,
        const typed::Profile& profile, PersistenceLimits limits) {
    try {
        return decode(bytes, limits, &profile);
    } catch (const std::bad_alloc&) {
        return {CampaignArchiveStatus::allocation_failure,{}};
    }
}
DecodedCampaignArchive CampaignPersistence::decode(std::span<const std::uint8_t> bytes,PersistenceLimits limits,
                                                    const typed::Profile* profile, bool profiled,
                                                    std::span<const std::uint8_t>* personal,
                                                    Timeline* decoded_nodes, bool initiative) {
    if (bytes.size()>limits.max_bytes) return {CampaignArchiveStatus::limit_exceeded,{}};
    if (bytes.size()<overhead) return {CampaignArchiveStatus::invalid_size,{}};
    if (!std::equal(magic.begin(),magic.end(),bytes.begin())) return {CampaignArchiveStatus::invalid_magic,{}};
    std::size_t pos=8;
    const auto read=[&](unsigned width=8) { std::uint64_t v=0; for (unsigned i=0;i<width;++i) v|=static_cast<std::uint64_t>(bytes[pos++])<<(8*i); return v; };
    const auto version=read(4);
    const bool independent = version == detail::i7::vital_version;
    if ((independent && (!profiled || !personal || !profile || initiative)) ||
        (!independent && ((version >= detail::i6::time_version) != initiative ||
        (personal && (version < 14 || version > detail::i7::bond_version))))) return {CampaignArchiveStatus::unsupported_version, {}};
    const auto expanded = profiled && (version >= 12 && version <= detail::i7::vital_version) && profile &&
        profile->save_budget.storage == ArchiveStorage::autonomy;
    if ((version >= 4 && version <= 7) || expanded) {
        const auto storage = expanded ? ArchiveStorage::autonomy : ArchiveStorage::historical;
        if (profile && profile->save_budget.storage != storage)
            return {CampaignArchiveStatus::profile_incompatible, {}};
        const bool evolved = version >= 5;
        const bool temporal = version >= 6;
        pos = bytes.size() - 4;
        if (read(4) != detail::save_checksum(bytes.first(bytes.size() - 4)))
            return {CampaignArchiveStatus::checksum_mismatch, {}};
        DecodedCampaignArchive result{CampaignArchiveStatus::success, std::optional<CampaignArchiveSnapshot>{
            std::in_place}};
        auto& s = *result.snapshot;
        if (decoded_nodes) {
            s.timeline.development_charge = decoded_nodes->state_.development_charge;
            s.timeline.development_frozen = decoded_nodes->state_.development_frozen;
        }
        std::span<const std::uint8_t> core;
        const bool commitments = version == 7 || expanded;
        const auto organizations = static_cast<std::uint8_t>(expanded && !independent ? std::min<std::uint64_t>(2, version - 12) : 0);
        const bool production = !independent && version >= 15;
        const bool logistics = !independent && version >= 16;
        using enum detail::AgendaDecode;
        switch (detail::read_agenda(bytes, s.timeline, core, evolved, temporal, commitments, storage, limits, organizations, production, logistics,
            decoded_nodes ? &decoded_nodes->pending_ : nullptr,
            decoded_nodes ? &decoded_nodes->terminal_ : nullptr, initiative)) {
        case size: return {CampaignArchiveStatus::invalid_size, {}};
        case version: return {CampaignArchiveStatus::unsupported_version, {}};
        case limit: return {CampaignArchiveStatus::limit_exceeded, {}};
        case invalid: return {CampaignArchiveStatus::invalid_timeline, {}};
        case ok: break;
        }
        const auto& config = *s.timeline.agenda;
        if (!detail::within_limits(config.limits, limits)) return {CampaignArchiveStatus::limit_exceeded, {}};
        const auto core_limits = detail::agenda_core_limits(config, evolved, temporal);
        if (!core_limits || core.size() > core_limits->max_bytes)
            return {CampaignArchiveStatus::limit_exceeded, {}};
        if (core.size() < 12) return {CampaignArchiveStatus::core_rejected, {}};
        const auto format = core[8];
        if ((profile && format != (personal ? 12 : profile->admission ? 5 : 4)) ||
            (!profile && (format == 4 || format == 5)))
            return {CampaignArchiveStatus::profile_incompatible, {}};
        if (profile && (!detail::within_limits(config.limits, profile->save_budget.limits) ||
                        config.reserved_streams < profile->save_budget.reserved_streams))
            return {CampaignArchiveStatus::profile_incompatible, {}};
        std::optional<typed::Profile> configured;
        if (profile) {
            configured.emplace(*profile);
            configure_agenda_profile(*configured, config, evolved, temporal);
        }
        auto decoded = configured ? Persistence::deserialize_profiled(core, *configured, config.limits, storage, personal)
                                  : Persistence::deserialize(core, config.limits);
        if (decoded.status == PersistenceStatus::allocation_failure)
            return {CampaignArchiveStatus::allocation_failure, {}};
        if (personal && decoded.status == PersistenceStatus::checksum_mismatch)
            return {CampaignArchiveStatus::checksum_mismatch, {}};
        if (personal && decoded.status == PersistenceStatus::limit_exceeded)
            return {CampaignArchiveStatus::limit_exceeded, {}};
        if (decoded.status == PersistenceStatus::profile_incompatible || decoded.status == PersistenceStatus::profile_required)
            return {CampaignArchiveStatus::profile_incompatible, {}};
        if (decoded.status != PersistenceStatus::success) return {CampaignArchiveStatus::core_rejected, {}};
        s.campaign = std::move(*decoded.snapshot);
        const auto status = validate_records(s, limits, decoded_nodes, initiative);
        if (status != CampaignArchiveStatus::success) return {status, {}};
        return result;
    }
    if (version!=(profile ? (profile->admission ? 3U : 2U) : 1U))
        return {CampaignArchiveStatus::unsupported_version,{}};
    const auto core_size=read(), now=read(), count=read(), policy=read();
    if (policy!=1) return {CampaignArchiveStatus::unsupported_version,{}};
    if (profile && count) return {CampaignArchiveStatus::invalid_timeline,{}};
    if (!fits(core_size,count,limits)) return {CampaignArchiveStatus::limit_exceeded,{}};
    if (bytes.size()!=overhead+core_size+count*record_size) return {CampaignArchiveStatus::invalid_size,{}};
    pos=bytes.size()-4;
    if (read(4)!=detail::save_checksum(bytes.first(bytes.size()-4))) return {CampaignArchiveStatus::checksum_mismatch,{}};
    const auto core=bytes.subspan(header,static_cast<std::size_t>(core_size));
    auto decoded=profile ? Persistence::deserialize_typed(core,*profile,limits) : Persistence::deserialize(core,limits);
    if (decoded.status==PersistenceStatus::allocation_failure) return {CampaignArchiveStatus::allocation_failure,{}};
    if (decoded.status==PersistenceStatus::profile_incompatible || decoded.status==PersistenceStatus::profile_required)
        return {CampaignArchiveStatus::profile_incompatible,{}};
    if (decoded.status!=PersistenceStatus::success) return {CampaignArchiveStatus::core_rejected,{}};
    DecodedCampaignArchive result{CampaignArchiveStatus::success,std::optional<CampaignArchiveSnapshot>{std::in_place}};
    auto& s=*result.snapshot;
    s.campaign=std::move(*decoded.snapshot);
    s.timeline.now=now; s.timeline.records.reserve(static_cast<std::size_t>(count));
    pos=header+static_cast<std::size_t>(core_size);
    for (std::uint64_t i=0;i<count;++i) {
        TimedRecord r;
        r.action.id=read(); r.action.due=read(); r.action.parent=read(); r.action.actor=EntityId{read()};
        const auto tag=read(), a=read(), b=read(), c=read();
        if (!detail::read_timed_operation(r.action.operation, tag, a, b, c))
            return {CampaignArchiveStatus::invalid_timeline, {}};
        const auto state=read(); r.revision_before=read(); r.revision_after=read(); r.roll=read();
        const auto rejection=read(), has_roll=read();
        if (state>4 || rejection>static_cast<unsigned>(ActionRejection::invalid_operation) || has_roll>1)
            return {CampaignArchiveStatus::invalid_timeline,{}};
        r.state=static_cast<TimedState>(state); r.rejection=static_cast<ActionRejection>(rejection); r.has_roll=has_roll!=0;
        s.timeline.records.push_back(r);
    }
    const auto status=validate(s,limits);
    if(status!=CampaignArchiveStatus::success) return {status,{}};
    return result;
}
CampaignArchiveStatus CampaignPersistence::restore(const CampaignArchiveSnapshot& s,WorldState& w,RandomStreams& r,
                                                    Timeline& t,PersistenceLimits limits,const ContentCatalog* catalog) {
    try {
        return restore_checked(s,w,r,t,limits,catalog,nullptr);
    } catch (const std::bad_alloc&) {
        if (s.timeline.agenda) return CampaignArchiveStatus::allocation_failure;
        throw;
    }
}
CampaignArchiveStatus CampaignPersistence::restore_typed(const CampaignArchiveSnapshot& s,WorldState& w,RandomStreams& r,
        Timeline& t,const typed::Profile& profile,PersistenceLimits limits,const ContentCatalog* catalog) {
    try {
        return restore_checked(s,w,r,t,limits,catalog,&profile);
    } catch (const std::bad_alloc&) {
        return CampaignArchiveStatus::allocation_failure;
    }
}
CampaignArchiveStatus CampaignPersistence::restore_checked(const CampaignArchiveSnapshot& s,WorldState& w,RandomStreams& r,
        Timeline& t,PersistenceLimits limits,const ContentCatalog* catalog,const typed::Profile* profile,
        const typed::AdmissionCatalog* publication, Timeline* decoded_nodes, bool initiative) {
    if (t.advancing_) return CampaignArchiveStatus::invalid_timeline;
    if (s.timeline.independent_vital && !decoded_nodes) return CampaignArchiveStatus::profile_incompatible;
    if (!profile && (w.typed_profile_active() || s.campaign.has_typed_profile()))
        return CampaignArchiveStatus::profile_incompatible;
    const auto status = validate_records(s, limits, decoded_nodes, initiative);
    if (status != CampaignArchiveStatus::success) return status;
    Timeline empty;
    auto& timeline = decoded_nodes ? *decoded_nodes : empty;
    timeline.rebuild(s.timeline, decoded_nodes != nullptr);
    std::optional<typed::Profile> configured;
    std::optional<PersistenceLimits> legacy_guard;
    std::uint64_t stream_limit = UINT64_MAX;
    std::uint64_t text_bytes = 0;
    if (s.timeline.agenda) {
        const auto& config = *s.timeline.agenda;
        const bool evolved = s.timeline.evolution.has_value();
        const bool temporal = s.timeline.temporal_version != 0;
        stream_limit = config.reserved_streams;
        if (profile) {
            if (config.storage != profile->save_budget.storage ||
                !detail::within_limits(config.limits, profile->save_budget.limits) ||
                stream_limit < profile->save_budget.reserved_streams) return CampaignArchiveStatus::profile_incompatible;
            // Construct the copy in place. A checked-iterator STL can
            // allocate when moving a vector from a temporary profile.
            configured.emplace(*profile);
            configure_agenda_profile(*configured, config, evolved, temporal);
            profile = &*configured;
        } else {
            legacy_guard = detail::agenda_world_limits(config, evolved, temporal);
            for (const auto& binding : s.campaign.definitions) text_bytes += binding.definition_id.size();
            for (const auto& record : s.campaign.knowledge) text_bytes += record.fact.definition_id().size();
        }
    }
    const auto storage = s.timeline.agenda ? s.timeline.agenda->storage : ArchiveStorage::historical;
    const auto restored = Persistence::restore_checked(s.campaign, w, r, limits, catalog, profile, publication, storage);
    if (restored==PersistenceStatus::profile_incompatible || restored==PersistenceStatus::profile_required)
        return CampaignArchiveStatus::profile_incompatible;
    if (restored==PersistenceStatus::allocation_failure) return CampaignArchiveStatus::allocation_failure;
    if (restored!=PersistenceStatus::success) return CampaignArchiveStatus::core_rejected;
    w.agenda_limits_ = legacy_guard;
    w.agenda_text_bytes_ = text_bytes;
    r.stream_limit_ = stream_limit;
    t.swap(timeline);
    return CampaignArchiveStatus::success;
}
CampaignArchiveStatus CampaignPersistence::load(std::span<const std::uint8_t> bytes,WorldState& w,RandomStreams& r,
                                                 Timeline& t,PersistenceLimits limits,const ContentCatalog* catalog) {
    if (w.typed_profile_active()) return CampaignArchiveStatus::profile_incompatible;
    const auto decoded=deserialize(bytes,limits);
    return decoded.status==CampaignArchiveStatus::success ? restore(*decoded.snapshot,w,r,t,limits,catalog) : decoded.status;
}
CampaignArchiveStatus CampaignPersistence::load_typed(std::span<const std::uint8_t> bytes,WorldState& w,RandomStreams& r,
        Timeline& t,const typed::Profile& profile,PersistenceLimits limits,const ContentCatalog* catalog) {
    const auto decoded=deserialize_typed(bytes,profile,limits);
    return decoded.status==CampaignArchiveStatus::success ? restore_typed(*decoded.snapshot,w,r,t,profile,limits,catalog)
                                                            : decoded.status;
}
CampaignArchiveStatus CampaignPersistence::restore_typed(const CampaignArchiveSnapshot& s,WorldState& w,RandomStreams& r,
        Timeline& t,const typed::Profile& profile,const typed::AdmissionCatalog& publication,PersistenceLimits limits) {
    try {
        return restore_checked(s,w,r,t,limits,&publication.catalog,&profile,&publication);
    } catch (const std::bad_alloc&) {
        return CampaignArchiveStatus::allocation_failure;
    }
}
CampaignArchiveStatus CampaignPersistence::load_typed(std::span<const std::uint8_t> bytes,WorldState& w,RandomStreams& r,
        Timeline& t,const typed::Profile& profile,const typed::AdmissionCatalog& publication,PersistenceLimits limits) {
    const auto decoded=deserialize_typed(bytes,profile,limits);
    return decoded.status==CampaignArchiveStatus::success
        ? restore_typed(*decoded.snapshot,w,r,t,profile,publication,limits) : decoded.status;
}
} // namespace corerpg
