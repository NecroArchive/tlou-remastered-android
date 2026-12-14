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
        assert(!SelectCenter(params,w/2,h/2) && params==src);
        assert(SelectCenter(params,w,h));
        for (unsigned i=0;i<8;++i)
            assert(i==4 ? params[i]>65504.f : params[i]==src[i]);
        for (unsigned i=0;i<=4;++i) {
            params=src;
            params[i]=std::numeric_limits<float>::quiet_NaN();
            assert(!SelectCenter(params,w,h));
        }
    }
}
""")
            subprocess.run([str(exe)], check=True)
