// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <array>
#include <bit>
#include <cstdint>

namespace VideoCore {
// One bit per byte, for half-open offsets clipped to [0,4096] by the caller.
class PageByteCoverage {
    using Word = std::uint64_t;
    std::array<Word, 64> bits{};
    static constexpr Word Full = ~Word{0};

    static constexpr Word Mask(unsigned lo, unsigned hi) {
        return (Full << (lo & 63)) & (Full >> ((0u - hi) & 63));
    }
public:
    void Mark(unsigned lo, unsigned hi) {
        if (hi == lo + 1) {
            bits[lo >> 6] |= Word{1} << (lo & 63);
            return;
        }
        if (lo >= hi) return;
        const unsigned first = lo >> 6, last = (hi - 1) >> 6;
        if (first == last) {
            bits[first] |= Mask(lo, hi);
            return;
        }
        bits[first] |= Full << (lo & 63);
        for (unsigned i = first + 1; i < last; ++i) bits[i] = Full;
        bits[last] |= Full >> ((0u - hi) & 63);
    }

    bool Contains(unsigned lo, unsigned hi) const {
        if (hi == lo + 1) return (bits[lo >> 6] >> (lo & 63)) & 1;
        while (lo < hi) {
            const unsigned end = (lo | 63u) + 1;
            if (~bits[lo >> 6] & Mask(lo, hi < end ? hi : end)) return false;
            lo = end;
        }
        return true;
    }

    // Emit uncovered spans in order. The consumer merges touching runs,
    // including runs on opposite sides of a word boundary.
    template<class Emit>
    void Gaps(unsigned lo, unsigned hi, Emit emit) const {
        while (lo < hi) {
            const unsigned base = lo & ~63u, end = base + 64;
            Word gaps = ~bits[lo >> 6] & Mask(lo, hi < end ? hi : end);
            while (gaps) {
                const unsigned start = std::countr_zero(gaps);
                const unsigned count = std::countr_one(gaps >> start);
                emit(base + start, count);
                gaps &= ~Mask(start, start + count);
            }
            lo = end;
        }
    }
};
} // namespace VideoCore
