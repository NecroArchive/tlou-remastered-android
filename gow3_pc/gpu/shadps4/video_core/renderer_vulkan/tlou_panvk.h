// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstdlib>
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
