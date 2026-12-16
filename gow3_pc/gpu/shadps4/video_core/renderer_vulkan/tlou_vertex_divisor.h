// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdint>

namespace Vulkan {
enum class DivisorRoute { Standard, Ext, Khr, Core };

constexpr DivisorRoute ChooseDivisorRoute(bool feature, bool ext, bool khr, bool core14) {
    if (!feature) return DivisorRoute::Standard;
    // Keep the established EXT route for drivers already using it.
    if (ext) return DivisorRoute::Ext;
    if (khr) return DivisorRoute::Khr;
    return core14 ? DivisorRoute::Core : DivisorRoute::Standard;
}

// Match GoW3's default instance stepping when custom rates are unavailable.
// A constant instance stream can still be represented exactly with stride 0.
template<class Binding>
constexpr std::uint32_t ResolveVertexDivisor(Binding& binding, std::uint32_t rate,
                                             bool custom, bool zero) {
    if (rate == 0 && !zero) {
        binding.stride = 0;
        return 1;
    }
    return custom ? rate : 1;
}
} // namespace Vulkan
