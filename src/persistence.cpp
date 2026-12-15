#include <corerpg/content_catalog.hpp>
#include <corerpg/persistence.hpp>
#include <corerpg/typed_state.hpp>

#include "persistence_internal.hpp"
#include "typed_persistence_internal.hpp"
#include "procedural_origin_internal.hpp"
#include "world_validation_internal.hpp"

#include <algorithm>
#include <new>
#include <limits>
#include <tuple>
#include <type_traits>
#include <utility>

namespace corerpg {
namespace {

struct SaveAccounting {
    std::uint64_t base_bytes;
    std::uint64_t streams;
};

// Calculate from the actual detached snapshot, never trust accounting carried
// by its shared typed state: public structural tables may have been edited.
std::optional<SaveAccounting> snapshot_accounting(
    const CampaignSnapshot& snapshot, const typed::SaveBudget& budget) noexcept {
    auto limits = budget.limits;
    if (budget.storage == ArchiveStorage::autonomy)
        limits.max_bytes = std::min(limits.max_bytes, archive_ceilings(ArchiveStorage::autonomy).root_bytes);
    const auto maximum = std::min(limits.max_bytes,
        static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max()));
    const auto legacy_overhead = detail::campaign_archive_overhead +
        (snapshot.format_version == save_format_version_v5 ? detail::save_v5_section_header_size
                                                          : detail::save_v4_section_header_size);
    const auto actual = static_cast<std::uint64_t>(snapshot.streams.size());
    const auto streams = std::max(actual, budget.reserved_streams);
    if (maximum < legacy_overhead || budget.reserved_agenda_bytes > maximum - legacy_overhead ||
        streams > limits.max_streams) return std::nullopt;
    const auto overhead = legacy_overhead + budget.reserved_agenda_bytes;
    const auto extra = streams - actual;
    if (extra > (maximum - overhead) / 16U) return std::nullopt;
    limits.max_bytes = maximum - overhead - extra * 16U;
    const auto base = detail::encoded_save_size(snapshot, limits);
    if (!base) return std::nullopt;
    return SaveAccounting{*base + overhead + extra * 16U, streams};
}

PersistenceStatus validate_snapshot_origins(const CampaignSnapshot& snapshot, const typed::detail::State& state,
                                            PersistenceLimits limits) {
    return typed::detail::validate_origins(state, limits.max_definition_bytes,
        snapshot.populations, snapshot.population_memberships, &snapshot,
        [](const void* input, EntityId id) -> std::string_view {
            const auto& definitions = static_cast<const CampaignSnapshot*>(input)->definitions;
            const auto binding = std::ranges::lower_bound(definitions, id, {}, &DefinitionBindingSnapshot::entity);
            return binding != definitions.end() && binding->entity == id ? binding->definition_id : std::string_view{};
        });
}

} // namespace

WorldState::WorldState(const CampaignSnapshot& snapshot, const ContentCatalog* catalog)
    : last_entity_id_{snapshot.last_entity_id}, revision_{snapshot.revision},
      containment_(snapshot.containment.size()), definitions_(0), relations_(snapshot.relations),
      populations_(snapshot.populations), population_memberships_(snapshot.population_memberships),
      knowledge_(snapshot.knowledge), typed_state_(snapshot.typed_), activation_blocked_(true) {
    for (std::size_t i = 0; i < snapshot.containment.size(); ++i) {
        containment_[i] = {snapshot.containment[i].entity, snapshot.containment[i].container};
    }
    definitions_.reserve(snapshot.definitions.size());
    for (const auto& binding : snapshot.definitions) {
        const auto& id = catalog->find_by_value(binding.definition_id)->id();
        definitions_.emplace_back(binding.entity, std::make_shared<const DefinitionId>(id));
    }
    // A caller-created snapshot may retain a mutable alias to a shared string.
    // Clone at the trust boundary so it cannot mutate the restored world's memory.
    for (auto& record : knowledge_) {
        if (!record.fact.definition) continue;
        const auto text = record.fact.definition_id();
        record.fact.definition = std::make_shared<const std::string>(text.data(), text.size());
    }
}

RandomStreams::RandomStreams(const CampaignSnapshot& snapshot)
    : master_seed_{snapshot.master_seed}, streams_{std::less<stream_id_type>{}} {
    for (const auto& stream : snapshot.streams) {
        streams_.emplace(stream.id, DeterministicRandom{stream.state});
    }
}

