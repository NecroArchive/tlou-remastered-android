// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "video_core/amdgpu/tlou_pm4_route.h"
#include "video_core/amdgpu/tlou_41_register_copy.h"
#include "video_core/amdgpu/pm4_opcodes.h"
namespace AmdGpu::Detail {
template<class Dirty> inline void MarkBounded(Dirty& d,u32 first,u32 n) {
    // Only after checking nonempty SET and bank bounds. Last is inclusive.
    const auto a=first/Dirty::BlockWords,b=(first+n-1)/Dirty::BlockWords;
    if ((a>>6)!=(b>>6)) { d.Mark(first,n); return; }
    d.blocks[a>>6] |= (~u64{0}<<(a&63)) & (~u64{0}>>(63-(b&63)));
    d.words_set |= u64{1}<<(a>>6);
}
}
