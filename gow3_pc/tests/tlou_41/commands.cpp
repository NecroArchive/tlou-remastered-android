// SPDX-License-Identifier: GPL-2.0-or-later
#include "video_core/amdgpu/tlou_41_register_copy.h"
#include <bits/stdc++.h>
#define XXH_INLINE_ALL
#include "video_core/amdgpu/pm4_packet_checksum.h"
using u32 = uint32_t;
using u64 = uint64_t;
struct BoundBuffer {
    const int *buffer;
    u64 offset;
    u32 size;
    bool is_written;
    bool operator==(const BoundBuffer &) const = default;
};
#include "code.inc"
extern "C" void init_vm();
extern "C" void reset_vm();
extern "C" u64 clamp_test(unsigned, unsigned);
unsigned maps;
int arenas[3];
std::atomic<u64> bits[1024];
std::mutex m;
std::vector<u64> img[4096];
u32 key(u64 a) { return (a * 0x9e3779b97f4a7c15ULL) >> 48; }
template <bool opt> [[gnu::noinline]] int invalidate(u64 a) {
    if (opt && !(bits[key(a) >> 6].load(std::memory_order_acquire) & (1ull << (key(a) & 63))))
        return 0;
    std::scoped_lock l{m};
    int n = 0;
    for (auto b : img[a >> 20])
        n += a == b;
    return n;
}
struct Packet {
    u32 a[20];
};
Packet cmds[4096];
RegDirty d;
u32 regs[Regs::NumRegs];
u64 hash40;
template <bool opt> [[gnu::noinline]] void command(const u32 *a) {
    auto n = a[0], off = a[1];
    if (opt)
        AmdGpu::Detail::CopyRegisterWords(regs + off, a + 2, n);
    else
        memcpy(regs + off, a + 2, n * 4);
    if (!opt) {
        d.Mark(off, n);
        hash40 = AmdGpu::Detail::PacketChecksum(hash40, a, n + 2);
    }
}
struct Sample {
    int frames, gfx, cs, images, eop, releases;
};
std::vector<Sample> w;
int frames;
template <bool opt> double run(int count, u64 &out) {
    long long ns = 0;
    std::vector<BoundBuffer> b;
    b.reserve(32);
    std::fill_n(regs, Regs::NumRegs, 0);
    hash40 = 0;
    d = {};
    for (auto z : w) {
        for (auto &v : img)
            v.clear();
        for (auto &v : bits)
            v.store(0);
        for (int j = 0; j < z.images; j++) {
            u64 a = (j * 1777ull % 16384) * 262144;
            img[a >> 20].push_back(a);
            bits[key(a) >> 6] |= 1ull << (key(a) & 63);
        }
        reset_vm();
        auto start = std::clock();
        for (unsigned i = 0; i < unsigned(z.gfx * 4 + z.cs * 7); ++i)
            out += clamp_test(i, maps);
        for (int i = 0; i < z.gfx / 2; i++) {
            for (int j = 0; j < count; j++)
                command<opt>(cmds[(i * count + j) & 4095].a);
            out += regs[cmds[(i * count) & 4095].a[1]];
        }
        for (int i = 0; i < z.cs; i++) {
            u64 a = (i * 4352ull) & 0xfffffff0ull;
            b.clear();
            for (int j = 0; j < 4; j++)
                b.push_back({arenas + ((j + i) % 3), a + j * 8192, 256, false});
            for (int j : {0, 12, 20}) {
                b.push_back({arenas + 1, a + j, 4096 - u32(j), true});
                out += invalidate<opt>(a + j);
            }
            if (opt)
                newer(b);
            else
                old(b);
            for (auto x : b)
                out += x.offset + x.size;
        }
        ns += (std::clock() - start) * 1000000000ll / CLOCKS_PER_SEC;
    }
    for (auto r : regs)
        out = out * 37 + r;
    return ns / 1e6 / frames;
}
int main(int argc, char **argv) {
    std::mt19937 rng(41);
    for (auto &cmd : cmds) {
        for (auto &x : cmd.a)
            x = rng();
        cmd.a[0] = 1u << (rng() % 5);
        cmd.a[1] = 0x2c00 + (rng() % 480);
    }
    for (int j = 0; j < 50000; j++) {
        std::vector<BoundBuffer> a;
        int n = rng() % 32;
        for (int i = 0; i < n; i++)
            a.push_back({arenas + rng() % 3, rng() % 65536, u32(rng() % 8192), bool(rng() % 2)});
        auto b = a;
        old(a);
        newer(b);
        assert(a == b);
    }
    Sample s;
    while (std::cin >> s.frames >> s.gfx >> s.cs >> s.images >> s.eop >> s.releases) {
        w.push_back(s);
        frames += s.frames;
    }

    assert(argc == 3 && frames > 0);
    init_vm();
    maps = atoi(argv[1]);
    int count = atoi(argv[2]);
    u64 digest = 0;
    assert(maps > 0 && maps <= 512 && count > 0 && count <= 256);
    double ms = run<OPT>(count, digest);
    printf("%d %d %u %d %.6f %lx %lx\n", OPT, frames, maps, count, ms, digest, hash40);
}
