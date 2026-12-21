#include "initiative_plan.hpp"

#include <gtest/gtest.h>
#include <algorithm>
#include <fstream>
#include <string>

namespace corerpg::detail::i6 {
namespace {

using Bytes = std::vector<std::uint8_t>;

Bytes hex(const std::string& line) {
    Bytes out;
    for (std::size_t n = 0; n < line.size(); n += 2)
        out.push_back(static_cast<std::uint8_t>(std::stoul(line.substr(n, 2), nullptr, 16)));
    return out;
}

Catalog catalog() {
    return {1, {'i', '6'}, {{1, 1, 1, 1, EntityId{1}, EntityId{2}, Trigger::opportunity, 0, 1, 200, 25, -20}},
        {{1, 1, Domain::compound, 0, 0}, {2, 1, Domain::activity, 1, 1}}, {{1, 1, 1, 0, {{2, 0}}}}};
}

TEST(InitiativeWire, CanonicalGoldenVectorsAndEveryTruncation) {
    std::ifstream input{CORERPG_I6_WIRE_FIXTURE};
    ASSERT_TRUE(input);
    Node leaf{0, Domain::activity, 1, 1, 1, 0, 0, 1};
    const std::array<Act, 14> acts{
        Evaluation{1,2,3,1024,0},
        Open{1,2,3,4,5,0,256,512},
        Search{1,2,1,1,0,8,SearchResult::pending,{{1,0,0,0,0,0,0,0}},{leaf}},
        Plan{1,1,{leaf}}, Proposal{1,2,0,256,1,2},
        Response{1,2,3,1,ResponseResult::accept},
        Leaf{1,2,1,0,Domain::activity}, Milestone{1,2,1,0,Domain::activity},
        Close{1,256,1,CloseResult::achieved}, Withdraw{1,2,1}, Cancel{1,1},
        Hypothesis{1,2,3,1,{5,7}}, Review{1,2,3,4,ReviewResult::accept}, Credit{1,2,3,1,2,0}
    };
    std::array<std::uint8_t, max_body_bytes> storage{};
    std::string line;
    for (std::size_t i = 0; i < acts.size(); ++i) {
        SCOPED_TRACE(i);
        ASSERT_TRUE(std::getline(input, line));
        auto golden = hex(line);
        EXPECT_TRUE(std::ranges::equal(golden, encode(acts[i], storage)));
        auto read = decode(golden);
        ASSERT_TRUE(read);
        EXPECT_EQ(read->index(), i);
        EXPECT_TRUE(std::ranges::equal(golden, encode(*read, storage)));
        for (std::size_t length = 0; length < golden.size(); ++length)
            EXPECT_FALSE(decode(std::span{golden}.first(length))) << length;
        golden.push_back(0);
        EXPECT_FALSE(decode(golden));
        golden[0] = 15;
        EXPECT_FALSE(decode(golden));
    }
    ASSERT_TRUE(std::getline(input, line));
    EXPECT_EQ(descriptor(catalog()), hex(line));
}

TEST(InitiativeWire, InclusiveLimitsAndInvalidReferences) {
    std::array<std::uint8_t, max_body_bytes> buffer{};
    Search search{1, 2, 1, 3, 2, 64, SearchResult::pending,
        std::vector<Frame>(8, Frame{1}), {}};
    for (unsigned i = 0; i < 32; ++i)
        search.nodes.push_back({static_cast<std::uint8_t>(i), Domain::activity, 1, 1, 1, 0, 0, 1});
    auto encoded = encode(search, buffer);
    ASSERT_EQ(encoded.size(), max_body_bytes);
    EXPECT_TRUE(decode(encoded));
    EXPECT_TRUE(encode(search, std::span{buffer}.first(max_body_bytes - 1)).empty());
    search.examined++;
    EXPECT_FALSE(valid(search));
    search.examined--;
    search.nodes.back().predecessors = 1U << 31;
    EXPECT_FALSE(valid(search));
    search.nodes.back().predecessors = 0;
    for (unsigned i = 1; i < 32; ++i)
        search.nodes[i].predecessors = i == 1 ? 1 : 3;
    search.nodes[31].predecessors = 31;
    EXPECT_TRUE(valid(search)); // 64 aristas.
    search.nodes[31].predecessors = 63;
    EXPECT_FALSE(valid(search));
    search.nodes[31].predecessors = 31;
    search.stack.emplace_back(Frame{1});
    EXPECT_FALSE(valid(search));
    EXPECT_FALSE(valid(Hypothesis{1,2,3,4,{1,2,3,3}}));
    EXPECT_FALSE(valid(Hypothesis{1,2,3,4,{1,2,3,4,5}}));

    auto c = catalog();
    c.methods[0].children = {{1, 0}};
    EXPECT_FALSE(descriptor(c));
    c = catalog();
    c.methods[0].children = {{2, 1}};
    EXPECT_FALSE(descriptor(c));
    c = catalog();
    for (std::uint32_t id = 2; id <= 4; ++id)
        c.methods.push_back({id, 1, 1, 0, {{2, 0}}});
    EXPECT_TRUE(descriptor(c));
    c.methods.push_back({5, 1, 1, 0, {{2, 0}}});
    EXPECT_FALSE(descriptor(c));
    c = catalog();
    for (std::uint32_t id = 3; id <= 62; ++id)
        c.tasks.push_back({id, 1, Domain::activity, 1, 1});
    c.tasks.push_back({63, 1, Domain::activity, 1, 1});
    EXPECT_TRUE(descriptor(c));
    c.tasks.push_back({64, 1, Domain::activity, 1, 1});
    EXPECT_FALSE(descriptor(c));
}

TEST(InitiativePlanning, FailedMethodAndPageRestoreKeepCanonicalPrecedences) {
    auto c = catalog();
    c.tasks.push_back({3, 1, Domain::activity, 2, 1});
    c.methods = {{1,1,1,0,{{3,0}}}, {2,1,1,1,{{2,0},{2,0},{2,3},
        {2,4},{2,0},{2,0},{2,0},{2,0},{2,0}}}};
    ASSERT_TRUE(descriptor(c));
    Search search{10, 4, 1, 1, 0, 0, SearchResult::pending, {{1}}, {}};
    const PlanningView view{nullptr, EntityId{2}, EntityId{3},
        [](const void*, const Task& task, std::span<const Node>, std::uint32_t) {
            return task.operation == 2 ? Feasibility::infeasible : Feasibility::eligible;
        }};
    expand(c, search, view);
    EXPECT_EQ(search.examined, 8);
    EXPECT_EQ(search.result, SearchResult::pending);
    std::array<std::uint8_t, max_body_bytes> wire{};
    auto serialized = encode(search, wire);
    auto restored = decode(serialized);
    ASSERT_TRUE(restored);
    auto resumed = std::get<Search>(*restored);
    expand(c, resumed, view);
    EXPECT_EQ(resumed.result, SearchResult::found);
    EXPECT_EQ(resumed.examined, 12);
    ASSERT_EQ(resumed.nodes.size(), 9u);
    const std::array<unsigned, 9> actual_expected{0,0,3,4,0,0,0,0,0};
    for (std::size_t n = 0; n < actual_expected.size(); ++n)
        EXPECT_EQ(resumed.nodes[n].predecessors, actual_expected[n]);
}

TEST(InitiativePlanning, DeclaredMethodPredicatePrecedesLeafValidation) {
    auto c = catalog();
    c.tasks.push_back({3, 1, Domain::activity, 2, 1});
    c.methods = {{1, 2, 1, 0, {{3, 0}}, 7}, {2, 1, 1, 1, {{2, 0}}}};
    ASSERT_TRUE(descriptor(c));
    for (const bool eligible : {false, true}) {
        Search search{10, 4, 1, 1, 0, 0, SearchResult::pending, {{1}}, {}};
        const PlanningView view{&eligible, EntityId{2}, EntityId{3},
            [](const void*, const Task&, std::span<const Node>, std::uint32_t) { return Feasibility::eligible; },
            [](const void* input, std::uint32_t action) { return action == 7 && *static_cast<const bool*>(input); }};
        expand(c, search, view);
        ASSERT_EQ(search.result, SearchResult::found);
        ASSERT_EQ(search.nodes.size(), 1u);
        EXPECT_EQ(search.nodes.front().definition, eligible ? 2u : 1u);
        EXPECT_EQ(search.examined, eligible ? 2 : 3);
    }
    c.methods.front().version = 1;
    EXPECT_FALSE(descriptor(c));
}

} // namespace
} // namespace corerpg::detail::i6
