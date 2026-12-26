#pragma once

#include <corerpg/initiative.hpp>
#include "adaptation.hpp"
#include "bond_wire.hpp"

#include <array>
#include <optional>
#include <span>
#include <variant>

namespace corerpg::detail::i6 {
using namespace psych::initiative;
using U = std::uint64_t;

inline constexpr unsigned wire_tag = 10;
inline constexpr unsigned time_version = 17;
inline constexpr unsigned descriptor_version = 1;
inline constexpr unsigned max_descriptor_bytes = 16'384;
inline constexpr unsigned max_body_bytes = 1467;
inline constexpr unsigned max_record_charge = 1571;
inline constexpr unsigned min_record_bytes = 45;

// Checked iterators can allocate their proxy when a standard vector moves.
// Construct it on a throwing path, then transfer storage without allocation.
template<class T>
class WireVector final : public std::vector<T> {
    using Base = std::vector<T>;
public:
    using Base::Base;
    WireVector() : Base(0) {}
    WireVector(const WireVector&) = default;
    WireVector& operator=(const WireVector&) = default;
    WireVector(WireVector&& source) : Base(0) { this->swap(source); }
    WireVector& operator=(WireVector&& source) noexcept {
        if (this != &source) {
            this->clear();
            this->swap(source);
        }
        return *this;
    }
    WireVector(Base&& source) : Base(0) { this->swap(source); }
};

struct Evaluation {
    U scope{}, object{}, episode{}, end{};
    std::uint8_t page{};
};
struct Open {
    std::uint32_t rule{}, version{};
    U scope{}, object{}, episode{}, goal{}, end{}, cooldown{};
};
struct Frame {
    std::uint32_t task{}, method{}, predecessors{};
    std::uint8_t next_method{}, next_child{}, base{};
    std::uint32_t premise{};
    std::uint8_t reserved{};
    std::array<std::uint8_t, max_nodes> child_ends{};
    bool operator==(const Frame&) const = default;
};
struct Node {
    std::uint8_t index{};
    Domain domain{};
    std::uint32_t definition{}, version{};
    U actor{}, argument{};
    std::uint32_t predecessors{};
    std::uint16_t role{};
    bool operator==(const Node&) const = default;
};
enum class SearchResult : std::uint8_t { pending, found, infeasible, limit, waiting, pending_wait };
struct Search {
    U project{}, premises{};
    std::uint32_t generation{};
    std::uint8_t attempt{}, reactivations{}, examined{};
    SearchResult result{};
    WireVector<Frame> stack;
    WireVector<Node> nodes;
};
struct Plan {
    U project{};
    std::uint32_t generation{};
    WireVector<Node> nodes;
};
struct Proposal {
    U project{}, participant{}, begin{}, end{};
    std::uint32_t terms{}, role{};
};
enum class ResponseResult : std::uint8_t { accept = 1, decline };
struct Response {
    U project{}, proposal{}, participant{};
    std::uint32_t terms{};
    ResponseResult result{};
};
struct Leaf {
    U project{}, act{};
    std::uint32_t generation{};
    std::uint8_t node{};
    Domain domain{};
};
struct Milestone {
    U project{}, receipt{};
    std::uint32_t generation{};
    std::uint8_t node{};
    Domain domain{};
};
enum class CloseResult : std::uint8_t { achieved = 1, expired, abandoned, rejected };
struct Close {
    U project{}, cooldown{};
    std::uint32_t generation{};
    CloseResult result{};
};
struct Withdraw {
    U project{}, proposal{};
    std::uint32_t terms{};
};
struct Cancel {
    U project{};
    std::uint32_t generation{};
};
struct Hypothesis {
    U project{}, proposition{};
    std::uint32_t trial{}, version{};
    WireVector<U> sources;
};
enum class ReviewResult : std::uint8_t { accept = 1, reject, request_evidence };
struct Review {
    U project{}, hypothesis{}, trial{}, grant{};
    ReviewResult result{};
};
struct Credit {
    U project{}, checkpoint{}, participant{};
    std::uint32_t generation{}, role{};
    std::uint8_t node{};
};
using Act = std::variant<Evaluation, Open, Search, Plan, Proposal, Response, Leaf,
                         Milestone, Close, Withdraw, Cancel, Hypothesis, Review, Credit, i7::Link, i7::Bond, i7::Fact>;

// Positions are fixed by the wire table. These values never participate in a
// public AgendaRequest variant's discriminant.
enum class Tag : std::uint8_t {
    evaluation = 1, open, search, plan, proposal, response, leaf, milestone,
    close, withdraw, cancel, hypothesis, review, credit
};

inline constexpr std::array<unsigned, 14> body_max{
    34, 57, max_body_bytes, 1038, 41, 30, 23, 23, 22, 21, 13, 58, 34, 34
};

[[nodiscard]] bool valid(const Act&) noexcept;
[[nodiscard]] bool valid(const Search&) noexcept;
[[nodiscard]] bool valid(const Plan&) noexcept;
[[nodiscard]] std::span<const std::uint8_t> encode(const Act&, std::span<std::uint8_t>) noexcept;
[[nodiscard]] std::optional<Act> decode(std::span<const std::uint8_t>);
[[nodiscard]] std::optional<std::vector<std::uint8_t>> descriptor(const Catalog&);

} // namespace corerpg::detail::i6
