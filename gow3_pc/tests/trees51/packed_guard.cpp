// SPDX-License-Identifier: GPL-2.0-or-later
#include <cassert>
#include <mutex>
#include <random>
#include <thread>
#include <vector>
#include <cstdio>
#include "packed.h"
#include "exact_range_set.h"

int main() {
    using U=std::uint64_t;
    VideoCore::Detail::PackedRanges memo;
    VideoCore::RangeSet r;
    std::shared_mutex lock;
    auto change=[&](U a,U n,bool add){
        std::unique_lock hold(lock);
        memo.before_add(a,n);
        if(add) r.Add(a,n);else r.Subtract(a,n);
    };
    auto check=[&](U a,U n){
        auto query=[&](U& lo,U& hi){return r.CleanGap(a,n,lo,hi);};
        auto got=memo.query<true>(a,n,lock,query);
        assert(got==r.Intersects(a,n));
    };
    std::mt19937_64 g(264);
    constexpr U max=U{1}<<40;
    const U bases[]={0,65536,4097ULL*65536,max-65536};
    for(auto a:bases){
        change(a,65536,true);check(a,65536);check(a+65535,1);
        change(a,65536,false);check(a,65536);check(a+65535,1);
        change(a+65535,1,true);check(a,65535);check(a+65535,1);
    }
    for(unsigned i=0;i<160000;i++){
        U a=bases[g()%4]+g()%65536,n=std::min<U>(max-a,1+g()%131072);
        change(a,n,g()%2);
        for(auto b:bases)check(b+g()%65536,1+g()%1024);
    }
    change(0,max,false);
    for(auto a:bases)check(a,65536);
    change(0,max,true);
    for(auto a:bases)check(a,65536);
    std::vector<std::thread> pool;
    for(int i=0;i<4;i++) pool.emplace_back([&,i]{
        for(int j=0;j<100000;j++)check(bases[(j+i)%4]+(j&65535),1);
    });
    for(auto& t:pool)t.join();
    puts("packed: boundary, collision, full invalidation, 640000 random and 400000 concurrent reads passed");
}
