"""Archive exact offline HTML and the already-built browser extension, no native install."""
from pathlib import Path
import argparse, hashlib, json, re, zipfile

ROOT=Path(__file__).resolve().parents[1]
EXT_NAMES={
    "manifest.json","background.js","content.js","settings.js","options.html","options.css","options.js",
    "engine.js","frequency-data.js","DATA-NOTICE.md","CC-BY-SA-4.0.txt",
    "frequency-layout.tsv","frequency-transpositions.tsv","frequency-repeats.tsv","frequency-splits.tsv","frequency-missing.tsv","frequency-insertions.tsv","LICENSE",
}
def digest(data):
    return hashlib.sha256(data).hexdigest()

def build(extension:Path, output:Path, commit:str, run_id:str):
    if not re.fullmatch(r"[a-f0-9]{40}",commit) or not re.fullmatch(r"[0-9]+", run_id):
        raise ValueError("Exact source commit and run identifier required")
    if output.exists():
        raise FileExistsError(output)
    children=list(extension.iterdir())
    if {p.name for p in children}!=EXT_NAMES or any(p.is_symlink() or not p.is_file() for p in children):
        raise ValueError("Unexpected extension content")
    manifest=json.loads((extension/"manifest.json").read_text(encoding="utf-8"))
    if set(manifest.get("permissions",()))!={"activeTab","scripting","storage"} or any(
        key in manifest for key in ("host_permissions","optional_host_permissions","content_scripts","externally_connectable","web_accessible_resources")
    ):
        raise ValueError("Unexpected browser permissions")
    for p in children:
        source=ROOT/("web" if p.name in {"engine.js","frequency-data.js"} else "data" if p.name in {
            "DATA-NOTICE.md","CC-BY-SA-4.0.txt","frequency-layout.tsv","frequency-transpositions.tsv","frequency-repeats.tsv","frequency-splits.tsv","frequency-missing.tsv","frequency-insertions.tsv"
        } else "browser-extension")
        if p.name=="LICENSE": expected=ROOT/"LICENSE"
        elif p.name=="DATA-NOTICE.md": expected=source/"README.md"
        else: expected=source/p.name
        if p.read_bytes()!=expected.read_bytes():raise ValueError("Extension source mismatch: "+p.name)
    files={
        "START-HERE.md":(ROOT/"docs/STANDARD-LAYOUTS.md").read_bytes(),
        "CybType.html":(ROOT/"CybType.html").read_bytes(),
        "LICENSE":(ROOT/"LICENSE").read_bytes(),
        "BUILD-ENVIRONMENT.txt":f"source_commit={commit}\nrun_id={run_id}\nprofile=ordinary RU/EN, no OS installer\n".encode(),
    }
    files.update({"Extension/"+p.name:p.read_bytes() for p in children})
    files["SHA256SUMS.txt"]="".join(f"{digest(data)}  {name}\n" for name,data in sorted(files.items())).encode()
    output.parent.mkdir(parents=True,exist_ok=True)
    with zipfile.ZipFile(output,"x",compression=zipfile.ZIP_DEFLATED) as z:
        for name,data in sorted(files.items()):
            entry=zipfile.ZipInfo(name,(2026,1,1,0,0,0))
            entry.compress_type=zipfile.ZIP_DEFLATED
            z.writestr(entry,data)
    with zipfile.ZipFile(output) as z:
        assert z.testzip() is None
        assert set(z.namelist())==set(files)
        for name,data in files.items():assert z.read(name)==data
    print(digest(output.read_bytes()),output.name)

if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("extension",type=Path)
    parser.add_argument("output",type=Path)
    parser.add_argument("--commit",required=True)
    parser.add_argument("--run-id",required=True)
    a=parser.parse_args()
    build(a.extension,a.output,a.commit,a.run_id)
