// Adapted from Bloodborne-Android 2e472653; Android presentation infrastructure.
// SPDX-License-Identifier: GPL-2.0-or-later
// gow3: the Bionic "swapchain": N VkImages backed by AHardwareBuffers, shown by the Android app.
//
// No VkSurfaceKHR / VkSwapchainKHR exists in the game process (a directly loaded Turnip has no WSI,
// and the process has no Surface). The presenter's interface is unchanged (acquire -> render -> present);
// behind it:
//  - the buffers are allocated here (R8G8B8A8_UNORM, GPU_COLOR_OUTPUT | GPU_SAMPLED_IMAGE |
//    COMPOSER_OVERLAY), imported with VK_ANDROID_external_memory_android_hardware_buffer, and sent
//    once to the app (gow3_present_client.h);
//  - AcquireNextImage takes a free buffer (waiting for the app's RELEASE when all are out) and turns
//    its release fence into a semaphore the presenter's submission waits on;
//  - Present exports the present-ready semaphore as a sync file (VK_KHR_external_semaphore_fd) and sends
//    it with the frame: the app's acquire fence.
// At most image_count - 1 frames are in the app's hands (plus the one being sent).
// Pacing is the app's: with GOW3_VSYNC=1 (gow3.ini vsync=1; GOW3_PRESENT_FLAG_FIFO in HELLO) it shows
// every frame for at least one display refresh, in order, and holds back the RELEASEs of the frames
// it has not shown yet, so AcquireNextImage blocks and the game runs at the refresh rate at most
// (GOW3_FPS_LIMIT=0). Without it the newest frame wins and the rest are skipped. Either way this class
// only waits for the RELEASEs; nothing here depends on the mode.
#pragma once

#ifdef __ANDROID__
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>
#include "gow3_present_client.h"
#include "common/types.h"
#include "video_core/renderer_vulkan/vk_common.h"
#include <vk_mem_alloc.h>

struct AHardwareBuffer;

namespace Frontend {
class WindowSDL;
}

namespace Vulkan {

class Instance;

class Swapchain {
public:
    explicit Swapchain(const Instance& instance, const Frontend::WindowSDL& window);
    ~Swapchain();

    /// Creates (or recreates) the buffers with a given size.
    void Create(u32 width, u32 height);
    void Recreate(u32 width, u32 height);

    /// Takes the next free buffer; false when the buffers must be recreated (0x0 size).
    bool AcquireNextImage();
    /// Hands the current buffer to the app.
    bool Present(u64 deadline_ns, bool non_game, vk::Semaphore timeline, u64 tick);
    bool CpuOutput() const { return cpu_output; }
    void RecordReadback(vk::CommandBuffer cmd);
    // Crop rectangle of the game image inside the AHB. Vulkan blits the scene
    // to a centred viewport, leaving black bars already inside the buffer.
    // The Android presentation layer can remove those bars for Fill Screen.
    void SetPresentContentRect(u32 x, u32 y, u32 w, u32 h) {
        if (!w || !h || x > 0xffff || y > 0xffff || w > 0xffff || h > 0xffff ||
            x > width || y > height || w > width - x || h > height - y) {
            crop_offset = crop_extent = 0;
        } else {
            crop_offset = (y << 16) | x;
            crop_extent = (h << 16) | w;
        }
        crop_pending = true;
    }
    vk::Image Image() const { return buffers[image_index].image; }
    vk::ImageView ImageView() const { return buffers[image_index].view; }
    vk::SurfaceFormatKHR GetSurfaceFormat() const { return surface_format; }
    bool IsPresentable() const { return !zero_extent && !buffers.empty(); }
    u32 GetWidth() const { return width; }
    u32 GetHeight() const { return height; }
    u32 GetImageCount() const { return image_count; }
    u32 GetFrameIndex() const { return image_index; }
    vk::Extent2D GetExtent() const { return extent; }

    /// The semaphore the frame's submission waits on; null when the buffer needs no wait.
    [[nodiscard]] vk::Semaphore GetImageAcquiredSemaphore() const {
        return !buffers.empty() && buffers[image_index].acquire_imported ? image_acquired[image_index]
                                                                          : vk::Semaphore{};
    }
    [[nodiscard]] vk::Semaphore GetPresentReadySemaphore() const {
        return present_ready[image_index];
    }

    // No HDR through AHardwareBuffers (RGBA8 only).
    bool HasHDR() const { return false; }
    void SetHDR(bool) {}
    void UpdateVsync(bool interpolate = false);
    u32 GenerationFactor() const { return generation_factor; }
    bool GetHDR() const { return false; }

    /// The layout and queue-family ownership the image has when handed to the app.
    vk::ImageLayout PresentLayout() const { return vk::ImageLayout::eGeneral; }
    /// {src, dst} of the barrier that takes the image back from the app / gives it to the app.
    std::pair<u32, u32> AcquireQueues() const;
    std::pair<u32, u32> ReleaseQueues() const;
    /// The presenter must have the submission with the present-ready signal queued before Present
    /// (the sync file of a semaphore needs its signal submitted).
    static constexpr bool NeedsSubmittedBeforePresent() { return true; }

private:
    struct Buffer {
        AHardwareBuffer* ahb{};
        vk::Image image{};
        vk::DeviceMemory memory{};
        vk::ImageView view{};
        VmaAllocation local_image{};
        VmaAllocation readback{};
        VkBuffer staging{};
        void* mapped{};
        int release_fd{-1}; ///< the app's release fence of the last frame, until it is waited on
        bool acquire_imported{false}; ///< release_fd was imported into image_acquired[index]
    };

    struct Job {
        u32 index;
        u64 cookie;
        u32 offset;
        u32 extent;
        vk::Semaphore timeline;
        u64 tick;
    };
    bool cpu_output{};
    bool fifo_mode{};
    std::mutex queue_mutex;
    std::condition_variable cv;
    std::deque<Job> jobs;
    bool stopping{};
    std::thread worker;
    void StartWorker();
    void StopWorker();
    void Deliver(const Job& job);
    void CreateLocal(Buffer& buffer);
    void Destroy();
    void CreateBuffer(u32 index);
    void HandleRelease(Gow3Present::Release& release);
    void PeerGone() const;
    int ExportPresentReady();
    void ImportAcquire(u32 index);

private:
    const Instance& instance;
    const Frontend::WindowSDL& window;
    Gow3Present::Client client;
    u32 generation_factor{};
    vk::SurfaceFormatKHR surface_format{vk::Format::eR8G8B8A8Unorm, vk::ColorSpaceKHR::eSrgbNonlinear};
    vk::Extent2D extent{};
    std::vector<Buffer> buffers;
    std::vector<vk::Semaphore> image_acquired;
    std::vector<vk::Semaphore> present_ready;
    std::deque<u32> free_queue; ///< buffers the game may render into, in release order
    u32 width = 0;
    u32 height = 0;
    u32 image_count = 3;
    u32 image_index = 0;
    u32 generation = 0;
    u64 frame_counter = 0;
    // Optional per-frame source rect, packed as two uint16 pairs. Both zero
    // when a loading/blank frame should remain uncropped.
    u32 crop_offset = 0;
    u32 crop_extent = 0;
    bool crop_pending = false;
    bool zero_extent = false;
    bool needs_recreation = true;
    bool sync_import_ok = true; ///< importing sync files as semaphores works (else poll them)
};

} // namespace Vulkan
#endif // __ANDROID__
