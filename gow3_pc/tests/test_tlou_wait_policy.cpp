// SPDX-License-Identifier: GPL-2.0-or-later
#include "../gpu/shadps4/video_core/buffer_cache/tlou_wait_policy.h"
#include <cassert>
#include <cstdio>
#include <atomic>
#include <thread>
#include <condition_variable>
#include <mutex>

int main() {
    using namespace VideoCore::Detail;
    constexpr auto read = 0x1026c35dd8ull;
    constexpr auto result = 0x1026c35e00ull;
    constexpr auto page = read >> 12;
    static_assert((result >> 12) == page && read + 8 <= result);
    ReadWatchRetries retries;
    unsigned legacy = 0;
    for (unsigned n=0; n<6001; ++n) {
        if (n && n%4==0) ++legacy;
        assert(!retries.Enter(page));
        retries.ResolvedRead(true, false);
    }
    assert(legacy==1500);
    for (int n=0;n<4;++n) {
        assert(!retries.Enter(page));
        retries.ResolvedRead(true,true);
    }
    assert(retries.Enter(page));
    for (int n=0;n<1000;++n) assert(!retries.Enter(page+(n%2)));
    assert(!CanWaitOnGuest(false,2,3,false));
    assert(!CanWaitOnGuest(true,0,3,false));
    assert(!CanWaitOnGuest(true,3,3,false));
    assert(!CanWaitOnGuest(true,4,3,false));
    assert(!CanWaitOnGuest(true,2,3,true));
    assert(CanWaitOnGuest(true,2,3,false));
    WatchFeedback feedback;
    feedback.Queued(0x1000, 10);
    assert(!feedback.Take(10));
    feedback.Blocked(0x1000);
    feedback.Queued(0x11000, 11); // same slot, different page
    assert(!feedback.Take(11));
    feedback.Queued(0x1000, 12);
    assert(feedback.Take(12) && !feedback.Take(12));
    feedback.Queued(0x1000, 20);
    assert(!feedback.Take(20));
    feedback.Blocked(0x2000);
    feedback.Queued(0x2000, 13);
    assert(!feedback.Take(13) && !feedback.Take(21));
    feedback.Blocked(0x2000);
    feedback.Queued(0x2000, 22);
    assert(feedback.Take(22));
    InlineUploadBudget budget;
    assert(!budget.Admit(1,4096,false));
    assert(!budget.Admit(1,16385,true));
    assert(!budget.Admit(1,0,true));
    assert(budget.Admit(1,4096,true));
    assert(budget.Admit(1,4096,true));
    assert(budget.Admit(1,16384,true));
    assert(budget.Admit(1,8192,true));
    assert(!budget.Admit(1,1,true));
    assert(budget.Admit(2,1,true));

    // Race idle checks against dequeue, execution and the last completion.
    // An empty queue during execution must never grant the caller access.
    std::atomic<bool> outstanding{false};
    std::mutex m;
    std::condition_variable work, idle;
    bool queued=false,busy=false,stop=false;
    unsigned waiters=0,completed=0;
    std::thread recorder([&] {
        std::unique_lock lk(m);
        for (;;) {
            work.wait(lk,[&]{return queued||stop;});
            if(stop) return;
            queued=false; busy=true;
            lk.unlock();
            ++completed;
            lk.lock();
            busy=false;
            outstanding.store(false,std::memory_order_release);
            if(waiters) idle.notify_all();
        }
    });
    for(unsigned n=1;n<=20000;++n) {
        {
            std::lock_guard lk(m);
            queued=true;
            outstanding.store(true,std::memory_order_release);
        }
        work.notify_one();
        if(n%2) std::this_thread::yield();
        if(outstanding.load(std::memory_order_acquire)) {
            std::unique_lock lk(m);
            if(queued||busy) {
                ++waiters;
                idle.wait(lk,[&]{return !queued&&!busy;});
                --waiters;
            }
        }
        assert(completed==n);
    }
    { std::lock_guard lk(m); stop=true; }
    work.notify_one();
    recorder.join();
    std::puts("PASS: 6001 resolved reads, persistent fault fallback, guest ticks, bounded uploads, 20000 recorder handoffs");
}
