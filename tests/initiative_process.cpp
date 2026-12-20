#include "fixtures/initiative_active.hpp"

#include <filesystem>

namespace {
using namespace initiative_fixture;

bool save_file(const std::filesystem::path& path, const Bytes& bytes) {
    if (bytes.empty()) return false;
    std::ofstream output{path, std::ios::binary};
    output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    return bool(output);
}

Bytes read_file(const std::filesystem::path& path) {
    std::ifstream input{path, std::ios::binary};
    return Bytes(std::istreambuf_iterator<char>{input}, {});
}

bool run_to(Campaign& campaign, std::span<const unsigned> sizes, bool observe) {
    std::size_t sample{};
    for (;;) {
        const auto batch = sizes[sample++ % sizes.size()];
        const auto result = campaign.advance(25, {batch, 64, 64, batch});
        if (observe)
            for (U id = 1; id <= campaign.last_agenda_id(); ++id)
                if (campaign.project(outsider, id)) return false;
        if (!result.more) return result.status == completed;
        if (result.status != action_limit || result.reached_tick > 25) return false;
    }
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 3) return 1;
    const auto policy = project_policy();
    const auto catalog = two_sessions();
    const std::filesystem::path base{argv[2]};
    const auto snapshot = base / "pending.crpg";
    const auto final = base / "final.crpg";
    Campaign campaign;
    if (std::string_view{argv[1]} == "write") {
        std::filesystem::create_directories(base);
        if (!pending_search(campaign, policy, catalog) || !save_file(snapshot, campaign.serialize_once()))
            return 2;
        if (!run_to(campaign, std::array{64u}, false)) return 3;
        return save_file(final, campaign.serialize_once()) ? 0 : 4;
    }
    const auto pending = read_file(snapshot);
    const auto expected = read_file(final);
    if (pending.empty() || expected.empty()) return 5;
    for (const auto& sizes : std::array{std::array{1u,1u,1u}, std::array{7u,7u,7u},
            std::array{64u,64u,64u}, std::array{7u,1u,64u}}) {
        if (campaign.restore_initiative(pending, inventory_profile(), policy, catalog,
                branch, config().limits) != ok || campaign.serialize_once() != pending) return 6;
        if (!run_to(campaign, sizes, true) || campaign.serialize_once() != expected) return 7;
    }
    return 0;
}
