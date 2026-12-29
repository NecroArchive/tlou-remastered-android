// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

// TLOU v0.17: exact-hash, opt-in repartition of an independent compute kernel.
// A virtual 1024x1x1 group maps to sixteen physical 64x1x1 groups.
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <span>

namespace TlouComputeSplit {
// One Vulkan device per runtime. Set from the ICD before starting compiler workers.
inline std::atomic<bool> panvk{false};
inline constexpr std::uint64_t Image2D = 0x4a705408ULL;
inline constexpr std::uint64_t Shared32 = 0x71859bbbULL;
// Keep original LocalSize for indirect dispatches and for oversized direct dispatches;
// they cannot share the optimized shader's program-cache identity.
constexpr std::uint64_t NativeFallbackHash(std::uint64_t hash) {
    return hash | (std::uint64_t{1} << 63);
}
constexpr bool IsImageProgram(std::uint64_t hash) {
    return hash == Image2D || hash == NativeFallbackHash(Image2D);
}
inline constexpr std::uint64_t QuarterDepth = 0x42cb16a5ULL;
constexpr bool IsDepthPass(std::uint64_t hash) {
    return hash == QuarterDepth || hash == Shared32 || hash == 0xe772672aULL;
}
inline bool IsPanvkShader(std::uint64_t hash) {
    return (IsImageProgram(hash) || IsDepthPass(hash)) && panvk.load(std::memory_order_relaxed);
}
inline constexpr std::uint64_t PanvkKey = 0x6b4cc27c92868a21ULL;
inline constexpr std::uint64_t HashA = 0x22e6e19eULL;
inline constexpr std::uint64_t HashB = 0x61d67259ULL;
inline constexpr std::uint32_t OriginalSize = 1024;
inline constexpr std::uint32_t PhysicalSize = 64;
inline constexpr std::uint32_t Factor = OriginalSize / PhysicalSize;

constexpr bool IsTarget(std::uint64_t hash) { return hash == HashA || hash == HashB; }
// The 64-thread SPIR-V has a separate *pipeline and metadata key*, not only
// a different binary filename. Otherwise alternating OFF/ON overwrites
// shader metadata and forces recompilation when returning to the other mode.
inline constexpr std::uint64_t SplitVersionKey = 0xe4c8e23263da959bULL;
constexpr std::uint64_t VariantPermutationKey(std::uint64_t shader_hash,
                                               std::uint64_t original_key,
                                               bool split_enabled) {
    return split_enabled && IsTarget(shader_hash) ? original_key ^ SplitVersionKey
                                                  : original_key;
}
// Warmup scans pipeline keys from both variants. Metadata for the other
// variant is not corrupt: reject it before BinaryMatchesMeta can erase
// the current variant's valid SPIR-V and metadata.
constexpr bool AcceptCachedMeta(std::uint64_t shader_hash, std::uint64_t original_key,
                                std::uint64_t stored_key, bool split_enabled) {
    return !IsTarget(shader_hash) ||
           VariantPermutationKey(shader_hash, original_key, split_enabled) == stored_key;
}
inline bool Enabled() {
    static const bool enabled = [] {
        const char* env = std::getenv("TLOU_SPLIT_CS64");
        return env && env[0] == '1' && env[1] == 0;
    }();
    return enabled;
}
inline std::uint64_t PermutationKey(std::uint64_t shader_hash,
                                    std::uint64_t original_key) {
    if (IsPanvkShader(shader_hash))
        return original_key ^ (IsDepthPass(shader_hash) ? 0x7cad30f09ce08a32ULL : PanvkKey);
    return VariantPermutationKey(shader_hash, original_key, Enabled());
}
constexpr bool EligibleGeometry(std::uint64_t hash, std::array<std::uint32_t, 3> local,
                                std::uint32_t shared_bytes, bool unsafe_group_ops) {
    return IsTarget(hash) && local[0] == OriginalSize && local[1] == 1 &&
           local[2] == 1 && shared_bytes == 0 && !unsafe_group_ops;
}
inline bool Use(std::uint64_t hash, std::array<std::uint32_t, 3> local,
                std::uint32_t shared_bytes, bool unsafe_group_ops) {
    if (hash == Image2D && IsPanvkShader(hash))
        return local == std::array<std::uint32_t,3>{32,32,1} &&
               shared_bytes == 0 && !unsafe_group_ops;
    return Enabled() && EligibleGeometry(hash, local, shared_bytes, unsafe_group_ops);
}
// Inspect the module used to create the pipeline. InfoPersistent does not
// serialize the subgroup or shared-memory flags collected from the IR.
// Only a single compute entry point with a literal LocalSize is eligible.
constexpr bool HasTileLocalSize(std::span<const std::uint32_t> code) {
    if (code.size() < 5 || code[0] != 0x07230203u) return false;
    std::uint32_t entry = 0, mode = 0;
    for (std::size_t at = 5; at < code.size();) {
        const auto length = code[at] >> 16;
        const auto op = code[at] & 0xffffu;
        if (!length || length > code.size() - at) return false;
        if (op == 15) { // OpEntryPoint GLCompute
            if (entry || length < 4 || code[at+1] != 5 || !code[at+2]) return false;
            entry = code[at+2];
        } else if (op == 16 && length >= 3 && code[at+2] == 17) { // LocalSize
            if (mode || length != 6 || !code[at+1] || code[at+3] != 32 ||
                code[at+4] != 2 || code[at+5] != 1) return false;
            mode = code[at+1];
        } else if (op == 331 && length >= 3 && code[at+2] == 38) {
            return false; // LocalSizeId
        }
        at += length;
    }
    return entry != 0 && entry == mode && entry < code[3];
}
constexpr bool CanExpandX(std::uint32_t groups, std::uint32_t limit) {
    return groups > 0 && groups <= limit / Factor;
}
constexpr std::uint32_t PhysicalGroupsX(std::uint32_t groups) { return groups * Factor; }
constexpr std::uint32_t VirtualGroupX(std::uint32_t group) { return group / Factor; }
constexpr std::uint32_t VirtualLocalX(std::uint32_t group, std::uint32_t local) {
    return (group % Factor) * PhysicalSize + local;
}
} // namespace TlouComputeSplit
