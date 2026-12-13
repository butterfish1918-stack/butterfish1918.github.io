import unittest
import numpy as np
from sense_fusion import GRAMMAR_KEYS,grammar_matrix,experiment

class FusionTests(unittest.TestCase):
    def test_fixed_schema(self):
        self.assertEqual(len(GRAMMAR_KEYS),87)
        x=grammar_matrix([{"target:NOUN":.7,"boundary:conflict":1.,"unrecognized":99.},{}],np)
        self.assertEqual(x.shape,(2,87))
        self.assertAlmostEqual(float(x[0,GRAMMAR_KEYS.index("target:NOUN")]),.7)
        self.assertEqual(x[0,GRAMMAR_KEYS.index("boundary:conflict")],1.)
        self.assertEqual(x[1].sum(),0.)
    def test_constant_and_unknown_words(self):
        train=[{"word":"甲","text":"<甲>乙","gold":"a"}]
        dev=[{"word":"甲","text":"<甲>丙","gold":"a"},{"word":"乙","text":"<乙>丙","gold":"b"}]
        result=experiment(train,dev,{},[{}],[{},{}],{},np)
        self.assertEqual(len(result),5)
        for row in result:
            self.assertEqual(row["accuracy"],.5)
            self.assertEqual(row["covered"],1)
            self.assertEqual(row["gates"]["0"]["asserted"],0)
    def test_misaligned_inputs(self):
        with self.assertRaises(ValueError):experiment([{}],[],{},[],[],{},np)
if __name__=="__main__":unittest.main()
