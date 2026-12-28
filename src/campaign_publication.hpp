#pragma once

#include <corerpg/history.hpp>
#include <corerpg/psychology.hpp>

namespace corerpg::psych::detail {

// C08, serialized single writer. Storage owns the durable pointer and the
// immutable previous generation. Its read methods must return the actual
// bytes from the respective slot. No path, new envelope or fallback policy.
class CampaignPublication final {
    std::unique_ptr<Campaign> live_;
    HistoryHash confirmed_;
    std::optional<HistoryHash> attempting_;
    bool busy_{};

    struct Guard {
        bool& busy;
        explicit Guard(bool& flag) : busy{flag} { busy = true; }
        ~Guard() { busy = false; }
    };

public:
    enum class Result { confirmed, preparation_failed, uncertain, blocked };

    // The initial identity is supplied by the trusted campaign manifest.
    explicit CampaignPublication(HistoryHash confirmed) : confirmed_{confirmed} {}
    CampaignPublication(const CampaignPublication&) = delete;
    CampaignPublication& operator=(const CampaignPublication&) = delete;

    [[nodiscard]] bool writable() const noexcept { return live_ && !busy_; }

    // The privileged dispatcher borrows the sole writer for one operation.
    // No campaign reference may escape a callback.
    [[nodiscard]] bool dispatch(auto&& operation) {
        if (!writable()) return false;
        Guard guard{busy_};
        operation(*live_);
        return true;
    }

    // Always read CURRENT. If unreadable, corrupt, unrelated or invalid
    // under the trusted policy, there is still no writer.
    [[nodiscard]] bool recover(auto& storage, const auto& restore) {
        if (live_ || busy_) return false;
        Guard guard{busy_};
        const auto& bytes = storage.current();
        const auto digest = HistoryPersistence::hash(bytes);
        if (digest != confirmed_ && attempting_ != digest) return false;
        auto candidate = std::make_unique<Campaign>();
        if (restore(*candidate, bytes) != CampaignArchiveStatus::success ||
            candidate->serialize_once() != bytes) return false;
        confirmed_ = digest;
        attempting_.reset();
        live_ = std::move(candidate);
        return true;
    }

    // Exceptions before replace leave the writer usable. At replace, even
    // an exception may mean that CURRENT already refers to the candidate.
    [[nodiscard]] Result publish(auto& storage, const auto& restore) {
        if (!writable()) return Result::blocked;
        Guard guard{busy_};
        HistoryHash next;
        {
            const auto bytes = live_->serialize_once();
            if (bytes.empty() || !storage.stage(bytes)) return Result::preparation_failed;
            next = HistoryPersistence::hash(bytes);
        }
        {
            const auto& stored = storage.staged();
            if (HistoryPersistence::hash(stored) != next) return Result::preparation_failed;
            Campaign check;
            if (restore(check, stored) != CampaignArchiveStatus::success || check.serialize_once() != stored)
                return Result::preparation_failed;
        }
        attempting_ = next;
        auto writer = std::move(live_);
        if (!storage.replace(confirmed_, next)) return Result::uncertain;
        confirmed_ = next;
        attempting_.reset();
        live_ = std::move(writer);
        return Result::confirmed;
    }
};

} // namespace corerpg::psych::detail
