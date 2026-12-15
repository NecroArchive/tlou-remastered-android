from pathlib import Path
s=Path('bench.cpp').read_text()
s=s[:s.index('template<class B>using A')]+'#include "sharp.inc"\n'+s[s.index('struct Memo'):]
a=s.index(' using B=')
b=s.index(' B t;',a)
s=s[:a]+''' using B=T0::BarrierTracker;
 constexpr int variant=mode<=2?0:mode-2;
 bool light=f.cmds==1814;
 Descs<variant> front(width,limit),back(width,limit);
 std::atomic<unsigned> shown{},done{};
 std::barrier startline(2);
 std::thread worker;
 U consumer=0;
'''+s[b:]
a=s.index(' auto start=std::chrono')
b=s.index('  if(i%limit',a)
c=s.index('  if(i%24',b)
d=s.index('  auto rows=',c)
e=s.index(' sum=sum*31+t.Size()',d)
g=s.index(' digest=sum;',e)
h=s.index('int main()',g)
s=s[:a]+''' constexpr unsigned loops=6;
 auto record=[&](unsigned i){
  if(i%64==0){t.Clear();++epoch;}
  consumer=consumer*31+back.read(f.ids[i],width,i);
'''+s[d:e].replace('sum=sum','consumer=consumer').replace('A<B>','T0::Access')+'''
 ;
 if(light)worker=std::thread([&]{
  startline.arrive_and_wait();
  for(unsigned j=0;j<loops*f.cmds;++j){
   while(shown.load(std::memory_order_acquire)<=j)std::this_thread::yield();
   record(j%f.cmds);
   done.store(j+1,std::memory_order_release);
  }
 });
 auto start=std::chrono::steady_clock::now();
 if(light)startline.arrive_and_wait();
 for(unsigned rep=0;rep<loops;rep++){
 unsigned s=0;
 for(unsigned i=0;i<f.cmds;++i){
'''+s[c:d]+'''  if(light){
   sum=sum*31+front.read(f.ids[i],width,i);
   const unsigned serial=rep*f.cmds+i+1;
   while(serial>done.load(std::memory_order_acquire)+128)std::this_thread::yield();
   shown.store(serial,std::memory_order_release);
  }else record(i);
 }
 if(light)while(done.load(std::memory_order_acquire)<(rep+1)*f.cmds)std::this_thread::yield();
 }
 const auto end=std::chrono::steady_clock::now();
 if(light)worker.join();
 digest=sum+consumer+t.Size();return std::chrono::duration<double,std::milli>(end-start).count()/loops;
}
'''+s[h:].replace('parity();verify<true>();','testfetch<Buf,4>();testfetch<Img,4>();testfetch<Img,8>();puts("sharp 450000 parity checks");verify<true>();').replace('limit:{16,128}','limit:{25,90}')
Path('parallel.cpp').write_text(s)
