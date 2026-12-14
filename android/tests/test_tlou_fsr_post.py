import subprocess
import tempfile
import unittest
from pathlib import Path

V = Path(__file__).resolve().parents[2] / 'gow3_pc/gpu/shadps4/video_core/renderer_vulkan'


class FsrPost(unittest.TestCase):
    def test_fxaa_constants(self):
        with tempfile.TemporaryDirectory() as d:
            exe = Path(d) / 'post'
            subprocess.run(['g++', '-std=c++20', '-I', str(V), '-x', 'c++', '-', '-o', str(exe)],
                           check=True, text=True, input=r"""
#include "tlou_fsr_fxaa.h"
#include <cassert>
#include <limits>
using namespace Vulkan::TlouFsrFxaa;
int main() {
    for (unsigned h : {720u,1080u}) {
        unsigned w=h*16/9;
        const Constants src{1.f/w,1.f/h,.75f,.166f,.0833f,300,0,0};
        auto params=src;
        assert(!TuneEdges(params,w/2,h/2) && params==src);
        assert(TuneEdges(params,w,h));
        for (unsigned i=0;i<8;++i)
            assert(i==2 ? params[i]==.25f : params[i]==src[i]);
        for (unsigned i=0;i<=4;++i) {
            params=src;
            params[i]=std::numeric_limits<float>::quiet_NaN();
            assert(!TuneEdges(params,w,h));
        }
    }
}
""")
            subprocess.run([str(exe)], check=True)

    def test_direct_hdr_requires_distinct_compatible_output(self):
        code = (V / 'vk_temporal_upscaler.cpp').read_text()
        run = code[code.index('void TemporalUpscaler::RunScaled('):code.index('vk::ImageView TemporalUpscaler::Mirror(')]
        for guard in ('hdr && host_scene_fsr && unified_fsr', 'dst.format == fsr_format',
                      'dst.extent.width == ow && dst.extent.height == oh',
                      '(dst.usage & required) == required', 'dst.mipLevels == 1'):
            self.assertIn(guard, run)
        self.assertLess(run.index('color_image == color.GetImage()'), run.index('runtime.PrepareHdrOverwrite(color)'))
        self.assertLess(run.index('runtime.PrepareHdrOverwrite(color)'), run.index('ffxVkPortableUpscaleContextRecordDispatch'))
        hdr = code[code.index('void TemporalUpscaler::OnUnifiedHdr('):code.index('void TemporalUpscaler::FinishCompositeTiming(')]
        self.assertLess(hdr.index('if (!ui_phase)'), hdr.index('DiscardForFullOverwrite'))
        self.assertIn('if (direct_hdr_output)', hdr)
        self.assertIn('cmd.copyImage(', hdr)

    def test_directional_filter_halo_and_flat_color(self):
        # Include all four corner lanes and both signs of the diagonal.
        import math
        self.assertAlmostEqual(.28 + 2*.23 + 2*.13, 1.)
        for center in (0, 7):
            for slope in (-.999, -.5, 0, .5, .999):
                for step in (-2, -1, 1, 2):
                    i = 2 + center + math.floor(slope * step)
                    self.assertGreaterEqual(i, 0)
                    self.assertLess(i + 1, 12)
        shader = (V.parent / 'host_shaders/tlou_edges.comp').read_text()
        self.assertIn('shared vec4 patchData[144]', shader)
        self.assertIn('vec4(result.bgr,0)', shader)
        self.assertLess(shader.index('barrier();'), shader.index('return;'))
