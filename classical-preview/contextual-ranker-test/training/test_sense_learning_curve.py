import unittest
from sense_learning_curve import group_order,subset,support_bucket,evaluate

class LearningCurveTests(unittest.TestCase):
    def test_nested_groups(self):
        rows=[{"word":"甲","text":"<甲>乙","gold":"a"},{"word":"乙","text":"甲<乙>","gold":"b"},
              {"word":"丙","text":"<丙>丁","gold":"c"},{"word":"戊","text":"<戊>己","gold":"d"}]
        groups=group_order(rows)
        self.assertEqual(len(groups),3)
        from sense_learn import group_key
        self.assertEqual([group_key(g[0]) for g in groups], [group_key(g[0]) for g in group_order(list(reversed(rows)))])
        small=subset(groups,.34);large=subset(groups,.67)
        self.assertEqual(large[:len(small)],small)
        self.assertEqual(len(subset(groups,1)),4)
        for g in groups:
            self.assertTrue(all(r in small for r in g) or all(r not in small for r in g))
        with self.assertRaises(ValueError):subset(groups,0)
    def test_support(self):
        counts={"甲":{"a":1,"b":5,"c":20,"d":100}}
        self.assertEqual([support_bucket(counts,"甲",k) for k in ("a","b","c","d","e")],
                         ["1-4","5-19","20-99","100+","unseen-sense"])
        self.assertEqual(support_bucket(counts,"乙","a"),"unseen-headword")
    def test_inventory_ceiling(self):
        train=[{"word":"行","text":"甲<行>乙","gold":"a"}]
        dev=[{"word":"行","text":"甲<行>丙","gold":"a"},
             {"word":"行","text":"丁<行>乙","gold":"b"},
             {"word":"陌","text":"甲<陌>乙","gold":"c"}]
        r=evaluate(train,dev)
        self.assertEqual(r["correct"],1)
        self.assertEqual(r["unseenGold"],2)
        self.assertAlmostEqual(r["inventoryCeiling"],1/3)
        self.assertEqual(r["seenSenseAccuracy"],1)
        self.assertEqual(sum(s["n"] for s in r["strata"].values()),3)
        self.assertEqual(sum(s["errors"] for s in r["strata"].values()),2)
if __name__=="__main__":unittest.main()