bool CampaignSnapshot::operator==(const CampaignSnapshot& other) const {
    const auto legacy_fields = [](const CampaignSnapshot& s) {
        return std::tie(s.format_version, s.rng_policy, s.last_entity_id, s.revision, s.master_seed,
                        s.containment, s.streams, s.definitions, s.relations, s.populations,
                        s.population_memberships, s.knowledge);
    };
    return legacy_fields(*this) == legacy_fields(other) &&
        (typed_ == other.typed_ || (typed_ && other.typed_ && typed_->same_wire_state(*other.typed_)));
}

CampaignSnapshot Persistence::capture(const WorldState& world, const RandomStreams& random) {
    CampaignSnapshot snapshot;
    snapshot.last_entity_id = world.last_entity_id_;
    snapshot.revision = world.revision_;
    snapshot.master_seed = random.master_seed_;
    if (!world.definitions_.empty() || !world.relations_.empty() || !world.populations_.empty() ||
        !world.population_memberships_.empty() ||
        (world.last_entity_id_ <= 1 && world.revision_ != world.last_entity_id_)) {
        snapshot.format_version = save_format_version_v2;
    }
    snapshot.definitions.reserve(world.definitions_.size());
    for (const auto& [entity, definition] : world.definitions_) {
        snapshot.definitions.emplace_back(entity, definition->value());
    }
    snapshot.relations = world.relations_;
    snapshot.populations = world.populations_;
    snapshot.population_memberships = world.population_memberships_;
    snapshot.knowledge = world.knowledge_;
    if (!snapshot.knowledge.empty()) snapshot.format_version = save_format_version_v3;
    snapshot.containment.reserve(world.containment_.size());
    for (const auto& [entity, container] : world.containment_) {
        snapshot.containment.push_back({entity, container});
    }
    snapshot.streams.reserve(random.streams_.size());
    for (const auto& [id, stream] : random.streams_) {
        snapshot.streams.push_back({id, stream.state()});
    }
    if (world.typed_profile_active()) {
        snapshot.format_version = world.typed_state_->profile.admission ? save_format_version_v5 : save_format_version_v4;
        snapshot.typed_ = world.typed_state_.share();
    }
    return snapshot;
}

std::optional<std::size_t> Persistence::encoded_size(const CampaignSnapshot& snapshot,
                                                     PersistenceLimits limits, ArchiveStorage storage) noexcept {
    const auto ceiling = archive_ceilings(storage);
    if (storage == ArchiveStorage::autonomy)
        limits.max_bytes = std::min(limits.max_bytes, ceiling.root_bytes);
    auto base = detail::encoded_save_size(snapshot, limits);
    if (!base || !snapshot.typed_) return base;
    if (snapshot.typed_->psychology) return std::nullopt;
    const auto typed_size = typed::detail::encoded_state_size(*snapshot.typed_);
    const auto maximum = std::min(limits.max_bytes,
        static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max()));
    const auto section_header = snapshot.typed_->profile.admission
        ? detail::save_v5_section_header_size : detail::save_v4_section_header_size;
    const auto procedural_size = typed::detail::procedural_size(*snapshot.typed_);
    if (typed_size > ceiling.typed_bytes || maximum - *base < section_header ||
        typed_size > maximum - *base - section_header ||
        procedural_size > ceiling.origin_bytes ||
        procedural_size > maximum - *base - section_header - typed_size) return std::nullopt;
    return *base + section_header + typed_size + procedural_size;
}

PersistenceStatus Persistence::validate(const CampaignSnapshot& snapshot,
                                        PersistenceLimits limits) {
    return validate_profiled(snapshot, limits, ArchiveStorage::historical);
}

PersistenceStatus Persistence::validate_profiled(const CampaignSnapshot& snapshot,
                                                  PersistenceLimits limits, ArchiveStorage storage) {
    if (snapshot.format_version != save_format_version &&
        snapshot.format_version != save_format_version_v2 &&
        snapshot.format_version != save_format_version_v3 &&
        snapshot.format_version != save_format_version_v4 &&
        snapshot.format_version != save_format_version_v5) {
        return PersistenceStatus::unsupported_version;
    }
    if (snapshot.typed_ && snapshot.typed_->psychology) return PersistenceStatus::profile_incompatible;
    if (snapshot.format_version >= save_format_version_v4 && !snapshot.has_typed_profile())
        return PersistenceStatus::unsupported_version;
    if (snapshot.typed_ && snapshot.format_version !=
        (snapshot.typed_->profile.admission ? save_format_version_v5 : save_format_version_v4))
        return PersistenceStatus::unexpected_fields;
    if (!snapshot.knowledge.empty() && snapshot.format_version < save_format_version_v3)
        return PersistenceStatus::unexpected_fields;
    if (snapshot.format_version == save_format_version &&
        (!snapshot.definitions.empty() || !snapshot.relations.empty() ||
         !snapshot.populations.empty() || !snapshot.population_memberships.empty())) {
        return PersistenceStatus::unexpected_fields;
    }
    if (snapshot.rng_policy != save_rng_policy) {
        return PersistenceStatus::unsupported_rng_policy;
    }
    if (!encoded_size(snapshot, limits, storage)) {
        return PersistenceStatus::limit_exceeded;
    }
    if (snapshot.typed_ && typed::detail::validate_complete(*snapshot.typed_, snapshot.last_entity_id)
            != typed::StateStatus::ok) return PersistenceStatus::invalid_typed_state;
    const auto structure = detail::validate_world_structure(snapshot);
    if (structure != PersistenceStatus::success || !snapshot.typed_) return structure;
    return validate_snapshot_origins(snapshot, *snapshot.typed_, limits);
}

