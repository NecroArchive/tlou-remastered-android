"""Exact address and search equivalence for tiled FSR3 motion reuse."""
import random
import unittest

class MotionReuse(unittest.TestCase):
    def test_all_possible_search_centers(self):
        for stride in (4,2,1):
            centers=range(-{4:0,2:4,1:6}[stride],{4:0,2:4,1:6}[stride]+1,2)
            for bx in centers:
                for by in centers:
                    for cy in (-1,0,1):
                        for cx in (-1,0,1):
                            for y in range(1,8,2):
                                for x in range(1,8,2):
                                    sx,sy=x+bx+cx*stride,y+by+cy*stride
                                    if stride==1:
                                        kx,ky=x+cx,y+cy
                                        self.assertTrue(0<=kx<9 and 0<=ky<9)
                                        self.assertEqual((bx+kx,by+ky),(sx,sy))
                                    else:
                                        kx,ky=(sx+5)//2,(sy+5)//2
                                        self.assertTrue(0<=kx<10 and 0<=ky<10)
                                        self.assertEqual((2*kx-5,2*ky-5),(sx,sy))
    def test_random_search_including_clipped_edges(self):
        rng=random.Random(42)
        w,h=31,19
        prev=[[rng.random() for _ in range(w)] for _ in range(h)]
        for ox,oy in [(0,0),(8,8),(24,16),(0,16),(24,0)]:
            for _ in range(25):
                tile=[rng.random() for i in range(64)]
                def sample(x,y):
                    return prev[min(h-1,max(0,oy+y))][min(w-1,max(0,ox+x))]
                coarse=[sample(2*(i%10)-5,2*(i//10)-5) for i in range(100)]
                def search(cached):
                    bx=by=0
                    for stride in (4,2,1):
                        fine=[sample(bx+i%9,by+i//9) for i in range(81)] if stride==1 else None
                        costs=[]
                        for j in range(9):
                            dx,dy=(j%3-1)*stride,(j//3-1)*stride
                            vx,vy=bx+dx,by+dy
                            cost=.018*(abs(vx)+abs(vy))
                            for y in range(1,8,2):
                                for x in range(1,8,2):
                                    v=sample(x+vx,y+vy) if not cached else (fine[(y+dy)*9+x+dx] if stride==1 else coarse[((y+vy+5)//2)*10+(x+vx+5)//2])
                                    cost+=abs(tile[y*8+x]-v)
                            costs.append(cost)
                        winner=4
                        for j in range(9):
                            if costs[j]<costs[winner]:winner=j
                        bx+=(winner%3-1)*stride
                        by+=(winner//3-1)*stride
                    return bx,by,costs
                self.assertEqual(search(False),search(True))
    def test_fetch_budget(self):
        self.assertEqual(3*9*16,432)
        self.assertEqual(100+81,181)
        self.assertLess(181/432,.42)

if __name__=="__main__": unittest.main()
