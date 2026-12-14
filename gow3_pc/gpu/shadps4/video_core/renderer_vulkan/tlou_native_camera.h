// SPDX-License-Identifier: GPL-2.0-or-later
// Verified from the dbdfaf50 fragment module and its original 320-byte
// constant buffer in TLOU log 22. No motion-blur intensity or distortion
// vector is interpreted as motion.
#pragma once
#include <array>
#include <algorithm>
#include <cmath>
namespace Vulkan::TlouNativeCamera {
using Constants = std::array<float,24>;
inline float Near(const Constants& c) { return -c[9]/c[8]; }
inline float Far(const Constants& c) { return c[9]/(1.f-c[8]); }
inline float Fov(const Constants& c) { return 2.f*std::atan(.5f*std::abs(c[1])); }
inline bool Valid(const Constants& c) {
    if (!std::all_of(c.begin(),c.end(),[](float v){return std::isfinite(v);})) return false;
    if (c[8]<=1.f || c[9]>=0.f || std::abs(c[0])<.01f || std::abs(c[1])<.01f) return false;
    const float n=Near(c), f=Far(c), fov=Fov(c);
    const float wnorm=std::abs(c[20])+std::abs(c[21])+std::abs(c[22]);
    return n>0.f && f>n && std::isfinite(f) && fov>.1f && fov<3.f && wnorm>.01f;
}
// Same arithmetic as the unattenuated camera branch of the guest producer.
inline std::array<float,2> Project(const Constants& c,float u,float v,float depth) {
    const float z=c[9]/(depth-c[8]), x=z*(c[0]*u+c[2]), y=z*(c[1]*v+c[3]);
    auto row=[&](unsigned i){return c[i]*x+c[i+1]*y+c[i+2]*z+c[i+3];};
    const float w=row(20);
    return {.5f+.5f*row(12)/w-u,.5f-.5f*row(16)/w-v};
}
}
