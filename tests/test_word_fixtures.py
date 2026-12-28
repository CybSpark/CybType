import hashlib
import json
from pathlib import Path
import tempfile
import unittest
import xml.etree.ElementTree as ET
from zipfile import ZipFile

from windows.word_fixtures import generate, W, PR, CT

NS = {"w": W, "pr": PR, "ct": CT}


class WordFixturesTests(unittest.TestCase):
    def test_repeatable_no_external_or_macro_parts(self):
        with tempfile.TemporaryDirectory() as tmp:
            a, b = Path(tmp) / "first", Path(tmp) / "second"
            ma, mb = generate(a), generate(b)
            self.assertEqual(ma, mb)
            self.assertTrue(ma["synthetic_only"])
            self.assertEqual(len(ma["fixtures"]), 7)
            self.assertEqual(json.loads((a / "manifest.json").read_text()), ma)
            for f in ma["fixtures"]:
                pa, pb = a / f["file"], b / f["file"]
                self.assertEqual(pa.read_bytes(), pb.read_bytes())
                self.assertEqual(hashlib.sha256(pa.read_bytes()).hexdigest(), f["sha256"])
                with ZipFile(pa) as z:
                    self.assertIsNone(z.testzip())
                    for part in z.namelist():
                        self.assertTrue(part.endswith((".xml", ".rels")))
                        self.assertNotIn("..", Path(part).parts)
                        node = ET.fromstring(z.read(part))
                        for rel in node.findall("pr:Relationship", NS):
                            self.assertIsNone(rel.get("TargetMode"))
                            self.assertNotIn(":", rel.get("Target"))
                        if part == "[Content_Types].xml":
                            for override in node.findall("ct:Override", NS):
                                self.assertNotIn("macroEnabled", override.get("ContentType"))
                    self.assertIn("word/document.xml", z.namelist())

    def test_expected_protection_and_structure(self):
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp) / "fixtures"
            generate(out)
            def doc(name, part="word/document.xml"):
                with ZipFile(out / name) as z:
                    return ET.fromstring(z.read(part))
            self.assertEqual(len(doc("01-ordinary.docx").findall(".//w:p", NS)), 2)
            self.assertEqual(len(doc("02-table.docx").findall(".//w:tc", NS)), 2)
            self.assertEqual(doc("02-table.docx").find(".//w:tc[2]//w:t", NS).text, "KEEP")
            self.assertEqual(doc("03-field.docx").find(".//w:fldSimple", NS).get(f"{{{W}}}instr"), "PAGE")
            self.assertIsNotNone(doc("04-content-control.docx").find(".//w:sdt/w:sdtContent", NS))
            protection = doc("05-protected.docx", "word/settings.xml").find("w:documentProtection", NS)
            self.assertEqual(protection.get(f"{{{W}}}edit"), "readOnly")
            self.assertEqual(protection.get(f"{{{W}}}enforcement"), "1")
            self.assertIsNotNone(doc("06-formatting.docx").find(".//w:b", NS))
            self.assertIsNotNone(doc("06-formatting.docx").find(".//w:i", NS))
            self.assertEqual(doc("07-header.docx", "word/header1.xml").find(".//w:t", NS).text, "HEADER KEEP")

    def test_refuse_existing_output(self):
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp) / "fixtures"
            out.mkdir()
            sentinel = out / "keep.txt"
            sentinel.write_text("untouched")
            with self.assertRaises(FileExistsError):
                generate(out)
            self.assertEqual(sentinel.read_text(), "untouched")


if __name__ == "__main__":
    unittest.main()
