import unittest
import numpy as np
from sense_grammar import target_run,grammatical_features,normalize_run
from joint_sequence import TAGS

class SenseGrammarTests(unittest.TestCase):
    def test_target_run(self):
        self.assertEqual(target_run("行","前文，我这<行>可以。后文"),("我这行可以",2,3))
        self.assertIsNone(target_run("行","<行>又<行>"))
        self.assertIsNone(target_run("甲，乙","<甲，乙>"))
    def test_normalization_offsets(self):
        from opencc import OpenCC
        convert=OpenCC("t2s").convert
        run=target_run("銀行","我在<銀行>工作。")
        self.assertEqual(normalize_run(run,convert),("我在银行工作",2,4))
        self.assertEqual(run,("我在銀行工作",2,4))
        self.assertEqual(normalize_run(("甲乙",0,1),lambda c:"甲甲"),("甲乙",0,1))
        self.assertEqual(normalize_run(("甲乙",0,1),lambda c:"。"),("甲乙",0,1))
    def test_features(self):
        b=np.zeros((3,4));b[:,3]=10.
        p=np.zeros((3,len(TAGS)))
        p[0,TAGS.index("PRON")]=10.
        p[1,TAGS.index("VERB")]=10.
        p[2,TAGS.index("NOUN")]=10.
        f=grammatical_features(b,p,1,2,np)
        self.assertEqual(f["boundary:aligned"],1.)
        self.assertGreater(f["target:VERB"],.99)
        self.assertGreater(f["L1:PRON"],.99)
        self.assertGreater(f["R1:NOUN"],.99)
        self.assertEqual(f["R2:missing"],1.)
        self.assertEqual(grammatical_features(b,p,0,2,np)["boundary:conflict"],1.)
        self.assertAlmostEqual(sum(v for k,v in f.items() if k.startswith("target:")),1.)
if __name__=="__main__":unittest.main()
