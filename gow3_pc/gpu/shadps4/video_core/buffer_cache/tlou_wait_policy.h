// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdint>
#include <atomic>

namespace VideoCore::Detail {

// Count retries of an unresolved access. Two independent read watches can
// protect the same page thousands of times without an instruction getting stuck.
class ReadWatchRetries {
    std::uint64_t page_ = 0;
    unsigned attempts_ = 0;
public:
    bool Enter(std::uint64_t page) noexcept {
        if (page != page_) {
            page_ = page;
            attempts_ = 0;
        }
        if (++attempts_ < 5) return false;
        attempts_ = 1;
        return true;
    }
    void ResolvedRead(bool handled, bool watched) noexcept {
        if (handled && !watched) attempts_ = 0;
    }
};

inline constexpr bool CanWaitOnGuest(bool allow, std::uint64_t tick,
                                     std::uint64_t current, bool complete) noexcept {
    return allow && tick && tick < current && !complete;
}

// A watch that actually blocked the guest earns one earlier submission
// when the same page recurs. Hints are advisory, never completion proofs.
// Aliasing or racing a newer hint only loses an optimization.
class WatchFeedback {
    using U = std::uint64_t;
    std::atomic<U> pages[16]{};
    std::atomic<U> requested{0};
    U last_flush = 0; // single PM4 producer
public:
    void Blocked(U page) noexcept {
        pages[(page >> 12) & 15].store(page | 1, std::memory_order_relaxed);
    }
    void Queued(U page, U tick) noexcept {
        auto& slot = pages[(page >> 12) & 15];
        U key = page | 1;
        if (slot.load(std::memory_order_relaxed) == key &&
            slot.compare_exchange_strong(key, 0, std::memory_order_relaxed))
            requested.store(tick, std::memory_order_release);
    }
    bool Take(U tick) noexcept {
        if (!tick || tick - last_flush < 8 ||
            requested.load(std::memory_order_acquire) != tick) return false;
        last_flush = tick;
        return true;
    }
};

// The existing <=256-byte stream path has priority and uses no staging budget.
// Keep bulk transfers on workers even in a long interval without guest fences.
class InlineUploadBudget {
    std::uint64_t epoch_ = 0;
public:
    static constexpr unsigned Limit = 16384;
    static constexpr unsigned Budget = 32768;
private:
    unsigned left_ = Budget;
public:
    bool Admit(std::uint64_t epoch, std::uint64_t bytes, bool ordered) noexcept {
        if (!ordered || !bytes || bytes > Limit) return false;
        if (epoch_ != epoch) {
            epoch_ = epoch;
            left_ = Budget;
        }
        if (bytes > left_) return false;
        left_ -= static_cast<unsigned>(bytes);
        return true;
    }
};
} // namespace VideoCore::Detail
