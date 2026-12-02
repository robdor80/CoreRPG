#include "fixtures/procedural_reserves_fixture.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>

int main(int argc, char* argv[]) {
    using namespace admission_fixture;
    if (argc != 3) return 1;
    const std::string_view operation = argv[1];
    const std::filesystem::path path{argv[2]};
    ReserveFixture run;
    if (operation == "write") {
        if (run.bootstrap().status != StateStatus::ok) return 2;
        const auto result = run.core.save();
        if (result.status != CampaignArchiveStatus::success) return 3;
        std::ofstream output{path, std::ios::binary | std::ios::trunc};
        output.write(reinterpret_cast<const char*>(result.bytes.data()),
                     static_cast<std::streamsize>(result.bytes.size()));
        output.close();
        return output ? 0 : 4;
    }
    if (operation != "read") return 1;
    std::ifstream input{path, std::ios::binary};
    const std::vector<std::uint8_t> original{std::istreambuf_iterator<char>{input}, {}};
    if (run.load(original) != CampaignArchiveStatus::success) return 5;
    const std::array scope{first_member};
    const auto replay = TypedState::admit(run.core.world,
        run.core.request(run.batch, first_member, scope), run.core.trusted());
    if (replay.status != StateStatus::ok || replay.admitted().size() != 3 ||
        run.core.world.revision() != 10 ||
        run.core.world.population_of(reserve_group) != PopulationRecord{reserve_group, 50, 48} ||
        run.core.world.population_origin(second_member) != reserve_group) return 6;
    return run.core.save().bytes == original ? 0 : 7;
}
