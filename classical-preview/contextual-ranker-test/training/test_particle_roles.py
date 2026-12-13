import tempfile
import unittest
from pathlib import Path
from particle_roles import read_rows,experiment,structural_vector

class ParticleRoleTests(unittest.TestCase):
    def test_exact_occurrences(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/"test.conllu"
            p.write_text("1\t我\t_\tPRON\t_\t_\t2\tnsubj\t_\t_\n2\t买\t_\tVERB\t_\t_\t0\troot\t_\t_\n3\t了\t_\tAUX\t_\t_\t2\taux\t_\t_\n4\t书\t_\tNOUN\t_\t_\t2\tobj\t_\t_\n5\t了\t_\tPART\t_\t_\t2\tdiscourse\t_\t_\n",encoding="utf-8")
            rows=read_rows(p)
            self.assertEqual([r["text"] for r in rows],["我买<了>书了","我买了书<了>"])
            self.assertEqual([r["label"] for r in rows],["AUX:aux","PART:discourse"])
            self.assertEqual(rows[0]["group"],rows[1]["group"])
    def test_clause_features(self):
        event=structural_vector("了","他买<了>三本书。")
        change=structural_vector("了","天冷<了>。")
        self.assertIn("clause:R:empty:False",event)
        self.assertIn("clause:R:empty:True",change)
        self.assertIn("sentence:right:sentence-break",change)
        self.assertNotIn("sentence:right:sentence-break",event)
        self.assertIn("sentence:right:clause-break",structural_vector("了","雨停<了>，我们走吧。"))
        self.assertIn("sentence:right:edge",structural_vector("了","天冷<了>"))
        self.assertNotIn("clause:R:empty:True",structural_vector("了","他<了>又<了>"))
    def test_unseen_roles(self):
        train=[{"word":"了","text":"买<了>书","label":"AUX:aux"}]
        dev=[{"word":"了","text":"冷<了>","label":"PART:discourse"}]
        result=experiment(train,dev)
        self.assertEqual(result["words"][0]["unseenRole"],1)
        self.assertEqual(result["microAccuracy"]["lexical"],0)
if __name__=="__main__":unittest.main()
