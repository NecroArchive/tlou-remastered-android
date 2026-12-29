// SPDX-License-Identifier: GPL-2.0-or-later
#include "../gpu/shadps4/video_core/renderer_vulkan/tlou_large_scalar_copy.h"
#include <cassert>
#include <algorithm>
#include <vector>
using namespace Vulkan::Detail;
int main() {
    constexpr auto base = 0x1000200000ULL;
    static_assert(PanvkFillBytes(base,0,32768,64,64,false,1,1)==32768);
    static_assert(PanvkFillBytes(base,4,8192,4096,64,true,0,0)==32768);
    static_assert(PanvkFillBytes(base,8,4096,64,64,false,0,0)==32768);
    static_assert(!PanvkFillBytes(base+1,0,32768,64,64,false,0,0));
    static_assert(!PanvkFillBytes(base,0,32768,64,64,false,1,2));
    static_assert(!PanvkFillBytes(base,0,32768,64,64,true,0,0));
    static_assert(!PanvkFillBytes(base,0,32768,64,32,false,0,0));
    static_assert(!PanvkFillBytes(base,0,32760,64,64,false,0,0));
    static_assert(!PanvkFillBytes(base,16,2048,64,64,false,0,0));
    static_assert(!PanvkFillBytes(base,8,1u<<29,1u<<23,64,false,0,0));
    static_assert(!PanvkFillBytes((1ULL<<40)-16,0,32768,64,64,false,0,0));
    for (unsigned groups : {1,64,576,2304}) {
        for (unsigned word : {0u,0xffffffffu,0x40490fdbu}) {
            const auto bytes=PanvkFillBytes(base,8,groups*64,groups,64,false,word,word);
            std::vector<unsigned> ref(2+128*groups,17), dst=ref;
            for(unsigned lane=0;lane<64*groups;++lane)
                ref[2*lane+1]=ref[2*lane+2]=word;
            assert(bytes==groups*512);
            std::fill_n(dst.begin()+1,bytes/4,word);
            assert(dst==ref);
        }
    }
    static_assert(PanvkCopyLocalSize(64,1,1));
    static_assert(!PanvkCopyLocalSize(64,2,1));
    static_assert(!PanvkCopyLocalSize(64,1,2));
    static_assert(!PanvkCopyLocalSize(32,2,1));
    static_assert(!PanvkCopyLocalSize(64,0,1));
    for (unsigned groups : {8,128,1152,4608}) {
        unsigned count=groups*64, bytes=count*4;
        assert(PanvkLinearCopy(groups,count,count,4096,4096+bytes,bytes));
        assert(PanvkLinearCopy(groups,count,count,4096+bytes,4096,bytes));
        assert(!PanvkLinearCopy(groups,count,count,4096,4092+bytes,bytes));
        assert(!PanvkLinearCopy(groups,count,count-1,4096,4096+bytes,bytes));
        assert(!PanvkLinearCopy(groups,count-1,count-1,4096,4096+bytes,bytes-4));
        assert(!PanvkLinearCopy(groups,count,count,4096,4097+bytes,bytes));
        assert(!PanvkLinearCopy(groups,count,count,UINT64_MAX-3,4096,bytes));
        assert(FitsTransfer(16,bytes+16,bytes));
        assert(!FitsTransfer(16,bytes+15,bytes));
        std::vector<unsigned> src(count),ref(count+2,11),dst=ref;
        for(unsigned i=0;i<count;i++)src[i]=i*271u;
        for(unsigned g=0;g<groups;g++)
            for(unsigned lane=0;lane<64;lane++)ref[1+64*g+lane]=src[64*g+lane];
        std::copy(src.begin(),src.end(),dst.begin()+1);
        assert(dst==ref);
    }
    assert(!FitsTransfer(UINT64_MAX-3,16,4));
    assert(!PanvkLinearCopy(0,0,0,4,8,0));
}
