// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <shared_mutex>

namespace VideoCore::Detail {
// One atomic holds valid + dirty + the full 24-bit 64 KiB window number
// and both 16-bit inclusive offsets. Only used for the 40-bit guest space.
// Query misses publish while holding a shared lock. The exclusive writer
// invalidates before every mutation, so old publishers cannot refill later.
class PackedRanges {
    using U = std::uint64_t;
    static constexpr U valid=U{1}<<63, dirty=U{1}<<62, ceiling=U{1}<<40;
    mutable std::array<std::atomic<U>,4096> entries{};
    static constexpr U slot(U p) { return (p^(p>>12)) & 4095; }
public:
    void before_add(U a,U n) {
        if (!n || a>=ceiling) return;
        U first=a>>16, last=(a+std::min(n,ceiling-a)-1)>>16;
        if (last-first>=entries.size()-1) {
            for(auto& e:entries)e.store(0,std::memory_order_release);
            return;
        }
        for(U p=first;p<=last;++p) entries[slot(p)].store(0,std::memory_order_release);
    }
    template<bool positive,class Read>
    bool query(U a,U n,std::shared_mutex& lock,Read read) const {
        U lo=0,hi=0;
        if(!n||a>=ceiling||n>65536-(a&65535)) {
            std::shared_lock guard(lock);
            return !read(lo,hi);
        }
        const U page=a>>16, tag=valid|(page<<32);
        auto& entry=entries[slot(page)];
        const U word=entry.load(std::memory_order_acquire);
        const U first=a&65535, last=first+n-1;
        if((word&~(dirty|U{0xffffffff}))==tag) {
            const U l=word&65535, h=(word>>16)&65535;
            if(word&dirty) {
                if(positive && first<=h && last>=l) return true;
            } else if(first>=l && last<=h) return false;
        }
        std::shared_lock guard(lock);
        const bool clean=read(lo,hi);
        const U base=page<<16;
        const U l=std::max(base,lo), e=std::min(base+65536,hi);
        if((clean||positive)&&e>l)
            entry.store(tag|(clean?0:dirty)|((e-base-1)<<16)|(l-base),std::memory_order_release);
        return !clean;
    }
};
}
