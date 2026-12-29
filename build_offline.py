"""One-file offline CybType web app; no external assets, no network on page."""
from pathlib import Path
root=Path(__file__).parent
web=root/"web"
html=(web/"index.html").read_text(encoding="utf-8")
css=(web/"style.css").read_text(encoding="utf-8")
assert (web/"browser-preferences.js").read_bytes()==(root/"browser-extension/settings.js").read_bytes(), "Shared preference format out of sync"
scripts="\n".join((web/name).read_text(encoding="utf-8") for name in ("frequency-data.js","engine.js","trainer.js","browser-preferences.js","app.js"))
html=html.replace('<link rel="stylesheet" href="style.css">', '<style>'+css+'</style>')
html=html.replace('<script defer src="frequency-data.js"></script><script defer src="engine.js"></script><script defer src="trainer.js"></script><script defer src="browser-preferences.js"></script><script defer src="app.js"></script>', "")
html=html.replace("<head>",'<head><meta http-equiv="Content-Security-Policy" content="default-src \'none\'; script-src \'unsafe-inline\'; style-src \'unsafe-inline\'; connect-src \'none\'; form-action \'none\'; base-uri \'none\'">')
# This is code from this repository, not a document to be rendered dynamically.
assert "</script" not in scripts.lower()
html=html.replace("</body>","<script>"+scripts+"</script></body>")
(root/"CybType.html").write_text(html,encoding="utf-8")
