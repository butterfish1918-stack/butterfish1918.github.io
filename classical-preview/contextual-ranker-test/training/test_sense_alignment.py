import unittest
import numpy as np
from sense_alignment import candidate_index,propose

class AlignmentTests(unittest.TestCase):
    def test_no_auto_approval(self):
        model={"銀行":{"a":{},"b":{}}}
        profiles={"銀行":{"a":{"definitions":{"金融機構"}},"b":{"definitions":{"河岸"}}}}
        entries=[{"kind":"dictionary","id":"x","term":"银行","aliases":"銀行","meaning":"financial institution"},{"kind":"dictionary","id":"y","term":"银行","aliases":"銀行","meaning":"river bank"}]
        vectors={"金融機構":np.array([1.,0.]),"河岸":np.array([0.,1.]),"financial institution":np.array([1.,0.]),"river bank":np.array([0.,1.])}
        rows,counts=propose(model,profiles,candidate_index(entries),vectors,np)
        self.assertEqual(counts["rankedSenses"],2)
        self.assertEqual([r["topCandidates"][0]["dictionaryId"] for r in rows],["x","y"])
        self.assertTrue(all(not r["approved"] and r["status"]=="unreviewed" for r in rows))
    def test_missing(self):
        rows,counts=propose({"甲":{"a":{}}},{},{},{},np)
        self.assertEqual(rows,[])
        self.assertEqual(counts["missingDefinition"],1)
if __name__=="__main__":unittest.main()
