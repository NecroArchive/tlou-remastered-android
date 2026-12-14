// SPDX-License-Identifier: GPL-2.0-or-later
#include "video_core/amdgpu/tlou_41_register_copy.h"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <array>
#include <sys/mman.h>
#include <unistd.h>
int main() {
    const size_t p = sysconf(_SC_PAGESIZE);
    auto raw = static_cast<unsigned char *>(
        mmap(nullptr, p * 2, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0));
    assert(raw != MAP_FAILED && mprotect(raw + p, p, PROT_NONE) == 0);
    auto end = reinterpret_cast<uint32_t *>(raw + p);
    std::array<uint32_t, 1032> out;
    for (unsigned k = 1; k <= 1024; k++) {
        end[-int(k)] = k;
        for (unsigned off = 0; off < 4; off++) {
            out.fill(0);
            AmdGpu::Detail::CopyRegisterWords(out.data() + off, end - k, k);
            assert(std::equal(end - k, end, out.data() + off) && !out[off + k] &&
                   (!off || !out[off - 1]));
        }
    }
    puts("4096 protected boundary copies passed");
}
