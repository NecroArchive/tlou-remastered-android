#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
tests=(auto_readback constant_ring_capacity constant_ring_recycle_gate constant_ring_stamp
       dirty_packet_write host_copy_batch host_copy_wait hot_srt_readback
       pending_granule_filter pending_prune_gate pending_write_index physics_readback
       readback_watch_gate ring_flush_batch ring_stage_lookup srt_batch_plan
       command_hot gpu_range_cache_index stream_copy_context eop_batch_policy)
for t in "${tests[@]}"; do
  echo "test $t"
  g++ -std=c++23 -pthread -O2 -UNDEBUG -I../gpu/shim -I../gpu/shadps4 "test_tlou_$t.cpp" -o "$tmp/$t"
  timeout 90 "$tmp/$t"
done
for t in test_window test_target; do
  g++ -std=c++20 -O2 -pthread -UNDEBUG -I../gpu/shadps4 "coverage51/$t.cpp" -o "$tmp/$t"
  timeout 90 "$tmp/$t"
done
python3 -B coverage51/test_windows.py
