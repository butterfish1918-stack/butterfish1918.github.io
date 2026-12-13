import tempfile
import unittest
from pathlib import Path
from sequence_boundaries import B,M,E,S,TRANS,decode,spans,read_ud

class BoundarySequenceTests(unittest.TestCase):
    def test_legal_decode(self):
        path=decode([[0,100,100,1],[0,0,100,1],[100,100,0,1]])
        self.assertIn(path[0],(B,S))
        self.assertIn(path[-1],(E,S))
        self.assertTrue(all(b in TRANS[a] for a,b in zip(path,path[1:])))
        self.assertEqual(decode([[100,100,100,0]]),[S])
        self.assertEqual(decode([]),[])
        self.assertEqual(spans([B,E,S]),{(0,2),(2,3)})
    def test_ud_runs(self):
        with tempfile.TemporaryDirectory() as d:
            path=Path(d)/"sample.conllu"
            path.write_text("# sent_id = x\n1\t銀行\t_\tNOUN\t_\t_\t0\troot\t_\t_\n2\t，\t_\tPUNCT\t_\t_\t1\tpunct\t_\t_\n3\t開門\t_\tVERB\t_\t_\t1\tdep\t_\t_\n4\t。\t_\tPUNCT\t_\t_\t1\tpunct\t_\t_\n\n",encoding="utf-8")
            self.assertEqual(read_ud(path),[[("銀行",(B,E)),("開門",(B,E))]])

if __name__=="__main__":unittest.main()
