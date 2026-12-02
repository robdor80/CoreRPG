#pragma once

#include <corerpg/definition_id.hpp>
#include <corerpg/pack_id.hpp>

#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace corerpg {

using ProceduralFingerprint = std::array<std::uint8_t, 32>;

class ProceduralKey final {
public:
    [[nodiscard]] static bool is_valid_text(std::string_view pack, std::string_view region,
        std::string_view entity_class, std::string_view local_key) noexcept;
    [[nodiscard]] static std::optional<ProceduralKey> parse(std::string_view pack,
        std::string_view region, std::string_view entity_class, std::string_view local_key);

    ProceduralKey(const ProceduralKey&) = default;
    ProceduralKey(ProceduralKey&&) = default;
    ProceduralKey& operator=(ProceduralKey&&) = default;
    ProceduralKey& operator=(const ProceduralKey& other) {
        static_assert(std::is_nothrow_move_assignable_v<ProceduralKey>);
        if (this != &other) {
            auto copy = other;
            *this = std::move(copy);
        }
        return *this;
    }

    [[nodiscard]] const PackId& pack() const noexcept { return pack_; }
    [[nodiscard]] std::string_view region() const noexcept { return region_; }
    [[nodiscard]] std::string_view entity_class() const noexcept { return entity_class_; }
    [[nodiscard]] std::string_view local_key() const noexcept { return local_key_; }

    // All stored text is ASCII. Member order is the canonical tuple order.
    auto operator<=>(const ProceduralKey&) const noexcept = default;

private:
    ProceduralKey(std::string_view pack, std::string_view region, std::string_view entity_class,
                  std::string_view local_key)
        : pack_{pack}, region_{region}, entity_class_{entity_class}, local_key_{local_key} {}

    PackId pack_;
    std::string region_;
    std::string entity_class_;
    std::string local_key_;
};

enum class ProceduralIdKind { capability, recipe };

template<ProceduralIdKind Kind>
class ProceduralId final {
public:
    [[nodiscard]] static std::optional<ProceduralId> parse(std::string_view text) {
        if (text.size() > 256 || text.find(':') > 64 || !DefinitionId::is_valid_text(text)) {
            return std::nullopt;
        }
        auto id = DefinitionId::parse(text);
        return ProceduralId{std::move(*id)};
    }

    ProceduralId(const ProceduralId&) = default;
    ProceduralId(ProceduralId&&) = default;
    ProceduralId& operator=(ProceduralId&&) = default;
    ProceduralId& operator=(const ProceduralId& other) {
        // Copy the entire legacy identity before replacing any of its strings.
        static_assert(std::is_nothrow_move_assignable_v<DefinitionId>);
        if (this != &other) {
            auto copy = other.id_;
            id_ = std::move(copy);
        }
        return *this;
    }

    [[nodiscard]] const DefinitionId& definition() const noexcept { return id_; }
    auto operator<=>(const ProceduralId&) const noexcept = default;

private:
    explicit ProceduralId(DefinitionId id) : id_{std::move(id)} {}
    DefinitionId id_;
};

using CapabilityId = ProceduralId<ProceduralIdKind::capability>;
using RecipeId = ProceduralId<ProceduralIdKind::recipe>;

class RecipeRef final {
public:
    [[nodiscard]] static std::optional<RecipeRef> make(const RecipeId& id, std::uint32_t version,
        ProceduralFingerprint recipe, ProceduralFingerprint catalog);

    [[nodiscard]] const RecipeId& id() const noexcept { return id_; }
    [[nodiscard]] std::uint32_t version() const noexcept { return version_; }
    [[nodiscard]] const ProceduralFingerprint& recipe_fingerprint() const noexcept { return recipe_; }
    [[nodiscard]] const ProceduralFingerprint& catalog_fingerprint() const noexcept { return catalog_; }
    auto operator<=>(const RecipeRef&) const noexcept = default;

private:
    RecipeRef(const RecipeId& id, std::uint32_t version, ProceduralFingerprint recipe,
              ProceduralFingerprint catalog)
        : id_{id}, version_{version}, recipe_{recipe}, catalog_{catalog} {}

    // Copy assignment stages the ID first. The remaining fields assign without throwing.
    RecipeId id_;
    std::uint32_t version_;
    ProceduralFingerprint recipe_;
    ProceduralFingerprint catalog_;
};

class SeedPolicy final {
public:
    static constexpr std::uint32_t version = 1;

    class Derivation final {
    public:
        [[nodiscard]] std::span<const std::uint8_t> encoding() const noexcept {
            return std::span{bytes_}.first(size_);
        }
        [[nodiscard]] const ProceduralFingerprint& digest() const noexcept { return digest_; }
        [[nodiscard]] std::uint64_t seed() const noexcept { return seed_; }

