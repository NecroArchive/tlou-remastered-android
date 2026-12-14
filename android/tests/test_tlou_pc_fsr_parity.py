import unittest
from pathlib import Path
import math
R=Path(__file__).resolve().parents[2]
V=R/'gow3_pc/gpu/shadps4/video_core/renderer_vulkan'
J=R/'android-launcher/app/src/main/java/ro/cobrabm/fexdroid'
class PcFsrParity(unittest.TestCase):
    def test_lod(self):
        self.assertAlmostEqual(math.log2(640/1280)-1,-2.)
        self.assertAlmostEqual(math.log2(960/1280)-1,-1.415037499,places=7)
        self.assertIn('return std::log2(render/output)-1.f;', (V/'scene_resolution.h').read_text())
        self.assertIn('SceneResolution::Fsr3MaterialMipBias(render,output)', (V/'vk_temporal_upscaler.cpp').read_text())
        r=(V/'vk_rasterizer.cpp').read_text()
        self.assertIn('scene_material && !Gow3Toggle::Disabled(Gow3Toggle::SceneMipBias)',r)
        self.assertIn('upscaler->RenderSizeTarget(image.info.size.width,image.info.size.height)',r)
        self.assertIn('!scene_material && upscaler->UnifiedFsr() && db_desc.first',r)
    def test_motion_blur_separate(self):
        j=(J/'PortSettings.java').read_text()
        self.assertIn('if(fsr3(p)) options.put("motion_blur",false)',j)
        self.assertIn('env.put("GOW3_NO_MOTION_BLUR",temporal && p.getBoolean("motion_blur",false)',j)
        r=(V/'vk_rasterizer.cpp').read_text()
        self.assertIn('runtime.ClearImage(&image, desc.view_info.range, vk::ClearValue{})',r)
    def test_jitter(self):
        j=(J/'PortSettings.java').read_text()
        self.assertIn('env.put("GOW3_JITTER_PS","a1f94b7c")',j)
        def halton(i,b):
            f=1.;r=0.
            while i:
                f/=b;r+=f*(i%b);i//=b
            return r-.5
        for w,h in ((640,360),(960,540),(1280,720),(1920,1080)):
            for phases in (8,18,23,32,72):
                for step in range(1,phases+1):
                    for extent,jitter in ((w,halton(step,2)),(h,halton(step,3))):
                        for sign in (-1,1):
                            a=jitter+(extent if sign<0 else 0)
                            b=a+sign*extent
                            self.assertLess(min(a,b),.5)
                            self.assertGreater(max(a,b),extent-.5)
                            for ndc in (-1.,-.5,0.,.5,1.):
                                v=a+(ndc+1)*sign*extent/2
                                unjittered=a-jitter+(ndc+1)*sign*extent/2
                                self.assertAlmostEqual(v-unjittered,jitter,places=10)
        r=(V/'vk_rasterizer.cpp').read_text()
        self.assertIn('if (pad && !upscaler->UnifiedFsr()',r)
        self.assertIn('upscaler->UnifiedFsr() && !regs.IsClipDisabled()',r)
        self.assertIn('viewport.x-=.5f*sx; viewport.width+=sx',r)
    def test_packed_display_round_trip(self):
        def decode(v):return v/12.92 if v<=.04045 else ((v+.055)/1.055)**2.4
        def encode(v):return 12.92*v if v<=.0031308 else 1.055*v**(1/2.4)-.055
        import struct
        # Simulate packed RGB10A2 -> FP16 linear -> packed RGB10A2.
        for code in range(1024):
            linear=struct.unpack("e",struct.pack("e",decode(code/1023)))[0]
            self.assertEqual(round(encode(linear)*1023),code)
        import random
        rng=random.Random(42)
        for _ in range(4096):
            r,g,b=[rng.randrange(1024) for _ in range(3)]
            packed=b|(g<<10)|(r<<20)|(3<<30)
            self.assertEqual((packed>>20)&1023,r)
            self.assertEqual((packed>>10)&1023,g)
            self.assertEqual(packed&1023,b)
        s=(V.parent/'host_shaders/tlou_fsr_display.comp').read_text()
        self.assertIn('rgb10_a2',s)
        self.assertIn('linearToSrgb(imageLoad(sourceImage,p).rgb)',s)
        self.assertIn('vec4(c.bgr,1.0)',s)
    def test_pre_hud_hook(self):
        r=(V/'vk_rasterizer.cpp').read_text()
        c=(V/'vk_temporal_upscaler.cpp').read_text()
        hook=r.index('cs.pgm_hash==0x15d34dcb')
        self.assertLess(r.rindex('ResetBindings(true);',0,hook),hook)
        self.assertIn('FrameCapture::IsDisplayBuffer(sharp.Address())',r)
        self.assertIn('compute_composite_seen=true',c)
        self.assertIn('it->second.valid=false',c)
        self.assertIn('RunScaled(false,true)',c)
        self.assertIn('FinishCompositeTiming()',c)
        self.assertIn('!db_desc.first && state.num_color_attachments==1',r)
    def test_linear_presentation_and_late_conversion(self):
        c=(V/'vk_temporal_upscaler.cpp').read_text()
        p=(V/'vk_presenter.cpp').read_text()
        compute=c[c.index('void TemporalUpscaler::OnUnifiedCompute'):c.index('void TemporalUpscaler::EncodeUnifiedDisplay')]
        self.assertIn('std::swap(output.image,ui_image)',compute)
        self.assertNotIn('cmd.dispatch',compute)
        self.assertIn('resolved=consume(displays)',c)
        self.assertIn('consume(linear_displays)',c)
        self.assertIn('EncodeUnifiedDisplay(source->second,packed)',c)
        self.assertIn('UnifiedPresentView(display.image,view_info.format)',p)
    def test_verified_blur_and_proxy_clear(self):
        c=(V/'vk_shader_util.cpp').read_text()
        r=(V/'vk_rasterizer.cpp').read_text()
        s=(V/'vk_scene_resolution.cpp').read_text()
        self.assertIn('TlouFsrBlur::Patch(patched)',c)
        self.assertIn('TlouFsrBlurBypassReady()',r)
        self.assertIn('upscaler->HostSceneFsr() && full_clear',r)
        self.assertIn('if(full_clear) ++clear_discard; else Copy',s)
        self.assertIn('TLOU FSR proxy: fill=',s)
    def test_hdr_and_mask(self):
        r=(V/'vk_rasterizer.cpp').read_text()
        c=(V/'vk_temporal_upscaler.cpp').read_text()
        h=(V/'vk_temporal_upscaler.h').read_text()
        j=(J/'PortSettings.java').read_text()
        s=(V.parent/'host_shaders/tlou_motion.comp').read_text()
        self.assertIn('cs.pgm_hash==0x8bfb95d1',r)
        self.assertIn('RunScaled(true,true)',c)
        self.assertIn('EnsureResources(w, h, tw, th, hdr)',c)
        self.assertIn('render_width==target_width && render_height==target_height',h)
        self.assertIn('host_scene_fsr ||',h)
        self.assertIn('scene_targets.DiscardForFullOverwrite(color)',c)
        self.assertIn('.extent={target_width,target_height,1}',c)
        self.assertIn('scene_targets.ReadStencil(camera_motion.Depth())',c)
        self.assertIn('SceneResolution::ShaderRatioSize(',r)
        self.assertIn('TLOU_HOST_SCENE_MODE","native-hud-fsr',j)
        self.assertIn('!NativeHdr() && Active() && depth && supported',c)
        self.assertIn('if("native".equals(preset)) return "720".equals(output(p))?"720":"original";',j)
        self.assertIn('layout(binding=6) uniform utexture2D nativeStencil',s)
        self.assertIn('bits & 0x50u',s)
        self.assertIn('stencil?8u:6u',c)
        for i in range(101):
            m=i/100
            masked=max(m,.15+.65*m)
            self.assertGreaterEqual(masked,m)
            self.assertLessEqual(masked,1.)
if __name__=='__main__': unittest.main()
