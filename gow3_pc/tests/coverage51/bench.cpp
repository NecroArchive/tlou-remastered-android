
#include <array>
#include <atomic>
#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <mutex>
#include <random>
#include <shared_mutex>
#include <span>
#include <thread>
#include <unordered_map>
#include <vector>
#include "exact_range_set.h"
#include "video_core/buffer_cache/tlou_gpu_dirty_memo.h"
using VideoCore::Detail::CleanRangeEpoch;
#include "page.h"
#include "old_command_hot.h"
#include "video_core/renderer_vulkan/tlou_command_hot.h"
using U=std::uint64_t;
struct Node {int parent;unsigned offset,extent;bool dynamic;};
struct Program {std::vector<unsigned> words;std::vector<Node> plan;};
[[gnu::noinline]] const void* ProgramCode(const Program* p){return p->words.data();}
using Plan=std::vector<Node>;
struct Cache {
 std::unordered_map<const void*,Plan> map;
 std::array<std::pair<const void*,const Plan*>,2048> memo{};
 [[gnu::noinline]] const Plan& miss(const Program* p,const void* k,std::pair<const void*,const Plan*>& m){
  auto [it,fresh]=map.try_emplace(k);if(fresh)it->second=p->plan;
  m={k,&it->second};return it->second;
 }
 template<bool opt>const Plan& get(const Program* p){
  const void* k=opt?static_cast<const void*>(p):ProgramCode(p);
  auto tag=reinterpret_cast<std::uintptr_t>(k)>>4;
  auto& m=memo[(tag^(tag>>7))&2047];if(m.first==k&&m.second)return *m.second;
  return miss(p,k,m);
 }
};
struct World {
 VideoCore::RangeSet ranges;
 std::shared_mutex lock;
 CleanRangeEpoch memo;
 std::array<std::atomic<U>,64> ever{};
 template<bool opt>void add(U a,U n){
  std::unique_lock guard(lock);
  // Model a miss of the separate repeated-add cache.
  if constexpr(opt)memo.before_add(a,n);
  if(n)for(U p=a>>16;p<=((a+n-1)>>16);++p)ever[(p&4095)>>6].fetch_or(1ULL<<(p&63),std::memory_order_relaxed);
  ranges.Add(a,n);
 }
 template<bool positive=false>void sub(U a,U n){std::unique_lock guard(lock);if constexpr(positive)memo.before_add(a,n);ranges.Subtract(a,n);}
 template<bool opt,bool positive=false>bool dirty(U a,U n){
  if(!n)return false;
  bool may=false;
  for(U p=a>>16;p<=((a+n-1)>>16);++p)may|=bool(ever[(p&4095)>>6].load(std::memory_order_relaxed)&(1ULL<<(p&63)));
  if(!may)return false;
  if constexpr(opt)return memo.query<positive>(a,n,lock,[&](U& lo,U& hi){return ranges.CleanGap(a,n,lo,hi);});
  else{std::shared_lock g(lock);return ranges.Intersects(a,n);}
 }
};
template<bool positive>static void verify(){
 World w;
 std::mt19937_64 r(1671);
 for(unsigned i=0;i<250000;++i){
  U a=(r()%4096)*65536+(r()%256)*64,n=1+r()%32768;
  if(i%3==0)w.add<true>(a,n);else if(i%3==1)w.sub<positive>(a,n);
  U q=(i%2==0?a:(r()%4096)*65536+(r()%128)*64),s=1+r()%8192;
  bool expected=w.dirty<false>(q,s);
  assert((w.dirty<true,positive>(q,s)==expected));assert((w.dirty<true,positive>(q,s)==expected));
 }
 World x;
 constexpr U a=65536+32;
 x.add<true>(65536,8);
 std::atomic<unsigned> ready{0},ack{~0u};
 std::thread writer([&]{
  for(unsigned i=1;i<=8000;++i){
   while(ack.load(std::memory_order_acquire)!=2*i-2)std::this_thread::yield();
   x.add<true>(a,8);ready.store(2*i-1,std::memory_order_release);
   while(ack.load(std::memory_order_acquire)!=2*i-1)std::this_thread::yield();
   x.sub<positive>(a,8);ready.store(2*i,std::memory_order_release);
  }
 });
 for(unsigned i=1;i<=8000;++i){
  assert((!x.dirty<true,positive>(a,8)));assert((!x.dirty<true,positive>(a,8)));ack.store(2*i-2,std::memory_order_release);
  while(ready.load(std::memory_order_acquire)!=2*i-1)std::this_thread::yield();
  assert(((x.dirty<true,positive>(a,8))));assert(((x.dirty<true,positive>(a,8))));ack.store(2*i-1,std::memory_order_release);
  while(ready.load(std::memory_order_acquire)!=2*i)std::this_thread::yield();
  assert((!x.dirty<true,positive>(a,8)));
 }
 writer.join();
 // Wide add must invalidate a cached negative in every covered bucket.
 x.add<true>(0,8);assert((!x.dirty<true,positive>(32,8)));x.add<true>(0,65*65536);assert((x.dirty<true,positive>(32,8)));
 // Cache must not cross object lifetimes or owner identity.
 World y;y.add<true>(0,8);assert((!y.dirty<true,positive>(32,8)));assert((x.dirty<true,positive>(32,8)));
 puts("parity=500000 randomized queries + ordered cross-thread queries + wide/owner checks");
}
struct Event{unsigned p,root;U addr,size;bool mutation;};
template<int mode>double run(const std::vector<Page>& pages,const std::vector<std::unique_ptr<Program>>& progs,const std::vector<Event>& ev,std::array<U,4096>& tables,unsigned reps,U& digest,unsigned coverage,unsigned dirty_pct){
 World w;Cache cache;
 for(U p=0;p<4096;++p)if((p*17)%100<coverage)w.add<(mode==2||mode==4)>(p*65536,dirty_pct==100?65536:64);
 for(U p=0;p<4096;++p)if((p*17)%100<coverage&&((p*37+13)%100>=dirty_pct))w.sub<(mode==2||mode==4)>(p*65536,65536);
 std::vector<Run> spans;spans.reserve(2048);
 auto begin=std::chrono::steady_clock::now();U sum=0;
 for(unsigned i=0;i<reps;++i){unsigned index=0;for(auto e:ev){
  if(index<pages.size()) {sum=sum*31+process<std::conditional_t<(mode>=3),Words,Scalar>>(pages[index],spans);++index;}
  if(e.mutation){w.add<(mode==2||mode==4)>(e.addr,e.size);w.sub<(mode==2||mode==4)>(e.addr,e.size);}
  auto& plan=cache.get<(mode!=0)>(progs[e.p].get());
  U root=reinterpret_cast<U>(&tables[e.root]);
  auto mapped=[&](U a,U n){U lo=reinterpret_cast<U>(tables.data());return a>=lo&&a+n<=lo+sizeof(tables);};
  auto dirty=[&](U a,U n){U lo=reinterpret_cast<U>(tables.data());return w.dirty<(mode==2||mode==4),(mode==2||mode==4)>(((a-lo)/8)*65536+e.addr%65536,n);};
  bool clean;
  if constexpr(mode==0)clean=OldVulkan::Detail::CleanSrt(plan,std::as_bytes(std::span{&root,1}),mapped,dirty);
  else clean=Vulkan::Detail::CleanSrt(plan,std::as_bytes(std::span{&root,1}),mapped,dirty);
  sum=sum*31+clean+plan.size();
 }}
 digest=sum;return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count()/reps;
}
int main(){
 verify<false>();verify<true>();
 std::mt19937 r(3141);
 std::array<U,4096> tables{};for(unsigned i=0;i<4096;++i)tables[i]=reinterpret_cast<U>(&tables[(i+1)%4096]);
 for(int light:{0,1})for(unsigned locality:{0u,95u})for(unsigned writes:{64u,256u})for(unsigned coverage:{25u,100u})for(unsigned dirty_pct:{25u,100u}){
  std::vector<std::unique_ptr<Program>> progs;
  for(unsigned i=0;i<634;++i){
   auto p=std::make_unique<Program>();p->words.resize(8+r()%64);
   unsigned n=r()%2?1:2+r()%6;for(unsigned j=0;j<n;++j)p->plan.push_back({j?int(j-1):-1,0,8,false});
   progs.push_back(std::move(p));
  }
  unsigned count=light?2622:4925;
  std::vector<Event> ev;
  for(unsigned i=0;i<count;++i){
   unsigned root=r()%100<locality?r()%16:r()%4096;
   ev.push_back({unsigned(r()%634),root,U(r()%4096)*65536+(r()%3?128:0),64,i%std::max(1u,count/writes)==0});
  }

  // Page calls are unknown. Vary them independently of scene and keep a zero control.
  for(unsigned n : {0u,4u,64u}){
   std::mt19937 prng(1234);
   std::vector<Page> pages;
   for(unsigned i=0;i<n;i++)
    pages.push_back(make_page(prng,coverage==25?4:256,4,dirty_pct==100 && i%4==0));
   for(int p=0;p<11;p++){
    U expected=0;
    for(int j=0;j<5;j++){
     int mode=(p+j)%5;U check=0;
     using Fn=decltype(&run<0>);
     static constexpr Fn fn[]={run<0>,run<1>,run<2>,run<3>,run<4>};
     double ms=fn[mode](pages,progs,ev,tables,6,check,coverage,dirty_pct);
     if(j==0)expected=check;else assert(expected==check);
     printf("mix,%d,%u,%u,%u,%u,%u,%d,%d,%.6f,%llu\n",light,locality,writes,coverage,dirty_pct,n,p,mode,ms,(unsigned long long)check);
    }
   }
  }
 }
}
