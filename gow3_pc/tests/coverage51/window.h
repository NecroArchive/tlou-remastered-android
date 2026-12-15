// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <array>
#include <atomic>
#include <cstdio>
#include <cstdlib>

namespace TlouWindow {
// Diagnostic only. Aggregate counts across producers. No guest addresses,
// clock reads, or callbacks in fault handling. Events can straddle a flip.
enum Event { InFlight, InFlightCovered, OneByte, Larger, PendingBytes,
             FetchEntered, FetchScanned, FetchPieces, FetchBytes, Count };
inline std::array<std::atomic<unsigned long long>, Count> counters{};
static_assert(std::atomic<unsigned long long>::is_always_lock_free);
inline void Note(Event key, unsigned long long n=1) {
    counters[key].fetch_add(n, std::memory_order_relaxed);
}
inline auto Drain() {
    std::array<unsigned long long, Count> totals{};
    for(unsigned i=0;i<Count;++i)
        totals[i]=counters[i].exchange(0,std::memory_order_relaxed);
    return totals;
}
inline void Report(unsigned frames) {
    const auto v=Drain();
    const char* memo=std::getenv("GOW3_GPU_DIRTY_MEMO");
    std::printf("TLOU coverage: frames=%u memo-requested=%d in-flight=%llu covered=%llu "
                "one-byte=%llu larger=%llu pending-bytes=%llu fetch-entered=%llu "
                "fetch-scanned=%llu fetch-pieces=%llu fetch-bytes=%llu\n",
                frames,int(memo && memo[0]=='1'),v[InFlight],v[InFlightCovered],
                v[OneByte],v[Larger],v[PendingBytes],v[FetchEntered],v[FetchScanned],
                v[FetchPieces],v[FetchBytes]);
}
}
