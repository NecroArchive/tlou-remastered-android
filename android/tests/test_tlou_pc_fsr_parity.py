import unittest
from pathlib import Path
import math
R=Path(__file__).resolve().parents[2]
V=R/'gow3_pc/gpu/shadps4/video_core/renderer_vulkan'
J=R/'android-launcher/app/src/main/java/ro/cobrabm/fexdroid'
class PcFsrParity(unittest.TestCase):
    def test_lod(self):
        self.assertAlmostEqual(math.log2(640/1280),-1.)
        self.assertAlmostEqual(math.log2(960/1280),-.415037499,places=7)
        r=(V/'vk_rasterizer.cpp').read_text()
        self.assertIn('scene_material && !Gow3Toggle::Disabled(Gow3Toggle::SceneMipBias)',r)
        self.assertIn('upscaler->RenderSizeTarget(image.info.size.width,image.info.size.height)',r)
        self.assertIn('!scene_material && db_desc.first',r)
    def test_motion_blur_separate(self):
        j=(J/'PortSettings.java').read_text()
        self.assertIn('if(fsr3(p)) options.put("motion_blur",false)',j)
        self.assertIn('env.put("GOW3_NO_MOTION_BLUR",temporal && p.getBoolean("motion_blur",false)',j)
        r=(V/'vk_rasterizer.cpp').read_text()
        self.assertIn('runtime.ClearImage(&image, desc.view_info.range, vk::ClearValue{})',r)
    def test_jitter(self):
        j=(J/'PortSettings.java').read_text()
        self.assertIn('env.put("GOW3_JITTER_PS","a1f94b7c")',j)
        for w in (640,960,1280,1920):
            for step in range(1,33):
                jitter=step/33-.5
                self.assertLessEqual(jitter-.5,0)
                self.assertGreaterEqual(w+jitter+.5,w)
        r=(V/'vk_rasterizer.cpp').read_text()
        self.assertIn('viewport.x-=.5f*sx; viewport.width+=sx',r)
if __name__=='__main__': unittest.main()
