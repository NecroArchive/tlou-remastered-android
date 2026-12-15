#define TLOU_TEST_ARM_POLL 1
#include "video_core/renderer_vulkan/tlou_host_copy_wait.h"
#include "target_wait.h"
#include <cassert>
#include <cstdio>
using namespace TlouTarget;
int main() {
    for(U a=0;a<140;a++)for(U b=0;b<140;b++){
        auto p=Split(30,110,a,b,true);
        assert(p.Total()==80);
        if(a>b || b>110)assert(p.unknown==80);
        else {
            assert(p.callback==std::max<U>(30,b)-std::max<U>(30,a));
            assert(p.tail==110-std::max<U>(30,b));
        }
        assert(Split(30,110,a,b,false).unknown==80);
    }
    Probe p;
    std::atomic<U> done{}, ready{};
    U data=0;
    std::thread worker([&]{
        for(U i=1;i<=40000;i++){
            while(ready.load(std::memory_order_acquire)<i)std::this_thread::yield();
            p.Record(i,[&]{data=i;});
            done.store(i,std::memory_order_release);
            done.notify_all();
        }
    });
    for(U i=1;i<=40000;i+=2){
        const bool early=(i%4==1);
        if(early){
            ready.store(i+1,std::memory_order_release);
            Vulkan::Detail::WaitForHostCopySequence(done,i+1,true);
        }
        assert(p.Arm(i+1) && !p.Arm(i+2));
        U publish=Ns(Clock::now());
        ready.store(i+1,std::memory_order_release);
        Vulkan::Detail::WaitForHostCopySequence(done,i+1,true);
        U wake=Ns(Clock::now());
        assert(data==i+1);
        auto result=p.Take(i+1,publish,wake);
        assert(result.Total()==wake-publish);
        assert(early ? result.unknown==result.Total() : result.unknown==0);
    }
    worker.join();
    puts("19600 interval pairs, 40000 ordered copies, 20000 exact waits OK");
}
