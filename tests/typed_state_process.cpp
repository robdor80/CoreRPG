#include "fixtures/typed_campaign_fixture.hpp"
#include "fixtures/typed_v4_golden.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string_view>

int main(int argc, char* argv[]) {
    using namespace typed_fixture;
    if (argc != 3) return 1;
    const std::string_view operation = argv[1];
    const std::filesystem::path path = argv[2];
    const auto profile = golden_profile();
    WorldState world;
    RandomStreams random{42};
    Timeline timeline;
    if (operation == "write") {
        if (!build_golden(world, random, timeline, profile)) return 2;
        const auto archive = CampaignPersistence::serialize(CampaignPersistence::capture(world, random, timeline));
        if (archive.status != CampaignArchiveStatus::success || !std::ranges::equal(archive.bytes, golden_v4)) return 3;
        std::ofstream file(path, std::ios::binary | std::ios::trunc);
        file.write(reinterpret_cast<const char*>(archive.bytes.data()), static_cast<std::streamsize>(archive.bytes.size()));
        file.close();
        return file ? 0 : 4;
    }
    if (operation != "read") return 1;
    std::ifstream file(path, std::ios::binary);
    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>{file}, {}};
    if (!std::ranges::equal(bytes, golden_v4)) return 5;
    if (CampaignPersistence::load_typed(bytes, world, random, timeline, profile) != CampaignArchiveStatus::success ||
        timeline.now() != 42 || world.entity_count() != 2 || random.master_seed() != 42) return 6;
    const auto canonical = CampaignPersistence::serialize(CampaignPersistence::capture(world, random, timeline));
    if (canonical.status != CampaignArchiveStatus::success || canonical.bytes != bytes) return 7;
    const std::array effects{Effect{actor, SetProperty{PropertyId{"powered"}, scalar(BooleanValue{false})}}};
    if (TypedState::apply(world, transaction(world, profile, effects)).status != StateStatus::ok ||
        world.revision() != 4) return 8;
    return 0;
}
