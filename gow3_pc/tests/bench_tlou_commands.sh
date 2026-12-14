#!/usr/bin/env bash
# Optional A/B test. Use a checkout with the #39 git object available.
# CXX=aarch64-linux-gnu-g++ RUNNER="qemu-aarch64 -cpu cortex-a76" CXXFLAGS="-static -march=armv8.2-a" bash gow3_pc/tests/bench_tlou_commands.sh
set -euo pipefail
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
base=${BASE:-72e9d509839ad8e940ee46b03627f5302332fa28}
v=gow3_pc/gpu/shadps4/video_core
git show "$base:$v/renderer_vulkan/vk_barrier_tracker.h" | sed 's/namespace Vulkan/namespace Old/g' > "$tmp/old.h"
git show "$base:$v/renderer_vulkan/vk_barrier_tracker.cpp" | sed -e 's/namespace Vulkan/namespace Old/g' -e 's|"video_core/renderer_vulkan/vk_barrier_tracker.h"|"old.h"|' > "$tmp/old.cpp"
git show "$base:$v/buffer_cache/tlou_wait_policy.h" | sed 's/VideoCore::Detail/OldBudget/g' > "$tmp/budget39.h"
python3 gow3_pc/tests/extract_host_copy_chunks.py "$tmp"
${CXX:-g++} -O3 -std=c++20 -pthread ${CXXFLAGS:-} -UNDEBUG -include cstddef \
  -I"$tmp" -Igow3_pc/gpu/shim -Igow3_pc/gpu/shadps4 "$tmp/old.cpp" \
  "$v/renderer_vulkan/vk_barrier_tracker.cpp" gow3_pc/tests/bench_tlou_commands.cpp -o "$tmp/commands"
${RUNNER:-} "$tmp/commands"
