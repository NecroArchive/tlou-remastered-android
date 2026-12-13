"""Color transfer contract for VideoOut FSR3: decode once, encode once."""
import math
import struct
import unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
def decode(v): return v/12.92 if v<=.04045 else ((v+.055)/1.055)**2.4
def encode(v): return v*12.92 if v<=.0031308 else 1.055*v**(1/2.4)-.055
class FsrLinear(unittest.TestCase):
    def test_10bit_round_trip(self):
        for i in range(1024):
            v=i/1023
            self.assertLess(abs(encode(decode(v))-v),1e-6)
    def test_shadow_precision(self):
        fp16=[struct.unpack('e',struct.pack('e',decode(i/1023)))[0] for i in range(1024)]
        self.assertEqual(len(set(fp16)),1024)
        self.assertLess(max(abs(encode(x)-i/1023) for i,x in enumerate(fp16)),.0003)
    def test_shader_present_contract(self):
        v=ROOT/'gow3_pc/gpu/shadps4/video_core'
        s=(v/'host_shaders/tlou_motion.comp').read_text()
        self.assertIn('rgba16f',s)
        self.assertIn('srgbToLinear(c.rgb)',s)
        p=(v/'renderer_vulkan/vk_presenter.cpp').read_text()
        self.assertIn('!(upscaled && upscaler.UnifiedFsr())',p)
        self.assertIn('view_info.format = display.format;',p)
if __name__=='__main__': unittest.main()
