// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdint>
namespace Vulkan::Detail {
// Only for optional short chunks at safe command boundaries. The producer
// owns both sequence counters. Queue depth excludes the chunk being replayed.
template<class Depth>
inline bool PublishCopyChunk(std::uint64_t bytes, std::uint64_t issued,
                             std::uint64_t published, Depth depth) {
    return bytes >= 4096 && issued != published && depth() == 0;
}
}
