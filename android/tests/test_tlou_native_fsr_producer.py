from pathlib import Path
import unittest
import tempfile
import subprocess
import shutil
import os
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
    @unittest.skipUnless(shutil.which("g++"),"native test needs g++")
    def test_binary_capture_exact_variants_and_bound(self):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)
            (root/"common").mkdir()
            (root/"common/types.h").write_text("#pragma once\n#include <cstdint>\nusing u32=uint32_t; using u64=uint64_t;\n")
            src=root/"test.cpp"
            src.write_text(r"""
#include "tlou_fsr_native_shader_trace.h"
#include <array>
int main() {
    using namespace Vulkan::TlouNativeFsrTrace;
    std::array<u32,5> a{0x07230203,1,2,3,4};
    Capture(0xdbdfaf50,0,a);
    Capture(0xdbdfaf50,0,a);
    a[4]=5; Capture(0xdbdfaf50,0,a);
    a[4]=6; Capture(0xdbdfaf50,1,a);
    Capture(0x12345678,0,a);
}
""")
            subprocess.run(["g++","-std=c++20","-pthread","-I",str(root),"-I",str(V),str(src),"-o",str(root/"test")],check=True)
            subprocess.run([str(root/"test")],env={**os.environ,"TLOU_FSR_NATIVE_TRACE":"1","GOW3_GPU_USER_DIR":str(root)},check=True)
            files=sorted(root.glob("*.spv"))
            self.assertEqual([x.name for x in files],["fsr-native-stage-dbdfaf50-0.spv","fsr-native-stage-dbdfaf50-1.spv"])
            self.assertEqual(files[0].read_bytes()[-4:],bytes([4,0,0,0]))
            self.assertEqual(files[1].read_bytes()[-4:],bytes([5,0,0,0]))
    def test_constants_bounded(self):
        s=(V/'vk_frame_capture.cpp').read_text()
        self.assertIn('producer ? 1024 : 128',s)
        self.assertIn('pending_buffers.size() >= 32',s)
        self.assertIn('entry.buffers.size() < 48',s)
if __name__=='__main__': unittest.main()
