from pathlib import Path
import unittest
R=Path(__file__).resolve().parents[2]
V=R/'gow3_pc/gpu/shadps4/video_core/renderer_vulkan'
J=R/'android-launcher/app/src/main/java/ro/cobrabm/fexdroid'
class NativeFsrTrace(unittest.TestCase):
    def test_trace_is_bounded(self):
        f=(V/'vk_frame_capture.cpp').read_text()
        s=(V/'vk_temporal_upscaler.cpp').read_text()
        p=(J/'PortSettings.java').read_text()
        self.assertIn('unified_resolves == 120 || unified_resolves == 2000',s)
        self.assertIn('env.put("GOW3_CAPTURE_PASSES","512")',p)
        self.assertIn('entry.sampled.size() < 96',f)
        self.assertIn('size = std::min<u64>(size, producer ? 1024 : 128)',f)
    def test_actual_shader_capture(self):
        c=(V/'vk_compute_pipeline.cpp').read_text()
        self.assertIn('LoadRecoverySpirv(device,module,hash,key,code,fresh)',c)
        self.assertIn('slot<2',c)
        self.assertIn('hash != 0xdd3851a0 && hash != 0x0eeec117',c)
        self.assertIn('sharp.Address()),int(sharp.Valid())',(V/'vk_rasterizer.cpp').read_text())
        self.assertIn('vk_binding+=count',(V/'vk_rasterizer.cpp').read_text())
    def test_export(self):
        r=(J/'RunLog.java').read_text()
        self.assertIn('fsr-native-graph-',r)
        self.assertIn('fsr-native-cs-',r)
if __name__=='__main__': unittest.main()
