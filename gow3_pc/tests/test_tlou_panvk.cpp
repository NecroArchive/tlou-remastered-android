// SPDX-License-Identifier: GPL-2.0-or-later
#include "../gpu/shadps4/video_core/renderer_vulkan/tlou_panvk.h"
#include <cassert>

int main() {
    struct Case { const char* mode; bool queue, timestamps; };
    constexpr Case tests[] = {{nullptr,true,true}, {"",true,true}, {"baseline",false,false},
                              {"queue",true,false}, {"timestamps",false,true}, {"unknown",true,true}};
    for (auto test : tests) {
        if (test.mode) setenv("TLOU_PANVK_MODE", test.mode, 1);
        else unsetenv("TLOU_PANVK_MODE");
        for (bool panvk : {false,true}) {
            const auto actual = Vulkan::TlouPanvk::ForDriver(panvk);
#ifdef __ANDROID__
            const bool active = panvk;
#else
            const bool active = false;
#endif
            assert(actual.single_queue == (active && test.queue));
            assert(actual.skip_timestamps == (active && test.timestamps));
            for (unsigned tick = 0; tick <= 64; ++tick) {
                assert(actual.GuardStartup(tick) == (active && test.queue && test.timestamps &&
                                                     tick >= 1 && tick <= 12));
            }
        }
    }
}
