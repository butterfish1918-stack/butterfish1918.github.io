import unittest
import numpy as np
from sense_distill import fold,soft_targets,crossfit,teacher_scores

class DistillTests(unittest.TestCase):
    def test_soft(self):
        p=soft_targets({"a":10000,"b":9996})
        self.assertAlmostEqual(sum(p.values()),1.)
        self.assertGreater(p["a"],p["b"])
        self.assertEqual(soft_targets({}),{})
    def test_group(self):
        self.assertEqual(fold({"word":"打","text":"他<打>電話。"}),fold({"word":"電話","text":"他打<電話>！"}))
    def test_crossfit(self):
        rows=[{"word":"甲","text":"他<甲>"+str(i),"gold":"s"+str(i%2)} for i in range(30)]
        vectors={i:np.array([float(i%2),float(i%3)],dtype=np.float32) for i in range(30)}
        targets,correct=crossfit(rows,vectors,np)
        self.assertEqual(len(targets),30)
        self.assertTrue(all(abs(sum(p.values())-1)<1e-8 for p in targets.values()))
        self.assertGreaterEqual(correct,0)

if __name__=="__main__":unittest.main()
