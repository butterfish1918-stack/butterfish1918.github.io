import unittest
import numpy as np
from sense_contextual import centered_vectors,experiment,VARIANTS

class ContextualTests(unittest.TestCase):
    def test_train_only_centering_and_missing(self):
        tv={0:np.array([0.,0.]),1:np.array([2.,0.])}
        dv={0:np.array([100.,0.]),1:np.array([1.,0.])}
        a,b=centered_vectors([0,1],[0,1,2],tv,dv,np,2)
        np.testing.assert_allclose(a,[[-1.,0.,1.],[1.,0.,1.]])
        np.testing.assert_allclose(b,[[1.,0.,1.],[0.,0.,0.],[0.,0.,0.]])
    def test_separable_context_and_unseen_gold(self):
        train=[{"word":"行","text":"甲<行>乙","gold":g} for g in ("a","a","b","b")]
        dev=[{"word":"行","text":"甲<行>乙","gold":"b"},{"word":"行","text":"甲<行>乙","gold":"unseen"},
             {"word":"陌","text":"甲<陌>乙","gold":"x"}]
        tv={i:np.array([float(i>=2),0.]) for i in range(4)}
        dv={0:np.array([1.,0.]),1:np.array([0.,0.]),2:np.array([1.,0.])}
        results=experiment(train,dev,tv,dv,np,2)
        self.assertEqual(len(results),len(VARIANTS))
        for r in results:
            self.assertEqual(r["covered"],2)
            self.assertEqual(r["unseenGold"],2)
            self.assertEqual(r["encodedCount"],2)
            self.assertLessEqual(r["accuracy"],1/3)
        for r in results:
            if r["method"]!="lexical":self.assertEqual(r["correct"],1)
    def test_unknown_headword_no_embedding(self):
        a,b=centered_vectors([],[0],{}, {0:np.array([1.,2.])},np,2)
        self.assertEqual(a.shape,(0,3))
        np.testing.assert_array_equal(b,np.zeros((1,3)))
if __name__=="__main__":unittest.main()
