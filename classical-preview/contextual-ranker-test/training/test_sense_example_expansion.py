import unittest
from sense_example_expansion import expand_examples,experiment,combined_weights
import numpy as np
from sense_learn import signature

class ExampleExpansionTests(unittest.TestCase):
    def test_overlap_conflict_and_dedup(self):
        rows=[{"word":"行","text":"甲<行>乙","gold":"old"}]
        profiles={"行":{
            "old":{"examples":{"甲<行>乙","丁<行>戊","丁，<行>戊"}},
            "new":{"examples":{"丙<行>己","辛<行>庚"}},
            "other":{"examples":{"辛<行>庚"}}
        }}
        extra,rejected=expand_examples(profiles,rows,signature)
        self.assertEqual(len(extra),2)
        self.assertEqual({r["gold"] for r in extra},{"old","new"})
        self.assertEqual(rejected,{"corpusOverlap":1,"duplicate":1,"ambiguous":2})
    def test_normalized_alias_overlap(self):
        rows=[{"word":"銀行","text":"甲<銀行>乙","gold":"a"}]
        profiles={"银行":{"b":{"examples":{"甲<银行>乙"}}}}
        extra,rejected=expand_examples(profiles,rows,lambda s:signature(s.replace("銀","银")))
        self.assertEqual(extra,[])
        self.assertEqual(rejected["corpusOverlap"],1)
    def test_combined_weights(self):
        labels=["a"]*12+["b"]*2+["c"]
        for exponent in (0.,.5,1.):
            w=combined_weights(labels,14,.25,exponent,np)
            self.assertAlmostEqual(float(w.sum()),14.25)
            self.assertTrue(np.all(w>0))
            if exponent==0:np.testing.assert_allclose(w,[1.]*14+[.25])
        full=combined_weights(labels,15,1.,1.,np)
        self.assertGreater(full[-1],full[0])
        from sense_learning_curve import sense_weights
        np.testing.assert_allclose(full,sense_weights(labels,1.,4.,np))
        with self.assertRaises(ValueError):combined_weights(labels,16,.25,1.,np)
    def test_expansion_ceiling(self):
        train=[{"word":"行","text":"甲<行>乙","gold":"a"}]
        dev=[{"word":"行","text":"丁<行>戊","gold":"b"}]
        extra=[{"word":"行","text":"丁<行>己","gold":"b"}]
        results=experiment(train,dev,extra)
        self.assertEqual(results[0]["inventoryCeiling"],0)
        self.assertEqual(results[0]["addedRows"],0)
        for r in results[1:]:
            self.assertEqual(r["inventoryCeiling"],1)
            self.assertEqual(r["originalUnseenGold"],1)
            self.assertEqual(r["addedRows"],1)
if __name__=="__main__":unittest.main()
