#include "fixtures/procedural_composition_fixture.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>

int main(int argc, char* argv[]) {
    using namespace composition_fixture;
    if (argc != 3) return 1;
    const std::string_view operation = argv[1];
    const std::filesystem::path path{argv[2]};
    CompositionRun run{false};
    if (operation == "write") {
        const auto sorted = order(run.plan);
        if (!sorted) return 2;
        for (const auto i : std::span{*sorted}.first(5)) {
            if (run.admit(run.plan.units[i]).status != StateStatus::ok) return 2;
        }
        const auto bytes = run.core.save();
        if (bytes.status != CampaignArchiveStatus::success) return 3;
        std::ofstream output{path, std::ios::binary | std::ios::trunc};
        output.write(reinterpret_cast<const char*>(bytes.bytes.data()),
                     static_cast<std::streamsize>(bytes.bytes.size()));
        output.close();
        return output ? 0 : 4;
    }
    if (operation != "read") return 1;
    std::ifstream input{path, std::ios::binary};
    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>{input}, {}};
    if (!run.restore(bytes)) return 5;
    const auto prefix = verify_prefix(run.plan, run.core.world);
    if (!prefix || prefix->people != 20) return 6;
    if (run.publish(run.plan) != StateStatus::ok) return 7;
    const auto full = verify_prefix(run.plan, run.core.world);
    if (!full || full->people != 120 || full->housed != 90 || full->employed != 100) return 8;
    CompositionRun control{false};
    if (control.publish(control.plan) != StateStatus::ok) return 9;
    return run.core.save().bytes == control.core.save().bytes ? 0 : 10;
}