SerializedSnapshot Persistence::serialize(const CampaignSnapshot& snapshot,
                                          PersistenceLimits limits) {
    return serialize_profiled(snapshot, limits, ArchiveStorage::historical);
}

SerializedSnapshot Persistence::serialize_profiled(const CampaignSnapshot& snapshot,
                                                    PersistenceLimits limits, ArchiveStorage storage) {
    const auto status = validate_profiled(snapshot, limits, storage);
    if (status != PersistenceStatus::success) {
        return {status};
    }
    std::vector<std::uint8_t> bytes(0);
    bytes.reserve(*encoded_size(snapshot, limits, storage));
    append_validated(bytes, snapshot);
    return {PersistenceStatus::success, std::move(bytes)};
}

void Persistence::append_validated(std::vector<std::uint8_t>& bytes, const CampaignSnapshot& snapshot) {
    const auto offset = bytes.size();
    bytes.insert(bytes.end(), detail::save_magic.begin(), detail::save_magic.end());
    detail::append_integer(bytes, snapshot.format_version, 4);
    detail::append_integer(bytes, snapshot.rng_policy, 4);
    detail::append_integer(bytes, snapshot.last_entity_id, 8);
    detail::append_integer(bytes, snapshot.revision, 8);
    detail::append_integer(bytes, snapshot.master_seed, 8);
    detail::append_integer(bytes, snapshot.containment.size(), 8);
    detail::append_integer(bytes, snapshot.streams.size(), 8);
    if (snapshot.format_version >= save_format_version_v2) {
        detail::append_integer(bytes, snapshot.definitions.size(), 8);
        detail::append_integer(bytes, snapshot.relations.size(), 8);
        detail::append_integer(bytes, snapshot.populations.size(), 8);
        detail::append_integer(bytes, snapshot.population_memberships.size(), 8);
    }
    if (snapshot.format_version >= save_format_version_v3)
        detail::append_integer(bytes, snapshot.knowledge.size(), 8);
    if (snapshot.typed_)
        detail::append_integer(bytes, typed::detail::encoded_state_size(*snapshot.typed_), 8);
    if (snapshot.format_version == save_format_version_v5)
        detail::append_integer(bytes, typed::detail::procedural_size(*snapshot.typed_), 8);
    for (const auto& link : snapshot.containment) {
        detail::append_integer(bytes, link.entity.value(), 8);
        detail::append_integer(bytes, link.container.value(), 8);
    }
    for (const auto& stream : snapshot.streams) {
        detail::append_integer(bytes, stream.id, 8);
        detail::append_integer(bytes, stream.state, 8);
    }
    if (snapshot.format_version >= save_format_version_v2) {
        for (const auto& binding : snapshot.definitions) {
            detail::append_integer(bytes, binding.entity.value(), 8);
            detail::append_integer(bytes, binding.definition_id.size(), 4);
            for (const auto character : binding.definition_id) {
                bytes.push_back(static_cast<std::uint8_t>(character));
            }
        }
        for (const auto& edge : snapshot.relations) {
            detail::append_integer(bytes, edge.source.value(), 8);
            detail::append_integer(bytes, edge.kind.value(), 8);
            detail::append_integer(bytes, edge.target.value(), 8);
        }
        for (const auto& population : snapshot.populations) {
            detail::append_integer(bytes, population.group.value(), 8);
            detail::append_integer(bytes, population.total, 8);
            detail::append_integer(bytes, population.latent, 8);
        }
        for (const auto& member : snapshot.population_memberships) {
            detail::append_integer(bytes, member.entity.value(), 8);
            detail::append_integer(bytes, member.population.value(), 8);
        }
    }
    for (const auto& record : snapshot.knowledge) {
        const auto& fact = record.fact;
        detail::append_integer(bytes, record.observer.value(), 8);
        detail::append_integer(bytes, fact.key.subject.value(), 8);
        detail::append_integer(bytes, static_cast<std::uint8_t>(fact.key.kind), 1);
        detail::append_integer(bytes, fact.key.relation_kind.value(), 8);
        detail::append_integer(bytes, fact.key.target.value(), 8);
        detail::append_integer(bytes, fact.present ? 1 : 0, 1);
        detail::append_integer(bytes, fact.reference.value(), 8);
        detail::append_integer(bytes, fact.total, 8);
        detail::append_integer(bytes, fact.latent, 8);
        const auto text = fact.definition_id();
        detail::append_integer(bytes, text.size(), 4);
        for (const auto character : text) bytes.push_back(static_cast<std::uint8_t>(character));
    }
    if (snapshot.typed_) typed::detail::append_state(bytes, *snapshot.typed_);
    if (snapshot.format_version == save_format_version_v5) typed::detail::append_origins(bytes, *snapshot.typed_);
    const auto checksum = detail::save_checksum(std::span<const std::uint8_t>{bytes}.subspan(offset));
    detail::append_integer(bytes, checksum, 4);
}

