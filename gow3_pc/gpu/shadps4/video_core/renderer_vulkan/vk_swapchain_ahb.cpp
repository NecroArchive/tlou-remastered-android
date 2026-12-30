// Adapted from Bloodborne-Android 2e472653; Android presentation infrastructure.
// SPDX-License-Identifier: GPL-2.0-or-later
// gow3: see vk_swapchain_ahb.h.
#ifdef __ANDROID__
#include <android/hardware_buffer.h>
#include <poll.h>
#include <cstring>
#include "tlou_panvk.h"
#include <unistd.h>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include "common/assert.h"
#include "gow3_settings.h"
#include "gow3_toggles.h"
#include "common/logging/log.h"
#include "imgui/renderer/imgui_core.h"
#include "sdl_window.h"
#include "video_core/renderer_vulkan/vk_instance.h"
#include "video_core/renderer_vulkan/vk_swapchain_ahb.h"

namespace Vulkan {

namespace {

constexpr u32 AhbFormat = AHARDWAREBUFFER_FORMAT_R8G8B8A8_UNORM;
constexpr u64 AhbUsage = AHARDWAREBUFFER_USAGE_GPU_COLOR_OUTPUT |
                         AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE |
                         AHARDWAREBUFFER_USAGE_COMPOSER_OVERLAY;

/// GOW3_PRESENT_BUFFERS: the number of buffers (3 by default: one shown, one pending, one rendered).
u32 BufferCount() {
    if (const char* value = std::getenv("GOW3_PRESENT_BUFFERS")) {
        const long count = std::strtol(value, nullptr, 10);
        if (count >= 2 && count <= static_cast<long>(8)) {
            return static_cast<u32>(count);
        }
    }
    return 3;
}

/// Waits (up to timeout_ms) for a sync file to signal. True when signaled.
bool WaitSyncFile(int fd, int timeout_ms) {
    pollfd pfd{fd, POLLIN, 0};
    int ready;
    do {
        ready = poll(&pfd, 1, timeout_ms);
    } while (ready < 0 && errno == EINTR);
    ASSERT_MSG(ready >= 0 && !(pfd.revents & (POLLNVAL | POLLERR | POLLHUP)),
               "AHB release fence failed fd={} revents={}", fd, pfd.revents);
    return ready > 0 && (pfd.revents & POLLIN);
}

} // namespace

Swapchain::Swapchain(const Instance& instance_, const Frontend::WindowSDL& window_)
    : instance{instance_}, window{window_} {
    image_count = BufferCount();
    fifo_mode = Gow3Settings::Get().vsync.load();
    cpu_output = TlouPanvk::Bachata(instance.GetVendorID());
    if (cpu_output) {
        sync_import_ok = false;
        std::fprintf(stderr, "TLOU R6 Bachata ordered CPU AHB buffers=%u\n", image_count);
    } else {
        const vk::PhysicalDeviceExternalSemaphoreInfo semaphore_info{
            .handleType = vk::ExternalSemaphoreHandleTypeFlagBits::eSyncFd,
        };
        const auto semaphore_props = instance.GetPhysicalDevice().getExternalSemaphoreProperties(semaphore_info);
        ASSERT_MSG(
            (semaphore_props.externalSemaphoreFeatures & vk::ExternalSemaphoreFeatureFlagBits::eExportable) &&
                (semaphore_props.externalSemaphoreFeatures & vk::ExternalSemaphoreFeatureFlagBits::eImportable),
            "The Vulkan driver cannot export and import sync-file semaphores (SYNC_FD): the AHB "
            "swapchain cannot synchronize with the app");
    }
    if (Gow3Present::Client::Configured()) {
        if (!client.Connect(window.GetWidth(), window.GetHeight(), AhbFormat, image_count,
                            Gow3Settings::Get().vsync.load())) {
            std::printf("Present: no connection to the app: frames are rendered but not shown\n");
        }
    } else {
        std::printf("Present: GOW3_PRESENT_SOCKET is not set: frames are rendered but not shown\n");
    }
    Create(window.GetWidth(), window.GetHeight());
}

void Swapchain::UpdateVsync(bool interpolate) {
    // A synthetic and its real successor are often submitted within one
    // refresh. Wait for a compositor commit before attaching the successor.
    const bool fifo = interpolate || Gow3Settings::Get().vsync.load();
    if (cpu_output && fifo != fifo_mode) StopWorker();
    fifo_mode = fifo;
    if (client.Connected()) client.SetFifo(fifo);
}

Swapchain::~Swapchain() {
    Destroy();
    client.Disconnect();
}

std::pair<u32, u32> Swapchain::AcquireQueues() const {
    if (cpu_output) return {VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED};
    return {VK_QUEUE_FAMILY_FOREIGN_EXT, instance.GetGraphicsQueueFamilyIndex()};
}

std::pair<u32, u32> Swapchain::ReleaseQueues() const {
    if (cpu_output) return {VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED};
    return {instance.GetGraphicsQueueFamilyIndex(), VK_QUEUE_FAMILY_FOREIGN_EXT};
}

void Swapchain::Create(u32 width_, u32 height_) {
    StopWorker(); // finish old jobs before changing size, even when minimized
    width = width_;
    height = height_;
    crop_offset = crop_extent = 0;
    crop_pending = false;
    needs_recreation = false;
    // A 0x0 output (no screen size) has no buffers; they come when the size is back.
    if (width == 0 || height == 0) {
        zero_extent = true;
        needs_recreation = true;
        return;
    }
    zero_extent = false;
    Destroy();
    extent = vk::Extent2D{width, height};
    ++generation;
    if (client.Connected()) {
        if (!client.BeginGeneration(generation, width, height, AhbFormat, image_count)) {
            PeerGone();
        }
    }
    const vk::Device device = instance.GetDevice();
    buffers.resize(image_count);
    image_acquired.resize(image_count);
    present_ready.resize(image_count);
    for (u32 i = 0; i < image_count; ++i) {
        CreateBuffer(i);
        if (!cpu_output) {
            auto [acquired_result, acquired] = device.createSemaphore({});
            ASSERT_MSG(acquired_result == vk::Result::eSuccess, "Failed to create semaphore: {}",
                       vk::to_string(acquired_result));
            image_acquired[i] = acquired;
            // The present-ready semaphore is exported as a sync file after its signal is submitted.
            const vk::ExportSemaphoreCreateInfo export_info{
                .handleTypes = vk::ExternalSemaphoreHandleTypeFlagBits::eSyncFd,
            };
            auto [ready_result, ready] = device.createSemaphore({.pNext = &export_info});
            ASSERT_MSG(ready_result == vk::Result::eSuccess, "Failed to create exportable semaphore: {}",
                       vk::to_string(ready_result));
            present_ready[i] = ready;
            SetObjectName(device, image_acquired[i], "AHB swapchain image_acquired {}", i);
            SetObjectName(device, present_ready[i], "AHB swapchain present_ready {}", i);
        }
        free_queue.push_back(i);
        if (client.Connected() &&
            !client.SendBuffer(generation, i, width, height, AhbFormat, buffers[i].ahb)) {
            PeerGone();
        }
    }
    image_index = 0;
    LOG_INFO(Render_Vulkan, "AHB swapchain: {} buffers {}x{} (generation {}, {})", image_count, width,
             height, generation, client.Connected() ? "app connected" : "no app");
}

void Swapchain::CreateBuffer(u32 index) {
    const vk::Device device = instance.GetDevice();
    Buffer& buffer = buffers[index];

    AHardwareBuffer_Desc desc{
        .width = width,
        .height = height,
        .layers = 1,
        .format = AhbFormat,
        .usage = AhbUsage,
    };
    if (cpu_output) desc.usage = AHARDWAREBUFFER_USAGE_CPU_WRITE_OFTEN |
        AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE | AHARDWAREBUFFER_USAGE_COMPOSER_OVERLAY;
    int allocated = AHardwareBuffer_allocate(&desc, &buffer.ahb);
    if (allocated && cpu_output) {
        desc.usage = AHARDWAREBUFFER_USAGE_CPU_WRITE_OFTEN | AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE;
        allocated = AHardwareBuffer_allocate(&desc, &buffer.ahb);
    }
    ASSERT_MSG(allocated == 0 && buffer.ahb, "AHardwareBuffer_allocate {}x{} failed: {}", width,
               height, allocated);

    if (cpu_output) return CreateLocal(buffer);

    auto [props_result, props_chain] = device.getAndroidHardwareBufferPropertiesANDROID<
        vk::AndroidHardwareBufferPropertiesANDROID, vk::AndroidHardwareBufferFormatPropertiesANDROID>(
        *buffer.ahb);
    ASSERT_MSG(props_result == vk::Result::eSuccess,
               "vkGetAndroidHardwareBufferPropertiesANDROID failed: {}", vk::to_string(props_result));
    const auto& props = props_chain.get<vk::AndroidHardwareBufferPropertiesANDROID>();
    const auto& format_props = props_chain.get<vk::AndroidHardwareBufferFormatPropertiesANDROID>();
    ASSERT_MSG(format_props.format != vk::Format::eUndefined,
               "The driver maps the AHardwareBuffer to no Vulkan format (external format {:#x})",
               format_props.externalFormat);
    const auto required = vk::FormatFeatureFlagBits::eColorAttachment | vk::FormatFeatureFlagBits::eBlitDst;
    ASSERT_MSG((format_props.formatFeatures & required) == required,
               "The driver cannot render/blit into the AHardwareBuffer format {} (features {})",
               vk::to_string(format_props.format), vk::to_string(format_props.formatFeatures));
    surface_format.format = format_props.format;

    vk::ImageUsageFlags usage =
        vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eTransferDst;
    if (format_props.formatFeatures & vk::FormatFeatureFlagBits::eTransferSrc) {
        usage |= vk::ImageUsageFlagBits::eTransferSrc;
    }
    if (format_props.formatFeatures & vk::FormatFeatureFlagBits::eSampledImage) {
        usage |= vk::ImageUsageFlagBits::eSampled;
    }
    const vk::ExternalMemoryImageCreateInfo external_info{
        .handleTypes = vk::ExternalMemoryHandleTypeFlagBits::eAndroidHardwareBufferANDROID,
    };
    const vk::ImageCreateInfo image_info{
        .pNext = &external_info,
        .imageType = vk::ImageType::e2D,
        .format = format_props.format,
        .extent = {width, height, 1},
        .mipLevels = 1,
        .arrayLayers = 1,
        .samples = vk::SampleCountFlagBits::e1,
        .tiling = vk::ImageTiling::eOptimal,
        .usage = usage,
        .sharingMode = vk::SharingMode::eExclusive,
        .initialLayout = vk::ImageLayout::eUndefined,
    };
    auto [image_result, image] = device.createImage(image_info);
    ASSERT_MSG(image_result == vk::Result::eSuccess, "Failed to create the AHB image: {}",
               vk::to_string(image_result));
    buffer.image = image;

    const auto memory_properties = instance.GetPhysicalDevice().getMemoryProperties();
    u32 memory_type = ~0u;
    for (u32 i = 0; i < memory_properties.memoryTypeCount; ++i) {
        if (!(props.memoryTypeBits & (1u << i))) {
            continue;
        }
        if (memory_type == ~0u) {
            memory_type = i;
        }
        if (memory_properties.memoryTypes[i].propertyFlags & vk::MemoryPropertyFlagBits::eDeviceLocal) {
            memory_type = i;
            break;
        }
    }
    ASSERT_MSG(memory_type != ~0u, "No memory type for the AHardwareBuffer (bits {:#x})",
               props.memoryTypeBits);
    const vk::MemoryDedicatedAllocateInfo dedicated{.image = image};
    const vk::ImportAndroidHardwareBufferInfoANDROID import_info{
        .pNext = &dedicated,
        .buffer = buffer.ahb,
    };
    auto [memory_result, memory] = device.allocateMemory({
        .pNext = &import_info,
        .allocationSize = props.allocationSize,
        .memoryTypeIndex = memory_type,
    });
    ASSERT_MSG(memory_result == vk::Result::eSuccess, "Failed to import the AHardwareBuffer: {}",
               vk::to_string(memory_result));
    buffer.memory = memory;
    const auto bind_result = device.bindImageMemory(image, memory, 0);
    ASSERT_MSG(bind_result == vk::Result::eSuccess, "Failed to bind the AHB image: {}",
               vk::to_string(bind_result));

    auto [view_result, view] = device.createImageView({
        .image = image,
        .viewType = vk::ImageViewType::e2D,
        .format = format_props.format,
        .subresourceRange = {.aspectMask = vk::ImageAspectFlagBits::eColor,
                             .levelCount = 1,
                             .layerCount = 1},
    });
    ASSERT_MSG(view_result == vk::Result::eSuccess, "Failed to create the AHB image view: {}",
               vk::to_string(view_result));
    buffer.view = view;
    SetObjectName(device, image, "AHB swapchain image {}", index);
    SetObjectName(device, view, "AHB swapchain view {}", index);
}

void Swapchain::Recreate(u32 width_, u32 height_) {
    LOG_DEBUG(Render_Vulkan, "Recreate the AHB swapchain: width={} height={}", width_, height_);
    Create(width_, height_);
}

void Swapchain::Destroy() {
    StopWorker();
    vk::Device device = instance.GetDevice();
    const auto wait_result = device.waitIdle();
    if (wait_result != vk::Result::eSuccess) {
        LOG_WARNING(Render_Vulkan, "Failed to wait for device to become idle: {}",
                    vk::to_string(wait_result));
    }
    for (Buffer& buffer : buffers) {
        device.destroyImageView(buffer.view);
        if (buffer.local_image) {
            vmaDestroyImage(instance.GetAllocator(), static_cast<VkImage>(buffer.image), buffer.local_image);
            vmaDestroyBuffer(instance.GetAllocator(), buffer.staging, buffer.readback);
        } else {
            device.destroyImage(buffer.image);
            device.freeMemory(buffer.memory);
        }
        // The app and the compositor keep the memory while they use it (reference counted).
        if (buffer.ahb) {
            AHardwareBuffer_release(buffer.ahb);
        }
        if (buffer.release_fd >= 0) {
            close(buffer.release_fd);
        }
    }
    buffers.clear();
    for (const auto sem : image_acquired) {
        device.destroySemaphore(sem);
    }
    for (const auto sem : present_ready) {
        device.destroySemaphore(sem);
    }
    image_acquired.clear();
    present_ready.clear();
    free_queue.clear();
}

void Swapchain::PeerGone() const {
    // The app is the game's screen: without it (closed, killed) the process ends, as when the
    // window of the glibc build is closed.
    LOG_INFO(Frontend, "The app closed the frame connection");
    std::fflush(stdout);
    std::_Exit(0);
}

void Swapchain::HandleRelease(Gow3Present::Release& release) {
    if (release.generation != generation || release.index >= buffers.size()) {
        if (release.fence_fd >= 0) {
            close(release.fence_fd); // a buffer of a set that is gone
        }
        return;
    }
    if (release.generation_factor >= 1 && release.generation_factor <= 4)
        generation_factor = release.generation_factor;
    Buffer& buffer = buffers[release.index];
    if (buffer.release_fd >= 0) {
        close(buffer.release_fd);
    }
    buffer.release_fd = release.fence_fd;
    free_queue.push_back(release.index);
}

bool Swapchain::AcquireNextImage() {
    Gow3Stats::WaitTimer timer{Gow3Stats::acquire_ns};
    if (zero_extent || buffers.empty()) {
        needs_recreation = true;
        return false;
    }
    Gow3Present::Release release;
    // Releases that arrived meanwhile.
    while (client.Connected()) {
        const int got = client.WaitRelease(release, 0);
        if (got < 0) {
            PeerGone();
        }
        if (got == 0) {
            break;
        }
        HandleRelease(release);
    }
    // All buffers are at the app: the display is slower than the game. Wait for one.
    const auto wait_start = std::chrono::steady_clock::now();
    bool warned = false;
    while (free_queue.empty()) {
        const int got = client.WaitRelease(release, 1000);
        if (got < 0) {
            PeerGone();
        }
        if (got > 0) {
            HandleRelease(release);
        } else if (!warned && std::chrono::steady_clock::now() - wait_start > std::chrono::seconds(5)) {
            warned = true;
            LOG_WARNING(Render_Vulkan, "AHB swapchain: no buffer released by the app for 5 s");
        }
    }
    image_index = free_queue.front();
    free_queue.pop_front();
    ImportAcquire(image_index);
    return !needs_recreation;
}

void Swapchain::ImportAcquire(u32 index) {
    Buffer& buffer = buffers[index];
    buffer.acquire_imported = false;
    const int fd = buffer.release_fd;
    if (fd < 0) {
        return; // never shown, or released at once: nothing to wait for
    }
    buffer.release_fd = -1;
    if (sync_import_ok) {
        const vk::ImportSemaphoreFdInfoKHR import_info{
            .semaphore = image_acquired[index],
            .flags = vk::SemaphoreImportFlagBits::eTemporary,
            .handleType = vk::ExternalSemaphoreHandleTypeFlagBits::eSyncFd,
            .fd = fd,
        };
        const auto result = instance.GetDevice().importSemaphoreFdKHR(import_info);
        if (result == vk::Result::eSuccess) {
            buffer.acquire_imported = true; // the driver owns the fd now
            return;
        }
        LOG_WARNING(Render_Vulkan,
                    "Importing the release fence failed ({}): waiting for fences on the CPU instead",
                    vk::to_string(result));
        sync_import_ok = false;
    }
    // CPU wait: the fence signals when the display is done with the buffer.
    while (!WaitSyncFile(fd, 1000)) {
        LOG_WARNING(Render_Vulkan, "AHB swapchain: release fence of buffer {} still pending", index);
    }
    close(fd);
}

int Swapchain::ExportPresentReady() {
    const auto [result, fd] = instance.GetDevice().getSemaphoreFdKHR({
        .semaphore = present_ready[image_index],
        .handleType = vk::ExternalSemaphoreHandleTypeFlagBits::eSyncFd,
    });
    if (result != vk::Result::eSuccess) {
        // Without the fence the app would read a half-drawn buffer: wait for the GPU here.
        static bool logged = false;
        if (!logged) {
            logged = true;
            LOG_ERROR(Render_Vulkan,
                      "Exporting the present-ready semaphore as a sync file failed ({}): falling "
                      "back to waiting for the GPU on every frame",
                      vk::to_string(result));
        }
        const auto idle = instance.GetDevice().waitIdle();
        ASSERT_MSG(idle == vk::Result::eSuccess, "waitIdle failed: {}", vk::to_string(idle));
        return -1;
    }
    return fd; // -1 is possible too: the semaphore was already signaled
}

bool Swapchain::Present(u64 deadline_ns, bool non_game, vk::Semaphore timeline, u64 tick) {
    Gow3Stats::WaitTimer timer{Gow3Stats::present_ns};
    const int fence_fd = cpu_output ? -1 : ExportPresentReady();
    ++frame_counter;
    if (client.Connected()) {
        // The previous Presenter::MakeImageBlitFit identified the exact
        // viewport. Other producers/blank frames send a full-buffer rect.
        const u32 sent_offset = crop_pending ? crop_offset : 0;
        const u32 sent_extent = crop_pending ? crop_extent : 0;
        crop_pending = false;
        // FRAME/RELEASE cookie is opaque. Reserve the top bits for pacing and HUD.
        const u64 cookie = (deadline_ns ? (deadline_ns | (1ULL << 62)) : frame_counter) |
                           (non_game ? (1ULL << 63) : 0);
        if (cpu_output) {
            StartWorker();
            {
                std::lock_guard lock{queue_mutex};
                jobs.push_back({image_index, cookie, sent_offset, sent_extent, timeline, tick});
            }
            cv.notify_one();
        } else if (!client.SendFrame(generation, image_index, cookie, width, height,
                              fence_fd, sent_offset, sent_extent)) {
            PeerGone();
        }
        // The buffer is the app's until its release.
    } else {
        if (cpu_output) {
            const vk::SemaphoreWaitInfo wait{.semaphoreCount=1, .pSemaphores=&timeline, .pValues=&tick};
            const auto done = instance.GetDevice().waitSemaphores(wait, ~0ULL);
            ASSERT_MSG(done == vk::Result::eSuccess, "Bachata offscreen wait: {}", vk::to_string(done));
        }
        // Nobody shows it: the sync file is dropped, the buffer is free at once.
        free_queue.push_back(image_index);
        buffers[image_index].release_fd = -1;
    }
    if (fence_fd >= 0) {
        close(fence_fd);
    }
    buffers[image_index].acquire_imported = false;
    return !needs_recreation;
}

void Swapchain::CreateLocal(Buffer& b) {
    const auto allocator = instance.GetAllocator();
    VkImageCreateInfo ci{};
    ci.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    ci.imageType = VK_IMAGE_TYPE_2D;
    ci.format = VK_FORMAT_R8G8B8A8_UNORM;
    ci.extent = {width, height, 1};
    ci.mipLevels = ci.arrayLayers = 1;
    ci.samples = VK_SAMPLE_COUNT_1_BIT;
    ci.usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT |
               VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    VmaAllocationCreateInfo ai{};
    ai.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
    VkImage image{};
    auto result = vmaCreateImage(allocator,&ci,&ai,&image,&b.local_image,nullptr);
    ASSERT_MSG(result == VK_SUCCESS, "Bachata image allocation: {}", int(result));
    b.image = vk::Image{image};
    auto [status,view] = instance.GetDevice().createImageView({
        .image=b.image,.viewType=vk::ImageViewType::e2D,.format=vk::Format::eR8G8B8A8Unorm,
        .subresourceRange={.aspectMask=vk::ImageAspectFlagBits::eColor,.levelCount=1,.layerCount=1}});
    ASSERT_MSG(status == vk::Result::eSuccess, "Bachata image view: {}", vk::to_string(status));
    b.view = view;
    VkBufferCreateInfo bi{};
    bi.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bi.size = VkDeviceSize(width)*height*4;
    bi.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    ai.usage = VMA_MEMORY_USAGE_AUTO_PREFER_HOST;
    ai.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
    VmaAllocationInfo mapping{};
    result = vmaCreateBuffer(allocator,&bi,&ai,&b.staging,&b.readback,&mapping);
    ASSERT_MSG(result == VK_SUCCESS && mapping.pMappedData, "Bachata staging buffer: {}", int(result));
    b.mapped = mapping.pMappedData;
}

void Swapchain::RecordReadback(vk::CommandBuffer cmd) {
    const auto& b = buffers[image_index];
    const vk::ImageMemoryBarrier src{
        .srcAccessMask=vk::AccessFlagBits::eMemoryWrite,.dstAccessMask=vk::AccessFlagBits::eTransferRead,
        .oldLayout=vk::ImageLayout::eGeneral,.newLayout=vk::ImageLayout::eTransferSrcOptimal,
        .srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,
        .image=b.image,.subresourceRange={.aspectMask=vk::ImageAspectFlagBits::eColor,.levelCount=1,.layerCount=1}};
    cmd.pipelineBarrier(vk::PipelineStageFlagBits::eAllCommands,vk::PipelineStageFlagBits::eTransfer,
                        {},{},{},src);
    const vk::BufferImageCopy region{
        .imageSubresource={.aspectMask=vk::ImageAspectFlagBits::eColor,.layerCount=1},
        .imageExtent={width,height,1}};
    cmd.copyImageToBuffer(b.image,vk::ImageLayout::eTransferSrcOptimal,vk::Buffer{b.staging},region);
    const vk::MemoryBarrier host{.srcAccessMask=vk::AccessFlagBits::eTransferWrite,
                                 .dstAccessMask=vk::AccessFlagBits::eHostRead};
    cmd.pipelineBarrier(vk::PipelineStageFlagBits::eTransfer,vk::PipelineStageFlagBits::eHost,
                        {},host,{},{});
}

// Only the presentation thread removes free slots. A slot cannot return until
// SendFrame and Android RELEASE, so the FIFO is bounded by image_count.
void Swapchain::StartWorker() {
    if (worker.joinable()) return;
    stopping=false;
    worker=std::thread([this] {
        for (;;) {
            std::unique_lock lock{queue_mutex};
            this->cv.wait(lock,[this]{ return stopping || !jobs.empty(); });
            if (jobs.empty()) return;
            auto job=jobs.front();
            jobs.pop_front();
            lock.unlock();
            Deliver(job);
        }
    });
}

void Swapchain::StopWorker() {
    if (!worker.joinable()) return;
    {
        std::lock_guard lock{queue_mutex};
        stopping=true;
    }
    cv.notify_one();
    worker.join();
}

void Swapchain::Deliver(const Job& job) {
    const auto& b=buffers[job.index];
    const vk::SemaphoreWaitInfo wait{
        .semaphoreCount=1, .pSemaphores=&job.timeline, .pValues=&job.tick};
    const auto done = instance.GetDevice().waitSemaphores(wait, ~0ULL);
    ASSERT_MSG(done == vk::Result::eSuccess, "Bachata frame wait {}: {}", job.tick, vk::to_string(done));
    const auto result = vmaInvalidateAllocation(instance.GetAllocator(), b.readback, 0,
                                                VkDeviceSize(width) * height * 4);
    ASSERT_MSG(result == VK_SUCCESS, "Bachata invalidation: {}", int(result));
    AHardwareBuffer_Desc desc{};
    AHardwareBuffer_describe(b.ahb, &desc);
    void* dst{};
    const int rc = AHardwareBuffer_lock(b.ahb, AHARDWAREBUFFER_USAGE_CPU_WRITE_OFTEN,
                                        -1, nullptr, &dst);
    ASSERT_MSG(!rc && dst && desc.width == width && desc.height == height &&
               desc.stride >= width && desc.format == AhbFormat, "Bachata AHB mapping: {}", rc);
    TlouPanvk::CopyRgba(dst, b.mapped, width, height, desc.stride);
    int fd = -1;
    const int unlock = AHardwareBuffer_unlock(b.ahb, &fd);
    ASSERT_MSG(!unlock, "Bachata AHB unlock: {}", unlock);
    const bool sent = client.SendFrame(generation, job.index, job.cookie, width, height,
                                       fd, job.offset, job.extent);
    if (fd >= 0) close(fd);
    if (!sent) PeerGone();
}

} // namespace Vulkan
#endif // __ANDROID__
