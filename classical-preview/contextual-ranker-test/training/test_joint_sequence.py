import tempfile
import unittest
from pathlib import Path
from joint_sequence import read_tagged,TAG_ID,B,E,S

class JointTests(unittest.TestCase):
    def test_labels_and_weights(self):
        with tempfile.TemporaryDirectory() as d:
            path=Path(d)/"sample.conllu"
            path.write_text("# sent_id = x\n1\t我\t_\tPRON\t_\t_\t2\tnsubj\t_\t_\n2\t研究\t_\tVERB\t_\t_\t0\troot\t_\t_\n3\t。\t_\tPUNCT\t_\t_\t2\tpunct\t_\t_\n\n",encoding="utf-8")
            rows=read_tagged(path)
            self.assertEqual(rows,[[("我研究",(S,B,E),(TAG_ID["PRON"],TAG_ID["VERB"],TAG_ID["VERB"]),(1.,.5,.5))]])
    def test_punctuation_and_missing_tags(self):
        with tempfile.TemporaryDirectory() as d:
            path=Path(d)/"sample.conllu"
            path.write_text("1\t甲\t_\t_\t_\t_\t0\troot\t_\t_\n2\t，\t_\tPUNCT\t_\t_\t1\tpunct\t_\t_\n3\t乙\t_\tNOUN\t_\t_\t1\tdep\t_\t_\n",encoding="utf-8")
            self.assertEqual(read_tagged(path),[[("甲",(S,),(-100,),(1.,)),("乙",(S,),(TAG_ID["NOUN"],),(1.,))]])

if __name__=="__main__":unittest.main()