DecodedSnapshot Persistence::deserialize(std::span<const std::uint8_t> bytes,
                                         PersistenceLimits limits) {
    return decode<false>(bytes, limits, nullptr);
}

DecodedSnapshot Persistence::deserialize_typed(std::span<const std::uint8_t> bytes,
                                               const typed::Profile& profile, PersistenceLimits limits) {
    return deserialize_profiled(bytes, profile, limits, ArchiveStorage::historical);
}

DecodedSnapshot Persistence::deserialize_profiled(std::span<const std::uint8_t> bytes,
    const typed::Profile& profile, PersistenceLimits limits, ArchiveStorage storage,
    std::span<const std::uint8_t>* personal) {
    if (profile.save_budget.storage != storage) return {PersistenceStatus::profile_incompatible, {}};
    try {
        return decode<true>(bytes, limits, &profile, storage, personal);
    } catch (const std::bad_alloc&) {
        return {PersistenceStatus::allocation_failure, {}};
    }
}

template<bool typed_save>
DecodedSnapshot Persistence::decode(std::span<const std::uint8_t> bytes, PersistenceLimits limits,
                                     const typed::Profile* profile, ArchiveStorage storage,
                                     std::span<const std::uint8_t>* personal) {
    const auto ceiling = archive_ceilings(storage);
    if (storage == ArchiveStorage::autonomy) limits.max_bytes = std::min(limits.max_bytes, ceiling.root_bytes);
    if (bytes.size() > limits.max_bytes) {
        return {PersistenceStatus::limit_exceeded, std::nullopt};
    }
    if (bytes.size() < detail::save_minimum_size) {
        return {PersistenceStatus::invalid_size, std::nullopt};
    }
    if (!std::equal(detail::save_magic.begin(), detail::save_magic.end(), bytes.begin())) {
        return {PersistenceStatus::invalid_magic, std::nullopt};
    }
    // Reads are bounded by the header check and then by the exact record counts.
    std::size_t position = detail::save_magic.size();
    const auto read = [&](unsigned width) {
        std::uint64_t value = 0;
        for (unsigned i = 0; i < width; ++i) {
            value |= static_cast<std::uint64_t>(bytes[position++]) << (8U * i);
        }
        return value;
    };
    auto version = static_cast<std::uint32_t>(read(4));
    if (personal) {
        if (version != 12 || storage != ArchiveStorage::autonomy || !profile)
            return {PersistenceStatus::unsupported_version, {}};
        version = profile->admission ? save_format_version_v5 : save_format_version_v4;
    }
    if constexpr (typed_save) {
        if (version != (profile->admission ? save_format_version_v5 : save_format_version_v4)) {
            if (version == save_format_version_v4 || version == save_format_version_v5)
                return {PersistenceStatus::profile_incompatible, {}};
            return {version >= save_format_version && version <= save_format_version_v3
                        ? PersistenceStatus::profile_required : PersistenceStatus::unsupported_version, {}};
        }
    } else {
        if (version < save_format_version || version > save_format_version_v3) {
            return {PersistenceStatus::unsupported_version, {}};
        }
    }
    const bool extended = version >= save_format_version_v2;
    const bool with_knowledge = version >= save_format_version_v3;
    const bool procedural = version == save_format_version_v5;
    const auto header_size = with_knowledge ? detail::save_v3_header_size
        : extended ? detail::save_v2_header_size : detail::save_header_size;
    const auto body_start = header_size + (procedural || personal ? detail::save_v5_section_header_size
        : typed_save ? detail::save_v4_section_header_size : 0U);
    if (bytes.size() < body_start + 4) {
        return {PersistenceStatus::invalid_size, std::nullopt};
    }
    const auto rng_policy = static_cast<std::uint32_t>(read(4));
    if (rng_policy != save_rng_policy) {
        return {PersistenceStatus::unsupported_rng_policy, std::nullopt};
    }
    const auto last = read(8);
    const auto revision = read(8);
    const auto master_seed = read(8);
    const auto link_count = read(8);
    const auto stream_count = read(8);
    const auto definition_count = extended ? read(8) : 0;
    const auto relation_count = extended ? read(8) : 0;
    const auto population_count = extended ? read(8) : 0;
    const auto membership_count = extended ? read(8) : 0;
    const auto knowledge_count = with_knowledge ? read(8) : 0;
    std::size_t typed_size = 0;
    std::size_t procedural_size = 0;
    if constexpr (typed_save) {
        const auto section = read(8);
        if (section > ceiling.typed_bytes) return {PersistenceStatus::limit_exceeded, {}};
        if (section < typed::detail::typed_header_size || section > bytes.size() - body_start - 4)
            return {PersistenceStatus::invalid_size, {}};
        typed_size = static_cast<std::size_t>(section);
        if (procedural || personal) {
            const auto origins = read(8);
            if (origins > ceiling.origin_bytes) return {PersistenceStatus::limit_exceeded, {}};
            if (bool(origins) != procedural || origins > bytes.size() - body_start - 4 - typed_size)
                return {PersistenceStatus::invalid_size, {}};
            procedural_size = static_cast<std::size_t>(origins);
        }
    }
    auto expected_size =
        extended ? detail::save_v2_minimum_size_for(link_count, stream_count, definition_count,
                                                    relation_count, population_count,
                                                    membership_count, limits)
                 : detail::save_size(link_count, stream_count, limits);
    if (with_knowledge)
        expected_size = detail::save_v3_minimum_size_for(link_count, stream_count, definition_count,
            relation_count, population_count, membership_count, knowledge_count, limits);
    if (!expected_size) {
        return {PersistenceStatus::limit_exceeded, std::nullopt};
    }
    if ((!extended && *expected_size != bytes.size()) ||
        *expected_size > bytes.size() - (body_start - header_size) - typed_size - procedural_size) {
        return {PersistenceStatus::invalid_size, std::nullopt};
    }
    position = bytes.size() - 4U;
    const auto checksum = static_cast<std::uint32_t>(read(4));
    if (checksum != detail::save_checksum(bytes.first(bytes.size() - 4U))) {
        return {PersistenceStatus::checksum_mismatch, std::nullopt};
    }

    // Preflight variable-length records and their exact suffix without allocation.
    const auto body_end = bytes.size() - 4U - typed_size - procedural_size;
    if (extended) {
        const auto tail = static_cast<std::size_t>(24U * relation_count + 24U * population_count +
                                                   16U * membership_count);
        position = body_start +
                   static_cast<std::size_t>(16U * (link_count + stream_count));
        for (std::uint64_t i = 0; i < definition_count; ++i) {
            if (position > body_end || body_end - position < 12U) {
                return {PersistenceStatus::invalid_size, std::nullopt};
            }
            static_cast<void>(read(8));
            const auto length = read(4);
            if (length > limits.max_definition_bytes) {
                return {PersistenceStatus::limit_exceeded, std::nullopt};
            }
            if (length > body_end - position) {
                return {PersistenceStatus::invalid_size, std::nullopt};
            }
            const std::string_view text{reinterpret_cast<const char*>(bytes.data() + position),
                                        static_cast<std::size_t>(length)};
            if (!DefinitionId::is_valid_text(text)) {
                return {PersistenceStatus::invalid_definition, std::nullopt};
            }
            position += static_cast<std::size_t>(length);
        }
        if (position > body_end || tail > body_end - position) {
            return {PersistenceStatus::invalid_size, std::nullopt};
        }
        position += tail;
        for (std::uint64_t i = 0; i < knowledge_count; ++i) {
            if (body_end - position < detail::knowledge_record_size)
                return {PersistenceStatus::invalid_size, std::nullopt};
            position += 33; // observer, subject, kind, relation kind, target
            if (read(1) > 1) return {PersistenceStatus::invalid_knowledge, std::nullopt};
            position += 24; // reference, total, latent
            const auto length = read(4);
            if (length > limits.max_definition_bytes)
                return {PersistenceStatus::limit_exceeded, std::nullopt};
            if (length > body_end - position)
                return {PersistenceStatus::invalid_size, std::nullopt};
            if (length != 0 && !DefinitionId::is_valid_text(std::string_view{
                reinterpret_cast<const char*>(bytes.data() + position), static_cast<std::size_t>(length)}))
                return {PersistenceStatus::invalid_knowledge, std::nullopt};
            position += static_cast<std::size_t>(length);
        }
        if (position != body_end) return {PersistenceStatus::invalid_size, std::nullopt};
    }

    DecodedSnapshot result{PersistenceStatus::success, std::optional<CampaignSnapshot>{std::in_place}};
    auto& snapshot = *result.snapshot;
    std::shared_ptr<typed::detail::State> decoded_state;
    std::span<const std::uint8_t> personal_section;
    if constexpr (typed_save) {
        auto typed_section = bytes.subspan(body_end, typed_size);
        if (personal) {
            constexpr std::size_t length_bytes = 8, minimum_personal_bytes = 40;
            if (typed_section.size() < length_bytes + minimum_personal_bytes)
                return {PersistenceStatus::invalid_size, {}};
            position = body_end;
            const auto core_length = read(length_bytes);
            if (core_length > typed_section.size() - length_bytes - minimum_personal_bytes)
                return {PersistenceStatus::invalid_size, {}};
            personal_section = typed_section.subspan(length_bytes + core_length);
            typed_section = typed_section.subspan(length_bytes, core_length);
        }
        auto decoded = typed::detail::decode_state(typed_section, last, *profile);
        if (decoded.status != PersistenceStatus::success) return {decoded.status, {}};
        decoded_state = std::move(decoded.state);
        if (procedural) {
            const auto status = typed::detail::decode_origins(bytes.subspan(body_end + typed_size, procedural_size),
                                                            *decoded_state, limits);
            if (status != PersistenceStatus::success) return {status, {}};
        }
    }
    snapshot.format_version = version;
    snapshot.last_entity_id = last;
    snapshot.revision = revision;
    snapshot.master_seed = master_seed;
    if (link_count > snapshot.containment.max_size() ||
        stream_count > snapshot.streams.max_size() ||
        definition_count > snapshot.definitions.max_size() ||
        relation_count > snapshot.relations.max_size() ||
        population_count > snapshot.populations.max_size() ||
        membership_count > snapshot.population_memberships.max_size() ||
        knowledge_count > snapshot.knowledge.max_size()) {
        return {PersistenceStatus::limit_exceeded, std::nullopt};
    }
    snapshot.containment.reserve(static_cast<std::size_t>(link_count));
    snapshot.streams.reserve(static_cast<std::size_t>(stream_count));
    snapshot.definitions.reserve(static_cast<std::size_t>(definition_count));
    snapshot.relations.reserve(static_cast<std::size_t>(relation_count));
    snapshot.populations.reserve(static_cast<std::size_t>(population_count));
    snapshot.population_memberships.reserve(static_cast<std::size_t>(membership_count));
    snapshot.knowledge.reserve(static_cast<std::size_t>(knowledge_count));
    position = body_start;
    for (std::uint64_t i = 0; i < link_count; ++i) {
        const auto entity = read(8);
        const auto container = read(8);
        snapshot.containment.push_back({EntityId{entity}, EntityId{container}});
    }
    for (std::uint64_t i = 0; i < stream_count; ++i) {
        const auto id = read(8);
        const auto state = read(8);
        snapshot.streams.push_back({id, state});
    }
    for (std::uint64_t i = 0; i < definition_count; ++i) {
        const EntityId entity{read(8)};
        const auto length = static_cast<std::size_t>(read(4));
        snapshot.definitions.emplace_back(
            entity,
            std::string_view{reinterpret_cast<const char*>(bytes.data() + position), length});
        position += length;
    }
    for (std::uint64_t i = 0; i < relation_count; ++i) {
        const EntityId source{read(8)};
        const RelationKind kind{read(8)};
        const EntityId target{read(8)};
        snapshot.relations.push_back({source, kind, target});
    }
    for (std::uint64_t i = 0; i < population_count; ++i) {
        const EntityId group{read(8)};
        const auto total = read(8);
        const auto latent = read(8);
        snapshot.populations.push_back({group, total, latent});
    }
    for (std::uint64_t i = 0; i < membership_count; ++i) {
        const EntityId entity{read(8)};
        const EntityId population{read(8)};
        snapshot.population_memberships.push_back({entity, population});
    }
    for (std::uint64_t i = 0; i < knowledge_count; ++i) {
        KnowledgeRecord record;
        record.observer = EntityId{read(8)};
        auto& fact = record.fact;
        fact.key.subject = EntityId{read(8)};
        fact.key.kind = static_cast<FactKind>(read(1));
        fact.key.relation_kind = RelationKind{read(8)};
        fact.key.target = EntityId{read(8)};
        fact.present = read(1) != 0;
        fact.reference = EntityId{read(8)};
        fact.total = read(8);
        fact.latent = read(8);
        const auto length = static_cast<std::size_t>(read(4));
        if (length != 0) fact.definition = std::make_shared<const std::string>(
            reinterpret_cast<const char*>(bytes.data() + position), length);
        position += length;
        snapshot.knowledge.push_back(std::move(record));
    }
    if constexpr (typed_save) {
        // Prepare the accounting while the state is still exclusively owned.
        // Deserialize remains governed by its explicit limits, even when the
        // owner's runtime budget is smaller. Restore will enforce that budget.
        if (const auto accounting = snapshot_accounting(snapshot, profile->save_budget)) {
            decoded_state->save_base_bytes = accounting->base_bytes;
            decoded_state->accounted_streams = accounting->streams;
        }
        snapshot.typed_ = std::move(decoded_state);
    }
    // The wire preflight has checked the section sizes, ordering of fields and
    // version policy. Check decoded world invariants without sizing it again.
    const auto status = detail::validate_world_structure(snapshot);
    if (status != PersistenceStatus::success) {
        return {status, std::nullopt};
    }
    if (procedural) {
        const auto origins = validate_snapshot_origins(snapshot, *snapshot.typed_, limits);
        if (origins != PersistenceStatus::success) return {origins, {}};
    }
    if (personal) *personal = personal_section;
    return result;
}

