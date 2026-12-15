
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
#include "tree0.h"
#include "tree1.h"
#include "tree2.h"
struct R{U k,x,y;bool wr;};
template<class B>using A=std::conditional_t<std::is_same_v<B,T0::BarrierTracker>,T0::Access,std::conditional_t<std::is_same_v<B,T1::BarrierTracker>,T1::Access,T2::Access>>;
void parity(){
 T0::BarrierTracker a;T1::BarrierTracker b;T2::BarrierTracker c;
 std::mt19937_64 g(667);
 for(int i=0;i<400000;i++){
  if(i%503==0){a.Clear();b.Clear();c.Clear();}
  U k=(g()%4)*0x200000+1,x=g()%30000,y=x+g()%240;
  int t=1+g()%2;
  auto add=[&](auto& v){v.InsertRange({k,x,y},A<std::decay_t<decltype(v)>>(t));};
  add(a);add(b);add(c);
  assert(a.Size()==b.Size()&&a.Size()==c.Size());
  for(int j=0;j<5;j++){
   U p=g()%30000,q=p+g()%50;
   auto test=[&](auto& v){return v.HasHazard({k,p,q},j&1);};
   assert(test(a)==test(b)&&test(a)==test(c));
  }
 }
 puts("tree parity 400000 inserts and 2000000 probes");
}
struct Memo{U k,x,y;unsigned epoch,access;};
struct Frame{
 std::vector<std::unique_ptr<Program>> progs;
 std::array<U,4096> tables;
 std::vector<unsigned> ids,roots;
 std::vector<R> ranges;
 unsigned count,cmds;
 Frame(int light,unsigned pattern,unsigned width){
  std::mt19937 g(1415+pattern);
  cmds=light?1814:3630;count=light?2622:4925;
  for(unsigned i=0;i<4096;++i)tables[i]=reinterpret_cast<U>(&tables[(i+1)%4096]);
  for(unsigned i=0;i<634;i++){
   auto p=std::make_unique<Program>();p->words.resize(8+g()%64);
   unsigned n=g()%2?1:2+g()%6;for(unsigned j=0;j<n;++j)p->plan.push_back({j?int(j-1):-1,0,8,false});
   progs.push_back(std::move(p));
  }
  for(unsigned i=0;i<count;++i){ids.push_back(g()%634);roots.push_back(g()%4096);}
  for(unsigned i=0;i<cmds;i++)for(unsigned j=0;j<width;j++){
   U addr=pattern==0?i*108:pattern==1?(i%12)*256:pattern==2?g()%8192*256:(j<2?i*108:g()%32*4096);
   addr+=j*8388608;
   ranges.push_back({0x1000000+(j%3)*256,addr,addr+95,j==0||(!light&&j==1)});
  }
 }
};
template<int mode>double run(Frame& f,unsigned width,unsigned limit,U& digest){
 using B=std::conditional_t<(mode<=2),T0::BarrierTracker,std::conditional_t<mode==3,T1::BarrierTracker,T2::BarrierTracker>>;
 B t;Memo memo[512]{};unsigned epoch=1;
 World w;Cache cache;
 for(U p=0;p<4096;++p){w.add<(mode>=2)>(p*65536,64);if(p%7>=2)w.sub<(mode>=2)>(p*65536,64);}
 U sum=0;
 auto start=std::chrono::steady_clock::now();
 for(int rep=0;rep<4;rep++){
 unsigned s=0;
 for(unsigned i=0;i<f.cmds;++i){
  if(i%limit==0){t.Clear();++epoch;}
  if(i%24==0){U a=(i%4096)*65536ULL+8192;w.add<(mode>=2)>(a,64);w.sub<(mode>=2)>(a,64);}
  while(s*f.cmds<(i+1)*f.count){
   auto& plan=cache.get<(mode!=0)>(f.progs[f.ids[s]].get());
   U root=f.tables[f.roots[s++]];
   U lo=reinterpret_cast<U>(f.tables.data());
   auto mapped=[&](U a,U n){return a>=lo&&a+n<=lo+sizeof(f.tables);};
   auto dirty=[&](U a,U n){return w.dirty<(mode>=2),(mode>=2)>(((a-lo)/8)*65536+(i%3?128:0),n);};
   bool clean;
   if constexpr(!mode)clean=OldVulkan::Detail::CleanSrt(plan,std::as_bytes(std::span{&root,1}),mapped,dirty);
   else clean=Vulkan::Detail::CleanSrt(plan,std::as_bytes(std::span{&root,1}),mapped,dirty);
   sum=sum*31+clean+plan.size();
  }
  auto rows=std::span(f.ranges).subspan(i*width,width);
  for(auto r:rows)if(t.HasHazard({r.k,r.x,r.y},r.wr)){sum=sum*31+i;t.Clear();++epoch;break;}
  for(auto [k,x,y,wr]:rows){
   if(!wr){x&=~U(4095);y|=4095;}
   auto add=[&](unsigned a){
    U h=k^x*0x9E3779B97F4A7C15ull^(y<<13)^(U(a)<<61);
    h=(h^(h>>31))*0xFF51AFD7ED558CCDull;
    auto& m=memo[(h^(h>>29))%512];
    if(m.epoch==epoch&&m.k==k&&m.x==x&&m.y==y&&m.access==a)return;
    t.InsertRange({k,x,y},A<B>(a));m={k,x,y,epoch,a};
   };
   if(wr)add(2);add(1);
  }
 }
 sum=sum*31+t.Size();
 }
 digest=sum;return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/4;
}
int main(){
 parity();verify<true>();
 for(int light:{0,1})for(unsigned p:{0,1,2,3})for(unsigned width:{4,7})for(unsigned limit:{16,128}){
 Frame f(light,p,width);
 for(int round=0;round<11;round++){
 U expected=0;
 for(int a=0;a<5;a++){
 int m=(round+(round%2?4-a:a))%5;U check=0;
 static constexpr decltype(&run<0>) fn[]={run<0>,run<1>,run<2>,run<3>,run<4>};
 double ms=fn[m](f,width,limit,check);
 if(!a)expected=check;else assert(expected==check);
 printf("mix,%d,%u,%u,%u,%d,%d,%.6f,%llu\n",light,p,width,limit,round,m,ms,(unsigned long long)check);
 }
 }
 }
}
