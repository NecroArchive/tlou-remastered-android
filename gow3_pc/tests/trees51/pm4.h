// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "video_core/amdgpu/tlou_pm4_route.h"
#include "video_core/amdgpu/tlou_41_register_copy.h"
#include "video_core/amdgpu/pm4_opcodes.h"
namespace AmdGpu::Detail {
struct CompactRoute {
    u32 word;
    constexpr explicit CompactRoute(Pm4Route r={})
        :word(r.base | (u32(r.set)<<16) | (u32(r.draw)<<17) |
              (u32(r.registers)<<18) | (u32(r.pipelined)<<19)) {}
    constexpr u32 Base() const {return word&65535;}
    constexpr bool Set() const {return word&(1u<<16);}
    constexpr bool Registers() const {return word&(1u<<18);}
    constexpr bool Pipelined() const {return word&(1u<<19);}
    // A block has at most 2^22 packets, so the set count cannot carry.
    constexpr u64 Counts() const {return ((word>>16)&1) | (u64((word>>17)&1)<<23);}
};
template<class Dirty> inline void MarkBounded(Dirty& d,u32 first,u32 n) {
    // Only after checking nonempty SET and bank bounds. Last is inclusive.
    const auto a=first/Dirty::BlockWords,b=(first+n-1)/Dirty::BlockWords;
    if ((a>>6)!=(b>>6)) { d.Mark(first,n); return; }
    d.blocks[a>>6] |= (~u64{0}<<(a&63)) & (~u64{0}>>(63-(b&63)));
    d.words_set |= u64{1}<<(a>>6);
}
}
