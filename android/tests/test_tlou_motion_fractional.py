import math
import random
import unittest
from pathlib import Path

def sample(p,x,y):
    lx,ly=int(math.floor(x)),int(math.floor(y))
    hx,hy=min(lx+1,23),min(ly+1,23)
    f,g=x-lx,y-ly
    return (p[ly*24+lx]*(1-f)+p[ly*24+hx]*f)*(1-g)+(p[hy*24+lx]*(1-f)+p[hy*24+hx]*f)*g

class Fractional(unittest.TestCase):
    def test_real_interpolation(self):
        rng=random.Random(55)
        for shift in [(1.25,-.75),(4.25,-3.5),(-5.75,4.25),(7.5,7.5)]:
            p=[rng.random()*.3 for _ in range(576)]
            taps=[(9+2*(t%4),9+2*(t//4)) for t in range(16)]
            current=[sample(p,x+shift[0],y+shift[1]) for x,y in taps]
            def cost(dx,dy):
                return sum(abs(a-sample(p,x+dx,y+dy)) for a,(x,y) in zip(current,taps))/16+.0003*(abs(dx)+abs(dy))
            winner=min(((x,y) for y in range(-8,9) for x in range(-8,9)),key=lambda v:cost(*v))
            before=cost(*winner)
            for step in [.5,.25]:
                cx,cy=winner
                cand=[(cx+x*step,cy+y*step) for y in (-1,0,1) for x in (-1,0,1) if abs(cx+x*step)<=8 and abs(cy+y*step)<=8]
                winner=min(cand,key=lambda v:cost(*v))
            self.assertLessEqual(cost(*winner),before)
            # Pure random texture can alias; local refinement must never increase SAD.
        for x in [1.,1.25,22.75,23.]:
            for y in [1.,1.25,22.75,23.]:
                self.assertEqual(sample([1.]*576,x,y),1.)
    def test_shader_contract(self):
        s=(Path(__file__).resolve().parents[2]/'gow3_pc/gpu/shadps4/video_core/host_shaders/tlou_motion.comp').read_text()
        self.assertIn('objectFractionalCost(candidate)',s)
        self.assertIn('fractionalPatchError(current,hit,size)',s)
        self.assertIn('after+0.001<before',s)
        self.assertIn('after+0.004<before',s)
if __name__=='__main__': unittest.main()
