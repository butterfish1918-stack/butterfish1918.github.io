import unittest
from sense_example_expansion import expand_examples,experiment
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
