// SPDX-License-Identifier: GPL-2.0-or-later
#include "../src/tlou_movie_clock.h"
#include <assert.h>
#include <stdio.h>

static void test_rate(int num, int den) {
    TlouMovieClock clock={0};
    const uint64_t start=4000000000ULL;
    uint64_t now=start;
    for (int i=0;i<4;i++) assert(tlou_movie_deadline(&clock,start,num,den)==start);
    for (uint64_t frame=1;frame<=36000;frame++) {
        now=tlou_movie_deadline(&clock,now+(frame%7)*150000,num,den);
        assert(now==start+frame*1000000000ULL*den/num);
    }
    now+=30000000000ULL;
    assert(tlou_movie_deadline(&clock,now,num,den)==now);
    assert(tlou_movie_deadline(&clock,now,num,den)==now+1000000000ULL*den/num);
}
int main(void) {
    test_rate(24000,1001); test_rate(24,1); test_rate(25,1);
    test_rate(30000,1001); test_rate(30,1); test_rate(50,1);
    test_rate(60000,1001); test_rate(60,1);
    TlouMovieClock a={0},b={0};
    for(int i=0;i<4;i++) {
        tlou_movie_deadline(&a,1000,0,0);
        tlou_movie_deadline(&b,1000,30,1);
    }
    assert(tlou_movie_deadline(&a,1000,-1,1)==1000+16666666);
    assert(tlou_movie_deadline(&b,1000,30,1)==1000+33333333);
    assert(tlou_movie_deadline(&b,1100,24,1)==1100 && b.frames==1);
    assert(!tlou_movie_rate_valid(120,1) && !tlou_movie_rate_valid(1,0));
    assert(!tlou_movie_rate_valid(INT32_MAX,INT32_MAX));
    puts("Movie pacing: 288000 deadlines, stall, rate change, isolation and fallback passed");
}
