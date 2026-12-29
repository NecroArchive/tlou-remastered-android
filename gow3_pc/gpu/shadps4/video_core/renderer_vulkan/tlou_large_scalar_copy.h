// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdint>
#include <limits>

namespace Vulkan::Detail {

// Only the known TLOU 64-wide scalar shader's fully readable, aligned large
// linear copies are eligible. Callers separately check mappings, descriptor
// format, swizzle and stencil surfaces before recording a transfer.
[[nodiscard]] constexpr bool EligibleLargeScalarCopy(
    std::uint64_t hash, std::uint64_t expected_hash,
    std::uint64_t count, std::uint64_t readable,
    std::uint64_t src, std::uint64_t dst, std::uint64_t bytes) noexcept {
    if (hash != expected_hash || count != readable ||
        bytes <= 65536 || bytes > std::numeric_limits<std::uint32_t>::max() ||
        src > std::numeric_limits<std::uint64_t>::max() - bytes ||
        dst > std::numeric_limits<std::uint64_t>::max() - bytes) {
        return false;
    }
    return src <= dst ? dst - src >= bytes : src - dst >= bytes;
}

inline constexpr std::uint64_t PanvkFillShader = 0x03f8640eULL;

// The TLOU clear writes one pair of dwords per lane. A Vulkan fill repeats
// one dword, so a partial, strided or non-uniform clear stays on the shader.
constexpr std::uint32_t PanvkFillBytes(std::uint64_t addr, std::uint32_t stride,
                                       std::uint32_t records, std::uint32_t x,
                                       std::uint32_t local_x, bool thread_count,
                                       std::uint32_t lo, std::uint32_t hi) {
    if (!addr || (addr & 3) || lo != hi || !x || local_x != 64 ||
        (stride && stride != 4 && stride != 8)) return 0;
    const auto size = std::uint64_t{stride ? stride : 1u} * records;
    const auto lanes = std::uint64_t{x} * (thread_count ? 1u : local_x);
    if (!size || size > UINT32_MAX || size != lanes * 8 ||
        size > (std::uint64_t{1} << 40) || addr > (std::uint64_t{1} << 40) - size)
        return 0;
    return static_cast<std::uint32_t>(size);
}

constexpr bool PanvkCopyLocalSize(std::uint32_t x, std::uint32_t y, std::uint32_t z) {
    return x == 64 && y == 1 && z == 1;
}

// The PanVK path also serves small full groups. Never turn a truncated
// load (which may require zero fill) into a full-range transfer.
constexpr bool PanvkLinearCopy(std::uint64_t groups, std::uint64_t count,
                                std::uint64_t readable, std::uint64_t src,
                                std::uint64_t dst, std::uint64_t bytes) {
    if (!groups || groups > UINT32_MAX / 256u || count != groups * 64 ||
        readable != count || bytes != count * 4 || !src || !dst ||
        ((src | dst) & 3) || src > UINT64_MAX - bytes || dst > UINT64_MAX - bytes)
        return false;
    return src < dst ? dst - src >= bytes : src - dst >= bytes;
}
constexpr bool FitsTransfer(std::uint64_t offset, std::uint64_t size, std::uint64_t bytes) {
    return !(offset & 3) && offset <= size && bytes <= size - offset;
}

// Vulkan disallows overlapping source/destination regions of one VkBuffer.
// Test by subtraction, not addition, to avoid overflow at large offsets.
[[nodiscard]] constexpr bool NonOverlappingVulkanCopy(
    bool same_buffer, std::uint64_t src_offset,
    std::uint64_t dst_offset, std::uint64_t bytes) noexcept {
    return !same_buffer ||
           (src_offset <= dst_offset
                ? dst_offset - src_offset >= bytes
                : src_offset - dst_offset >= bytes);
}
} // namespace Vulkan::Detail
