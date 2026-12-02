#include <corerpg/procedural.hpp>

#include <corerpg/history.hpp>

#include <algorithm>
#include <functional>
#include <new>
#include <type_traits>

namespace corerpg {
namespace {

constexpr char seed_domain[] = "CRPG-PROC-SEED-V1";
constexpr char capability_domain[] = "CRPG-PROC-CAP-V1";

bool valid_path(std::string_view text, std::size_t limit, bool allow_slash) noexcept {
    if (text.empty() || text.size() > limit) {
        return false;
    }

    bool at_start = true;
    for (const char byte : text) {
        const bool alphanumeric = (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9');
        if (alphanumeric || (!at_start && (byte == '-' || byte == '_' || byte == '.'))) {
            at_start = false;
        } else if (allow_slash && !at_start && byte == '/') {
            at_start = true;
        } else {
            return false;
        }
    }
    return !at_start;
}

// Both callers provide buffers sized by the validated framing.
struct Encoder {
    std::span<std::uint8_t> out;
    std::size_t size{};

    void integer(std::uint64_t value, unsigned width) noexcept {
        for (unsigned index = 0; index < width; ++index) {
            out[size++] = static_cast<std::uint8_t>(value >> (index * 8));
        }
    }

    void bytes(auto value) noexcept {
        std::copy(value.begin(), value.end(), out.data() + size);
        size += value.size();
    }

    void text(std::string_view value) noexcept {
        integer(value.size(), 4);
        bytes(value);
    }
};

using Status = ProceduralStatus;

const auto& descriptor_id(const CapabilityDescriptor& descriptor) { return descriptor.id; }
const auto& descriptor_id(const RecipeDescriptor& descriptor) { return descriptor.ref.id(); }
auto descriptor_version(const CapabilityDescriptor& descriptor) { return descriptor.version; }
auto descriptor_version(const RecipeDescriptor& descriptor) { return descriptor.ref.version(); }

bool allows_dependency(const CapabilityDescriptor& source, const CapabilityDescriptor& target) {
    return source.mode == CapabilityMode::disabled || target.mode == CapabilityMode::enabled;
}

bool allows_dependency(const RecipeDescriptor&, const RecipeDescriptor&) { return true; }

constexpr std::size_t text_size(std::string_view value) noexcept { return 4 + value.size(); }

bool add_within(std::size_t& total, std::size_t amount, std::size_t limit) noexcept {
    if (amount > limit - total) {
        return false;
    }
    total += amount;
    return true;
}

template<class Descriptor, class DescriptorSize>
Status preflight(std::span<const Descriptor> input, std::size_t per_node, std::size_t max_edges,
                 std::size_t& edges, std::size_t max_bytes, std::size_t& bytes,
                 DescriptorSize descriptor_size) noexcept {
    for (const auto& descriptor : input) {
        const auto id = descriptor_id(descriptor).definition().value();
        if (id.empty()) {
            return Status::invalid_identity;
        }
        if (descriptor_version(descriptor) == 0) {
            return Status::invalid_version;
        }
        if (descriptor.dependencies.size() > per_node ||
            !add_within(edges, descriptor.dependencies.size(), max_edges)) {
            return Status::limit_exceeded;
        }
        if constexpr (std::is_same_v<Descriptor, CapabilityDescriptor>) {
            switch (descriptor.mode) {
            case CapabilityMode::disabled:
                if (!descriptor.depth.empty()) {
                    return Status::invalid_depth;
                }
                break;
            case CapabilityMode::enabled:
                if (!valid_path(descriptor.depth, 64, false)) {
                    return Status::invalid_depth;
                }
                break;
            default:
                return Status::invalid_mode;
            }
        }
        if (!add_within(bytes, descriptor_size(descriptor), max_bytes)) {
            return Status::limit_exceeded;
        }
        for (const auto& dependency : descriptor.dependencies) {
            const auto target = dependency.id.definition().value();
            if (target.empty()) {
                return Status::invalid_identity;
            }
            if (dependency.version == 0) {
                return Status::invalid_version;
            }
            if (!add_within(bytes, text_size(target) + 4, max_bytes)) {
                return Status::limit_exceeded;
            }
        }
    }
    return Status::success;
}

template<class Descriptor>
void append_canonical(std::vector<Descriptor>& canonical, const Descriptor& source) {
    auto& target = [&]() -> Descriptor& {
        if constexpr (std::is_same_v<Descriptor, CapabilityDescriptor>) {
            return canonical.emplace_back(source.id, source.version, source.mode, source.depth,
                                          source.policy_fingerprint);
        } else {
            return canonical.emplace_back(source.ref);
        }
    }();

    using Dependency = typename decltype(source.dependencies)::value_type;
    constexpr auto max_dependencies = std::is_same_v<Descriptor, CapabilityDescriptor>
        ? CapabilityManifest::max_dependencies_per_capability
        : RecipeManifest::max_dependencies_per_recipe;
    std::array<const Dependency*, max_dependencies> sorted{};
    const auto dependencies = std::span{sorted}.first(source.dependencies.size());
    std::ranges::transform(source.dependencies, dependencies.begin(), [](const auto& dependency) {
        return &dependency;
    });
    std::ranges::sort(dependencies, {}, [](const Dependency* dependency) -> const auto& {
        return dependency->id;
    });
    target.dependencies.reserve(dependencies.size());
    for (const auto* dependency : dependencies) {
        target.dependencies.push_back(*dependency);
    }
}

template<class Descriptor>
Status validate_graph(std::span<const Descriptor> input, std::size_t edge_count,
                      std::vector<Descriptor>& canonical, std::vector<std::size_t>& order) {
    const auto count = input.size();
    // Explicit size constructors keep debug iterator bookkeeping inside the
    // builders' recoverable allocation boundary on MSVC.
    std::vector<const Descriptor*> sorted(0);
    sorted.reserve(count);
    for (const auto& descriptor : input) {
        sorted.push_back(&descriptor);
    }
    const auto id_of = [](const Descriptor* descriptor) -> const auto& {
        return descriptor_id(*descriptor);
    };
    std::ranges::sort(sorted, {}, id_of);
    if (std::ranges::adjacent_find(sorted, {}, id_of) != sorted.end()) {
        return Status::duplicate_id;
    }

    struct Edge {
        std::size_t dependent;
        std::size_t next;
    };
    // Adjacency lists run from each dependency to its dependents.
    const auto no_edge = edge_count;
    std::vector<std::size_t> first_edge(count, no_edge);
    std::vector<Edge> edges(0);
    edges.reserve(edge_count);
    std::vector<std::size_t> outstanding(count);
    std::vector<std::size_t> seen_by(count, count);
    for (std::size_t source = 0; source < count; ++source) {
        const auto& descriptor = *sorted[source];
        outstanding[source] = descriptor.dependencies.size();
        auto compatibility = Status::success;
        for (const auto& dependency : descriptor.dependencies) {
            const auto found = std::ranges::lower_bound(sorted, dependency.id, {}, id_of);
            if (found == sorted.end() || id_of(*found) != dependency.id) {
                return Status::missing_dependency;
            }
            const auto target = static_cast<std::size_t>(found - sorted.begin());
            if (seen_by[target] == source) {
                return Status::duplicate_dependency;
            }
            seen_by[target] = source;
            edges.push_back({source, first_edge[target]});
            first_edge[target] = edges.size() - 1;
            if (compatibility == Status::success) {
                if (descriptor_version(**found) != dependency.version) {
                    compatibility = Status::incompatible_version;
                } else if (!allows_dependency(descriptor, **found)) {
                    compatibility = Status::disabled_dependency;
                }
            }
        }
        // Duplicates are invalid by ID even if the required versions differ.
        if (compatibility != Status::success) {
            return compatibility;
        }
    }

    std::vector<std::size_t> ready(0);
    ready.reserve(count);
    constexpr std::greater<> by_lowest_id;
    for (std::size_t node = 0; node < count; ++node) {
        if (outstanding[node] == 0) {
            ready.push_back(node);
        }
    }
    std::ranges::make_heap(ready, by_lowest_id);
    order.reserve(count);
    while (!ready.empty()) {
        std::ranges::pop_heap(ready, by_lowest_id);
        const auto node = ready.back();
        ready.pop_back();
        order.push_back(node);
        for (auto edge = first_edge[node]; edge != no_edge; edge = edges[edge].next) {
            const auto dependent = edges[edge].dependent;
            if (--outstanding[dependent] == 0) {
                ready.push_back(dependent);
                std::ranges::push_heap(ready, by_lowest_id);
            }
        }
    }
    if (order.size() != count) {
        return Status::cycle;
    }

    canonical.reserve(count);
    for (const auto* descriptor : sorted) {
        append_canonical(canonical, *descriptor);
    }
    return Status::success;
}

} // namespace

std::optional<ProceduralKey> ProceduralKey::parse(std::string_view pack, std::string_view region,
    std::string_view entity_class, std::string_view local_key) {
    if (!is_valid_text(pack, region, entity_class, local_key)) return std::nullopt;
    // Keep checked-iterator string proxy allocations inside a throwing constructor.
    const ProceduralKey key{pack, region, entity_class, local_key};
    return key;
}

bool ProceduralKey::is_valid_text(std::string_view pack, std::string_view region,
    std::string_view entity_class, std::string_view local_key) noexcept {
    return pack.size() <= 64 && PackId::is_valid_text(pack) && valid_path(region, 128, true) &&
        valid_path(entity_class, 64, false) && valid_path(local_key, 128, true);
}

std::optional<RecipeRef> RecipeRef::make(const RecipeId& id, std::uint32_t version,
    ProceduralFingerprint recipe, ProceduralFingerprint catalog) {
    if (version == 0 || id.definition().value().empty()) {
        return std::nullopt;
    }
    return RecipeRef{id, version, recipe, catalog};
}

std::optional<SeedPolicy::Derivation> SeedPolicy::derive_v1(std::uint64_t master_seed,
    const ProceduralKey& key, std::uint32_t recipe_version, std::string_view purpose) noexcept {
    if (recipe_version == 0 || !valid_path(purpose, 128, true) || key.pack().value().empty() ||
        key.region().empty() || key.entity_class().empty() || key.local_key().empty()) {
        return std::nullopt;
    }

    Derivation result;
    Encoder encoder{result.bytes_};
    encoder.bytes(std::string_view(seed_domain, sizeof(seed_domain)));
    encoder.integer(master_seed, 8);
    encoder.text(key.pack().value());
    encoder.text(key.region());
    encoder.text(key.entity_class());
    encoder.text(key.local_key());
    encoder.integer(recipe_version, 4);
    encoder.text(purpose);
    result.size_ = encoder.size;
    result.digest_ = HistoryPersistence::hash(result.encoding());
    for (unsigned index = 0; index < 8; ++index) {
        result.seed_ |= std::uint64_t{result.digest_[index]} << (index * 8);
    }
    return result;
}

ProceduralResult<CapabilityManifest> CapabilityManifest::build(std::uint32_t version,
    std::span<const CapabilityDescriptor> input) {
    if (version != contract_version) {
        return {Status::unsupported_version, nullptr};
    }
    if (input.size() > max_capabilities) {
        return {Status::limit_exceeded, nullptr};
    }
    std::size_t edges = 0;
    std::size_t bytes = sizeof(capability_domain) + 8;
    const auto status = preflight(input, max_dependencies_per_capability, max_edges, edges,
        max_encoded_bytes, bytes, [](const CapabilityDescriptor& value) {
            return text_size(value.id.definition().value()) + 4 + 1 + text_size(value.depth) + 32 + 4;
        });
    if (status != Status::success) {
        return {status, nullptr};
    }

    try {
        auto result = std::unique_ptr<CapabilityManifest>(new CapabilityManifest);
        const auto graph = validate_graph(input, edges, result->descriptors_, result->order_);
        if (graph != Status::success) {
            return {graph, nullptr};
        }
        result->bytes_.resize(bytes);
        Encoder encoder{result->bytes_};
        encoder.bytes(std::string_view(capability_domain, sizeof(capability_domain)));
        encoder.integer(version, 4);
        encoder.integer(result->descriptors_.size(), 4);
        for (const auto& descriptor : result->descriptors_) {
            encoder.text(descriptor.id.definition().value());
            encoder.integer(descriptor.version, 4);
            encoder.integer(static_cast<std::uint8_t>(descriptor.mode), 1);
            encoder.text(descriptor.depth);
            encoder.bytes(std::span{descriptor.policy_fingerprint});
            encoder.integer(descriptor.dependencies.size(), 4);
            for (const auto& dependency : descriptor.dependencies) {
                encoder.text(dependency.id.definition().value());
                encoder.integer(dependency.version, 4);
            }
        }
        result->fingerprint_ = HistoryPersistence::hash(result->bytes_);
        return {Status::success, std::move(result)};
    } catch (const std::bad_alloc&) {
        return {Status::allocation_failure, nullptr};
    }
}

ProceduralResult<RecipeManifest> RecipeManifest::build(ProceduralFingerprint catalog,
    std::span<const RecipeDescriptor> input) {
    if (input.size() > max_recipes) {
        return {Status::limit_exceeded, nullptr};
    }
    std::size_t edges = 0;
    std::size_t bytes = 0;
    // Measure the descriptor fields (length-prefixed IDs, u32 scalars and fixed fingerprints).
    // Only the budget is used here. Recipe payloads have no I1 wire format.
    const auto status = preflight(input, max_dependencies_per_recipe, max_edges, edges,
        max_descriptor_bytes, bytes, [](const RecipeDescriptor& value) {
            return text_size(value.ref.id().definition().value()) + 4 + 32 + 32 + 4;
        });
    if (status != Status::success) {
        return {status, nullptr};
    }
    for (const auto& descriptor : input) {
        if (descriptor.ref.catalog_fingerprint() != catalog) {
            return {Status::incompatible_catalog, nullptr};
        }
    }

    try {
        auto result = std::unique_ptr<RecipeManifest>(new RecipeManifest);
        result->catalog_ = catalog;
        const auto graph = validate_graph(input, edges, result->descriptors_, result->order_);
        if (graph != Status::success) {
            return {graph, nullptr};
        }
        return {Status::success, std::move(result)};
    } catch (const std::bad_alloc&) {
        return {Status::allocation_failure, nullptr};
    }
}

} // namespace corerpg
