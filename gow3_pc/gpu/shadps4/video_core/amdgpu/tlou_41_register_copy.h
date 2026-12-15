// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdint>
#include <cstring>

namespace AmdGpu::Detail {
// PM4 payload and register bank are disjoint. Constant-sized copies avoid
// a libc call for common scalar, pointer and descriptor writes. Never load
// past the packet: even one extra word could be on a protected guest page.
inline void CopyRegisterWords(std::uint32_t* dst, const std::uint32_t* src,
                              std::uint32_t words) {
    if (words == 1) { *dst = *src; return; }
    if (words >= 2 && words <= 4) {
        std::memcpy(dst, src, 8);
        std::memcpy(dst + words - 2, src + words - 2, 8);
        return;
    }
    if (words >= 5 && words <= 8) {
        std::memcpy(dst, src, 16);
        std::memcpy(dst + words - 4, src + words - 4, 16);
        return;
    }
    if (words >= 9 && words <= 16) {
        std::memcpy(dst, src, 32);
        std::memcpy(dst + words - 8, src + words - 8, 32);
        return;
    }
    if (words) std::memcpy(dst, src, words * sizeof(*src));
}
}
