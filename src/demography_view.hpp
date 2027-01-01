#pragma once
#include "demography_internal.hpp"

namespace corerpg::psych::detail::demography {
// C1, private only. The session authority authenticates the observer and
// explicitly allows material disclosure of each metric (V,L,I,B,D,E,S).
// A capability is scoped to this sealed balance, session and request.
// Revocation, close and restore MUST retire its key even on regrant.
struct CountQuery {
    U unit{};
    W purpose{}, metrics{}, size{};
};
struct CountAccess {
    U lineage{}, session{}, observer{};
    W material{};
    Hash key{};
};
struct CountSession {
    virtual ~CountSession()=default;
    virtual std::optional<CountAccess> current(const Balance&,CountQuery) const noexcept=0;
};
struct CountPage {
    enum class Status : B { denied_or_not_visible, ok, stale };
    Status status{};
    Bytes rows, next;
    bool operator==(const CountPage&) const=default;
};
struct CountView {
    // nullopt starts a view. An explicitly empty continuation is invalid.
    [[nodiscard]] static CountPage read(const Balance&,const CountSession&,CountQuery,
        std::optional<std::span<const B>> token=std::nullopt);
};
}
