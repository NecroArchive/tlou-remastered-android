// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace TlouRender {
using Word = std::uint64_t;

// Cache stable map nodes, never bytes, GPU readiness or vector elements.
// Invalidate before any erase. unordered_map rehash preserves references.
template<class Map>
struct PageMemo {
    struct Entry { Word page{}; typename Map::mapped_type* writes{}; };
    std::array<Entry,128> entries{};
    Entry& Slot(Word page) { return entries[(page ^ (page >> 7)) & 127]; }
    auto& Lookup(Map& map, Word page) {
        auto& e = Slot(page);
        if (!e.writes || e.page != page) e = {page, &map[page]};
        return *e.writes;
    }
    void Forget(Word page) { Slot(page) = {}; }
    void Clear() { entries.fill({}); }
};

// Limit only the ordinary LRU walk. Fresh memory readings, recycler trimming,
// low-memory devices and near-pressure submissions retain their original cadence.
struct Collection {
    unsigned skipped{};
    Word previous{};
    bool Run(Word used, Word pressure, bool low_ram) {
        constexpr Word margin = 96ull << 20;
        const bool urgent = low_ram || used >= pressure || pressure - used <= margin ||
                            used > previous + (8ull << 20);
        if (!urgent && previous && skipped < 3) { ++skipped; return false; }
        previous = used;
        skipped = 0;
        return true;
    }
};

// Only probe the first alternative in the same order as the full lookup.
// Specialization equality ignores invalid bindings on its RHS. If the
// original module could still win the full comparison, fall back to it.
template<class Modules, class Matches>
std::size_t Select(const Modules& modules, std::size_t last, Matches matches) {
    if (last >= modules.size()) return modules.size();
    if (matches(modules[last].spec)) return last;
    const std::size_t alt = last == 0 ? 1 : 0;
    if (alt < modules.size()) {
        const auto& other = modules[alt].spec;
        if (other.bitset.any() && matches(other) && !(modules[last].spec == other))
            return alt;
    }
    return modules.size();
}
}
