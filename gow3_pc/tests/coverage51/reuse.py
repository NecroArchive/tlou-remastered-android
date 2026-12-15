from pathlib import Path
p=Path('reuse.patch').read_text()
start=p.index('+    // Single detached')
end=p.index('\n     void Add(',start)
methods=''.join(row[1:]+'\n' for row in p[start:end].splitlines() if row.startswith('+'))
r=Path('exact_range_set.h').read_text()
Path('reuse_set.h').write_text(r.replace('    void Add(',methods+'    void Add(',1))
s=Path('bench.cpp').read_text().replace('#include "exact_range_set.h"','#include "reuse_set.h"\n#include "video_core/buffer_cache/gpu_range_cache_index.h"')
s=s.replace('struct World {','''template<bool reuse>struct RangeWorld {
 VideoCore::RangeSet::Spare spare;
 VideoCore::Detail::GpuRangeCacheIndex<> index;
 std::array<std::pair<U,U>,512> recent{};''')
a=s.index('  // Model a miss')
b=s.index(' template<bool opt,bool positive',a)
s=s[:a]+'''  auto slot=((a>>6)^(a>>18)^n)&511;
  if(recent[slot]==std::pair{a,n}) return;
  index.Replace(slot,a,n);
  recent[slot]={a,n};
  VideoCore::Detail::MarkGpuWriteWindows(ever.data(),4096,a,n);
  auto invalidate=[&]{if constexpr(opt)memo.before_add(a,n);};
  if constexpr(reuse) ranges.AddReusing(a,n,spare,invalidate);
  else {invalidate();ranges.Add(a,n);}
 }
 template<bool positive=false>void sub(U a,U n){
  std::unique_lock guard(lock);
  auto invalidate=[&]{if constexpr(positive)memo.before_add(a,n);};
  if constexpr(reuse) ranges.SubtractReusing(a,n,spare,invalidate);
  else {invalidate();ranges.Subtract(a,n);}
  index.ForCandidates(a,n,[&](size_t slot){
   auto [b,len]=recent[slot];
   if(len&&b<a+n&&a<b+len){recent[slot]={};index.Clear(slot);}
  });
 }
'''+s[b:]
s=s.replace('template<bool positive>static void verify(){','''using World=RangeWorld<true>;
template<bool positive>static void verify(){''')
s=s.replace(' World w;Cache cache;', ' RangeWorld<(mode>=3)> w;Cache cache;').replace('w.add<(','w.template add<(').replace('w.sub<(','w.template sub<(').replace('w.dirty<(','w.template dirty<(')
s=s.replace('int main(){','''int main(){
 RangeWorld<false> base;
 RangeWorld<true> next;
 std::mt19937_64 gen(88);
 for(int i=0;i<200000;i++){
  U a=gen()%1048576,n=1+gen()%4096;
  if(i%2){base.add<true>(a,n);next.add<true>(a,n);}
  else {base.sub<true>(a,n);next.sub<true>(a,n);}
  assert(base.ranges.Count()==next.ranges.Count());
  U q=gen()%1048576;
  assert((base.dirty<false>(q,32)==next.dirty<true,true>(q,32)));
  if(i%100==0){
   std::vector<std::pair<U,U>> x,y;
   base.ranges.ForEach([&](auto l,auto h){x.emplace_back(l,h);});
   next.ranges.ForEach([&](auto l,auto h){y.emplace_back(l,h);});
   assert(x==y);
  }
 }
 puts("200k mutations, 2k complete set comparisons with production add index");''')
s=s.replace('0u,4u,64u','0u,1u').replace('for(unsigned i=0;i<n;i++)','for(unsigned i=0;i<0;i++)')
s=s.replace('  if(e.mutation){','  if(e.mutation){').replace('w.template sub<(mode==2||mode==4)>(e.addr,e.size);','w.template sub<(mode==2||mode==4)>(e.addr+(i%2?e.size:0),e.size);')
s=s.replace('for(int p=0;p<11;p++){','''auto events=ev;
   if(n)for(auto& e:events){ e.size=4u<<(prng()%9); e.addr=(prng()%32)*65536+prng()%4096; }
   for(int p=0;p<11;p++){''').replace('(pages,progs,ev,tables,6,','(pages,progs,events,tables,8,')
s=s.replace('for(unsigned i=0;i<0;i++)\n    pages.push_back(make_page(prng,coverage==25?4:256,4,dirty_pct==100 && i%4==0));','')
Path('reuse.cpp').write_text(s)
