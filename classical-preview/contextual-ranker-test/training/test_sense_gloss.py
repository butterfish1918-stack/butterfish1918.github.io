import unittest
from sense_gloss import grams, similarity, compile_inventory, experiment
from sense_learn import fit

class GlossTests(unittest.TestCase):
    def test_similarity(self):
        self.assertEqual(similarity({"電話"},{"電話"},{}),1.)
        self.assertEqual(similarity({"電話"},{"球場"},{}),0.)
        self.assertEqual(similarity(set(),{"電話"},{}),0.)
    def test_candidate_evidence(self):
        model=fit([{"word":"打","text":"他<打>電話。","gold":"call"}]*5+[{"word":"打","text":"他<打>籃球。","gold":"play"}]*5)
        entries={"打":{"call":{"definitions":{"使用電話"},"examples":{"她<打>電話。"}},"play":{"definitions":{"進行籃球比賽"},"examples":{"她<打>籃球。"}}}}
        profiles=compile_inventory(entries)
        rows=[{"word":"打","text":"我<打>電話。","gold":"call"},{"word":"打","text":"我<打>籃球。","gold":"play"}]
        self.assertEqual(experiment(model,rows,profiles,2,4)["correct"],2)
        self.assertEqual(grams("。"),set())

if __name__=="__main__":unittest.main()
