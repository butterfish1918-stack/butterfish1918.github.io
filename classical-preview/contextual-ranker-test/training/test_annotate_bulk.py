import bz2
import tempfile
import unittest
from pathlib import Path
from collections import Counter
from types import SimpleNamespace
from annotate_bulk import eligible, agreement, annotation, partial_labels
from bulk_learn import signature

class AnnotationTests(unittest.TestCase):
    def test_agreement(self):
        self.assertEqual(agreement("研究历史。",["研究","历史","。"],["研究","历史","。"]),({(0,2),(2,4)},{(0,2),(2,4)}))
        self.assertNotEqual(*agreement("研究历史",["研究","历史"],["研","究历史"]))
        self.assertIsNone(agreement("研究历史",["研究"],["研究","历史"]))
        self.assertIsNone(agreement("研究 历史",["研究","历史"],["研究","历史"]))
    def test_partial_labels(self):
        self.assertEqual(partial_labels("研究历史问题",["研究","历史","问题"],["研究","历","史","问题"]),[[1,-1],[5,-1]])
        self.assertEqual(partial_labels("研究历史问题答案",["研究","历史","问题","答案"],["研究","历","史","问题","答案"]),[[1,-1],[5,-1],[6,1],[7,-1]])
        self.assertEqual(partial_labels("研究历史",["研究","历史"],["研究","历史"]),[])
        self.assertEqual(partial_labels("研究历史",["研究"],["研究","历史"]),[])
    def test_sampling(self):
        with tempfile.TemporaryDirectory() as tmp:
            p=Path(tmp)/"source.bz2"
            p.write_bytes(bz2.compress("1\tcmn\t研究中国历史。\n2\tcmn\t研究中国历史！\n3\tcmn\t学习中文语法。\n4\tcmn\t我 有 一本书。\n5\teng\twrong\n".encode()))
            stats=Counter()
            rows=list(eligible(p,{signature("学习中文语法。")},1,10,stats))
            self.assertEqual(rows,[("研究中国历史。","1")])
            self.assertEqual(stats["overlap_or_duplicate"],2)
    def test_annotation(self):
        class Doc(list): pass
        doc=Doc([SimpleNamespace(text="研究",idx=0,pos_="VERB",dep_="ROOT",head=SimpleNamespace(i=0)),SimpleNamespace(text="历史",idx=2,pos_="NOUN",dep_="dobj",head=SimpleNamespace(i=0))])
        doc.text="研究历史"
        tokens,status=annotation(doc,["研究","历史"])
        self.assertEqual(status,"accepted")
        self.assertEqual(tokens[1]["start"],2)
        self.assertEqual(annotation(doc,["研","究历史"])[1],"disagreement")
        doc[1].head.i=7
        self.assertEqual(annotation(doc,["研究","历史"])[1],"invalid_grammar")

if __name__=="__main__":
    unittest.main()
