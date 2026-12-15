// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <array>
#include <cstddef>

namespace Vulkan::Detail {
// Non-owning, command-thread only. The map owns stable heap allocations.
// Stage hashes select a candidate, never prove equality. A different byte
// anywhere in the rebuilt key, including indirect state, forces map lookup.
template<class Pipeline>
class GraphicsLookup {
    std::array<const Pipeline*, 1024> slots{};
public:
    const Pipeline*& Slot(const auto& key) {
        const auto tag = key.stage_hashes[0] ^ (key.stage_hashes[3] * 31u) ^ key.mrt_mask;
        return slots[(tag ^ (tag >> 13)) & (slots.size() - 1)];
    }
    void Clear() { slots.fill(nullptr); }
};
} // namespace Vulkan::Detail
