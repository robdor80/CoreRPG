#include "fixtures/composite_campaign_fixture.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>

namespace {
using namespace composite_fixture;

bool write(const std::filesystem::path& path, const std::vector<std::uint8_t>& data) {
    if (data.empty()) return false;
    std::ofstream file{path, std::ios::binary | std::ios::trunc};
    file.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    file.close();
    return static_cast<bool>(file);
}

std::vector<std::uint8_t> read(const std::filesystem::path& path) {
    std::ifstream file{path, std::ios::binary};
    return {std::istreambuf_iterator<char>{file}, {}};
}
} // namespace

int main(int argc, char* argv[]) {
    if (argc != 4) return 1;
    const std::string_view operation = argv[1];
    const bool repair = std::string_view{argv[2]} == "repair";
    if (!repair && std::string_view{argv[2]} != "energy") return 1;
    const std::filesystem::path path{argv[3]};
    auto final = path;
    final += ".continued";
    const auto config = profile(repair);
    WorldState world;
    RandomStreams rng{123};
    Timeline time;
    if (operation == "write") {
        if (!activate(world, rng, time, config) || build(world, config, repair).status != StateStatus::ok)
            return 2;
        if (!write(path, bytes(world, rng, time)) || !continue_campaign(world, config, repair)) return 3;
        (void)rng.stream(71).next();
        return write(final, bytes(world, rng, time)) ? 0 : 4;
    }
    if (operation != "read") return 1;
    const auto original = read(path);
    if (CampaignPersistence::load_typed(original, world, rng, time, config) != CampaignArchiveStatus::success ||
        original != bytes(world, rng, time) || time.now() != 42 || !time.records().empty()) return 5;
    if (!continue_campaign(world, config, repair)) return 6;
    (void)rng.stream(71).next();
    return read(final) == bytes(world, rng, time) ? 0 : 7;
}
