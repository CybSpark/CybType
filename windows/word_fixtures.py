#!/usr/bin/env python3
"""Generate synthetic-only DOCX acceptance fixtures into a new directory.

No existing documents are read, no Word or keyboard session is started,
and no network access is used. All payloads are fixed public test strings.
"""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

W = "http://schemas.openxmlformats.org/wordprocessingml/2006/main"
R = "http://schemas.openxmlformats.org/officeDocument/2006/relationships"
PR = "http://schemas.openxmlformats.org/package/2006/relationships"
CT = "http://schemas.openxmlformats.org/package/2006/content-types"
XML = '<?xml version="1.0" encoding="UTF-8" standalone="yes"?>'
REL_PREFIX = R + "/"
MAIN = "application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"
STAMP = (2026, 1, 1, 0, 0, 0)


def p(text: str = "", formatting: str = "") -> str:
    if not text:
        return "<w:p/>"
    # All calls use fixed synthetic ASCII strings; never accept arbitrary input.
    return f'<w:p><w:r>{formatting}<w:t>{text}</w:t></w:r></w:p>'


def relationship(rid: str, kind: str, target: str) -> str:
    return f'<Relationship Id="{rid}" Type="{REL_PREFIX}{kind}" Target="{target}"/>'


def relationships(entries: str) -> str:
    return f'{XML}<Relationships xmlns="{PR}">{entries}</Relationships>'


def package(body: str, *, settings: str | None = None, header: str | None = None) -> dict[str, str]:
    overrides = {"/word/document.xml": MAIN}
    rels = ""
    parts = {}
    section = ""
    if settings is not None:
        overrides["/word/settings.xml"] = "application/vnd.openxmlformats-officedocument.wordprocessingml.settings+xml"
        rels += relationship("rIdSettings", "settings", "settings.xml")
        parts["word/settings.xml"] = f'{XML}<w:settings xmlns:w="{W}">{settings}</w:settings>'
    if header is not None:
        overrides["/word/header1.xml"] = "application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml"
        rels += relationship("rIdHeader", "header", "header1.xml")
        section = '<w:headerReference w:type="default" r:id="rIdHeader"/>'
        parts["word/header1.xml"] = f'{XML}<w:hdr xmlns:w="{W}">{header}</w:hdr>'
    content_types = (f'{XML}<Types xmlns="{CT}"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
                     '<Default Extension="xml" ContentType="application/xml"/>'
                     + ''.join(f'<Override PartName="{part}" ContentType="{kind}"/>' for part, kind in sorted(overrides.items()))
                     + '</Types>')
    parts.update({
        "[Content_Types].xml": content_types,
        "_rels/.rels": relationships(relationship("rIdMain", "officeDocument", "word/document.xml")),
        "word/document.xml": f'{XML}<w:document xmlns:w="{W}" xmlns:r="{R}"><w:body>{body}<w:sectPr>{section}</w:sectPr></w:body></w:document>',
    })
    if rels:
        parts["word/_rels/document.xml.rels"] = relationships(rels)
    return parts


def fixtures() -> dict[str, tuple[dict[str, str], str]]:
    table = ('<w:tbl><w:tblPr><w:tblW w:w="0" w:type="auto"/></w:tblPr>'
             '<w:tblGrid><w:gridCol w:w="3000"/><w:gridCol w:w="3000"/></w:tblGrid>'
             '<w:tr><w:tc><w:tcPr/><w:p/></w:tc><w:tc><w:tcPr/>' + p("KEEP") + '</w:tc></w:tr></w:tbl>')
    field = '<w:p><w:r><w:t>FIELD TEST</w:t></w:r><w:fldSimple w:instr="PAGE"><w:r><w:t>1</w:t></w:r></w:fldSimple></w:p>'
    control = ('<w:sdt><w:sdtPr><w:alias w:val="Synthetic control"/><w:tag w:val="cybtype-test"/>'
               '<w:id w:val="12345"/><w:text/></w:sdtPr><w:sdtContent>'
               + p("KEEP") + '</w:sdtContent></w:sdt>')
    mixed = ('<w:p><w:r><w:rPr><w:b/></w:rPr><w:t>KEEP</w:t></w:r>'
             '<w:r><w:rPr><w:i/></w:rPr><w:t xml:space="preserve"> MIXED</w:t></w:r></w:p>')
    return {
        "01-ordinary.docx": (package(p("TEST START") + p()), "Plain paragraph; cold/warm profile, pause, Enter and undo."),
        "02-table.docx": (package(p("TABLE TEST") + table + p()), "Type in the left cell only; right-cell KEEP must remain unchanged."),
        "03-field.docx": (package(field + p()), "PAGE field: native correction must refuse the document."),
        "04-content-control.docx": (package(control + p()), "Content control: refuse both inside and outside the control."),
        "05-protected.docx": (package(p("TEST START") + p(), settings='<w:documentProtection w:edit="readOnly" w:enforcement="1"/>'), "Read-only protection: input must not edit the document."),
        "06-formatting.docx": (package(mixed + p()), "Synthetic mixed-style sentinel; test uniform and mixed fresh words without changing KEEP MIXED."),
        "07-header.docx": (package(p("BODY KEEP") + p(), header=p("HEADER KEEP")), "Header story must pass through; main-story body remains separate."),
    }


def write_fixture(path: Path, parts: dict[str, str]) -> str:
    # Exclusive creation; no existing fixture is overwritten even on a race.
    with ZipFile(path, "x", compression=ZIP_DEFLATED, compresslevel=9) as z:
        for name, payload in sorted(parts.items()):
            info = ZipInfo(name, STAMP)
            info.compress_type = ZIP_DEFLATED
            info.external_attr = 0o600 << 16
            z.writestr(info, payload.encode("utf-8"), compress_type=ZIP_DEFLATED, compresslevel=9)
    return hashlib.sha256(path.read_bytes()).hexdigest()


def generate(output: Path) -> dict:
    output.mkdir(parents=False, exist_ok=False)
    results = []
    for name, (parts, scenario) in fixtures().items():
        digest = write_fixture(output / name, parts)
        results.append({"file": name, "sha256": digest, "scenario": scenario})
    manifest = {"synthetic_only": True, "fixtures": results}
    (output / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    return manifest


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="New directory; existing directories are refused.")
    args = parser.parse_args()
    try:
        manifest = generate(args.output)
    except FileExistsError:
        parser.error("The output directory already exists; choose a new directory.")
    print(f"Generated {len(manifest['fixtures'])} synthetic fixtures and manifest.")


if __name__ == "__main__":
    main()
