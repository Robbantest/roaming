#!/usr/bin/env python3
"""Inline CSS, JS modules, and base64-encoded game.wasm into a single standalone HTML file."""
import base64
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DIST = ROOT / "dist"
WEB = ROOT / "web"

html = (WEB / "index.html").read_text(encoding="utf-8")
css = (WEB / "style.css").read_text(encoding="utf-8")
wasm_b64 = base64.b64encode((DIST / "game.wasm").read_bytes()).decode("ascii")

gltf_js = (WEB / "gltf_loader.js").read_text(encoding="utf-8")
gpu_js = (WEB / "gpu_driver.js").read_text(encoding="utf-8")
input_js = (WEB / "input.js").read_text(encoding="utf-8")
audio_js = (WEB / "audio.js").read_text(encoding="utf-8")
main_js = (WEB / "main.js").read_text(encoding="utf-8")

# Strip ES module exports/imports to form a single inline classic/module bundle
def strip_mod(src: str) -> str:
    out = []
    for line in src.splitlines():
        if line.startswith("import "):
            continue
        if line.startswith("export "):
            line = line[len("export "):]
        out.append(line)
    return "\n".join(out)

bundled_js = "\n\n".join([
    f"window.__WASM_BASE64__ = '{wasm_b64}';",
    strip_mod(gltf_js),
    strip_mod(gpu_js),
    strip_mod(input_js),
    strip_mod(audio_js),
    strip_mod(main_js),
])

html = html.replace('<link rel="stylesheet" href="style.css" />', f"<style>\n{css}\n</style>")
html = html.replace('<script type="module" src="main.js"></script>', f"<script>\n{bundled_js}\n</script>")

out_path = DIST / "roaming_standalone.html"
out_path.write_text(html, encoding="utf-8")
print(f"Created {out_path} ({len(html)} bytes)")
