from pathlib import Path
import unittest
R=Path(__file__).resolve().parents[2]
J=R/'android-launcher/app/src/main/java/ro/cobrabm/fexdroid'
class Daedalus030(unittest.TestCase):
    def test_new_package(self):
        b=(R/'android-launcher/app/build.gradle').read_text()
        self.assertIn("applicationId 'com.daedalus.tlou.remastered.daedalus'",b)
        self.assertIn("signingConfig null",b)
    def test_fsr_gated(self):
        a=(J/'PortSettings.java').read_text()
        self.assertIn('"fsr3".equals(env.get("GOW3_UPSCALER"))',(J/'GameActivity.java').read_text())
        p=(R/'gow3_pc/gpu/shadps4/video_core/renderer_vulkan/vk_presenter.cpp').read_text()
        self.assertIn('getBoolean("fsr1",false)',a)
        self.assertIn('boolean temporal="fsr3".equals(mode)',a)
        self.assertIn('&& resolution.equals(effectiveResolution(p))',a)
        self.assertIn('return "720".equals(output(p))?"720":"original";',a)
        self.assertIn('static String fsrRenderResolution(SharedPreferences p)',a)
        self.assertIn('env.put("GOW3_RENDER_RES",renderSize);',a)
        self.assertIn('env.put("GOW3_SCENE_SIZE",actualSize);',a)
        self.assertIn('env.put("TLOU_EXPECT_HOST_SCENE",renderSize);',a)
        self.assertIn('env.put("GOW3_UPSCALER","fsr3");',a)
        self.assertIn('if (fsr_available)',p)
        self.assertIn('eFragmentShader | vk::PipelineStageFlagBits2::eComputeShader',p)
    def test_fsr_packed_videoout(self):
        core=R/'gow3_pc/gpu/shadps4/video_core'
        fsr=(core/'renderer_vulkan/vk_temporal_upscaler.cpp').read_text()
        present=(core/'renderer_vulkan/vk_presenter.cpp').read_text()
        shader=(core/'host_shaders/tlou_motion.comp').read_text()
        # Android VideoOut format 64 must be sampled as packed pixels.
        # The FSR dispatch and final presentation both consume linear FP16.
        self.assertIn('format == vk::Format::eA2B10G10R10UnormPack32',fsr)
        self.assertIn('fsr_format = unified_fsr ? vk::Format::eR16G16B16A16Sfloat',fsr)
        self.assertIn('info.color = Describe(color_image, fsr_format',fsr)
        self.assertIn('EnsureUiResources(ow, oh, fsr_format',fsr)
        self.assertLess(shader.index('c=c.bgra'),shader.index('tile[lane]=luma(c.rgb)'))
        self.assertIn('view_info.format = display.format;',present)

    def test_driver_provenance(self):
        d=(J/'OnlineDrivers.java').read_text()
        self.assertIn('StevenMXZ/Adreno-Tools-Drivers/releases',d)
        self.assertIn('DriverArchive.install',d)
        self.assertIn('Driver SHA-256 mismatch',d)
    def test_signer(self):
        w=(R/'.github/workflows/tlou-daedalus-030.yml').read_text()
        self.assertIn('8bb0455f6225c63a259de25227f205b08b54c92d2ef3f04bb1e85b5f1ac85719',w)
        self.assertNotIn('keytool -genkey',w)
