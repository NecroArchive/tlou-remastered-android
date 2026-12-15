// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdint>

namespace Vulkan::Detail {
// Producer-owned lower bound on the monotonically advancing consumer cursor.
// A previously acquired completion remains proof of free space. A stale
// bound may cause a refresh, but must never authorize overwriting live data.
class PipeCapacityWatermark {
    std::uint64_t completed_ = 0;
public:
    [[nodiscard]] static constexpr bool Fits(std::uint64_t at, std::uint64_t size,
                                             std::uint64_t capacity,
                                             std::uint64_t completed) noexcept {
        return at >= completed && size <= capacity && at - completed <= capacity - size;
    }
    template <class AcquireCompleted>
    [[nodiscard]] bool TryReserve(std::uint64_t at, std::uint64_t size,
                                  std::uint64_t capacity, AcquireCompleted acquire) noexcept {
        if (Fits(at, size, capacity, completed_)) return true;
        const auto observed = acquire();
        if (observed > completed_) completed_ = observed;
        return Fits(at, size, capacity, completed_);
    }
};
} // namespace Vulkan::Detail
