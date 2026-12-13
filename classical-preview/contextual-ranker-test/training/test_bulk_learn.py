import bz2
import json
import tempfile
import unittest
from pathlib import Path
from bulk_learn import learn, runs, signature

class BulkTests(unittest.TestCase):
    def test_stream(self):
        with tempfile.TemporaryDirectory() as tmp:
            p = Path(tmp)
            reserved = p / "reserved.conllu"
            reserved.write_text("1\t学习\n2\t中文\n\n", encoding="utf-8")
            source = p / "raw.bz2"
            source.write_bytes(bz2.compress(("1\tcmn\t研究历史。\n2\tcmn\t研究历史！\n3\tcmn\t学习中文。\n4\teng\tEnglish\n5\tcmn\t研究，历史。\n6\tcmn\t历史研究。\n7\tcmn\t研究历史学。\n").encode()))
            report = p / "report.json"
            learn(source,p/"stats.db",report,[reserved],[])
            result = json.loads(report.read_text())
            self.assertEqual(result["stats"]["accepted"],3)
            self.assertEqual(result["stats"]["duplicate"],2)
            self.assertEqual(result["stats"]["reserved_exact_overlap"],1)
            self.assertEqual(result["stats"]["invalid"],1)
            self.assertEqual(result["features"]["2"]["研究"],3)
            self.assertEqual(result["features"]["2"]["历史"],3)
            self.assertEqual(result["language"],"cmn")
            with self.assertRaises(ValueError):
                learn(source,p/"stats.db",report,[reserved],[])
    def test_boundaries(self):
        self.assertEqual(list(runs("研究，历史𠮷 ABC 中文")),["研究","历史𠮷","中文"])
        self.assertEqual(signature("学习 中文。"),signature("学习中文！"))

if __name__ == "__main__":
    unittest.main()
