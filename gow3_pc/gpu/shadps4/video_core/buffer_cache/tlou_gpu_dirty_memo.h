#pragma once
#include <array>
#include <atomic>
#include <algorithm>
#include <cstdint>
#include <limits>
#include <shared_mutex>
namespace VideoCore::Detail {
class CleanRangeEpoch {
 using U=std::uint64_t;
 static inline std::atomic<U> next{1};
 const U id=next.fetch_add(1,std::memory_order_relaxed);
 std::array<std::atomic<U>,4096> epochs{};
 std::atomic<U> wide{0};
 static U bucket(U p){return (p^(p>>12)^(p>>24))&4095;}
 struct Memo {U owner,addr,size,epoch,wide;bool dirty;};
 static inline thread_local std::array<Memo,4096> recent{};
public:
 // Caller owns the exact range-set exclusive lock; invalidate BEFORE mutation.
 void before_add(U a,U n){
  if(!n)return;
  if(n-1>std::numeric_limits<U>::max()-a){wide.fetch_add(1,std::memory_order_acq_rel);return;}
  U p=a>>16,last=(a+n-1)>>16;
  if(last-p>=64){wide.fetch_add(1,std::memory_order_acq_rel);return;}
  for(;p<=last;++p)epochs[bucket(p)].fetch_add(1,std::memory_order_acq_rel);
 }
 template<bool positive,class Read> bool query(U a,U n,std::shared_mutex& lock,Read read)const{
  if(!n||n-1>std::numeric_limits<U>::max()-a||(a>>16)!=((a+n-1)>>16)){
   std::shared_lock guard(lock);U lo=0,hi=0;return !read(lo,hi);
  }
  U b=bucket(a>>16);
  auto& m=recent[b];
  if(m.owner==id&&(!m.dirty?(a>=m.addr&&a+n<=m.size):(positive&&a<m.size&&a+n>m.addr))&&
     m.wide==wide.load(std::memory_order_acquire)&&
     m.epoch==epochs[b].load(std::memory_order_acquire))return m.dirty;
  std::shared_lock guard(lock);
  U lo=0,hi=0;
  bool clean=read(lo,hi);
  if(clean||positive)m={id,std::max<U>(lo,a&~65535ULL),std::min<U>(hi,(a&~65535ULL)+65536),epochs[b].load(std::memory_order_relaxed),wide.load(std::memory_order_relaxed),!clean};
  return !clean;
 }
};
} // namespace VideoCore::Detail
