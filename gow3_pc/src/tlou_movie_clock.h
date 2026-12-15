// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdint.h>

/* One clock per decoder. Only decoded display pictures advance it. Input
 * packet timestamps can be opaque game data and can arrive in B-frame order. */
typedef struct {
    uint64_t next_ns, carry, frames;
    int num, den;
} TlouMovieClock;

static inline int tlou_movie_rate_valid(int num, int den) {
    return den > 0 && num >= 20LL * den && num <= 60LL * den;
}

static inline uint64_t tlou_movie_deadline(TlouMovieClock *c, uint64_t now,
                                            int num, int den) {
    /* No trustworthy AVC timing: retain the console's ceiling. Never invent
     * an SPS rate for the guest, or assume a 90 kHz unit for input PTS. */
    if (!tlou_movie_rate_valid(num, den)) {
        num = 60;
        den = 1;
    }
    const uint64_t numerator = UINT64_C(1000000000) * (unsigned)den;
    const uint64_t period = numerator / (unsigned)num;
    if (num != c->num || den != c->den) {
        *c = (TlouMovieClock){.num=num, .den=den};
    }
    /* A short preroll lets the title fill its initial queue. On stalls do
     * not repay accumulated time by decoding a burst of stale pictures. */
    if (++c->frames < 4) return now;
    if (!c->next_ns || (now > c->next_ns && now-c->next_ns >= period)) {
        c->next_ns = now;
        c->carry = 0;
    }
    const uint64_t target = c->next_ns;
    c->next_ns += (numerator + c->carry) / (unsigned)num;
    c->carry = (numerator + c->carry) % (unsigned)num;
    return target > now ? target : now;
}
