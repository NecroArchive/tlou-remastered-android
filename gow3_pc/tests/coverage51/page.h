// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <bitset>
#include "video_core/buffer_cache/tlou_page_coverage.h"
struct Scalar {
    std::bitset<4096> bits;
    void Mark(unsigned a, unsigned b) {
        for (; a < b; ++a) bits.set(a);
    }
    bool Contains(unsigned a, unsigned b) const {
        for (; a < b; ++a) if (!bits.test(a)) return false;
        return true;
    }
    template<class F> void Gaps(unsigned a, unsigned b, F emit) const {
        for (; a < b; ++a) if (!bits.test(a)) emit(a, 1);
    }
};
using Words = VideoCore::PageByteCoverage;
using Run = std::pair<unsigned,unsigned>;
struct Page {
    std::vector<Run> marks, queries;
    bool fetch = false;
};
template<class T>
[[gnu::noinline]] std::uint64_t process(const Page& page, std::vector<Run>& out) {
    T bits;
    out.clear();
    for (auto [a,b] : page.marks) bits.Mark(a,b);
    bool all = true;
    for (auto [a,b] : page.queries) {
        if (!page.fetch) all = all && bits.Contains(a,b);
        else bits.Gaps(a,b,[&](unsigned start, unsigned n) {
            if (!out.empty() && out.back().first + out.back().second == start)
                out.back().second += n;
            else out.emplace_back(start,n);
        });
    }
    std::uint64_t hash = all;
    for (auto [a,n] : out) hash = (hash * 1000003 + a) * 4099 + n;
    return hash;
}
inline Page make_page(std::mt19937& rng, unsigned width, unsigned count, bool fetch) {
    Page p;
    p.fetch = fetch;
    for (unsigned k=0;k<count;k++) {
        unsigned a = rng() % (4097-width);
        p.marks.emplace_back(a,a+width);
    }
    if (fetch || !count) p.queries.emplace_back(0,4096);
    else p.queries = p.marks;
    return p;
}
inline void verify_pages() {
    std::mt19937 rng(5112);
    std::vector<Run> a,b;
    auto check = [&](Page& p) {
        for (bool fetch : {false,true}) {
            p.fetch = fetch;
            auto x = process<Scalar>(p,a);
            auto y = process<Words>(p,b);
            assert(x==y && a==b);
        }
    };
    for (unsigned i=0;i<50000;i++) {
        Page p;
        for (unsigned j=rng()%20;j;j--) {
            unsigned lo = rng()%4097;
            p.marks.emplace_back(lo,lo+rng()%(4097-lo));
        }
        for (unsigned lo=0;lo<4096;) {
            unsigned hi=std::min(4096u,lo+1+unsigned(rng()%512));
            p.queries.emplace_back(lo,hi);
            lo=hi+rng()%128;
        }
        check(p);
    }
    for (unsigned lo=0;lo<=4096;++lo) {
        for (unsigned n : {0u,1u,63u,64u,65u,4096u}) {
            unsigned hi=std::min(4096u,lo+n);
            Page p{{{lo,hi}},{{0,lo},{lo,hi},{hi,4096}}};
            check(p);
            p.queries={{lo,hi}};
            check(p);
        }
    }
    Page striped;
    for(unsigned i=0;i<4096;i+=2) striped.marks.emplace_back(i,i+1);
    striped.queries={{0,4096}};
    check(striped);
    puts("99165 page fixtures, both operations, ordered runs checked");
}
