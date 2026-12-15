#pragma once
#include <map>
#include <algorithm>
#include <iterator>
#include <cstdint>
namespace VideoCore { using VAddr=std::uint64_t;
struct RangeSet {
    explicit RangeSet() = default;
    ~RangeSet() = default;

    void Add(VAddr base_address, size_t size) {
        if (size == 0) {
            return;
        }
        VAddr start = base_address;
        VAddr end = base_address + size;
        // From the last range starting at or before `start` when it reaches it (touching
        // included), every range starting at or before `end` is joined into this one.
        auto it = m_ranges.upper_bound(start);
        if (it != m_ranges.begin()) {
            const auto prev = std::prev(it);
            if (prev->second >= start) {
                // Most adds rewrite a range the set holds or grow one: no node is freed and
                // allocated for them (the draw recording thread adds per written buffer).
                if (prev->second >= end) {
                    return;
                }
                while (it != m_ranges.end() && it->first <= end) {
                    end = std::max(end, it->second);
                    it = m_ranges.erase(it);
                }
                prev->second = end;
                return;
            }
        }
        while (it != m_ranges.end() && it->first <= end) {
            start = std::min(start, it->first);
            end = std::max(end, it->second);
            it = m_ranges.erase(it);
        }
        m_ranges.emplace_hint(it, start, end);
    }

    void Subtract(VAddr base_address, size_t size) {
        if (size == 0 || m_ranges.empty()) {
            return;
        }
        const VAddr start = base_address;
        const VAddr end = base_address + size;
        auto it = FirstEndingAfter(start);
        while (it != m_ranges.end() && it->first < end) {
            const VAddr lo = it->first;
            const VAddr hi = it->second;
            it = m_ranges.erase(it);
            if (lo < start) {
                m_ranges.emplace_hint(it, lo, start);
            }
            if (hi > end) {
                m_ranges.emplace_hint(it, end, hi);
                break;
            }
        }
    }

    void Clear() {
        m_ranges.clear();
    }

    /// Every byte of [base_address, base_address + size) is in the set (an empty range is).
    bool Contains(VAddr base_address, size_t size) const {
        if (size == 0) {
            return true;
        }
        auto it = m_ranges.upper_bound(base_address);
        if (it == m_ranges.begin()) {
            return false;
        }
        --it;
        return it->second >= base_address + size;
    }

    /// gow3: number of disjoint ranges (statistics).
    size_t Count() const {
        return m_ranges.size();
    }

    bool CleanGap(VAddr a, size_t n, VAddr& lo, VAddr& hi) const {
        if (!n) {lo=a;hi=a;return true;}
        auto it=m_ranges.upper_bound(a);
        lo=0;
        if(it!=m_ranges.begin()){
            auto prev=std::prev(it);
            if(prev->second>a){lo=prev->first;hi=prev->second;return false;}
            lo=prev->second;
        }
        hi=it==m_ranges.end()?~VAddr(0):it->first;
        if(hi<a+n){lo=it->first;hi=it->second;return false;}
        return true;
    }

    bool Intersects(VAddr base_address, size_t size) const {
        if (size == 0) {
            return false;
        }
        const auto it = FirstEndingAfter(base_address);
        return it != m_ranges.end() && it->first < base_address + size;
    }

    template <typename Func>
    void ForEach(Func&& func) const {
        for (const auto& [start, end] : m_ranges) {
            func(start, end);
        }
    }

    /// The parts of the set inside [base_addr, base_addr + size), in address order. The set must
    /// not change while it runs.
    template <typename Func>
    void ForEachInRange(VAddr base_addr, size_t size, Func&& func) const {
        if (size == 0 || m_ranges.empty()) {
            return;
        }
        const VAddr start_address = base_addr;
        const VAddr end_address = start_address + size;
        for (auto it = FirstEndingAfter(start_address); it != m_ranges.end() && it->first < end_address;
             ++it) {
            func(std::max(it->first, start_address), std::min(it->second, end_address));
        }
    }

    template <typename Func>
    void ForEachNotInRange(VAddr base_addr, size_t size, Func&& func) const {
        const VAddr end_addr = base_addr + size;
        ForEachInRange(base_addr, size, [&](VAddr range_addr, VAddr range_end) {
            if (size_t gap_size = range_addr - base_addr; gap_size != 0) {
                func(base_addr, gap_size);
            }
            base_addr = range_end;
        });
        if (base_addr != end_addr) {
            func(base_addr, end_addr - base_addr);
        }
    }

private:
    using Map = std::map<VAddr, VAddr>;

    /// The first range ending after `address` (holding it, or the first one after it).
    Map::const_iterator FirstEndingAfter(VAddr address) const {
        auto it = m_ranges.upper_bound(address);
        if (it != m_ranges.begin()) {
            const auto prev = std::prev(it);
            if (prev->second > address) {
                return prev;
            }
        }
        return it;
    }
    Map::iterator FirstEndingAfter(VAddr address) {
        auto it = m_ranges.upper_bound(address);
        if (it != m_ranges.begin()) {
            const auto prev = std::prev(it);
            if (prev->second > address) {
                return prev;
            }
        }
        return it;
    }

    Map m_ranges;
};

}
