import random
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
V = ROOT / 'gow3_pc/gpu/shadps4/video_core/renderer_vulkan'

class BlurAndMotion(unittest.TestCase):
    @unittest.skipUnless(shutil.which('g++'), 'requires C++20 compiler')
    def test_real_instruction_shape(self):
        # Synthetic SPIR-V instruction stream matching the captured dataflow.
        # No game bytecode is embedded in this fixture.
        src = r'''
#include "tlou_fsr_blur.h"
#include <cassert>
using Vulkan::TlouFsrBlur::Patch;
int main() {
    std::vector<uint32_t> code{
        0x07230203,0x10000,0,128,0,
        (4u<<16)|43,10,30,0,
        (4u<<16)|43,10,88,88,
        (4u<<16)|43,10,8,8,
        (6u<<16)|65,11,70,55,30,88,
        (4u<<16)|61,10,71,70,
        (5u<<16)|199,10,72,71,8,
        (5u<<16)|171,3,73,72,30,
        (3u<<16)|247,76,0,
        (4u<<16)|250,73,75,76
    };
    auto original=code;
    assert(Patch(code));
    size_t changed=0;
    for(size_t i=0;i<code.size();++i) {
        if(code[i]!=original[i]) {
            ++changed;
            assert(original[i]==8 && code[i]==30);
        }
    }
    assert(changed==1);
    assert(!Patch(code));
    original[12]=87; // unrelated UBO field, must not be patched
    assert(!Patch(original));
}
'''
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)
            (p/'test.cpp').write_text(src)
            subprocess.run(['g++','-std=c++20','-O2','-I',str(V),str(p/'test.cpp'),'-o',str(p/'test')],check=True)
            subprocess.run([str(p/'test')],check=True)

    def test_character_motion_search(self):
        # Same three-tap SAD, candidate order, confidence thresholds as shader.
        rng=random.Random(1701)
        prev=[[rng.random() for _ in range(20)] for _ in range(20)]
        def patch(x,y): return (prev[y][x],prev[y][x+1],prev[y+1][x])
        def refine(cur,x,y):
            def error(a,b): return sum(abs(i-j) for i,j in zip(a,b))/3
            base=error(cur,patch(x,y)); best=second=base; offset=(0,0)
            for dy in (-2,0,2):
                for dx in (-2,0,2):
                    if not (dx or dy): continue
                    e=error(cur,patch(x+dx,y+dy))+.006
                    if e<best: second,best,offset=best,e,(dx,dy)
                    else: second=min(second,e)
            return offset if base-best>.025 and second-best>.008 and best<base*.7 else (0,0)
        for offset in ((2,0),(-2,0),(0,2),(0,-2),(2,2)):
            ok=0
            for y in range(4,15):
                for x in range(4,15):
                    ok+=refine(patch(x+offset[0],y+offset[1]),x,y)==offset
            self.assertGreater(ok,100)
        self.assertEqual(refine(patch(8,8),8,8),(0,0))
        prev[:]=[[.5]*20 for _ in range(20)]
        self.assertEqual(refine((.5,.5,.5),8,8),(0,0))

if __name__=='__main__': unittest.main()
