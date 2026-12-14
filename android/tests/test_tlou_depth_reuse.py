"""Exercise depth/stencil coherence across native and reduced draws."""
import subprocess
import tempfile
import unittest
from pathlib import Path

V = Path(__file__).resolve().parents[2] / 'gow3_pc/gpu/shadps4/video_core/renderer_vulkan'


class DepthReuse(unittest.TestCase):
    def test_interleaved_access(self):
        with tempfile.TemporaryDirectory() as tmp:
            exe = Path(tmp) / 'coherence'
            subprocess.run(['g++', '-std=c++20', '-I', str(V), '-x', 'c++', '-', '-o', str(exe)],
                           input=r"""
#include "scene_resolution.h"
#include <cassert>
using Vulkan::SceneResolution::Coherence;

// Compare the production state machine with two independent dirty bits.
void check(Coherence c, bool z, bool mask, int remaining) {
    assert(c.NeedsResolve(true) == z);
    assert(c.NeedsResolve(false) == (z || mask));
    assert(!c.dirty || c.valid);
    if (!remaining) return;
    auto next = c;
    if (!next.valid) next.CopiedToProxy();
    next.ProxyWrite(true);
    check(next, z, true, remaining-1);
    next.ProxyWrite();
    check(next, true, true, remaining-1);
    next = c;
    if (next.NeedsResolve(true)) next.Resolved(true);
    check(next, false, mask, remaining-1);
    next = c;
    if (next.NeedsResolve(true)) next.Resolved();
    check(next, false, !z && mask, remaining-1);
    next = c;
    if (next.NeedsResolve(false)) next.Resolved();
    check(next, false, false, remaining-1);
    next.NativeWrite();
    assert(!next.valid);
    check(next, false, false, remaining-1);
}
int main() { check({}, false, false, 8); }
""", text=True, check=True)
            subprocess.run([str(exe)], check=True)
