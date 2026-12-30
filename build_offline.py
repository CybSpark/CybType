"""One-file offline CybType web app; no external assets or network."""
from pathlib import Path
import base64
import hashlib

root=Path(__file__).parent
web=root/"web"
html=(web/"index.html").read_text(encoding="utf-8")
css=(web/"style.css").read_text(encoding="utf-8")
if (web/"browser-preferences.js").read_bytes()!=(root/"browser-extension/settings.js").read_bytes():
    raise ValueError("Shared preference format out of sync")
scripts="\n".join((web/name).read_text(encoding="utf-8") for name in ("frequency-data.js","engine.js","trainer.js","browser-preferences.js","app.js"))

def csp_hash(value):
    return "sha256-"+base64.b64encode(hashlib.sha256(value.encode("utf-8")).digest()).decode("ascii")

def replace_once(value,marker,replacement):
    if value.count(marker)!=1:
        raise ValueError("Unexpected offline template marker: "+marker)
    return value.replace(marker,replacement,1)

# Exact inline assets only; no arbitrary script attributes, eval or network.
# These assets are code from this repository, not a document to render.
if "</script" in scripts.lower() or "</style" in css.lower():
    raise ValueError("Inline asset closes its containing HTML element")
policy=f"default-src 'none'; script-src '{csp_hash(scripts)}'; style-src '{csp_hash(css)}'; object-src 'none'; connect-src 'none'; form-action 'none'; base-uri 'none'"
# Content fingerprint identifies the deterministic offline build without
# embedding a self-referential Git commit. It is not a digital signature.
identity=hashlib.sha256("\0".join((html,css,scripts,policy)).encode("utf-8")).hexdigest()[:12]
footer='<footer>Веб-версия · preview</footer>'
html=replace_once(html,footer,f'<footer data-build-id="{identity}">Веб-версия · preview <code title="Отпечаток сборки, не цифровая подпись">{identity}</code></footer>')
html=replace_once(html,'<link rel="stylesheet" href="style.css">','<style>'+css+'</style>')
html=replace_once(html,'<script defer src="frequency-data.js"></script><script defer src="engine.js"></script><script defer src="trainer.js"></script><script defer src="browser-preferences.js"></script><script defer src="app.js"></script>',"")
html=replace_once(html,"<head>",f'<head><meta http-equiv="Content-Security-Policy" content="{policy}">')
html=replace_once(html,"</body>","<script>"+scripts+"</script></body>")
(root/"CybType.html").write_text(html,encoding="utf-8")
