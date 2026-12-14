import unittest
import numpy as np
from sense_learning_curve import sense_weights
from sense_balance import run,VARIANTS

class SenseBalanceTests(unittest.TestCase):
    def test_normalization_and_order(self):
        labels=["a"]*100+["b"]*10+["c"]
        for exponent,cap in VARIANTS:
            weights=sense_weights(labels,exponent,cap,np)
            self.assertAlmostEqual(float(weights.sum()),len(labels))
            self.assertTrue(np.all(np.isfinite(weights)))
            self.assertTrue(np.all(weights>0))
            if exponent:
                self.assertGreater(weights[-1],weights[0])
                self.assertLessEqual(weights[-1]/weights[-11],cap+1e-10)
            else:np.testing.assert_array_equal(weights,np.ones(len(labels)))
    def test_invalid_configuration(self):
        for exponent,cap in ((-1,4),(2,4),(.5,0)):
            with self.assertRaises(ValueError):sense_weights(["a"],exponent,cap,np)
    def test_matched_denominators(self):
        train=[{"word":"行","text":"甲<行>乙","gold":"a"}]*6+[{"word":"行","text":"丙<行>丁","gold":"b"}]
        dev=[{"word":"行","text":"丙<行>戊","gold":"b"},{"word":"行","text":"甲<行>己","gold":"a"},
             {"word":"行","text":"庚<行>辛","gold":"c"}]
        results=run(train,dev)
        self.assertEqual(len(results),len(VARIANTS))
        for r in results:
            self.assertEqual(r["development"],3)
            self.assertEqual(r["unseenGold"],1)
            self.assertAlmostEqual(r["inventoryCeiling"],2/3)
            self.assertEqual(r["rareN"],2)
            self.assertLessEqual(r["correct"],2)
if __name__=="__main__":unittest.main()
