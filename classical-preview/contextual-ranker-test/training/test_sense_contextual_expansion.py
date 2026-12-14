import unittest
import numpy as np
from sense_contextual_expansion import experiment,VARIANTS,bucket

class ContextualExpansionTests(unittest.TestCase):
    def test_support_buckets(self):
        self.assertEqual([bucket(n) for n in (0,1,4,5,19,20,99,100)],
                         ["unseen","1-4","1-4","5-19","5-19","20-99","20-99","100+"])
    def test_augmented_inventory_and_fixed_denominator(self):
        train=[{"word":"行","text":"甲<行>乙","gold":"a"},{"word":"行","text":"丙<行>丁","gold":"b"}]
        extra=[{"word":"行","text":"戊<行>己","gold":"c"}]
        dev=[{"word":"行","text":"戊<行>庚","gold":"c"},{"word":"行","text":"甲<行>庚","gold":"a"},
             {"word":"陌","text":"甲<陌>乙","gold":"d"}]
        tv={0:np.array([1.,0.]),1:np.array([0.,1.])}
        ev={0:np.array([-1.,0.])}
        dv={0:np.array([-1.,0.]),1:np.array([1.,0.])}
        results=experiment(train,dev,extra,tv,dv,ev,np,2)
        self.assertEqual(len(results),len(VARIANTS))
        for r in results:
            self.assertEqual(r["covered"],2)
            self.assertEqual(sum(s["n"] for s in r["strata"].values()),3)
            self.assertEqual(r["strata"]["unseen"]["n"],2)
            self.assertEqual(r["addedRows"],int(bool(r["exampleWeight"])))
            self.assertEqual(r["unseenGoldAfterExpansion"],2-int(bool(r["exampleWeight"])))
            self.assertLessEqual(r["correct"],2)
    def test_missing_vectors_keep_lexical_evidence(self):
        train=[{"word":"行","text":"甲<行>乙","gold":"a"},{"word":"行","text":"丙<行>丁","gold":"b"}]
        r=experiment(train,train,[],{}, {},{},np,2)
        self.assertTrue(all(x["covered"]==2 for x in r))
if __name__=="__main__":unittest.main()
