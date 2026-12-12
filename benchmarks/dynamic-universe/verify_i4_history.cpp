#include <corerpg/campaign_persistence.hpp>
#include <corerpg/history.hpp>
#include <corerpg/content_json/content_catalog_loader.hpp>

#include <array>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

namespace {
using namespace corerpg;

void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

std::vector<std::uint8_t> read(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    require(input.good(), "reading fixture");
    return {std::istreambuf_iterator<char>{input}, {}};
}

void emit(const std::filesystem::path& path, std::size_t entities, std::uint64_t tick,
          const std::vector<std::uint8_t>& canonical) {
    std::cout << path.filename().string() << ' ' << entities << ' ' << tick << ' ' << canonical.size() << ' ';
    constexpr auto hex = "0123456789abcdef";
    for (auto byte : HistoryPersistence::hash(canonical)) std::cout << hex[byte >> 4] << hex[byte & 15];
    std::cout << '\n';
}

void host(const std::filesystem::path& path) {
    const auto bytes = read(path);
    auto decoded = CampaignPersistence::deserialize(bytes);
    require(decoded.status == CampaignArchiveStatus::success && decoded.snapshot.has_value(), "decoding F04");
    require(decoded.snapshot->timeline.records.empty() && !decoded.snapshot->timeline.agenda, "empty F04 agenda");
    require(CampaignPersistence::serialize(*decoded.snapshot).bytes == bytes, "F04 detached roundtrip");
    WorldState world;
    RandomStreams rng{91};
    Timeline time;
    const auto before = CampaignPersistence::serialize(CampaignPersistence::capture(world, rng, time));
    const auto restored = CampaignPersistence::restore(*decoded.snapshot, world, rng, time);
    require(restored == CampaignArchiveStatus::core_rejected, "F04 restore without its catalog");
    require(CampaignPersistence::serialize(CampaignPersistence::capture(world, rng, time)).bytes == before.bytes,
            "F04 rejection preserves destinations");
    emit(path, decoded.snapshot->campaign.last_entity_id, decoded.snapshot->timeline.now, bytes);
}

void nimroel(const std::filesystem::path& path, const ContentCatalog& catalog) {
    const auto bytes = read(path);
    auto decoded = Persistence::deserialize(bytes);
    require(decoded.status == PersistenceStatus::success && decoded.snapshot.has_value(), "decoding Nimroel SAVE");
    require(Persistence::serialize(*decoded.snapshot).bytes == bytes, "Nimroel detached roundtrip");
    WorldState world;
    RandomStreams rng{0};
    require(Persistence::restore(*decoded.snapshot, world, rng, {}, &catalog) == PersistenceStatus::success, "restoring Nimroel SAVE");
    const auto restored = Persistence::serialize(Persistence::capture(world, rng));
    require(restored.status == PersistenceStatus::success, "capturing restored Nimroel SAVE");
    emit(path, world.entity_count(), 0, restored.bytes);
}
}

int main(int argc, char** argv) {
    if (argc != 5) return 2;
    try {
        host(argv[1]);
        host(argv[2]);
        const std::array pack{std::filesystem::path{argv[4]}};
        const auto catalog = content_json::load_content_catalog(pack);
        require(catalog.succeeded(), "loading the pinned Nimroel catalog");
        nimroel(argv[3], *catalog.catalog());
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
