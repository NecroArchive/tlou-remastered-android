// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <array>
#include <cstdint>
namespace Vulkan::Detail {
// Single owner. The barrier tree is monotone within an epoch. Remember the
// exact pair of endpoints and independent access bits, never a hash alone.
class AccessRangeMemo {
    using U = std::uint64_t;
    struct Entry { U resource, first, last; std::uint32_t epoch, present; };
    std::array<Entry, 512> slots{};
public:
    void Reset() { slots = {}; }
    template<class Insert>
    inline void Record(U resource, U first, U last, std::uint32_t epoch,
                       unsigned mask, Insert insert) {
        if (!mask) return;
        U h = (resource ^ first * 0x9e3779b97f4a7c15ULL ^ (last << 13));
        h = (h ^ (h >> 31)) * 0xff51afd7ed558ccdULL;
        auto& e = slots[(h ^ (h >> 29)) & 511];
        const unsigned old = e.epoch == epoch && e.resource == resource &&
            e.first == first && e.last == last ? e.present : 0;
        const auto missing = mask & ~old;
        if (!missing) return;
        if (missing & 2) insert(2u);
        if (missing & 1) insert(1u);
        e = {resource, first, last, epoch, old | mask};
    }
};
}
