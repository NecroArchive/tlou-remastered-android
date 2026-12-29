// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cstdlib>
#include <string_view>

namespace Vulkan {
struct TlouPanvk {
    bool single_queue;
    bool skip_timestamps;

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
