import tempfile
import unittest
from pathlib import Path
from micls_learn import read_micls
from sense_learn import split_rows

class MiCLSTests(unittest.TestCase):
    def test_grouping(self):
        lines=[
            "新书\t他买了#新书#。\t刚出版的书\t定中\t新\t书\t1",
            "新书\t他买了#新书#。\t未使用过的书\t定中\t新\t书\t0",
            "新书\t他买了#新书#。\t刚出版的书\t定中\t新\t书\t1",
            "新书\t她读#新书#。\t刚出版的书\t定中\t新\t书\t1",
            "新书\t她读#新书#。\t未使用过的书\t定中\t新\t书\t1",
            "新书\t没有标记。\t刚出版的书\t定中\t新\t书\t1",
        ]
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/"train.tsv"
            p.write_text("\n".join(lines),encoding="utf-8")
            rows,stats=read_micls(p)
        self.assertEqual(stats["rawRows"],6)
        self.assertEqual(stats["accepted"],1)
        self.assertEqual(stats["conflictingOrMissingGold"],1)
        self.assertEqual(stats["invalidOccurrenceOrDefinition"],1)
        self.assertEqual(len(rows[0]["candidates"]),2)
        self.assertEqual(rows[0]["text"],"他买了<新书>。")
        self.assertTrue(rows[0]["gold"].startswith("micls:"))

if __name__=="__main__":unittest.main()
