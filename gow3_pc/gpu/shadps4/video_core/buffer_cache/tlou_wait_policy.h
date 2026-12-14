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
