import tempfile
import json
import unittest
from pathlib import Path
from sequence_boundaries import B,M,E,S,TRANS,decode,spans,read_ud,pseudo_runs

class BoundarySequenceTests(unittest.TestCase):
    def test_legal_decode(self):
        path=decode([[0,100,100,1],[0,0,100,1],[100,100,0,1]])
        self.assertIn(path[0],(B,S))
        self.assertIn(path[-1],(E,S))
        self.assertTrue(all(b in TRANS[a] for a,b in zip(path,path[1:])))
        self.assertEqual(decode([[100,100,100,0]]),[S])
        self.assertEqual(decode([]),[])
        self.assertEqual(spans([B,E,S]),{(0,2),(2,3)})
    def test_pseudo_import(self):
        with tempfile.TemporaryDirectory() as d:
            path=Path(d)/"pseudo.jsonl"
            row={"boundaryEvidence":"exact-span agreement: spacy+ jieba","offsetUnit":"Unicode code point","tokens":[{"form":"銀行","start":0,"end":2},{"form":"開門","start":2,"end":4}]}
            path.write_text(json.dumps(row)+"\n"+json.dumps(row)+"\n",encoding="utf-8")
            self.assertEqual(pseudo_runs(path,set()),[[("銀行開門",(B,E,B,E))]])
            self.assertEqual(pseudo_runs(path,{"銀行開門"}),[])
            row["tokens"][1]["start"]=1
            path.write_text(json.dumps(row),encoding="utf-8")
            with self.assertRaises(ValueError):pseudo_runs(path,set())
    def test_ud_runs(self):
        with tempfile.TemporaryDirectory() as d:
            path=Path(d)/"sample.conllu"
            path.write_text("# sent_id = x\n1\t銀行\t_\tNOUN\t_\t_\t0\troot\t_\t_\n2\t，\t_\tPUNCT\t_\t_\t1\tpunct\t_\t_\n3\t開門\t_\tVERB\t_\t_\t1\tdep\t_\t_\n4\t。\t_\tPUNCT\t_\t_\t1\tpunct\t_\t_\n\n",encoding="utf-8")
            self.assertEqual(read_ud(path),[[("銀行",(B,E)),("開門",(B,E))]])

if __name__=="__main__":unittest.main()
