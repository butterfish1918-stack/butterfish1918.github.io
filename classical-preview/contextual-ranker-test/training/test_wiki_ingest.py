import bz2
import json
import tempfile
import unittest
from pathlib import Path
from wiki_ingest import convert, passages
from bulk_learn import learn

class WikiTests(unittest.TestCase):
    def test_extract(self):
        self.assertEqual(list(passages("{{Publish}}\n他今天正在[[歷史|研究歷史]]問題。\n== 消息來源 ==\n這一段不應該出現在結果。")),["他今天正在研究歷史問題。"])
        self.assertEqual(list(passages("{{模板|這一段不應該出現在結果。}}\n* 這一段不應該出現在結果。")),[])
    def test_stream_and_provenance(self):
        with tempfile.TemporaryDirectory() as tmp:
            p=Path(tmp)
            xml="""<mediawiki xmlns="http://www.mediawiki.org/xml/export-0.11/"><page><title>報道</title><ns>0</ns><id>1</id><revision><id>21</id><timestamp>2025-01-01</timestamp><text>{{Publish}}
今天研究人員公布了新的研究結果。</text></revision></page><page><title>草稿</title><ns>0</ns><id>2</id><revision><id>22</id><text>沒有發表標記的文字不能採用。</text></revision></page></mediawiki>"""
            source=p/"wiki.bz2"
            source.write_bytes(bz2.compress(xml.encode()))
            convert(source,p/"rows.bz2",p/"meta.json",p/"prov.jsonl")
            meta=json.loads((p/"meta.json").read_text())
            self.assertEqual(meta["stats"]["sentences"],1)
            self.assertEqual(meta["stats"]["unverified_or_excluded"],1)
            self.assertEqual(json.loads((p/"prov.jsonl").read_text())["revision"],"21")
            self.assertIn("今天研究人員",bz2.open(p/"rows.bz2","rt").read())
            reserve=p/"reserved"
            reserve.write_text("",encoding="utf-8")
            learn(p/"rows.bz2",p/"db",p/"report.json",[reserve],[],source_metadata=p/"meta.json")
            report=json.loads((p/"report.json").read_text())
            self.assertEqual(report["source"]["name"],meta["name"])
            self.assertEqual(report["source"]["originalSha256"],meta["originalSha256"])

if __name__=="__main__":
    unittest.main()
