// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>

namespace TlouTarget {
using Clock = std::chrono::steady_clock;
using U = std::uint64_t;
struct Parts {
    U before{}, callback{}, tail{}, unknown{};
    U Total() const { return before + callback + tail + unknown; }
};
inline U Ns(Clock::time_point t) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(t.time_since_epoch()).count();
}
// Partition only the interval AFTER KickRecording. Never infer GPU busy time.
// If recording had already reached the callback, leave the whole interval unclassified.
inline Parts Split(U publish, U wake, U start, U finish, bool matched) {
    if (wake <= publish) return {};
    if (!matched || finish < start || finish > wake) return {0,0,0,wake-publish};
    const U a=std::max(publish,start), b=std::max(publish,finish);
    return {a-publish,b-a,wake-b,0};
}
struct Probe {
    std::atomic<U> armed{}, captured{};
    U begin{}, end{};
    // One owner per scheduler. A second waiter does not reuse an active sample.
    bool Arm(U target) {
        U idle=0;
        return target && armed.compare_exchange_strong(idle,target,std::memory_order_acq_rel);
    }
    template<class Copy> void Record(U seq, Copy&& copy) {
        if (!seq || armed.load(std::memory_order_acquire)!=seq) {
            copy();
            return;
        }
        begin=Ns(Clock::now());
        copy();
        end=Ns(Clock::now());
        captured.store(seq,std::memory_order_release);
    }
    // Only the owner calls this, after the original acquire of the exact sequence.
    Parts Take(U target, U publish, U wake) {
        const bool seen=captured.load(std::memory_order_acquire)==target;
        const Parts p=seen ? Split(publish,wake,begin,end,true) : Split(publish,wake,0,0,false);
        armed.store(0,std::memory_order_release);
        return p;
    }
};
}
