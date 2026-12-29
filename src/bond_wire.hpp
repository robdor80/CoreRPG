#pragma once
#include <corerpg/timeline.hpp>

namespace corerpg::detail::i7 {
using U = std::uint64_t;
inline constexpr unsigned bond_version = 19;
inline constexpr unsigned vital_version = 20;
enum class Verb : std::uint8_t { offer = 1, yes, no, revoke, open, end, notice, correct };
struct Key {
    std::uint16_t mode{};
    U low{}, high{};
    auto operator<=>(const Key&) const = default;
    bool contains(U actor) const noexcept {
        return actor == low || actor == high;
    }
};
struct Bond {
    Verb verb{};
    std::uint8_t reason{};
    Key key{};
    U terms{}, until{}, interval{}, base{}, x{}, y{};
    bool operator==(const Bond&) const = default;
};
struct Vital {
    std::uint8_t cause{};
    U authority{}, evidence{}, serial{};
    std::vector<U> subjects = std::vector<U>(0);
    bool operator==(const Vital&) const = default;
    unsigned target() const noexcept {
        return cause == 1 ? 3 : cause == 2 ? 2 : 1;
    }
};
// Large groups never enlarge every initiative node.
using Fact = std::shared_ptr<const Vital>;
bool valid(const Bond&, const AgendaRequest&, U last) noexcept;
bool valid(const Fact&, const AgendaRequest&, U last) noexcept;
void associate(AgendaRequest&, const Bond&);
std::vector<std::uint8_t> body(const Bond&);
std::vector<std::uint8_t> body(const Fact&);
bool decode_bond(AgendaRequest&, unsigned tag, std::span<const std::uint8_t>);
} // namespace corerpg::detail::i7
