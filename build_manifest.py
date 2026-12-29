"""Collect the launcher digest, runtime build metadata and packaging license notices."""
from pathlib import Path
from importlib.metadata import distribution
import hashlib
import platform
import shutil
import sys
import sysconfig

def main():
    path = Path(sys.argv[1])
    out = path.parent
    (out / "SHA256SUMS.txt").write_text(
        f"{hashlib.sha256(path.read_bytes()).hexdigest()}  {path.name}\n", encoding="ascii")
    shutil.copyfile("LICENSE", out / "LICENSE")
    (out / "BUILD.txt").write_text(
        f"Platform: {platform.platform()}\nArchitecture: {platform.machine()}\nPython: {platform.python_version()}\nPyInstaller: {distribution('pyinstaller').version}\n", encoding="utf-8")
    notices = out / "third-party-licenses"
    notices.mkdir(exist_ok=True)
    lexical = notices / "frequency-data"
    lexical.mkdir(exist_ok=True)
    for name in ("README.md", "CC-BY-SA-4.0.txt", "frequency-layout.tsv", "frequency-transpositions.tsv", "frequency-repeats.tsv", "frequency-splits.tsv", "frequency-missing.tsv","frequency-insertions.tsv"):
        shutil.copyfile(Path("data") / name, lexical / name)
    for pkg in ("pyinstaller", "pyinstaller-hooks-contrib", "altgraph", "packaging", "setuptools"):
        try:
            dist = distribution(pkg)
        except Exception as exc:
            if type(exc).__name__ == "PackageNotFoundError":
                continue
            raise
        for f in dist.files or []:
            if Path(f).name.lower().startswith(("license", "copying", "notice")) and ".dist-info" in str(f):
                target = notices / pkg / str(f).split(".dist-info/", 1)[-1]
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(dist.locate_file(f), target)
    src = Path(sysconfig.get_config_var("srcdir") or ".")
    for p in (src / "LICENSE", Path(sys.base_prefix) / "LICENSE.txt",
              Path(sys.base_prefix) / "LICENSE"):
        if p.is_file():
            shutil.copyfile(p, notices / "Python-LICENSE.txt")
            break
    # The artifacts are development builds; review complete runtime notices
    # for the specific OS before promoting any binary to a public release.
if __name__ == "__main__":
    main()
