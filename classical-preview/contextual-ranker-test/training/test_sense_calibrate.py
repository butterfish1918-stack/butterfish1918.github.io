import unittest
from sense_calibrate import wilson_lower, measure, select, accepts

class CalibrationTests(unittest.TestCase):
    def test_uncertainty(self):
        self.assertIsNone(wilson_lower(0,0))
        self.assertLess(wilson_lower(5,5),.95)
        self.assertGreater(wilson_lower(100,100),.95)
    def test_fail_closed(self):
        rows=[dict(word="打",correct=False,eligible=True,margin=10,evidence=10,support=10,group=str(i),unseen=False) for i in range(100)]
        self.assertIsNone(select(rows)[0])
        self.assertEqual(measure(rows,None)["asserted"],0)
    def test_group_diagnostic(self):
        rows=[dict(word="打",correct=True,eligible=True,margin=10,evidence=10,support=10,group="same",unseen=False) for _ in range(100)]
        self.assertIsNone(select(rows)[0])
        rows=[dict(r,group=str(i)) for i,r in enumerate(rows)]
        gate,result,_=select(rows)
        self.assertIsNotNone(gate)
        self.assertEqual(result["coverage"],1)
        self.assertFalse(accepts(dict(rows[0],eligible=False),gate))

if __name__=="__main__":unittest.main()
