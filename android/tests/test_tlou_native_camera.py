"""Native TLOU camera reprojection, from log 22's verified producer."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

R=Path(__file__).resolve().parents[2]
V=R/'gow3_pc/gpu/shadps4/video_core/renderer_vulkan'

class NativeCamera(unittest.TestCase):
    @unittest.skipUnless(shutil.which("g++"),"native C++ test needs g++")
    def test_cpp_projection(self):
        with tempfile.TemporaryDirectory() as d:
            src=Path(d)/"test.cpp"
            src.write_text(r'''
#include "tlou_native_camera.h"
#include <cassert>
#include <limits>
using namespace Vulkan::TlouNativeCamera;
int main() {
    Constants c{-2.51434f,-1.41432f,1.25717f,.707159f,-.795436f,1.41411f,0,0,
        1.00001f,-.0500005f,0,0,-.795436f,-4.65661e-10f,2.98023e-8f,-1.49012e-8f,
        -1.86265e-9f,1.41411f,-3.72529e-9f,0,0,0,1,0};
    assert(Valid(c)); assert(std::abs(Near(c)-.05f)<1e-6f);
    assert(Far(c)>4900.f && Far(c)<5100.f);
    assert(std::abs(Fov(c)*180.f/3.14159265f-70.5328f)<.01f);
    // Use original observed projection in every test; change only the
    // preceding camera's clip translation. Translation should be depth dependent.
    unsigned count=0;
    for(float d : {0.f,.1f,.5f,.9f,.95f,.99f,1.f})
      for(unsigned i=0;i<32;++i) for(unsigned j=0;j<18;++j) {
        float u=(i+.5f)/32.f, v=(j+.5f)/18.f;
        const float z=c[9]/(d-c[8]);
        auto a=Project(c,u,v,d);
        assert(std::abs(a[0]*1280)<.004f && std::abs(a[1]*720)<.004f);
        auto translated=c; translated[15]+=.002f; translated[19]-=.003f;
        auto b=Project(translated,u,v,d);
        assert(std::abs((b[0]-a[0])-.001f/z)<2e-6f);
        assert(std::abs((b[1]-a[1])-.0015f/z)<2e-6f);
        ++count;
      }
    assert(count==4032);
    auto bad=c; bad[8]=0; assert(!Valid(bad));
    bad=c; bad[15]=std::numeric_limits<float>::quiet_NaN(); assert(!Valid(bad));
    bad=c; bad[9]=0; assert(!Valid(bad));
    bad=c; bad[22]=0; assert(!Valid(bad));
}
''')
            subprocess.run(["g++","-std=c++20","-O2","-I",str(V),str(src),"-o",str(Path(d)/"test")],check=True)
            subprocess.run([str(Path(d)/"test")],check=True)
    def test_live_resources_and_shader_abi(self):
        r=(V/'vk_rasterizer.cpp').read_text()
        h=(V/'vk_temporal_upscaler.h').read_text()
        c=(V/'vk_temporal_upscaler.cpp').read_text()
        s=(V.parent/'host_shaders/tlou_motion.comp').read_text()
        self.assertIn('stage.pgm_hash == 0xdbdfaf50',r)
        self.assertIn('memory->TryReadBacking(address,constants.data(),sizeof(constants))',r)
        self.assertIn('upscaler->OnNativeMotionDepth(image_id)',r)
        self.assertIn('if (native_velocity) upscaler->BeginNativeMotion()',r)
        self.assertIn('native_camera_valid = native_depth_valid = false',h)
        self.assertIn('static_assert(sizeof(MotionParams)==128)',c)
        self.assertIn('native-camera=%u optical-fallback=%u',c)
        self.assertIn('layout(binding=5) uniform texture2D nativeDepth',s)
        self.assertIn('vec4 camera[6]',s)
        self.assertIn('motionPx=(oldUv-uv)*vec2(size)',s)
        self.assertLess(s.index('if ((flags & 8u) != 0u)'),s.index('tile[lane]=luma(c.rgb)'))

if __name__=='__main__': unittest.main()
