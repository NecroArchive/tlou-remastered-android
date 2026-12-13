from pathlib import Path
import unittest
R=Path(__file__).resolve().parents[2]
V=R/'gow3_pc/gpu/shadps4/video_core/renderer_vulkan'
J=R/'android-launcher/app/src/main/java/ro/cobrabm/fexdroid'
class NativeProducer(unittest.TestCase):
    def test_observed_pipeline(self):
        h=(V/'tlou_fsr_native_shader_trace.h').read_text()
        j=(J/'RunLog.java').read_text()
        for s in ('dbdfaf50','f5cc405e','e496ff45','440ca07c','01c6d4a7','15d34dcb'):
            self.assertIn('0x'+s,h)
            self.assertIn('"'+s+'"',j)
        self.assertIn('slot<2',h)
        self.assertIn('code.size() > 262144',h)
    def test_fresh_cached_and_warmup(self):
        c=(V/'vk_pipeline_cache.cpp').read_text()
        s=(V/'vk_pipeline_serialization.cpp').read_text()
        self.assertIn('Capture(build->info.pgm_hash, build->permutation, effective_spv)',c)
        self.assertIn('Capture(info.pgm_hash, perm_idx, is_patched ? *patch : spv)',c)
        self.assertIn('Capture(program->info.pgm_hash, perm_idx, spv)',s)
        self.assertIn('Capture(stage->program->info.pgm_hash, stage->perm_idx, spv)',s)
    def test_constants_bounded(self):
        s=(V/'vk_frame_capture.cpp').read_text()
        self.assertIn('producer ? 1024 : 128',s)
        self.assertIn('pending_buffers.size() >= 32',s)
        self.assertIn('entry.buffers.size() < 48',s)
if __name__=='__main__': unittest.main()
