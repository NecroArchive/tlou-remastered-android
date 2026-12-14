// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <atomic>
#include <cstdint>
#include <thread>

namespace Vulkan::Detail {

// Wait for the exact recorder-copy sequence requested by the guest-visible
// fence. The recording chunk is already published by KickRecording(true).
// Short completions use a few yields; long waits park instead of burning a
// whole core while the Vulkan recorder or other game workers need CPU time.
// Every release-store that advances completed must notify_all().
inline void WaitForHostCopySequence(std::atomic<std::uint64_t>& completed,
                                    std::uint64_t target, bool cortex = false) {
    // Android's scheduler yield is relatively costly on the measured
    // 5-10 us handoffs. A bounded local poll gives the already-running
    // recorder time to publish its sequence before we enter the kernel.
    // Never spin indefinitely or weaken the acquire on guest-copy data.
#if (defined(__ANDROID__) && defined(__aarch64__)) || defined(TLOU_TEST_ARM_POLL)
    // A parked thread has to be scheduled again even if the recorder
    // finishes just after wait(). Adapt a small per-thread poll budget to
    // short handoffs. Back off on long copies and never delay a ready fence.
    static thread_local unsigned budget = 128;
    const auto relax = [] {
#ifdef TLOU_TEST_ARM_POLL
        std::atomic_signal_fence(std::memory_order_seq_cst);
#else
        asm volatile("yield" ::: "memory");
#endif
    };
    for (unsigned i = 0; i < 128; ++i) {
        if (completed.load(std::memory_order_acquire) >= target) {
            if (cortex && i > 64) budget = 256;
            return;
        }
        relax();
    }
    if (cortex) {
        for (unsigned i = 128; i < budget; ++i) {
            if (completed.load(std::memory_order_acquire) >= target) {
                if (budget < 512) budget *= 2;
                return;
            }
            relax();
        }
    }
    if (cortex && budget > 128) budget /= 2;
#else
    (void)cortex;
    for (unsigned i = 0; i < 4; ++i) {
        if (completed.load(std::memory_order_acquire) >= target) return;
        std::this_thread::yield();
    }
#endif
    for (;;) {
        const auto observed = completed.load(std::memory_order_acquire);
        if (observed >= target) return;
        completed.wait(observed, std::memory_order_acquire);
    }
}

} // namespace Vulkan::Detail
