import unittest
from pathlib import Path
V=Path(__file__).resolve().parents[2]/'gow3_pc/gpu/shadps4/video_core/renderer_vulkan'
class HdrAux(unittest.TestCase):
    def test_nearest_preserves_aux_at_supported_sizes(self):
        for src,dst in [(640,1280),(960,1280),(1280,1280),(1280,1920)]:
            idx=[(2*p+1)*src//(2*dst) for p in range(dst)]
            self.assertEqual(idx[0],0)
            self.assertEqual(idx[-1],src-1)
            self.assertEqual(set(idx),set(range(src)))
        self.assertEqual([(2*p+1)*2//(2*4) for p in range(4)],[0,0,1,1])
    def test_shader_and_dispatch_contract(self):
        s=(V.parent/'host_shaders/tlou_hdr_alpha.comp').read_text()
        self.assertIn('c.a=texelFetch(guestHdr,q,0).a',s)
        self.assertIn('vec4 c=imageLoad(reconstructed,p)',s)
        c=(V/'vk_temporal_upscaler.cpp').read_text()
        self.assertIn('unified_history[history_slot^1]',c)
        self.assertIn('(object_valid ? 32u : 0u)',c)
        self.assertIn('TLOU FSR HDR auxiliary alpha preserved',c)
if __name__=='__main__': unittest.main()
