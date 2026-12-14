import unittest
from sense_overlap_audit import ContextIndex,screened
from sense_learn import signature

class OverlapTests(unittest.TestCase):
    def test_exact_and_near(self):
        source="甲乙丙丁戊己庚辛壬癸子丑寅卯辰巳午未申酉戌亥"
        index=ContextIndex([source,"银行"])
        self.assertEqual(index.match(source),"exact")
        self.assertEqual(index.match("银行"),"exact")
        self.assertEqual(index.match(source.replace("子","天")),"near")
        self.assertEqual(index.match(source+"天"),"near")
        self.assertIsNone(index.match("银号"))
        self.assertIsNone(index.match("甲乙丙丁戊己庚辛"))
        self.assertIsNone(index.match(source[::-1]))
    def test_sentence_group_not_gold(self):
        rows=[{"word":"銀行","text":"甲<銀行>乙","gold":"a"},
              {"word":"甲","text":"<甲>銀行乙","gold":"b"},
              {"word":"行","text":"丙<行>丁","gold":"a"}]
        canon=lambda s:signature(s.replace("銀","银"))
        kept,audit=screened(rows,ContextIndex(["甲银行乙"]),canon)
        self.assertEqual(kept,rows[2:])
        self.assertEqual(audit,{"rows":{"exact":2},"groups":{"exact":1}})
        changed=[{**r,"gold":"different"} for r in rows]
        self.assertEqual(screened(changed,ContextIndex(["甲银行乙"]),canon)[1],audit)
if __name__=="__main__":unittest.main()
