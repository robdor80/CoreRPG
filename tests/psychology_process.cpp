#include "fixtures/memory_fixture.hpp"
#include <iostream>
using namespace personal_fixture;
int main(int argc, char **argv) {
    if (argc != 3 && argc != 4)
        return 1;
    Campaign c;
    auto s = schema();
    auto p = argc == 4 ? memory_fixture::remembered() : policy();
    auto golden = [&](const char *name) {
        return p.memory_rules ? memory_fixture::image(name) : personal_fixture::golden(name);
    };
    if (argc == 4 && std::string_view{argv[3]} == "proposition") {
        using namespace corerpg::psych::memory;
        const Claim claim{90, 1, 1};
        const PropositionStatus expected{{Stance::believes, 42}, ClaimValidity::current};
        auto recovered = [&] {
            return c.now() == 56 && !c.recall(recipient, recipient) &&
                   c.proposition(recipient, recipient, claim) == expected;
        };
        if (std::string_view{argv[1]} == "write") {
            if (c.restore(golden("rich"), s, p, branch) != CampaignArchiveStatus::success ||
                c.proposition(recipient, recipient, claim) != expected ||
                c.advance(56).status != TimelineStatus::completed || !recovered())
                return 9;
            const auto bytes = save(c);
            std::ofstream out(argv[2], std::ios::binary);
            out.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
            out.close();
            return out ? 0 : 10;
        }
        std::ifstream in(argv[2], std::ios::binary);
        const Bytes bytes{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
        return c.restore(bytes, s, p, branch) == CampaignArchiveStatus::success &&
                       recovered() && save(c) == bytes ? 0 : 11;
    }
    if (std::string_view{argv[1]} == "write") {
        if (c.restore(golden("before"), s, p, branch) != CampaignArchiveStatus::success)
            return 2;
        if (!c.receive(*c.pending(), c.revision(), true).receipt)
            return 3;
        const auto bytes = save(c);
        std::ofstream out(argv[2], std::ios::binary);
        out.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        out.close();
        return out && bytes == golden("deferred") ? 0 : 4;
    }
    std::ifstream in(argv[2], std::ios::binary);
    Bytes bytes{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
    if (c.restore(bytes, s, p, branch) != CampaignArchiveStatus::success || save(c) != golden("deferred"))
        return 5;
    if (c.advance(5).more || save(c) != golden("enrolled"))
        return 6;
    if (c.schedule(gift(2, 6, 2)) != TimelineStatus::completed || c.advance(6).more ||
        save(c) != golden("rich"))
        return 7;
    auto page = c.query(recipient, recipient, Purpose::self);
    return page && page->fields.size() == 12 && page->fields[0].value == 3 && page->fields[9].value == 20 ? 0
                                                                                                          : 8;
}
