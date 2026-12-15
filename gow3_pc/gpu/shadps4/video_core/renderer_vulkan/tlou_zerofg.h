// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstdlib>
#include <zerofg/zerofg.h>

namespace Vulkan {

// Lives on the presentation queue. Only a copy of the last real frame survives
// its fence. The game and SurfaceControl retain ownership of their own images.
struct ZeroFrameGenerator {
    const Instance& host;
    std::unique_ptr<zerofg::Interpolator> engine;
    zerofg::Image history{}, output{}, current{};
    VmaAllocation allocations[2]{};
    u64 ticks[6]{};
    u64 serial{}, start{}, spacing{};
    unsigned slot{}, factor{1};
    bool failed{};

    explicit ZeroFrameGenerator(const Instance& instance) : host(instance) {
        const char* opt = std::getenv("TLOU_ZEROFG");
        if (opt && opt[0] >= '2' && opt[0] <= '4' && !opt[1]) factor = opt[0] - '0';
    }
    ~ZeroFrameGenerator() { Release(); }

    void Release() {
        engine.reset();
        for (auto* img : {&history, &output}) {
            if (img->view) host.GetDevice().destroyImageView(img->view);
            if (img->image) vmaDestroyImage(host.GetAllocator(), img->image,
                                            allocations[img == &output]);
            *img = {};
        }
    }

    bool Allocate(zerofg::Image& img, unsigned index) {
        img = current;
        img.image = VK_NULL_HANDLE;
        img.view = VK_NULL_HANDLE;
        img.sequence = 0;
        img.usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT |
                    VK_IMAGE_USAGE_SAMPLED_BIT;
        VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        ci.imageType = VK_IMAGE_TYPE_2D;
        ci.format = img.format;
        ci.extent = {img.width, img.height, 1};
        ci.mipLevels = ci.arrayLayers = 1;
        ci.samples = VK_SAMPLE_COUNT_1_BIT;
        ci.usage = img.usage;
        VmaAllocationCreateInfo mem{};
        mem.flags = VMA_ALLOCATION_CREATE_WITHIN_BUDGET_BIT;
        mem.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
        if (vmaCreateImage(host.GetAllocator(), &ci, &mem, &img.image, &allocations[index],
                           nullptr) != VK_SUCCESS) return false;
        VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        vi.image = img.image;
        vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
        vi.format = img.format;
        vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        return VULKAN_HPP_DEFAULT_DISPATCHER.vkCreateImageView(host.GetDevice(), &vi, nullptr,
                                                               &img.view) == VK_SUCCESS;
    }

    unsigned Begin(Scheduler& queue, const Frame& frame, vk::Format format, bool real) {
        if (failed || factor == 1) return 1;
        if (!real) { history.sequence = 0; return 1; }
        current.image = frame.image;
        current.view = frame.image_view;
        current.format = static_cast<VkFormat>(format);
        current.layout = VK_IMAGE_LAYOUT_GENERAL;
        current.width = frame.width;
        current.height = frame.height;
        current.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                        VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        current.sequence = ++serial;
        if (!engine || history.width != frame.width || history.height != frame.height ||
            history.format != current.format) {
            if (engine) { queue.Finish(); Release(); }
            zerofg::CreateInfo ci{};
            ci.vulkan.instance = host.GetInstance();
            ci.vulkan.physical_device = host.GetPhysicalDevice();
            ci.vulkan.device = host.GetDevice();
            ci.vulkan.get_instance_proc_addr = VULKAN_HPP_DEFAULT_DISPATCHER.vkGetInstanceProcAddr;
            ci.mode = zerofg::Mode::kReallyZero;
            ci.backend = zerofg::Backend::kCompat;
            ci.frame_context_count = 6;
            ci.capabilities.effective_api_version = VK_API_VERSION_1_3;
            ci.capabilities.synchronization2_enabled = host.SupportsZeroFG();
            ci.capabilities.shader_storage_image_extended_formats_enabled = host.SupportsZeroFG();
            engine = zerofg::Interpolator::Create(ci);
            if (!engine || !Allocate(history, 0) || !Allocate(output, 1) ||
                engine->Resize(frame.width, frame.height, current.format, current.format) !=
                    zerofg::Status::kSuccess) {
                Release();
                failed = true;
                std::fprintf(stderr, "ZeroFG unavailable, using real frames only\n");
                return 1;
            }
            std::fprintf(stderr, "ZeroFG x%u %ux%u\n", factor, frame.width, frame.height);
        }
        const u64 now = std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
        const u64 elapsed = now - start;
        start = now;
        spacing = elapsed / factor;
        if (elapsed > 100000000 || !history.sequence) {
            current.sequence = ++serial; // invalidate the engine's cached pair after a gap
            return 1;
        }
        return factor;
    }

    static void Barrier(VkCommandBuffer cmd, VkImage image, bool discard = false) {
        VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
        b.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
        b.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
        b.oldLayout = discard ? VK_IMAGE_LAYOUT_UNDEFINED : VK_IMAGE_LAYOUT_GENERAL;
        b.newLayout = VK_IMAGE_LAYOUT_GENERAL;
        b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        b.image = image;
        b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        VULKAN_HPP_DEFAULT_DISPATCHER.vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
            VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
    }

    bool Generate(Scheduler& queue, unsigned phase) {
        if (ticks[slot]) queue.Wait(ticks[slot]);
        VkCommandBuffer cmd = queue.CommandBuffer();
        Barrier(cmd, current.image);
        Barrier(cmd, output.image, true);
        if (engine->Interpolate(cmd, slot, history, current, float(phase) / factor, output) !=
            zerofg::Status::kSuccess) {
            failed = true;
            std::fprintf(stderr, "ZeroFG interpolation failed, continuing with real frames\n");
            return false;
        }
        Barrier(cmd, output.image);
        ticks[slot] = queue.CurrentTick();
        slot = (slot + 1) % 6;
        return true;
    }

    void Remember(VkCommandBuffer cmd) {
        if (!engine || failed) return;
        Barrier(cmd, current.image);
        Barrier(cmd, history.image, true);
        VkImageCopy copy{};
        copy.srcSubresource = copy.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        copy.extent = {current.width, current.height, 1};
        VULKAN_HPP_DEFAULT_DISPATCHER.vkCmdCopyImage(cmd, current.image, current.layout,
                                                     history.image, history.layout, 1, &copy);
        Barrier(cmd, history.image);
        history.sequence = current.sequence;
    }
};

} // namespace Vulkan
