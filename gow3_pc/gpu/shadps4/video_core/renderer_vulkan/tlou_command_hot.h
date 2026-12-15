// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdint>
#include <cstring>
#include <span>

namespace Vulkan::Detail {
// Inline the common 1-4 descriptor records and user-data copies. Never
// round up a range, since the last word may be next to an unmapped page.
inline void CopyCommandBytes(void* dst, const void* src, std::size_t n) {
    switch (n) {
    case 0: return;
    case 16: return (void)std::memcpy(dst, src, 16);
    case 24: return (void)std::memcpy(dst, src, 24);
    case 32: return (void)std::memcpy(dst, src, 32);
    case 48: return (void)std::memcpy(dst, src, 48);
    case 64: return (void)std::memcpy(dst, src, 64);
    case 72: return (void)std::memcpy(dst, src, 72);
    case 96: return (void)std::memcpy(dst, src, 96);
    case 120: return (void)std::memcpy(dst, src, 120);
    case 144: return (void)std::memcpy(dst, src, 144);
    case 168: return (void)std::memcpy(dst, src, 168);
    case 192: return (void)std::memcpy(dst, src, 192);
    default: std::memcpy(dst, src, n);
    }
}

// Both snapshots are immutable until the packet is retired. Only alias
// after an exact prefix comparison at the original snapshot point.
inline std::size_t SnapshotPrefix(const void* user, std::size_t bytes,
                                  const void* flat, std::size_t available) {
    return bytes && (bytes > available || std::memcmp(user, flat, bytes)) ? bytes : 0;
}

// Read fresh pointers in parent order. A possible producer forces the
// original walker BEFORE fetching any child pointer from its destination.
template<class Nodes, class Mapped, class Written>
inline bool CleanSrt(const Nodes& nodes, std::span<const std::byte> user,
                     Mapped mapped, Written written) {
    if (nodes.size() == 1) {
        const auto& n = nodes[0];
        if (n.dynamic) return true;
        if (n.parent >= 0) return false;
        if (std::size_t(n.offset) + sizeof(std::uint64_t) > user.size()) return true;
        std::uint64_t v;
        std::memcpy(&v, user.data() + n.offset, sizeof(v));
        v &= 0xffffffffffffULL;
        return !v || !n.extent || !written(v, n.extent);
    }
    std::uint64_t tables[16];
    if (nodes.size() > 16) return false;
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        const auto& n = nodes[i];
        tables[i] = 0;
        if (n.dynamic) continue;
        std::uint64_t v;
        if (n.parent < 0) {
            if (std::size_t(n.offset) + sizeof(v) > user.size()) continue;
            std::memcpy(&v, user.data() + n.offset, sizeof(v));
        } else {
            if (std::size_t(n.parent) >= i) return false;
            const auto parent = tables[n.parent];
            if (!parent || !mapped(parent + n.offset, sizeof(v))) continue;
            std::memcpy(&v, reinterpret_cast<const void*>(parent + n.offset), sizeof(v));
        }
        tables[i] = v & 0xffffffffffffULL;
        if (tables[i] && n.extent && written(tables[i], n.extent)) return false;
    }
    return true;
}
} // namespace Vulkan::Detail
