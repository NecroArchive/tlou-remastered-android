// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <bit>
#include <cstdint>
#include <cstring>
namespace Shader {
template<unsigned N>
inline bool SharpRun(const std::uint16_t* offsets, std::uint8_t mask) {
    static_assert(N == 4 || N == 8);
    constexpr unsigned all = (1u << N) - 1;
    const unsigned first = offsets[0];
    if ((mask & all) != all || first + N > 0xffffu) return false;
    if constexpr (std::endian::native == std::endian::little) {
        // Range check above excludes carry between 16-bit lanes and
        // the unknown-location sentinel, including the final lane.
        const auto run = first * 0x0001000100010001ULL + 0x0003000200010000ULL;
        std::uint64_t lo;
        std::memcpy(&lo, offsets, 8);
        if constexpr (N == 4) return lo == run;
        std::uint64_t hi;
        std::memcpy(&hi, offsets+4, 8);
        return lo == run && hi == run + 0x0004000400040004ULL;
    }
    for (unsigned i=1; i<N; ++i) if (offsets[i] != first+i) return false;
    return true;
}
}
