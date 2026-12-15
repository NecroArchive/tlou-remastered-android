// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstddef>
#include <cstring>

namespace Shader {
// Exact 32-bit word span, no alignment requirement. Avoid a dynamic
// libc call on each stage. Head and tail may meet or overlap within dst.
inline void CopyUserWords(void* dst, const void* src, std::size_t words) {
    auto* d = static_cast<std::byte*>(dst);
    const auto* s = static_cast<const std::byte*>(src);
    const auto n = words * 4;
    if (words > 16) {
        std::memcpy(dst, src, n);
    } else if (words >= 8) {
        std::memcpy(d, s, 32);
        if (words != 8) std::memcpy(d+n-32, s+n-32, 32);
    } else if (words >= 4) {
        std::memcpy(d, s, 16);
        if (words != 4) std::memcpy(d+n-16, s+n-16, 16);
    } else if (words >= 2) {
        std::memcpy(d, s, 8);
        if (words == 3) std::memcpy(d+8, s+8, 4);
    } else if (words) {
        std::memcpy(d, s, 4);
    }
}
}
