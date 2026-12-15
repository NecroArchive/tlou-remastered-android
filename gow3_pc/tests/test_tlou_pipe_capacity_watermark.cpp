// SPDX-License-Identifier: GPL-2.0-or-later
#include "video_core/renderer_vulkan/tlou_pipe_capacity_watermark.h"
#include <array>
#include <atomic>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <random>
#include <thread>
using Vulkan::Detail::PipeCapacityWatermark;
int main() {
    // Differential test: stale lower bound never approves a reservation
    // which the acquire-loaded reference rejects, including wrap padding.
    std::mt19937_64 rng(0x830750);
    constexpr std::uint64_t cap = 4096;
    PipeCapacityWatermark p;
    std::uint64_t head=0, consumed=0, loads=0, accepted=0;
    for (unsigned i=0;i<1000000;++i) {
        consumed += (head-consumed) ? rng() % (head-consumed+1) : 0;
        auto size=1+rng()%1024;
        const auto off=head%cap;
        if (off+size>cap) size=cap-off;
        const bool actual=p.TryReserve(head,size,cap,[&]{++loads;return consumed;});
        const bool reference=PipeCapacityWatermark::Fits(head,size,cap,consumed);
        assert(actual==reference);
        if(actual){head+=size;++accepted;}
    }
    std::printf("random: accepted=%llu, acquire-refreshes=%llu / 1000000 attempts\n",(unsigned long long)accepted,(unsigned long long)loads);
    // Actual SPSC handoff: same release/acquire publication and retirement
    // as the original ring; every reused slot is read before reuse.
    constexpr std::uint64_t n=2000000, slots=8192;
    std::array<std::uint64_t,slots> ring{};
    std::atomic<std::uint64_t> published{0}, done{0};
    std::thread worker([&]{
        for(std::uint64_t i=0;i<n;++i){
            while(published.load(std::memory_order_acquire)<=i) std::this_thread::yield();
            assert(ring[i%slots]==(i^0xfeedface12345678ULL));
            done.store(i+1,std::memory_order_release);
        }
    });
    PipeCapacityWatermark w; std::uint64_t reads=0;
    for(std::uint64_t i=0;i<n;++i){
        while(!w.TryReserve(i,1,slots,[&]{++reads;return done.load(std::memory_order_acquire);})) std::this_thread::yield();
        ring[i%slots]=i^0xfeedface12345678ULL;
        published.store(i+1,std::memory_order_release);
    }
    worker.join();
    assert(done.load()==n);
    std::printf("SPSC: %llu ordered payloads verified; %llu refreshes incl retries\n",(unsigned long long)n,(unsigned long long)reads);
}
