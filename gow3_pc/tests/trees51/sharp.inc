#include "shader_recompiler/tlou_sharp_run.h"
#include "sharp0.h"
#include "sharp1.h"
#include "sharp2.h"
#include <barrier>
using Buf=std::array<u32,4>;
using Img=std::array<u32,8>;
template<int n,class T>using Fetch=std::conditional_t<n==0,S0::SharpFetch<T>,std::conditional_t<n==1,S1::SharpFetch<T>,S2::SharpFetch<T>>>;
template<class T>auto create(std::mt19937& g,int mix,unsigned n){
 S0::SharpFetch<T> f{};
 unsigned first=g()%240;
 for(unsigned i=0;i<T{}.size();i++){
  f.offsets[i]=mix==0?first+i:g()%256;
  f.immediates[i]=g();
 }
 f.load_mask=mix==0||mix==1?255:mix==2?0:g();
 if(mix==4)f.offsets[n%T{}.size()]=65535;
 f.PlanFetch();return f;
}
template<int n,class T>auto convert(const S0::SharpFetch<T>& src){
 Fetch<n,T> f{};
 static_assert(sizeof(f)==sizeof(src));
 f.immediates=src.immediates;f.load_mask=src.load_mask;f.offsets=src.offsets;f.PlanFetch();
 return f;
}
template<class T,unsigned N>void testfetch(){
 std::mt19937 g(997);u32 flat[256]{};
 for(unsigned i=0;i<150000;i++){
  auto a=create<T>(g,i%5,i/5);auto b=convert<1>(a);auto c=convert<2>(a);
  flat[g()%256]=g();T x{},y{},z{};x.fill(0xdeadbeef);y=z=x;
  auto test=[&](auto& f,T& v){return f.template Fetch<N>(flat,&v);};
  bool ok=test(a,x);
  assert(test(b,y)==ok&&test(c,z)==ok&&x==y&&x==z);
  b.valid_prefix_plus_one=c.valid_prefix_plus_one=0;
  assert(test(b,y)==ok&&test(c,z)==ok&&x==y&&x==z);
 }
}
template<int n>struct Descs {
 std::vector<Fetch<n,Buf>> data;
 std::array<u32,256> flat;
 Descs(unsigned width,int mix){
  std::mt19937 g(41);
  for(auto& v:flat)v=g();
  for(unsigned i=0;i<634*width;i++)data.push_back(convert<n>(create<Buf>(g,(g()%100<static_cast<unsigned>(mix))?0:1+g()%3,i)));
 }
 [[gnu::noinline]] U read(unsigned idx,unsigned width,unsigned i){
  flat[i%256]+=i;
  U sum=0;
  for(unsigned j=0;j<width;j++){
   Buf x;
   if(data[idx*width+j].Fetch(flat.data(),&x))sum+=U(x[0]^x[2])+(x[1]^x[3]);
  }
  return sum;
 }
};
