import unittest
class MotionSubpixel(unittest.TestCase):
    def test_parabola(self):
        for shift in [-.5,-.25,0,.125,.25,.5]:
            l,c,r=[(x-shift)**2 for x in (-1,0,1)]
            self.assertAlmostEqual(.5*(l-r)/(l+r-2*c),shift)
    def test_jitter_cancel(self):
        for motion in [-4.,-1.25,0.,1.25,4.]:
            for prev,cur in [(.25,-.25),(-.125,.375),(0.,0.)]:
                observed=motion+prev-cur
                self.assertAlmostEqual(observed-(prev-cur),motion)
if __name__=="__main__": unittest.main()
