// SPDX-License-Identifier: GPL-2.0-or-later
#include <array>
#include <cassert>
#include <cstdio>
#include <random>
#include <deque>
#include <cstdint>
#include "video_core/renderer_vulkan/tlou_access_memo.h"
#include "video_core/renderer_vulkan/tlou_copy_publish.h"
#include "video_core/buffer_cache/tlou_readback_watch_gate.h"
int main() {
    std::mt19937 g(1702);
    Vulkan::Detail::AccessRangeMemo memo;
    std::array<unsigned,2048> expected{}, seen{};
    unsigned epoch=1;
    unsigned issued=0,published=0,completed=0,bytes=0;
    std::deque<unsigned> fifo;
    VideoCore::Detail::TlouReadbackWatchSweepGate gate;
    unsigned tick=1;
    std::deque<unsigned> pending;
    for(unsigned i=0;i<1000000;++i) {
        if (!(i%997)) {
            if(!(i%9970)) { memo.Reset(); epoch=0; } else ++epoch;
            expected.fill(0); seen.fill(0);
        }
        unsigned k=g()%2048, mask=g()%4;
        unsigned before=seen[k];
        memo.Record((k%8)*4096ULL,(k/8%64)*64,(k/8%64)*64+31+(k/512),epoch,mask,
          [&](unsigned a){assert(a==1||a==2);seen[k]|=a;});
        expected[k]|=mask;
        assert(seen[k]==expected[k] && (seen[k]&before)==before);
        if(!(g()%7)) ++issued;
        bytes+=g()%1024;
        bool force=g()%53==0;
        auto publish=[&]{if(published<issued)fifo.push_back(issued);published=issued;bytes=0;};
        bool early=Vulkan::Detail::PublishCopyChunk(bytes,issued,published,[&]{return fifo.size()>1;});
        assert(early==(bytes>=4096&&issued!=published&&fifo.size()<2));
        if(force||early||bytes>=32768)publish();
        while(!fifo.empty()&&(force||g()%9==0)){
            assert(fifo.front()>completed);completed=fifo.front();fifo.pop_front();
        }
        if(force)assert(completed==issued);
        if(g()%19==0)++tick;
        if(g()%5==0)pending.push_back(tick);
        if(!pending.empty()){
            bool skip=gate.Unsubmitted(tick,pending.front());
            bool sweep=gate.ShouldSweep(tick);
            if(skip)assert(!sweep&&pending.front()==tick);
            if(pending.front()<tick&&g()%2==0) pending.pop_front();
        }
    }
    puts("1000000 access checks, FIFO model and submission transitions passed");
}
