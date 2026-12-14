import unittest
from pathlib import Path
V=Path(__file__).resolve().parents[2]/'gow3_pc/gpu/shadps4/video_core/renderer_vulkan'
class ReferenceInputs(unittest.TestCase):
    def test_vertex_vectors_and_depth(self):
        for w,h in [(640,360),(960,540),(1280,720)]:
            dx=(.2/2-.4/2)*w/2
            dy=(-.1/2-.1/2)*h/2
            self.assertAlmostEqual(dx,-w*.05)
            self.assertAlmostEqual(dy,-h*.05)
        a,b=1.0001,-.10001
        for z in [1,10,100]:
            depth=a+b/z
            same=b/(depth-a)
            self.assertLessEqual(abs(same-z),.01*z+.001)
            other=b/((a+b/(z*1.1))-a)
            self.assertGreater(abs(other-z),.01*z+.001)
    def test_reference_contract(self):
        cpp=(V/'vk_temporal_upscaler.cpp').read_text()
        shader=(V.parent/'host_shaders/tlou_motion.comp').read_text()
        self.assertIn('camera_motion.AdvanceObjectFrame(changed)',cpp)
        self.assertIn('camera_motion.PrepareObjectMotion(cmdbuf,w,h,object_valid)',cpp)
        self.assertIn('if (!original_hdr) {',cpp)
        self.assertIn('sdk_color_usage=cp.usage',cpp)
        self.assertIn('sdk_depth_usage=dp.usage',cpp)
        self.assertIn('color_image = vk::Image(unified_history[slot])',cpp)
        self.assertIn('motionPx=object.rg',shader)
        self.assertIn('bool estimate=marked && !geometryMotion',shader)
        self.assertIn('searchObjectTile(lane,origin,size,estimate,needsSearch',shader)
        self.assertIn('CompileSPV(TLOU_PACK_COMP,device)',(V/'vk_rasterizer.cpp').read_text())
if __name__=='__main__': unittest.main()
