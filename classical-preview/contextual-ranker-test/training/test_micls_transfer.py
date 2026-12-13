import unittest
from micls_transfer import pair_features, overlap

class TransferTests(unittest.TestCase):
    def test_candidate_features(self):
        row={"word":"打","text":"他<打>電話聯絡。","gold":"secret"}
        profile={"word":"打","definition":"使用電話聯絡","formation":"","morpheme1":"","morpheme2":""}
        a=pair_features(row,profile)
        self.assertGreater(a["definitionCosine"],0)
        self.assertEqual(a,pair_features(dict(row,gold="other"),profile))
        self.assertNotIn("secret",str(a))
        self.assertEqual(overlap(set(),{"甲"}),0)
        with self.assertRaises(ValueError):pair_features(row,dict(profile,word="讀"))
        with self.assertRaises(ValueError):pair_features(dict(row,text="打電話"),profile)

if __name__=="__main__":unittest.main()
