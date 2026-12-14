# SPDX-License-Identifier: GPL-2.0-or-later
"""Run from repository root with #40 history, Linux AArch64 GCC, xxhash.h
and qemu-aarch64. Use python3 gow3_pc/tests/tlou_41/replay.py [runtime.log].
CFLAGS, CXXFLAGS, CC and CXX can override cross compiler/sysroot paths.

CPU microbenchmark only. Six #40 intervals (28..33) supply flip estimates,
graphics and compute shader calls and image populations. Absent reports count
as zero. EOP and release counts identify the intervals, never simulated as time.
The log does not contain a command stream. Assume two graphics stages/draw,
four guest buffers per graphics stage and seven per compute (four inputs,
three overlapping views). Sweep 8 vs 24 register writes per draw and 128 vs
512 rotating VMAs from test_memory_walk_cost. PM4 payloads and image addresses
are modeled. No Vulkan driver, GPU waits, AOT game code or frame pacing.
"""
import os
from pathlib import Path
import re
import shlex
import statistics
import subprocess
import sys
import tempfile

base = 'a6d9fd39e1fa1a8b458e3471ea86e649070e8eb9'
tests = Path('gow3_pc/tests')
here = tests / 'tlou_41'
gpu = Path('gow3_pc/gpu/shadps4')
video = gpu / 'video_core'
fixture = """276 458752 262144 410 7024 918
307 458752 262144 380 10629 903
301 458752 262144 382 11048 906
304 458752 0 380 11622 948
316 0 262144 372 11430 924
309 393216 262144 395 11400 930
"""


def workload(path):
    rows = []
    for block in path.read_text(errors='replace').split('TLOU frame summary: ')[28:34]:
        def count(pattern):
            return sum(map(int, re.findall(pattern, block)))

        seconds = float(re.search(r'waits over ([\d.]+)s', block)[1])
        rows.append([round(float(block.split()[0]) * seconds),
                     count(r'graphics direct spec.*?calls=(\d+)'),
                     count(r'compute buffer-only fast.*?calls=(\d+)'),
                     count(r'textures: (\d+) images'),
                     count(r'EOP batching.*?graphics=(\d+)'),
                     count(r'EOP batching.*?compute=(\d+)')])
    assert len(rows) == 6
    return ''.join(' '.join(map(str, row)) + '\n' for row in rows)


def original(path):
    return subprocess.check_output(['git', 'show', f'{base}:{path}'], text=True)


def section(source, start, end):
    pos = source.index(start)
    return source[pos:source.index(end, pos)]


def extract():
    # Use both real range reduction loops and the original dirty bitset.
    regs = (video / 'amdgpu/regs.h').read_text()
    header = 'struct Regs{static constexpr u32 NumRegs=0xD000;};\n'
    header += section(regs, 'struct RegDirty {', '    template <typename T>\n    void MarkField') + '};\n'
    path = video / 'renderer_vulkan/vk_rasterizer.cpp'
    for name, source in [('old', original(path)), ('newer', path.read_text())]:
        header += '[[gnu::noinline]] void ' + name + '(std::vector<BoundBuffer>& bound_buffers, bool is_compute=true){\n'
        header += section(source, '    if (is_compute && bound_buffers.size() > 1)',
                          '    for (const auto [buffer, offset, size, is_written]')
        header += '}\n'
    return header


def run(tmp):
    cc = shlex.split(os.getenv('CC', 'aarch64-linux-gnu-gcc'))
    cxx = shlex.split(os.getenv('CXX', 'aarch64-linux-gnu-g++'))
    flags = ['-march=armv8.2-a', '-O3', '-pthread', '-static']
    cc += flags + ['-std=c11'] + shlex.split(os.getenv('CFLAGS', ''))
    cxx += flags + ['-std=c++20', '-I', str(gpu), '-I', str(tmp)] + shlex.split(os.getenv('CXXFLAGS', ''))
    qemu = ['qemu-aarch64', '-cpu', 'cortex-a76']
    (tmp / 'code.inc').write_text(extract())
    subprocess.check_call(cxx + [here / 'bounds.cpp', '-o', tmp / 'bounds'])
    subprocess.check_call(qemu + [tmp / 'bounds'])
    for path in [tests / 'test_memory_walk_cost.c', Path('gow3_pc/src/runtime_memory.c'),
                 Path('gow3_pc/src/tlou_region_hot_lookup.h')]:
        (tmp / path).parent.mkdir(parents=True, exist_ok=True)
        (tmp / path).write_text(original(path))
    for variant, include in enumerate([tmp / tests, tests]):
        subprocess.check_call(cc + ['-I', include, '-I', 'gow3_pc/src', '-c', here / 'mappings.c',
                                    '-o', tmp / 'map.o'])
        subprocess.check_call(cxx + [f'-DOPT={variant}', here / 'commands.cpp', tmp / 'map.o',
                                     '-o', tmp / str(variant)])
    data = workload(Path(sys.argv[1])) if len(sys.argv) > 1 else fixture
    print(data, flush=True)
    for maps, sets, repeat in [(512, 24, 5), (128, 8, 1)]:
        gains = []
        for index in range(repeat):
            result = {}
            for v in [index % 2, 1 - index % 2]:
                row = subprocess.check_output(qemu + [tmp / str(v), str(maps), str(sets)],
                                              input=data, text=True)
                print(row.strip(), flush=True)
                result[v] = row.split()
            assert result[0][5] == result[1][5]
            gains.append(float(result[0][4]) - float(result[1][4]))
        print('paired CPU ms per estimated flip', gains, 'median', statistics.median(gains))


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as directory:
        run(Path(directory))
