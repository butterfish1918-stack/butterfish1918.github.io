import unittest
from sense_mapping_audit import audit

class MappingAuditTests(unittest.TestCase):
    def test_no_automatic_mapping(self):
        model={"銀行":{"x":{},"y":{}},"行":{"z":{}},"缺":{"w":{}}}
        dictionary=[{"kind":"dictionary","id":"a","term":"银行","aliases":"銀行"},{"kind":"dictionary","id":"b","term":"行","aliases":""},{"kind":"dictionary","id":"c","term":"行","aliases":""}]
        r=audit(model,dictionary)
        self.assertEqual(r["approvedMappings"],0)
        self.assertEqual(r["counts"]["researchSensesWithHeadwordCandidates"],3)
        self.assertEqual(r["counts"]["candidatePairs"],4)
        self.assertEqual(r["counts"]["noHeadwordMatch"],1)
        self.assertEqual(r["counts"]["manyResearchSensesOneDictionaryCandidate"],1)
        with self.assertRaises(ValueError):audit(model,dictionary+dictionary)
if __name__=="__main__":unittest.main()
