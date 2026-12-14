// SPDX-License-Identifier: GPL-2.0-or-later
// Three synthetic binding patterns: sequential, recurring and scattered.
// Production tracker, copy budgets and RecordChunk, with single-threaded
// playback and modeled callbacks. No GPU, real guest waits or FPS here.
// No runtime AccessMemo or coarse rounding: this measures tracker work.
#include <cstdio>
#include <chrono>
#include <algorithm>
#include <random>
#include <cassert>
#include <cstddef>
#include "old.h"
#include "tlou_record_chunks_both.h"
#include "video_core/buffer_cache/tlou_wait_policy.h"
#include "budget39.h"
#include "video_core/renderer_vulkan/vk_barrier_tracker.h"
using namespace std::chrono;
template<class B> auto run(B& t, int n, unsigned pattern){
 using A=std::conditional_t<std::is_same_v<B,Old::BarrierTracker>,Old::Access,Vulkan::Access>;
 constexpr bool old=std::is_same_v<B,Old::BarrierTracker>;
 std::conditional_t<old,OldBudget::InlineUploadBudget,VideoCore::Detail::InlineUploadBudget> budget;
 Vulkan::RecordChunk chunk;
 unsigned long long total=0;
 std::array<unsigned char,8192> src{},dst{};
 std::atomic<u64> done{0};
 u64 issued=0,epoch=0;
 auto drain=[&]{chunk.Execute(0);assert(done.load(std::memory_order_acquire)==issued);};
 for(int frame=0;frame<n;frame++){
   t.Clear();
   for(unsigned draw=0;draw<2200;draw++){
     if(draw%128==0)t.Clear();
     if(draw%220==0){drain();++epoch;}
     if(draw%40==0){
       const u64 bytes=draw%220==0?8192:768;
       src[bytes-1]=static_cast<unsigned char>(bytes/256);
       auto copy=[&,bytes]{std::memcpy(dst.data(),src.data(),bytes);};
       if(budget.Admit(epoch,bytes,done.load()==issued))copy();
       else assert(chunk.Push([&,copy,seq=++issued](int){copy();done.store(seq,std::memory_order_release);done.notify_all();}));
     }
     if(draw%5<2){
       // Model push constants + descriptor template. Only CPU recording is executed.
       std::array<u64,16> data{};data[0]=draw;
       auto constants=[&,data](int){total=total*31+data[0];};
       auto descriptors=[&,draw](int){total=total*31+draw*3;};
       if constexpr(old){assert(chunk.Push(constants));assert(chunk.Push(descriptors));}
       else assert(chunk.Push([=](int c){constants(c);descriptors(c);}));
     }
     if(chunk.Size()>=32768||(!old&&chunk.Size()>=8192&&done.load()!=issued))drain();
     bool flush=false;
     const auto start=[&](unsigned b)->u64{
       const u64 offset=pattern==0?draw*108:pattern==1?(draw%12)*256:((draw*17+b*139)%256)*256;
       return offset+ b*65536;
     };
     for(unsigned b=0;b<8;b++){
       if constexpr(!std::is_same_v<B,Old::BarrierTracker>) if(flush) break;
       const auto x=start(b);
       if constexpr(std::is_same_v<B,Old::BarrierTracker>)
         flush|=t.FindRange({4,x,x+95},A::Write) || (b<2&&t.FindRange({4,x,x+95},A::Read));
       else flush|=t.HasHazard({4,x,x+95},b<2);
     }
     if(flush){++total;t.Clear();}
     for(unsigned b=0;b<8;b++){
       const auto x=start(b);
       if(b<2)t.InsertRange({4,x,x+95},A::Write);
       t.InsertRange({4,x,x+95},A::Read);
     }
   }
   drain();assert(dst[8191]==32 && dst[767]==3);total+=t.Size()+dst[8191]+dst[767];
 }
 return total;
}
int main(){
 Old::BarrierTracker o; Vulkan::BarrierTracker v;
 std::mt19937 g(56);
 for(int i=0;i<250000;i++){
 if(i%537==0){o.Clear();v.Clear();}
 u64 k=(g()%3)*32+1,x=g()%40000,y=x+g()%190;
 auto a=g()%2?Old::Access::Write:Old::Access::Read;
 auto b=Vulkan::Access(a);
 o.InsertRange({k,x,y},a);v.InsertRange({k,x,y},b);
 for(int j=0;j<6;++j){
  u64 z=g()%40000;
  assert(v.HasHazard({k,z,z+3},true)==(o.FindRange({k,z,z+3},Old::Access::Write)||o.FindRange({k,z,z+3},Old::Access::Read)));
  assert(o.FindRange({k,z,z+3},a)==v.FindRange({k,z,z+3},b));
 }
 assert(o.Size()==v.Size());
 }
 puts("250000 inserts / 1500000 queries parity OK");
 for(unsigned p=0;p<3;p++){
 double l[9],r[9];
 for(int i=0;i<9;i++){
 unsigned long long a,b;
 auto measure=[&](auto& t, auto& c){auto before=steady_clock::now();c=run(t,8,p);return duration<double,std::milli>(steady_clock::now()-before).count()/8;};
 if(i%2){r[i]=measure(v,b);l[i]=measure(o,a);}else{l[i]=measure(o,a);r[i]=measure(v,b);}
 assert(a==b);
 }
 std::sort(l,l+9);std::sort(r,r+9);printf("%d 2200 x 8 median %.4f -> %.4f ms delta %.4f\n",p,l[4],r[4],l[4]-r[4]);
 }
}
