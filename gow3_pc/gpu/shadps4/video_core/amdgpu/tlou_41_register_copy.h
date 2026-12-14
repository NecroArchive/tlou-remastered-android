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
    switch (words) {
    case 1: *dst = *src; return;
    case 2: std::memcpy(dst, src, 8); return;
    case 3: std::memcpy(dst, src, 12); return;
    case 4: std::memcpy(dst, src, 16); return;
    case 8: std::memcpy(dst, src, 32); return;
    case 16: std::memcpy(dst, src, 64); return;
    default: std::memcpy(dst, src, words * sizeof(*src)); return;
    }
}
}