PersistenceStatus Persistence::restore(const CampaignSnapshot& snapshot, WorldState& world,
                                       RandomStreams& random, PersistenceLimits limits,
                                       const ContentCatalog* catalog) {
    if (world.agenda_limits_) return PersistenceStatus::profile_incompatible;
    return restore_checked(snapshot, world, random, limits, catalog, nullptr);
}

PersistenceStatus Persistence::restore_checked(const CampaignSnapshot& snapshot, WorldState& world,
                                               RandomStreams& random, PersistenceLimits limits,
                                               const ContentCatalog* catalog, const typed::Profile* profile,
                                               const typed::AdmissionCatalog* publication, ArchiveStorage storage) {
    if (profile && profile->save_budget.storage != storage) return PersistenceStatus::profile_incompatible;
    if (profile == nullptr) {
        if (world.typed_profile_active() || snapshot.has_typed_profile())
            return PersistenceStatus::profile_required;
    } else {
        const auto same_callbacks = [profile](const typed::Profile& bound) noexcept {
            return bound.validator == profile->validator && bound.composite_validator == profile->composite_validator &&
                bound.bootstrap_dependencies == profile->bootstrap_dependencies &&
                typed::detail::same_admission_callbacks(bound.admission, profile->admission);
        };
        if (!snapshot.typed_ || (world.activation_blocked_ && !world.typed_state_) ||
            !typed::detail::same_profile(*snapshot.typed_, *profile) ||
            (profile->admission && (!publication || !typed::detail::catalog_matches(*profile->admission, *publication))) ||
            (!profile->admission && publication) ||
            (world.typed_state_ && (!typed::detail::same_profile(*world.typed_state_, *profile) ||
                                   !same_callbacks(world.typed_state_->profile)))) {
            return PersistenceStatus::profile_incompatible;
        }
    }
    const auto status = validate_profiled(snapshot, limits, storage);
    if (status != PersistenceStatus::success) {
        return status;
    }

    if (!snapshot.definitions.empty() && catalog == nullptr) {
        return PersistenceStatus::catalog_required;
    }
    for (const auto& binding : snapshot.definitions) {
        if (catalog->find_by_value(binding.definition_id) == nullptr) {
            return PersistenceStatus::definition_not_found;
        }
    }
    for (const auto& record : snapshot.knowledge) {
        if (!record.fact.definition) continue;
        if (catalog == nullptr) return PersistenceStatus::catalog_required;
        if (catalog->find_by_value(record.fact.definition_id()) == nullptr)
            return PersistenceStatus::definition_not_found;
    }
    WorldState replacement_world{snapshot, catalog};
    RandomStreams replacement_random{snapshot};
    if (profile != nullptr) {
        // Recompute accounting even if the capture retains a typed state.
        const auto accounting = snapshot_accounting(snapshot, profile->save_budget);
        if (!accounting) return PersistenceStatus::limit_exceeded;
        const auto& bound = *replacement_world.typed_state_;
        const bool indexed = profile->dependency_projection && profile->dependency_projection->use_reverse_index;
        std::shared_ptr<typed::detail::State> configured;
        if (bound.profile.validator != profile->validator ||
            bound.profile.composite_validator != profile->composite_validator ||
            bound.profile.bootstrap_dependencies != profile->bootstrap_dependencies ||
            (bound.profile.dependency_projection && bound.profile.dependency_projection->use_reverse_index != indexed) ||
            !typed::detail::same_admission_callbacks(bound.profile.admission, profile->admission) ||
            bound.profile.save_budget != profile->save_budget ||
            bound.save_base_bytes != accounting->base_bytes ||
            bound.accounted_streams != accounting->streams) {
            configured = std::make_shared<typed::detail::State>(bound);
            configured->profile.validator = profile->validator;
            configured->profile.composite_validator = profile->composite_validator;
            configured->profile.bootstrap_dependencies = profile->bootstrap_dependencies;
            configured->profile.admission = profile->admission;
            configured->profile.save_budget = profile->save_budget;
            if (configured->profile.dependency_projection)
                configured->profile.dependency_projection->use_reverse_index = indexed;
            configured->save_base_bytes = accounting->base_bytes;
            configured->accounted_streams = accounting->streams;
            configured->reverse_dependencies.reset();
            replacement_world.typed_state_.publish(configured);
        }
        if (!typed::detail::fits_save_budget(*replacement_world.typed_state_))
            return PersistenceStatus::limit_exceeded;
        const auto domain = replacement_world.typed_state_->domain_bootstrap(
            typed::ValidationPhase::restore, replacement_world);
        if (domain == typed::StateStatus::allocation_failure) return PersistenceStatus::allocation_failure;
        if (domain != typed::StateStatus::ok) return PersistenceStatus::invalid_typed_state;
        if (publication) {
            const auto& candidate = *replacement_world.typed_state_;
            try {
                for (const auto& origin : candidate.origins->records) {
                    if (!typed::detail::definition_allowed(*profile->admission, *publication, origin->key.pack(),
                            *replacement_world.definition_of(origin->entity)))
                        return PersistenceStatus::profile_incompatible;
                    if (const auto group = replacement_world.population_origin(origin->entity)) {
                        const auto* group_origin = candidate.origins->find(*group);
                        if (!typed::detail::population_group_allowed(*profile->admission, *publication,
                                origin->key.pack(), group_origin ? &group_origin->key.pack() : nullptr,
                                replacement_world.definition_of(*group)))
                            return PersistenceStatus::profile_incompatible;
                    }
                }
            } catch (const std::bad_alloc&) {
                return PersistenceStatus::allocation_failure;
            } catch (...) {
                return PersistenceStatus::invalid_typed_state;
            }
            const auto admission = candidate.domain_admission_snapshot(typed::AdmissionPhase::restore, replacement_world);
            if (admission == typed::StateStatus::allocation_failure) return PersistenceStatus::allocation_failure;
            if (admission != typed::StateStatus::ok) return PersistenceStatus::invalid_typed_state;
        }
        if (indexed) {
            try {
                if (!configured) configured = std::make_shared<typed::detail::State>(*replacement_world.typed_state_);
                configured->rebuild_dependency_index();
                replacement_world.typed_state_.publish(std::move(configured));
            } catch (const std::bad_alloc&) {
                // The validated capture is still usable with its original index
                // or with the complete walk if it has no index.
            }
        }
    }

    // Nothing below can allocate or throw, including MSVC checked-iterator builds.
    static_assert(noexcept(world.containment_.swap(replacement_world.containment_)));
    static_assert(noexcept(random.streams_.swap(replacement_random.streams_)));
    static_assert(std::is_nothrow_swappable_v<std::uint64_t>);
    world.swap_state(replacement_world);
    std::swap(random.master_seed_, replacement_random.master_seed_);
    random.streams_.swap(replacement_random.streams_);
    return PersistenceStatus::success;
}

PersistenceStatus Persistence::load(std::span<const std::uint8_t> bytes, WorldState& world,
                                    RandomStreams& random, PersistenceLimits limits,
                                    const ContentCatalog* catalog) {
    if (world.typed_profile_active()) return PersistenceStatus::profile_required;
    const auto decoded = deserialize(bytes, limits);
    return decoded.status == PersistenceStatus::success
               ? restore(*decoded.snapshot, world, random, limits, catalog)
               : decoded.status;
}

} // namespace corerpg
