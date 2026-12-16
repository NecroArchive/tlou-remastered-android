// SPDX-License-Identifier: GPL-2.0-or-later
#include "../gpu/shadps4/video_core/renderer_vulkan/tlou_vertex_divisor.h"
#include <cassert>
using namespace Vulkan;
int main() {
    for (unsigned mask = 0; mask < 16; ++mask) {
        const bool feature = mask & 1, ext = mask & 2, khr = mask & 4, core = mask & 8;
        const auto route = ChooseDivisorRoute(feature, ext, khr, core);
        assert((route != DivisorRoute::Standard) == (feature && (ext || khr || core)));
        if (feature && ext) assert(route == DivisorRoute::Ext);
        if (feature && !ext && khr) assert(route == DivisorRoute::Khr);
        if (feature && !ext && !khr && core) assert(route == DivisorRoute::Core);
        for (unsigned rate = 0; rate <= 32; ++rate) {
            for (unsigned z = 0; z < 2; ++z) {
                const bool custom = route != DivisorRoute::Standard;
                struct { unsigned stride; } binding{16};
                const auto result = ResolveVertexDivisor(binding, rate, custom, custom && z);
                assert(result == (custom && (rate || z) ? rate : 1));
                assert(binding.stride == ((!rate && !(custom && z)) ? 0u : 16u));
            }
        }
    }
}
