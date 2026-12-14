// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstddef>
#include <span>

namespace Vulkan::Detail {
// Vulkan-Hpp also offers a const DataType& overload. A typed pointer selects
// that overload and forwards &pointer, not the descriptor payload. Force the
// raw void-pointer API; callers and tests share this exact wrapper.
template <class CommandBuffer, class Update, class Layout, class BufferInfo>
void PushBufferDescriptorTemplate(CommandBuffer command, Update update, Layout layout,
                                  std::span<const BufferInfo> buffers) {
    command.pushDescriptorSetWithTemplateKHR(
        update, layout, 0, static_cast<const void*>(buffers.data()));
}

// Only the immutable descriptor layout is reused. Every invocation still
// snapshots the current buffer handles, offsets and ranges for its dispatch.
// Keep unusual writes (arrays, extension chains, noncanonical pointers) on
// the ordinary push-descriptor path.
template <class Write, class BufferInfo, class DescriptorType>
bool MatchesBufferDescriptorTemplate(std::span<const Write> writes,
                                     std::span<const BufferInfo> buffers,
                                     std::size_t count, DescriptorType storage_type) {
    if (count < 4 || writes.size() != count || buffers.size() != count) {
        return false;
    }
    for (std::size_t i = 0; i < count; ++i) {
        const auto& write = writes[i];
        if (write.pNext || write.dstBinding != i || write.dstArrayElement != 0 ||
            write.descriptorCount != 1 || write.descriptorType != storage_type ||
            write.pBufferInfo != buffers.data() + i) {
            return false;
        }
    }
    return true;
}
// Only a contiguous, complete sequence can be relocated by a pair of cursors.
// Dynamic arrays, extension chains and unusual pointers keep the general copy path.
template<class Write, class Buffer, class Image>
bool OrderedDescriptorSources(std::span<const Write> writes, std::span<const Buffer> buffers,
                              std::span<const Image> images) {
    if (writes.size() < 6 || writes.size() != buffers.size() + images.size()) return false;
    std::size_t b = 0, i = 0;
    for (const auto& w : writes) {
        if (w.pNext || w.pTexelBufferView || w.descriptorCount != 1) return false;
        if (w.pBufferInfo) {
            if (w.pImageInfo || b == buffers.size() || w.pBufferInfo != &buffers[b++]) return false;
        } else if (i == images.size() || w.pImageInfo != &images[i++]) {
            return false;
        }
    }
    return true;
}

template<class Write, class Buffer, class Image>
void RelocateOrderedDescriptors(std::span<Write> copies, std::span<const Buffer> buffers,
                                std::span<const Image> images) {
    std::size_t b = 0, i = 0;
    for (auto& w : copies) {
        if (w.pBufferInfo) w.pBufferInfo = &buffers[b++];
        else w.pImageInfo = &images[i++];
    }
}
} // namespace Vulkan::Detail
