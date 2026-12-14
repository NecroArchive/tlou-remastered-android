// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cmath>

namespace Vulkan::SceneResolution {
struct Size {
    uint32_t width = 1920, height = 1080;
    bool operator==(const Size&) const = default;
};
inline Size ForPreset(int preset, Size output = {}) {
    // Even dimensions for half-resolution effects; match the preset labels exactly.
    constexpr std::array<double, 5> scales{1.0, 1.5, 1.7, 2.0, 3.0};
    const double scale = scales[std::clamp(preset, 0, 4)];
    return {uint32_t(std::max(1l, std::lround(output.width / scale / 2)) * 2),
            uint32_t(std::max(1l, std::lround(output.height / scale / 2)) * 2)};
}
// AMD FSR 3.1.4 integration recommendation for scaled scene materials.
inline float Fsr3MaterialMipBias(float render, float output) {
    if (render<=0.f || output<=0.f || render>=output) return 0.f;
    return std::log2(render/output)-1.f;
}
constexpr uint32_t Pack(Size size) { return size.width | (size.height << 16); }
// Existing shader ABI divides 1920/1080 by the packed dimensions. Encode
// the real guest/render ratio without changing SPIR-V or pipeline cache keys.
constexpr Size ShaderRatioSize(Size render, Size guest) {
    return {uint32_t(uint64_t(render.width)*1920/guest.width),
            uint32_t(uint64_t(render.height)*1080/guest.height)};
}
constexpr uint32_t Divisor(Size surface, Size guest, Size render) {
    if (surface==guest) return 1;
    if (surface.width*2==guest.width && surface.height*2==guest.height &&
        render.width%2==0 && render.height%2==0) return 2;
    return 0;
}
constexpr Size Unpack(uint32_t packed) {
    return packed ? Size{packed & 65535u, packed >> 16} : Size{};
}
// A proxy and the guest-size image hold the same logical surface. Native shader reads
// need a resolve after proxy writes; native writes invalidate the cached proxy.
struct Coherence {
    bool valid = false, dirty = false;
    // A stencil-only draw can leave native Z current. Never clear an
    // earlier pending depth write until both aspects have been resolved.
    bool stencil_only = false;
    void ProxyWrite(bool only_stencil = false) {
        stencil_only = only_stencil && (!dirty || stencil_only);
        valid = dirty = true;
    }
    bool NeedsResolve(bool depth_only_read) const {
        return dirty && !(depth_only_read && stencil_only);
    }
    void CopiedToProxy() { valid = true; dirty = stencil_only = false; }
    void Resolved(bool depth_only = false) { dirty = stencil_only = depth_only; }
    void NativeWrite() { valid = dirty = stencil_only = false; }
};
} // namespace Vulkan::SceneResolution
