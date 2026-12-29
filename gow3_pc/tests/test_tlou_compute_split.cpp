// SPDX-License-Identifier: GPL-2.0-or-later
#include "../gpu/shadps4/shader_recompiler/backend/spirv/tlou_split_compute.h"
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <unordered_set>
int main() {
    using namespace TlouComputeSplit;
    assert(IsTarget(HashA) && IsTarget(HashB));
    assert(!IsTarget(NativeFallbackHash(HashA)));
    assert(!IsTarget(NativeFallbackHash(HashB)));
    // The original 1024-thread meta and experimental 64-thread meta must
    // never share the same cache identity across A/B sessions.
    for (std::uint64_t base : {0ULL, 1ULL, 0xa15b4c93de120001ULL}) {
        assert(VariantPermutationKey(HashA, base, false) == base);
        assert(VariantPermutationKey(HashB, base, false) == base);
        assert(VariantPermutationKey(HashA, base, true) != base);
        assert(VariantPermutationKey(HashB, base, true) != base);
        assert(VariantPermutationKey(0xdeadbeef, base, true) == base);
        assert(VariantPermutationKey(NativeFallbackHash(HashA), base, true) == base);
        assert(VariantPermutationKey(HashA, base, true) ==
               VariantPermutationKey(HashA, base, true));
        // A/B mode toggles must not cause old warmup entries to be
        // misdiagnosed as corrupted SPIR-V and deleted.
        for (const auto hash : {HashA, HashB}) {
            const auto native = VariantPermutationKey(hash, base, false);
            const auto split = VariantPermutationKey(hash, base, true);
            assert(AcceptCachedMeta(hash, base, native, false));
            assert(AcceptCachedMeta(hash, base, split, true));
            assert(!AcceptCachedMeta(hash, base, native, true));
            assert(!AcceptCachedMeta(hash, base, split, false));
        }
        assert(AcceptCachedMeta(0xdeadbeefULL, base, base, true));
        assert(AcceptCachedMeta(NativeFallbackHash(HashA), base, base, true));
    }
    assert(EligibleGeometry(HashA, {1024,1,1}, 0, false));
    assert(EligibleGeometry(HashB, {1024,1,1}, 0, false));
    assert(!EligibleGeometry(HashA, {64,1,1}, 0, false));
    assert(!EligibleGeometry(HashA, {1024,2,1}, 0, false));
    assert(!EligibleGeometry(HashA, {1024,1,1}, 1024, false));
    assert(!EligibleGeometry(HashA, {1024,1,1}, 0, true));
    assert(!EligibleGeometry(0xdeadbeef, {1024,1,1}, 0, false));
    assert(CanExpandX(4095,65535));
    assert(!CanExpandX(4096,65535));
    assert(!CanExpandX(0,65535));
    for (std::uint32_t groups : {1u, 2u, 7u, 53u}) {
        std::unordered_set<std::uint32_t> visited;
        visited.reserve(groups*OriginalSize);
        for (std::uint32_t physical_group=0; physical_group<PhysicalGroupsX(groups); ++physical_group) {
            const auto original_group=VirtualGroupX(physical_group);
            for (std::uint32_t physical_local=0; physical_local<PhysicalSize; ++physical_local) {
                const auto original_local=VirtualLocalX(physical_group,physical_local);
                assert(original_group<groups && original_local<OriginalSize);
                const auto original_index=original_group*OriginalSize+original_local;
                assert(original_index == physical_group*PhysicalSize+physical_local);
                assert(visited.insert(original_index).second);
            }
        }
        assert(visited.size() == groups*OriginalSize);
    }
    std::puts("TLOU 1024->64 index equivalence: PASS");
    assert(!Use(Image2D,{32,32,1},0,false));
    const auto old = PermutationKey(Image2D, 13);
    for (auto hash : std::array<std::uint64_t,3>{QuarterDepth,Shared32,0xe772672aULL}) {
        assert(IsDepthPass(hash) && !IsPanvkShader(hash));
        auto native=PermutationKey(hash,13);
        panvk.store(true);
        assert(IsPanvkShader(hash) && PermutationKey(hash,13)!=native);
        assert(PermutationKey(hash,13)!=(13^PanvkKey));
        panvk.store(false);
        assert(PermutationKey(hash,13)==native);
    }
    panvk.store(true);
    assert(PermutationKey(Image2D,13)!=old && PermutationKey(Shared32,42)!=42);
    assert(Use(Image2D,{32,32,1},0,false));
    assert(!Use(Image2D,{32,32,1},0,true));
    assert(!Use(Image2D,{32,32,1},512,false));
    assert(IsPanvkShader(NativeFallbackHash(Image2D)));
    assert(PermutationKey(NativeFallbackHash(Image2D), 13) != 13);
    assert(!Use(NativeFallbackHash(Image2D),{32,32,1},0,false));
    assert(!Use(Shared32,{32,32,1},0,false));
    std::array<bool,128*128> seen{};
    for (unsigned gy=0;gy<4;++gy) for (unsigned gx=0;gx<PhysicalGroupsX(4);++gx)
        for (unsigned ly=0;ly<2;++ly) for (unsigned lx=0;lx<32;++lx) {
            const auto y=2*(gx%16)+ly;
            assert(VirtualLocalX(gx,32*ly+lx)==32*y+lx);
            const auto index=(32*gy+y)*128+32*VirtualGroupX(gx)+lx;
            assert(index<seen.size() && !seen[index]);
            seen[index]=true;
        }
    for (bool b:seen) assert(b);
    constexpr std::array<std::uint32_t,16> module{
        0x07230203u, 0x10000u, 0u, 9u, 0u, (5u<<16)|15u, 5u, 8u, 0x6e69616du, 0u,
        (6u<<16)|16u, 8u, 17u, 32u, 2u, 1u};
    static_assert(HasTileLocalSize(module));
    auto native = module;
    native[14] = 32;
    assert(!HasTileLocalSize(native));
    for (std::size_t i = 0; i < module.size(); ++i)
        assert(!HasTileLocalSize(std::span{module}.first(i)));
    auto mismatched = module;
    mismatched[11] = 7;
    assert(!HasTileLocalSize(mismatched));
    panvk.store(false);
    assert(PermutationKey(Image2D,13)==old);
    std::puts("PanVK 32x32 -> 16 x 32x2, tile coverage and cache isolation: PASS");
}
