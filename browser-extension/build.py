"""Build the unpacked extension from audited local sources (no dependencies)."""
from pathlib import Path
import hashlib, json, shutil, zipfile, sys

ROOT=Path(__file__).resolve().parents[1]
def build(output: Path):
    source=ROOT/"browser-extension"
    assert (source/"settings.js").read_bytes()==(ROOT/"web"/"browser-preferences.js").read_bytes(), "Shared preference format out of sync"
    target=output.resolve()
    if target.exists(): raise ValueError("Choose a new, empty output path")
    target.mkdir(parents=True)
    names=("manifest.json","background.js","content.js","settings.js","options.html","options.css","options.js")
    for name in names: shutil.copyfile(source/name,target/name)
    shutil.copyfile(ROOT/"web/engine.js",target/"engine.js")
    shutil.copyfile(ROOT/"web/frequency-data.js",target/"frequency-data.js")
    shutil.copyfile(ROOT/"data/README.md",target/"DATA-NOTICE.md")
    for name in ("CC-BY-SA-4.0.txt","frequency-layout.tsv","frequency-transpositions.tsv","frequency-repeats.tsv","frequency-splits.tsv","frequency-missing.tsv","frequency-insertions.tsv"):
        shutil.copyfile(ROOT/"data"/name,target/name)
    shutil.copyfile(ROOT/"LICENSE",target/"LICENSE")
    manifest=json.loads((target/"manifest.json").read_text())
    assert set(manifest["permissions"])=={"activeTab","scripting","storage"}
    assert not any(key in manifest for key in ("host_permissions","optional_host_permissions","content_scripts","externally_connectable","web_accessible_resources"))
    assert (target/"engine.js").read_bytes()==(ROOT/"web/engine.js").read_bytes()
    return target
if __name__=="__main__":
    target=build(Path(sys.argv[1]))
    archive=target.with_suffix(".zip")
    with zipfile.ZipFile(archive,"x",compression=zipfile.ZIP_DEFLATED) as z:
        for path in sorted(target.iterdir()):
            info=zipfile.ZipInfo(path.name,(2026,1,1,0,0,0))
            info.compress_type=zipfile.ZIP_DEFLATED
            z.writestr(info,path.read_bytes())
    print(hashlib.sha256(archive.read_bytes()).hexdigest(),archive.name)
