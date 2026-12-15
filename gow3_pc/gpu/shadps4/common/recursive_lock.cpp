// SPDX-FileCopyrightText: Copyright 2024 shadPS4 Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later

#include <unordered_map>
#include "common/assert.h"
#include "common/recursive_lock.h"

namespace Common::Detail {

struct RecursiveLockState {
    RecursiveLockType type;
    int count;
};

thread_local std::unordered_map<void*, RecursiveLockState> g_recursive_locks;

// A standalone or recursive acquisition of the same mutex needs no
// allocation. Distinct nested locks still use the existing map. Only
// promote when the map is empty, even if locks are released out of order.
static thread_local void* primary_mutex{};
static thread_local RecursiveLockState primary{};

bool IncrementRecursiveLock(void* mutex, RecursiveLockType type) {
    if (!primary.count && g_recursive_locks.empty()) primary_mutex = mutex;
    auto& state = primary_mutex == mutex ? primary : g_recursive_locks[mutex];
    if (state.count == 0) {
        ASSERT(state.type == RecursiveLockType::None);
        state.type = type;
    }
    ASSERT(state.type == type);
    return state.count++ == 0;
}

bool DecrementRecursiveLock(void* mutex, RecursiveLockType type) {
    auto& state = primary_mutex == mutex ? primary : g_recursive_locks[mutex];
    ASSERT(state.type == type && state.count > 0);
    if (--state.count == 0) {
        if (primary_mutex == mutex) {
            primary_mutex = nullptr;
            primary = {};
        } else {
            g_recursive_locks.erase(mutex);
        }
        return true;
    }
    return false;
}

} // namespace Common::Detail
