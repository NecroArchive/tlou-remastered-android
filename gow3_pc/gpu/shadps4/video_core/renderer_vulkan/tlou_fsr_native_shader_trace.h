// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <exception>
#include <string>
#include <mutex>
#include <span>
#include <system_error>
#include "common/types.h"

namespace Vulkan::TlouNativeFsrTrace {
// Observed in both log 20 graphs. Capture the original producer, its VS,
// the HDR composition/blur-composite and the final display converter.
// Do not export unrelated game shaders or infer a motion convention from a hash.
inline constexpr bool IsInputStage(u64 hash) noexcept {
    switch (hash) {
    case 0xdbdfaf50: case 0xf5cc405e: case 0xe496ff45: case 0x440ca07c:
    case 0x01c6d4a7: case 0x15d34dcb:
        return true;
    default: return false;
    }
}
inline void Capture(u64 hash, size_t permutation, std::span<const u32> code) {
    if (!IsInputStage(hash) || code.size() < 5 || code.size() > 262144 ||
        code[0] != 0x07230203) return;
    const char* flag = std::getenv("TLOU_FSR_NATIVE_TRACE");
    const char* root = std::getenv("GOW3_GPU_USER_DIR");
    if (!flag || flag[0] != '1' || !root || !*root) return;
    static std::mutex mutex;
    std::scoped_lock lock(mutex);
    // Diagnostics must never abort a real shader compilation.
    try {
        for (unsigned slot=0; slot<2; ++slot) {
            char stem[80];
            std::snprintf(stem,sizeof(stem),"fsr-native-stage-%08x-%u",u32(hash),slot);
            const auto binary=std::filesystem::path(root)/(std::string(stem)+".spv");
            const auto meta=std::filesystem::path(root)/(std::string(stem)+".txt");
            std::error_code ec;
            if (std::filesystem::exists(binary,ec)) {
                std::ifstream in(meta);
                size_t old_permutation{}, old_words{};
                if (in >> old_permutation >> old_words && old_permutation==permutation &&
                    old_words==code.size()) {
                    std::ifstream src(binary,std::ios::binary);
                    bool equal=true;
                    for (const u32 word : code) {
                        u32 saved{};
                        if (!src.read(reinterpret_cast<char*>(&saved),sizeof(saved)) || saved!=word) {
                            equal=false; break;
                        }
                    }
                    if (equal) return;
                }
                continue;
            }
            if (ec) return;
            std::ofstream out(binary,std::ios::binary|std::ios::trunc);
            if (!out) return;
            out.write(reinterpret_cast<const char*>(code.data()),std::streamsize(code.size_bytes()));
            out.close();
            if (!out) { std::filesystem::remove(binary,ec); return; }
            std::ofstream report(meta);
            report << permutation << " " << code.size() << "\n";
            std::printf("TLOU native FSR stage: hash=%08x perm=%zu slot=%u bytes=%zu\n",
                        u32(hash),permutation,slot,code.size_bytes());
            return;
        }
    } catch (const std::exception&) {
        // Optional export; never affect the rendering path.
    }
}
} // namespace Vulkan::TlouNativeFsrTrace
