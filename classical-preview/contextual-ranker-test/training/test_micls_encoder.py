import unittest
import numpy as np
from micls_encoder import dense_pair, bounded

class SharedEncoderTests(unittest.TestCase):
    def test_dense(self):
        zero=np.zeros(3,dtype=np.float32)
        one=np.array([1,0,0],dtype=np.float32)
        same=dense_pair(one,one,zero,zero,np)
        self.assertEqual(same.shape,(7,))
        self.assertAlmostEqual(float(same[0]),1.)
        self.assertTrue(np.isfinite(dense_pair(zero,zero,zero,zero,np)).all())
    def test_bounded(self):
        rows=[{"word":"甲","text":"<甲>"+str(i)} for i in range(20)]
        self.assertEqual(bounded(rows,5,"test"),bounded(list(reversed(rows)),5,"test"))
        self.assertEqual(len(bounded(rows,5,"test")),5)

if __name__=="__main__":unittest.main()
