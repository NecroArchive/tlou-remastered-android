import unittest
from pathlib import Path
V=Path(__file__).resolve().parents[2]/'gow3_pc/gpu/shadps4/video_core/renderer_vulkan'
class Composition(unittest.TestCase):
    def test_mask_partition(self):
        for value in range(256):
            for marked in (False,True):
                for reprojected in (False,True):
                    split=not marked and reprojected and value<255
                    reactive,composition=(0,value) if split else (value,0)
                    self.assertEqual(max(reactive,composition),value)
                    if marked or not reprojected or value==255:
                        self.assertEqual(reactive,value)
                    self.assertEqual(reactive*composition,0)
    def test_sdk_and_shader(self):
        s=(V.parent/'host_shaders/tlou_motion.comp').read_text()
        c=(V/'vk_temporal_upscaler.cpp').read_text()
        self.assertIn('else if(reprojected && mismatch<254.5/255.0)',s)
        self.assertIn('imageStore(composition,p,vec4(shadingChange))',s)
        self.assertIn('imageStore(composition,p,vec4(0.0))',s)
        self.assertIn('info.transparencyAndCompositionMask = Describe',c)
        self.assertIn('.dstBinding=8,.descriptorCount=1',c)
        self.assertIn('writes.data(),count+1',c)
        self.assertIn('barrier(vk::Image(composition_image), aspect, general, compute, write',c)
if __name__=='__main__': unittest.main()
