// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <string_view>

namespace Vulkan {
struct TlouPanvk {
    bool single_queue;
    bool skip_timestamps;

    // Two failing starts lost progress around submissions 4-6. Keep
    // conservative compute barriers out of steady-state rendering.
    constexpr bool GuardStartup(unsigned long long tick) const {
        return single_queue && skip_timestamps && tick > 0 && tick <= 12;
    }

    static constexpr TlouPanvk Select(bool panvk, std::string_view mode) {
        if (!panvk || mode == "baseline") return {false, false};
        if (mode == "queue") return {true, false};
        if (mode == "timestamps") return {false, true};
        return {true, true};
    }

    // The launcher sets the flag only after verifying the pinned APK asset and ICD.
    static bool Bachata([[maybe_unused]] unsigned vendor) {
#ifdef __ANDROID__
        static const bool selected = [] {
            const auto* flag = std::getenv("TLOU_BACHATA_CSF");
            return flag && std::string_view(flag) == "1";
        }();
        return vendor == 0x13b5 && selected;
#else
        return false;
#endif
    }

    static constexpr std::uint64_t WaitBeforeSubmit(std::uint64_t next, std::uint64_t complete) {
        return next > 2 && complete < next - 2 ? next - 2 : 0;
    }

    // Vulkan buffer rows are packed. The Android allocator may pad each scanline.
    static void CopyRgba(void* output, const void* input, std::size_t width,
                         std::size_t height, std::size_t stride) {
        auto* dst = static_cast<unsigned char*>(output);
        auto* src = static_cast<const unsigned char*>(input);
        if (stride == width) {
            std::memcpy(dst, src, width * height * 4);
            return;
        }
        for (std::size_t y = 0; y < height; ++y)
            std::memcpy(dst + y * stride * 4, src + y * width * 4, width * 4);
    }

    static TlouPanvk ForDriver([[maybe_unused]] bool panvk) {
#ifdef __ANDROID__
        const char* mode = std::getenv("TLOU_PANVK_MODE");
        return Select(panvk, mode ? mode : "");
#else
        return Select(false, {});
#endif
    }
};
} // namespace Vulkan
