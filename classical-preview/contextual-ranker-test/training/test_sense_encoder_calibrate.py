import unittest
from sense_encoder_calibrate import choose,passes,predict
import numpy as np

class EncoderCalibrationTests(unittest.TestCase):
    def test_gate_selection(self):
        rows=[{"word":"甲","group":str(i),"correct":i<200,"eligible":True,
               "margin":10 if i<200 else 0,"support":10,"evidence":3,"unseen":False} for i in range(240)]
        gate,result,trials,frontier=choose(rows)
        self.assertEqual(trials,108)
        self.assertTrue(passes(result))
        self.assertEqual(result["asserted"],200)
        self.assertEqual(result["correct"],200)
        self.assertTrue(frontier)
        self.assertIsNone(choose([dict(r,correct=False) for r in rows])[0])
    def test_missing_encoder(self):
        rows=[{"word":"甲","text":"他<甲>乙","gold":"a"}]
        model={"甲":{"a":{"n":2,"f":{}},"b":{"n":1,"f":{}}}}
        from collections import Counter
        for s in model["甲"].values():s["f"]=Counter(s["f"])
        result=predict(rows,{},model,{},np)
        self.assertFalse(result[0]["eligible"])
        self.assertTrue(result[0]["correct"])

if __name__=="__main__":unittest.main()
