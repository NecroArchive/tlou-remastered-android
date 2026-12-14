import math
import random
import unittest
from pathlib import Path
class TileSearch(unittest.TestCase):
    def test_motion_and_confidence(self):
        rng=random.Random(20261214)
        patch=[rng.random()*.3 for _ in range(576)]
        def sample(dx,dy):
            return [patch[(1+2*(t//4)+8+dy)*24+1+2*(t%4)+8+dx] for t in range(16)]
        def fit(cur):
            costs=[]
            for y in range(-8,9):
                for x in range(-8,9):
                    costs.append(sum(abs(a-b) for a,b in zip(cur,sample(x,y)))/16+.0003*(abs(x)+abs(y)))
            winner=min(range(289),key=costs.__getitem__)
            best=costs[winner];base=costs[144]
            second=min(c for i,c in enumerate(costs) if i!=winner)
            if base-best>.008 and best<base*.7 and second-best>.001:
                return winner%17-8,winner//17-8
            return None
        self.assertIsNone(fit(sample(0,0)))
        for dx,dy in [(1,0),(2,2),(3,1),(-4,3),(6,-5),(8,7),(-8,-8)]:
            self.assertEqual(fit(sample(dx,dy)),(dx,dy))
        patch[:]=[.1]*576
        self.assertIsNone(fit(sample(4,4)))
    def test_all_search_indices(self):
        for dx in range(-8,9):
            for dy in range(-8,9):
                for t in range(16):
                    x=1+2*(t%4)+8+dx;y=1+2*(t//4)+8+dy
                    self.assertTrue(0<=x<24 and 0<=y<24)
        shader=(Path(__file__).resolve().parents[2]/'gow3_pc/gpu/shadps4/video_core/host_shaders/tlou_motion.comp').read_text()
        self.assertIn('if(objectNeed==0u || objectTapCount<8u)',shader)
        self.assertIn('objectPatch[576]',shader)
        self.assertIn('objectCosts[289]',shader)
        self.assertIn('before-after>0.004 && after<before*0.85',shader)
if __name__=='__main__': unittest.main()
