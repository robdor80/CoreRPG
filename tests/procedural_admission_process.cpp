#include "fixtures/procedural_admission_fixture.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>

int main(int argc, char* argv[]) {
    using namespace admission_fixture;
    if (argc != 3) return 1;
    const std::string_view operation = argv[1];
    const std::filesystem::path path{argv[2]};
    Fixture run;
    if (operation == "write") {
        if (run.bootstrap().status != StateStatus::ok) return 2;
        const auto result = run.save();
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
    if (CampaignPersistence::load_typed(original, run.world, run.rng, run.timeline, run.profile, run.trusted())
        != CampaignArchiveStatus::success) return 5;
    const std::array scope{person_id};
    const auto replay = TypedState::admit(run.world, run.request(run.batch, person_id, scope), run.trusted());
    if (replay.status != StateStatus::ok || replay.admitted().size() != 2 || run.world.revision() != 6) return 6;
    return run.save().bytes == original ? 0 : 7;
}
