#include "lab.hpp"

#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <utility>

namespace lab {
namespace {
constexpr Id residents = 128;
using Due = std::pair<Id, Id>; // synthetic (tick, recipient), unique per tick
using Factory = std::unique_ptr<Store> (*)();

void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

Input initial() {
    Input rows(residents);
    for (Id id = 1; id < residents; ++id) {
        auto& row = rows[id - 1];
        row.enabled = true;
        row.fields.fill(static_cast<Score>(id));
        for (std::uint16_t key = 1; key <= 8; ++key)
            row.interests.push_back({key, static_cast<Score>(-key)});
    }
    rows[126].fields[10] = 1000;
    // A reference needs a resident, not necessarily a psychological profile.
    rows[0].edges = {{128, 1, 21, 2, -13}};
    rows[0].episodes = {{128, 1, 21, 1, -7, 900}};
    return rows;
}

void check_rows(const Store& store, const Input& expected) {
    for (Id id = 1; id <= residents; ++id)
        require(store.read(id) == expected[id - 1], "oracle: row mismatch");
}

void adversarial(Store& store) {
    const auto before = store.save();
    require(!before.empty(), "oracle: no archive");
    const auto rejected = [&](bool ok, const char* reason) {
        require(!ok, reason);
        require(store.save() == before, "oracle: partial publication");
    };
    rejected(store.adjust(std::array<Id, 2>{1, 127}, 1), "oracle: overflow in second effect");
    rejected(store.replace_edges(1, std::array{Edge{129, 2, 22, 1, 0}}), "oracle: bad target");
    rejected(store.replace_edges(1, std::array{Edge{1, 2, 22, 1, 0}}), "oracle: self edge");
    const std::array duplicate{Edge{2, 2, 22, 1, 0}, Edge{2, 3, 23, 1, 1}};
    rejected(store.replace_edges(1, duplicate), "oracle: duplicate target");
    const std::array conflict{Episode{2, 2, 22, 1, 0, 900}, Episode{3, 2, 22, 1, 1, 800}};
    rejected(store.replace_episodes(1, conflict), "oracle: duplicate cause");
    const std::array invalid{Episode{2, 2, 22, 1, 0, 1001}};
    rejected(store.replace_episodes(1, invalid), "oracle: confidence out of range");
    auto damaged = before;
    damaged[damaged.size() / 2] ^= 1;
    rejected(store.load(damaged), "oracle: bit flip");
    rejected(store.load(std::span{before}.first(before.size() - 1)), "oracle: truncation");
}

constexpr Id end_tick = 81;

struct Boundary {
    Id tick;
    std::vector<Id> recipients;
    Input expected;
};

// Intentionally slow reference: membership by exhaustive search at every tick.
// Compute the entire trace without a store, an index or batch arithmetic.
std::vector<Boundary> sweep(const std::vector<Due>& input) {
    auto state = initial();
    std::vector<Boundary> scanned;
    for (Id tick = 1; tick <= end_tick; ++tick) {
        std::vector<Id> recipients;
        for (Id id = 1; id <= residents; ++id) {
            if (std::ranges::find(input, Due{tick, id}) == input.end()) continue;
            recipients.push_back(id);
            auto& field = state[id - 1].fields[10];
            if (tick % 2 == 0) ++field;
            else --field;
        }
        if (!recipients.empty()) scanned.push_back({tick, std::move(recipients), state});
    }
    return scanned;
}

// Only a fixture: input boundaries and continuation offset are supplied by the
// test harness. No claim about Timeline delivery, causal receipts or durable ACK.
Bytes replay(Factory make, std::vector<Due> index, const std::vector<Boundary>& scanned,
             std::span<const std::size_t> widths, bool resume, Id& digest) {
    auto store = make();
    require(store->activate(initial()), "oracle: activation failed");
    std::ranges::sort(index);
    std::size_t cursor = 0, batch = 0, step = 0, boundary = 0;
    digest = 14695981039346656037ULL;
    for (Id horizon = 0; horizon < end_tick;) {
        const auto limit = resume && horizon < 7 ? Id{7} : end_tick;
        horizon = resume ? std::min(limit, horizon + Id{widths[step++ % widths.size()]}) : limit;
        while (cursor < index.size() && index[cursor].first <= horizon) {
            const Id tick = index[cursor].first;
            const int delta = tick % 2 ? -1 : 1;
            std::vector<Id> due;
            while (cursor < index.size() && index[cursor].first == tick)
                due.push_back(index[cursor++].second);
            const auto& reference = scanned.at(boundary++);
            require(tick == reference.tick && due == reference.recipients, "oracle: due order");
            auto pending = std::span<const Id>{due};
            while (!pending.empty()) {
                const auto count = std::min(pending.size(), widths[batch++ % widths.size()]);
                require(store->adjust(pending.first(count), delta), "oracle: batch rejected");
                pending = pending.subspan(count);
            }
            for (Id id : due) {
                const auto field = reference.expected[id - 1].fields[10];
                const auto value = store->peek(id);
                require(value == field, "oracle: selective read");
                // Trace of the ordered transitions. Equality uses full rows below.
                for (Id word : std::array<Id, 3>{tick, id, static_cast<std::uint16_t>(value)})
                    digest = (digest ^ word) * 1099511628211ULL;
            }
            check_rows(*store, reference.expected);
        }
        require(boundary == scanned.size() || scanned[boundary].tick > horizon,
                "oracle: late event");
        if (resume && horizon == 7) {
            const auto bytes = store->save();
            auto next = make();
            require(next->load(bytes) && next->save() == bytes, "oracle: restore boundary");
            store = std::move(next);
            check_rows(*store, scanned.at(boundary - 1).expected);
        }
    }
    require(cursor == index.size() && boundary == scanned.size(), "oracle: pending work");
    return store->save();
}
} // namespace

void oracle() {
    const std::array<Factory, 3> factories{
        [] { return typed(residents, true); },
        [] { return typed(residents, false); },
        [] { return compact(residents); },
    };
    std::vector<Due> input;
    for (Id id = 1; id <= 126; ++id) {
        if (id <= 96) input.emplace_back(2, id);
        if (id % 5 == 0) input.emplace_back(5, id);
        if (id % 37 == 0) input.emplace_back(7, id);
        if (id > 15) input.emplace_back(9, id);
        if (id % 17 == 0) input.emplace_back(71, id);
        if (id == 1) input.emplace_back(79, id);
    }
    const std::array<std::vector<std::size_t>, 4> widths{{{1}, {7}, {64}, {3, 61, 2, 13, 7}}};
    const auto scanned = sweep(input);
    Id first{};
    std::size_t runs = 0;
    for (const auto make : factories) {
        auto store = make();
        const auto rows = initial();
        require(store->activate(rows), "oracle: negative fixture activation");
        adversarial(*store);
        check_rows(*store, rows);
        auto reversed = input;
        std::ranges::reverse(reversed);
        for (const auto& partition : widths) {
            Id direct{}, resumed{};
            const auto bytes = replay(make, input, scanned, partition, false, direct);
            const auto restored = replay(make, reversed, scanned, partition, true, resumed);
            // Transaction counts can vary across partitions. Compare bytes only
            // within a single storage policy and transaction grouping.
            require(!bytes.empty() && restored == bytes, "oracle: order or resume altered bytes");
            if (runs == 0) first = direct;
            require(first == direct && first == resumed, "oracle: trace mismatch");
            runs += 2;
        }
    }
    std::cout << "oracle runs=" << runs << " events_per_run=" << input.size()
              << " trace=" << first << '\n';
}
} // namespace lab
