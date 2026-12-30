"""Exact single-file CSP assets and deterministic visible fingerprint."""
import base64
import hashlib
from html.parser import HTMLParser
from pathlib import Path
import unittest

ROOT=Path(__file__).resolve().parents[1]

class Assets(HTMLParser):
    def __init__(self):
        super().__init__(convert_charrefs=False)
        self.policy=None
        self.content={"script":[],"style":[]}
        self.current=None
        self.identity=None

    def handle_starttag(self,tag,attributes):
        attrs=dict(attributes)
        if tag=="meta" and attrs.get("http-equiv","").lower()=="content-security-policy":
            assert self.policy is None
            self.policy=attrs["content"]
        if tag=="link":
            assert attrs.get("rel")!="stylesheet"
        if tag in self.content:
            assert self.current is None and "src" not in attrs
            self.current=tag
            self.content[tag].append("")
        if tag=="footer":
            self.identity=attrs.get("data-build-id")

    def handle_data(self,data):
        if self.current:
            self.content[self.current][-1]+=data

    def handle_endtag(self,tag):
        if tag==self.current:self.current=None

def csp_hash(content):
    return "'sha256-"+base64.b64encode(hashlib.sha256(content.encode("utf-8")).digest()).decode("ascii")+"'"

class OfflineCspTests(unittest.TestCase):
    def test_exact_assets_only_and_deterministic_identity(self):
        actual=(ROOT/"CybType.html").read_text(encoding="utf-8")
        parser=Assets();parser.feed(actual)
        self.assertIsNotNone(parser.policy)
        directives={parts[0]:parts[1:] for raw in parser.policy.split(";") if (parts:=raw.strip().split())}
        self.assertEqual(len(parser.content["script"]),1)
        self.assertEqual(len(parser.content["style"]),1)
        self.assertEqual(directives["script-src"],[csp_hash(parser.content["script"][0])])
        self.assertEqual(directives["style-src"],[csp_hash(parser.content["style"][0])])
        for directive in ["default-src","object-src","connect-src","form-action","base-uri"]:
            self.assertEqual(directives[directive],["'none'"])
        self.assertNotIn("'unsafe-inline'",parser.policy)
        self.assertNotIn("'unsafe-eval'",parser.policy)
        self.assertRegex(parser.identity or "",r"^[0-9a-f]{12}$")
        web=ROOT/"web"
        html=(web/"index.html").read_text(encoding="utf-8")
        css=(web/"style.css").read_text(encoding="utf-8")
        scripts="\n".join((web/name).read_text(encoding="utf-8") for name in
                          ("frequency-data.js","engine.js","trainer.js","browser-preferences.js","app.js"))
        self.assertEqual(parser.content["script"][0],scripts)
        self.assertEqual(parser.content["style"][0],css)
        self.assertEqual(parser.identity,hashlib.sha256("\0".join((html,css,scripts,parser.policy)).encode("utf-8")).hexdigest()[:12])

if __name__=="__main__":unittest.main()
