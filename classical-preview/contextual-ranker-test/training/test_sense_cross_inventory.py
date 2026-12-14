import unittest
from sense_cross_inventory import pair_vector,training_pairs,screen_transfer,evaluate
from sense_learn import signature

class CrossInventoryTests(unittest.TestCase):
    def test_candidate_metadata_and_labels(self):
        row={"word":"行","text":"銀行<行>存款","gold":"a","candidates":{"a","b"}}
        good=pair_vector(row,["銀行存款"],signature)
        bad=pair_vector(row,["步行運動"],signature)
        self.assertGreater(good[0],bad[0])
        self.assertEqual(good,pair_vector({**row,"gold":"b"},["銀行存款"],signature))
        x,y,w,n,skip=training_pairs([row],{"行":{"a":("銀行存款",),"b":("步行運動",),"c":("其他",)}},signature)
        self.assertEqual(len(x),3)
        self.assertEqual(sum(y),1)
        self.assertAlmostEqual(sum(w),1)
        self.assertEqual((n,skip),(1,0))
    def test_overlap(self):
        rows=[{"word":"銀行","text":"甲<銀行>乙","gold":"x"},{"word":"行","text":"丙<行>丁","gold":"y"}]
        canon=lambda s:signature(s.replace("銀","银"))
        self.assertEqual(screen_transfer(rows,{"甲银行乙"},canon),rows[1:])
    def test_distinct_inventories(self):
        train=[{"word":"行","text":"銀行<行>存款","gold":"a"},{"word":"行","text":"步<行>運動","gold":"b"}]
        external=[{"word":"走","text":"徒步<走>運動","gold":"micls:x"},{"word":"走","text":"離開<走>別處","gold":"micls:y"}]
        dev=[{"word":"行","text":"銀行<行>貸款","gold":"a"},{"word":"行","text":"奔<行>道路","gold":"c"}]
        r=evaluate(train,dev,{"行":{"a":("銀行存款",),"b":("步行運動",),"c":("奔跑道路",)}},
                   external,{"走":{"micls:x":("徒步運動",),"micls:y":("離開別處",)}},signature)
        self.assertEqual(r["unseenDevelopment"],1)
        self.assertEqual(r["missingCandidateGold"],0)
        self.assertEqual(r["cwnTrainingGroups"],2)
        self.assertEqual(r["miclsTrainingGroups"],2)
        for s in r["results"].values():self.assertEqual(s["covered"],2)
if __name__=="__main__":unittest.main()
