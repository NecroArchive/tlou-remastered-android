import subprocess
import tempfile
import unittest
from pathlib import Path
V=Path(__file__).resolve().parents[2]/'gow3_pc/gpu/shadps4/video_core/renderer_vulkan'
class MipReference(unittest.TestCase):
    def test_actual_cpp_amd_scaled_presets(self):
        with tempfile.TemporaryDirectory() as d:
            exe=Path(d)/'bias'
            subprocess.run(['g++','-std=c++20','-I',str(V),'-x','c++','-','-o',str(exe)],check=True,text=True,input=r'''
#include "scene_resolution.h"
#include <cassert>
#include <cmath>
using Vulkan::SceneResolution::Fsr3MaterialMipBias;
int main(){
    assert(Fsr3MaterialMipBias(640,1280)==-2.f);
    assert(std::abs(Fsr3MaterialMipBias(960,1280)+1.4150375f)<1e-6f);
    assert(std::abs(Fsr3MaterialMipBias(1280,1920)+1.5849625f)<1e-6f);
    assert(std::abs(Fsr3MaterialMipBias(640,1920)+2.5849625f)<1e-6f);
    assert(Fsr3MaterialMipBias(1280,1280)==0.f);
    assert(Fsr3MaterialMipBias(0,1280)==0.f);
    assert(Fsr3MaterialMipBias(1280,0)==0.f);
}
''')
            subprocess.run([str(exe)],check=True)
if __name__=='__main__': unittest.main()
