// SPDX-License-Identifier: GPL-2.0-or-later
#define main test_main
#include "test_memory_walk_cost.c"
#undef main
void init_vm(void) { setup(); }
void reset_vm(void) { cold_cache(); }
uint64_t clamp_test(unsigned i, unsigned maps) {
    return runtime_memory_clamp(vmas[(i * 17u) % maps].start + 64, 128);
}
