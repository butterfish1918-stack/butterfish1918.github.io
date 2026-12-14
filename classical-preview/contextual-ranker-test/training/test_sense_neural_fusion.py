import unittest
import numpy as np
from sense_neural_fusion import experiment,VARIANTS

class NeuralFusionTests(unittest.TestCase):
    def test_matched_controls_and_expansion(self):
        train=[{"word":"行","text":"甲<行>乙","gold":"a"},{"word":"行","text":"丙<行>丁","gold":"b"}]
        dev=[{"word":"行","text":"甲<行>庚","gold":"a"},{"word":"行","text":"戊<行>庚","gold":"c"},
             {"word":"陌","text":"甲<陌>乙","gold":"d"}]
        extra=[{"word":"行","text":"戊<行>己","gold":"c"}]
        tv={0:np.array([1.,0.]),1:np.array([-1.,0.])}
        dv={0:np.array([1.,0.]),1:np.array([0.,1.])}
        ev={0:np.array([0.,1.])}
        g=[{"target:NOUN":1.},{"target:VERB":1.}]
        table={"甲":np.ones(32,dtype=np.float32)}
        results=experiment(train,dev,extra,table,g,g+[{}],[{}],tv,dv,ev,2)
        self.assertEqual(len(results),len(VARIANTS))
        for r in results:
            self.assertEqual(r["covered"],2)
            self.assertEqual(r["rareN"],3)
            self.assertEqual(r["originalUnseenN"],2)
            self.assertEqual(r["addedRows"],int(bool(r["exampleWeight"])))
            self.assertEqual(r["unseenGoldAfterExpansion"],2-int(bool(r["exampleWeight"])))
            self.assertLessEqual(r["correct"],2)
            self.assertLessEqual(r["gates"]["0"]["asserted"],2)
    def test_feature_mismatch_rejected(self):
        with self.assertRaises(ValueError):
            experiment([{}],[],[],{},[],[],[],{},{},{},2)
if __name__=="__main__":unittest.main()
