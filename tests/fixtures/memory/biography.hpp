#pragma once
#include <array>
#include <cstdint>

// Contract only for UD-03.07. Ordinals in a pack calendar never enter Timeline.
namespace biography {
enum class Origin { generated, authored, imported, reported };
enum class Topic { childhood, training, employment, loss, award };
struct Antecedent {
    unsigned history_key, start_year, end_year;
    Origin authority;
    Topic topic;
};
struct Perspective {
    unsigned person, key, lived_year, learned_year, admission_tick, incorporation_tick;
    bool private_record;
    int interpretation;
};
constexpr unsigned campaign_year = 240;
constexpr std::array facts{Antecedent{10, 201, 202, Origin::generated, Topic::childhood},
                           Antecedent{11, 214, 218, Origin::authored, Topic::training},
                           Antecedent{12, 219, 231, Origin::imported, Topic::employment},
                           Antecedent{13, 232, 232, Origin::generated, Topic::loss},
                           Antecedent{14, 220, 220, Origin::reported, Topic::award}};
constexpr std::array views{
    Perspective{1, 10, 201, 201, 0, 0, false, 3},  Perspective{1, 11, 214, 214, 0, 0, false, 5},
    Perspective{2, 11, 215, 215, 0, 0, false, -2}, Perspective{1, 12, 219, 219, 0, 0, false, 8},
    Perspective{1, 13, 232, 232, 0, 0, true, -9},  Perspective{1, 14, 0, 225, 0, 0, true, 4}};
constexpr bool valid(const auto &entries, const auto &perspectives) {
    for (auto f : entries) {
        if (!f.history_key || f.start_year > f.end_year || f.end_year >= campaign_year)
            return false;
        int matches = 0;
        for (auto other : entries)
            matches += other.history_key == f.history_key;
        if (matches != 1)
            return false;
    }
    for (auto p : perspectives) {
        bool resolved = false;
        for (auto f : entries) {
            if (f.history_key != p.key)
                continue;
            resolved = p.person && p.admission_tick <= p.incorporation_tick &&
                       p.learned_year >= f.start_year && p.learned_year < campaign_year &&
                       (f.authority == Origin::reported
                            ? p.lived_year == 0
                            : p.lived_year >= f.start_year && p.lived_year <= f.end_year &&
                                  p.learned_year >= p.lived_year);
        }
        if (!resolved)
            return false;
    }
    return true;
}
} // namespace biography
