// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <array>
#include <cmath>

namespace Vulkan::TlouFsrFxaa {
using Constants = std::array<float,8>;
// 15d34dcb compares luma range against max(c[4], c[3]*maxLuma).
// Its low-contrast path stores the center sample with the original RGB10 swizzle.
// Keep the dispatch and its output conversion. Only modify a private copy.
inline bool TuneEdges(Constants& c, unsigned width, unsigned height) {
    if (width == 0 || height == 0 ||
        !(std::abs(c[0]*width-1.f)<.001f && std::abs(c[1]*height-1.f)<.001f &&
          std::abs(c[2]-.75f)<.001f && std::abs(c[3]-.166f)<.001f &&
          std::abs(c[4]-.0833f)<.001f)) return false;
    // Leave the contrast thresholds and directional edge search intact.
    // c[2] multiplies the squared subpixel term before max(edge, subpixel).
    c[2]=.25f;
    return true;
}
}
