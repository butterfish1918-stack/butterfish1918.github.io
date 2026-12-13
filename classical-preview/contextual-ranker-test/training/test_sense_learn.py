import unittest
from sense_learn import features, fit, rank, split_rows, group_key

class SenseTests(unittest.TestCase):
    def test_context(self):
        rows=[{"word":"打","text":"他<打>電話。","gold":"call"}]*8+[{"word":"打","text":"他<打>籃球。","gold":"play"}]*8
        model=fit(rows)
        self.assertEqual(rank(model,"打","我<打>電話。")[0][0],"call")
        self.assertEqual(rank(model,"打","我<打>籃球。")[0][0],"play")
        self.assertEqual(rank(model,"不存在","<不存在>。"),[])
        self.assertEqual(features("打","打球"),set())
        self.assertEqual(features("打","<打>球又<打>球"),set())
    def test_split(self):
        rows=[{"word":"打","text":"他<打>電話。"},{"word":"電話","text":"他打<電話>！"}]
        train,dev=split_rows(rows)
        self.assertEqual(group_key(rows[0]),group_key(rows[1]))
        self.assertIn(len(train),(0,2))
        self.assertEqual(len(train)+len(dev),2)

if __name__=="__main__":unittest.main()