    private:
        friend class SeedPolicy;
        Derivation() = default;
        static constexpr std::size_t max_encoding_size =
            sizeof("CRPG-PROC-SEED-V1") + 8 + 5 * 4 + 4 + 64 + 128 + 64 + 128 + 128;
        std::array<std::uint8_t, max_encoding_size> bytes_{};
        std::size_t size_{};
        ProceduralFingerprint digest_{};
        std::uint64_t seed_{};
    };

    [[nodiscard]] static std::optional<Derivation> derive_v1(std::uint64_t master_seed,
        const ProceduralKey& key, std::uint32_t recipe_version, std::string_view purpose) noexcept;
};

enum class CapabilityMode : std::uint8_t { disabled = 0, enabled = 1 };

template<class Id>
struct ProceduralDependency {
    Id id;
    std::uint32_t version;
    bool operator==(const ProceduralDependency&) const = default;
};

struct CapabilityDescriptor {
    CapabilityId id;
    std::uint32_t version;
    CapabilityMode mode;
    std::string depth;
    ProceduralFingerprint policy_fingerprint;
    std::vector<ProceduralDependency<CapabilityId>> dependencies =
        std::vector<ProceduralDependency<CapabilityId>>({});
    bool operator==(const CapabilityDescriptor&) const = default;
};

struct RecipeDescriptor {
    RecipeRef ref;
    std::vector<ProceduralDependency<RecipeId>> dependencies =
        std::vector<ProceduralDependency<RecipeId>>({});
    bool operator==(const RecipeDescriptor&) const = default;
};

enum class ProceduralStatus {
    success,
    unsupported_version,
    invalid_identity,
    invalid_version,
    invalid_mode,
    invalid_depth,
    incompatible_catalog,
    limit_exceeded,
    duplicate_id,
    duplicate_dependency,
    missing_dependency,
    incompatible_version,
    disabled_dependency,
    cycle,
    allocation_failure
};

template<class Manifest>
struct ProceduralResult {
    ProceduralStatus status;
    std::unique_ptr<const Manifest> manifest;
};

class CapabilityManifest final {
public:
    // Validated manifests are owned and transferred through ProceduralResult.
    CapabilityManifest(const CapabilityManifest&) = delete;
    CapabilityManifest& operator=(const CapabilityManifest&) = delete;

    static constexpr std::uint32_t contract_version = 1;
    static constexpr std::size_t max_capabilities = 256;
    static constexpr std::size_t max_dependencies_per_capability = 64;
    static constexpr std::size_t max_edges = 4096;
    static constexpr std::size_t max_encoded_bytes = 2 * 1024 * 1024;

    /// Descriptors and dependencies are copied in ID order after validation.
    [[nodiscard]] static ProceduralResult<CapabilityManifest> build(std::uint32_t version,
        std::span<const CapabilityDescriptor> descriptors);

    [[nodiscard]] std::span<const CapabilityDescriptor> descriptors() const noexcept { return descriptors_; }
    /// Indices into descriptors(), in dependency-first order with ties resolved by ID.
    [[nodiscard]] std::span<const std::size_t> topological_order() const noexcept { return order_; }
    [[nodiscard]] std::span<const std::uint8_t> encoding() const noexcept { return bytes_; }
    [[nodiscard]] const ProceduralFingerprint& fingerprint() const noexcept { return fingerprint_; }

private:
    CapabilityManifest() : descriptors_({}), order_(0), bytes_(0) {}
    std::vector<CapabilityDescriptor> descriptors_;
    std::vector<std::size_t> order_;
    std::vector<std::uint8_t> bytes_;
    ProceduralFingerprint fingerprint_{};
};

class RecipeManifest final {
public:
    // Validated manifests are owned and transferred through ProceduralResult.
    RecipeManifest(const RecipeManifest&) = delete;
    RecipeManifest& operator=(const RecipeManifest&) = delete;

    static constexpr std::size_t max_recipes = 4096;
    static constexpr std::size_t max_dependencies_per_recipe = 64;
    static constexpr std::size_t max_edges = 16384;
    static constexpr std::size_t max_descriptor_bytes = 8 * 1024 * 1024;

    /// All refs must pin catalog. Descriptors and dependencies are returned in ID order.
    [[nodiscard]] static ProceduralResult<RecipeManifest> build(ProceduralFingerprint catalog,
        std::span<const RecipeDescriptor> descriptors);

    [[nodiscard]] const ProceduralFingerprint& catalog_fingerprint() const noexcept { return catalog_; }
    [[nodiscard]] std::span<const RecipeDescriptor> descriptors() const noexcept { return descriptors_; }
    /// Indices into descriptors(), in dependency-first order with ties resolved by ID.
    [[nodiscard]] std::span<const std::size_t> topological_order() const noexcept { return order_; }

private:
    RecipeManifest() : descriptors_({}), order_(0) {}
    ProceduralFingerprint catalog_{};
    std::vector<RecipeDescriptor> descriptors_;
    std::vector<std::size_t> order_;
};

} // namespace corerpg
