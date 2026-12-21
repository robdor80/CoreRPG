#include "fixtures/adaptation.hpp"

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

bool run_to(Campaign& campaign, std::span<const unsigned> sizes, bool observe, U horizon) {
    std::size_t sample{};
    for (;;) {
        const auto batch = sizes[sample++ % sizes.size()];
        const auto result = campaign.advance(horizon, {batch, 64, 64, batch});
        if (observe) {
            if (campaign.social_proposals(outsider).total ||
                campaign.recall(outsider, buyer) || campaign.social_view(outsider, buyer)) return false;
            for (U id = 1; id <= campaign.last_agenda_id(); ++id)
                if (campaign.project(outsider, id)) return false;
        }
        if (!result.more) return result.status == completed;
        if (result.status != action_limit || result.reached_tick > horizon) return false;
    }
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 3) return 1;
    const auto policy = project_policy();
    const auto catalog = two_sessions();
    const auto social_policy = coexistence_policy();
    const auto social_catalog = coexistence_catalog();
    const std::filesystem::path base{argv[2]};
    const auto snapshot = base / "pending.crpg";
    const auto final = base / "final.crpg";
    Campaign campaign;
    using adaptation_fixture::Case;
    const auto study = adaptation_fixture::study_policy(true);
    if (std::string_view{argv[1]} == "write") {
        std::filesystem::create_directories(base);
        Campaign live;
        if (!adaptation_fixture::study_start(live, study, 2) || !run_to(live, std::array{64u}, false, 12) ||
            !save_file(base / "trial-cut", live.serialize_once()) || !run_to(live, std::array{64u}, false, 44) ||
            !save_file(base / "trial-end", live.serialize_once())) return 17;
    } else {
        const auto cut = read_file(base / "trial-cut");
        Campaign copy;
        if (copy.restore_adaptation(cut, inventory_profile(), study, adaptation_fixture::study_catalog(),
                branch, adaptation_fixture::pack, 1, config().limits) != ok || copy.capture().serialize() != cut ||
            !run_to(copy, std::array{7u, 1u, 64u}, true, 44) ||
            copy.serialize_once() != read_file(base / "trial-end")) return 18;
    }
    for (auto test : {Case::after, Case::temporary, Case::shift, Case::uncovered}) {
        const auto p = adaptation_fixture::workshop_policy(test);
        const auto path = base / ("recovery-" + std::to_string(static_cast<unsigned>(test)));
        if (std::string_view{argv[1]} == "write") {
            std::filesystem::create_directories(path);
            Campaign live;
            if (!adaptation_fixture::start(live, p, test) || !run_to(live, std::array{64u}, false, 9) ||
                !save_file(path / "cut", live.serialize_once()) || !run_to(live, std::array{64u}, false, 51) ||
                !save_file(path / "end", live.serialize_once())) return 15;
        } else {
            const auto cut = read_file(path / "cut");
            Campaign copy;
            if (copy.restore_adaptation(cut, inventory_profile(), p, catalog, branch, adaptation_fixture::pack,
                    test >= Case::shift ? 4 : 1, config().limits) != ok || copy.capture().serialize() != cut ||
                !run_to(copy, std::array{1u, 7u, 64u}, true, 51) ||
                copy.serialize_once() != read_file(path / "end")) return 16;
        }
    }
    if (std::string_view{argv[1]} == "write") {
        std::filesystem::create_directories(base);
        if (!pending_search(campaign, policy, catalog) || !save_file(snapshot, campaign.serialize_once()))
            return 2;
        if (!run_to(campaign, std::array{64u}, false, 25)) return 3;
        if (!save_file(final, campaign.serialize_once())) return 4;
        Campaign communal;
        if (!coexistence_start(communal, social_policy, social_catalog) ||
            !save_file(base / "coexistence-start.crpg", communal.serialize_once())) return 8;
        if (!run_to(communal, std::array{64u}, false, 60)) return 9;
        return save_file(base / "coexistence-final.crpg", communal.serialize_once()) ? 0 : 10;
    }
    const auto pending = read_file(snapshot);
    const auto expected = read_file(final);
    const auto communal_start = read_file(base / "coexistence-start.crpg");
    const auto communal_final = read_file(base / "coexistence-final.crpg");
    if (pending.empty() || expected.empty() || communal_start.empty() || communal_final.empty()) return 5;
    for (const auto& sizes : std::array{std::array{1u,1u,1u}, std::array{7u,7u,7u},
            std::array{64u,64u,64u}, std::array{7u,1u,64u}}) {
        if (campaign.restore_initiative(pending, inventory_profile(), policy, catalog,
                branch, config().limits) != ok || campaign.serialize_once() != pending) return 6;
        const auto pause = campaign.advance(25, {64, 64, 64, 0});
        if (pause.status != action_limit || !pause.more || pause.decisions || pause.reached_tick >= 25) return 13;
        const auto suspended = campaign.capture().serialize();
        if (suspended.empty() || campaign.restore_initiative(suspended, inventory_profile(), policy, catalog,
                branch, config().limits) != ok || campaign.serialize_once() != suspended) return 14;
        if (!run_to(campaign, sizes, true, 25) || campaign.serialize_once() != expected) return 7;
        if (campaign.restore_initiative(communal_start, inventory_profile(), social_policy, social_catalog,
                branch, config().limits) != ok || campaign.serialize_once() != communal_start) return 11;
        if (!run_to(campaign, sizes, true, 60) || campaign.serialize_once() != communal_final) return 12;
    }
    return 0;
}
