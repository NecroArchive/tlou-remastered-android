#include "pm4.h"
#include "dirty.inc"
using Op=AmdGpu::PM4ItOpcode;
namespace D=AmdGpu::Detail;
constexpr auto routes=[]{
 auto t=D::Pm4Routes<Op,Regs>();
 for(auto& x:t)x.pipelined=x.set||x.draw;
 t[16].pipelined=true;
 return t;
}();
constexpr auto compact=[]{
 std::array<D::CompactRoute,256> out;
 for(unsigned i=0;i<256;i++)out[i]=D::CompactRoute(routes[i]);
 return out;
}();
static void checkpm(){
 for(unsigned i=0;i<256;i++){
  auto c=compact[i];auto r=routes[i];
  assert(c.Base()==r.base&&c.Registers()==r.registers&&c.Pipelined()==r.pipelined&&c.Set()==r.set);
  assert(c.Counts()==(u64(r.set)|(u64(r.draw)<<23)));
 }
 std::mt19937 g(85);
 for(unsigned j=0;j<200000;j++){
  RegDirty a{},b{};
  unsigned pos=g()%Regs::NumRegs;
  unsigned n=1+g()%std::min(Regs::NumRegs-pos,1u<<(j%15));
  a.Mark(pos,n);D::MarkBounded(b,pos,n);
  assert(a.words_set==b.words_set&&a.blocks==b.blocks);
 }
 puts("pm4 parity 256 opcode records + 200000 bounded sets");
}
struct CmdStream {
 std::array<u32,Regs::NumRegs> bank{};
 RegDirty dirty;
 std::vector<u32> data,indices;
 std::atomic<u32> queued{},opcode{};
 unsigned packets=0;
 U counts=0;
 CmdStream(bool light,unsigned pattern,unsigned cmds){
  std::mt19937 g(0x25+pattern);
  unsigned draws=light?1184:2130;
  unsigned n=(4194304ULL*draws)/(light?196210:182487);
  unsigned sets=n*(light?2094699ULL:2095197ULL)/4194304;
  std::vector<Op> ops(n,Op::Nop);
  for(unsigned j=0;j<sets;j++)ops[j]=std::array{Op::SetShReg,Op::SetContextReg,Op::SetShReg,Op::SetUconfigReg}[g()%4];
  for(unsigned j=sets;j<sets+draws;j++)ops[j]=Op::DrawIndex2;
  if(pattern%2)std::shuffle(ops.begin(),ops.end(),g);
  else std::stable_sort(ops.begin(),ops.end(),[](auto a,auto b){return a<b;});
  for(unsigned i=0;i<n;i++){
   if(i==indices.size()*n/cmds)indices.push_back(data.size());
   unsigned w=pattern<2?1+g()%4:1+g()%16;
   if(!routes[u32(ops[i])].set)w=1;
   data.push_back(0xc0000000|(w<<16)|(u32(ops[i])<<8));
   data.push_back(g()%480);
   while(w--)data.push_back(g());
  }
  indices.push_back(data.size());assert(indices.size()==cmds+1);
 }
 template<int v>[[gnu::noinline]] U step(unsigned i,bool light){
  U result=0;
  for(auto pos=indices[i];pos<indices[i+1];){
   if(queued.load(std::memory_order_acquire))std::abort();
   const auto* p=data.data()+pos;
   u32 op=(p[0]>>8)&255,w=(p[0]>>16)&16383;
   opcode.store(op,std::memory_order_relaxed);
   auto r=routes[op];auto c=compact[op];
   counts+=v==1?c.Counts():r.counts;
   ++packets;
   if(v==1?c.Set():r.set){
    u32 first=(v==1?c.Base():r.base)+p[1];
    if(w&&first+w<=Regs::NumRegs){
     D::CopyRegisterWords(bank.data()+first,p+2,w);
     if(light){
      if constexpr(v==2)D::MarkBounded(dirty,first,w);
      else dirty.Mark(first,w);
     }
    }
   }
   pos+=w+2;
  }
  result=bank[i%480+0x2c00]+dirty.words_set;
  dirty.ForEach([&](unsigned j){result+=bank[j*32];});
  dirty.Clear();
  return result;
 }
 template<int v>U finish(){
  U h=packets+((counts>>(v==1?23:32))*31)+(counts&((U(1)<<(v==1?23:32))-1));
  for(auto x:bank)h=h*31+x;
  return h;
 }
};
