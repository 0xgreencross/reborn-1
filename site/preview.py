#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The pages and the pattern editor as one HTML file each, for looking at a design before it is live:  python3 site/preview.py site/dist OUT_DIR [FM1_BUILD]
Nothing is sent, and the install page has a simulated FM-1 and an empty file for its firmware."""
import base64
import re
import subprocess
import sys
from pathlib import Path

D = Path(sys.argv[1])
KIND = {".png": "image/png", ".woff2": "font/woff2", ".wasm": "application/wasm"}


def data(f):
    return f"data:{KIND[Path(f).suffix]};base64," + base64.b64encode((D / f).read_bytes()).decode()


def plain(f):                                        # a module's text, to stand in one script with the others
    s = re.sub(r"^import .*\n", "", (D / f).read_text(), flags=re.M)
    return re.sub(r"^export ", "", s, flags=re.M)


OUT = Path(sys.argv[2])
OUT.mkdir(exist_ok=True)


def swap(text, a, b):
    if text.count(a) != 1:
        raise SystemExit(f"{a[:60]!r}: {text.count(a)} times, want 1")
    return text.replace(a, b)


html = (D / "index.html").read_text().replace('href="install/#stock"', 'href="install.html"').replace('href="manual/"', 'href="manual.html"').replace('href="manual/full.html"', 'href="manual-full.html"')
css = re.sub(r"url\((fonts/[^)]+)\)", lambda m: f"url({data(m[1])})", (D / "style.css").read_text())
html = re.sub(r'<link rel="preload".*\n', "", html)
html = html.replace('<link rel="stylesheet" href="style.css">',
                    '<meta name="robots" content="noindex">\n<meta name="claude:search" content="A design preview of the ReBorn-1 website: a landing page '
                    'for groovebox firmware, with a working FM-1 synthesizer you can play in the page, its machines, USB recording, performance pads and a beta sign-up.">\n'
                    f"<style>\n{css}</style>")
html = re.sub(r'data-still="((?:manual/)?img/[^"]+)"', lambda m: f'data-still="{data(m[1])}"', html)
core = plain("fm1.js")
site = plain("site.js").replace('fetch("x0x.wasm").then((r) => { if (!r.ok) throw new Error("x0x.wasm " + r.status); return r.arrayBuffer(); })',
                                "Promise.resolve(Uint8Array.from(atob(WASM), (c) => c.charCodeAt(0)).buffer)")
site = site.replace('addModule("worklet.js")', 'addModule(URL.createObjectURL(new Blob([WORKLET], { type: "text/javascript" })))')
assert "WASM" in site and "WORKLET" in site
sent = site.index('$("signup").addEventListener')
site = site[:sent] + """$("signup").addEventListener("submit", (e) => {
  e.preventDefault();
  $("signed").innerHTML = 'This is a design preview, so nothing was sent. <a href="install.html">See the install page</a>';
});
// the groove kept by the pattern editor, in place of the built-in one
(async () => {
  const db = await globalThis.claude?.use?.("db");
  const doc = db && await db.doc("site/groove").get();
  if (!doc?.exists) return;
  useGroove(JSON.parse(doc.data().text));
  draws.forEach((d) => d());
  await wasm;
  const fm = await FM1.load(bytes.slice(0));
  fm.boot(store);
  if (scene || !quiet) return;
  if (!quiet.splash) fm.script(["tap HOME", "tap PLAY"]);
  quiet.fm = fm;
  quiet.blits = -1;
})().catch((e) => console.error(e));
"""
html = swap(html, '<a class="alt" href="#beta">Join the beta</a>\n', '<a class="alt" href="#beta">Join the beta</a>\n      <a class="alt" href="editor.html">Edit this pattern</a>\n')
work = (core + plain("worklet.js")).replace("\\", "\\\\").replace("`", "\\`").replace("${", "\\${")
# const names that two of the files share would clash in one script
device = plain("audio.js") + plain("screen.js") + plain("device.js") + plain("deck.js") + plain("pads.js")
js = f"const WASM = \"{base64.b64encode((D / 'x0x.wasm').read_bytes()).decode()}\";\nconst WORKLET = `{work}`;\n{core}\n{device}\n{plain('demo-data.js')}\n{site}"
html = html.replace('<script type="module" src="site.js"></script>', '<script type="module">\n' + js.replace("</script", "<\\/script") + "</script>")
(OUT / "index.html").write_text(html)

page = (D / "install" / "index.html").read_text().replace('href="../"', 'href="index.html"')
page = swap(page, '<link rel="stylesheet" href="../style.css">\n<link rel="stylesheet" href="install.css">',
            '<meta name="claude:search" content="A design preview of the ReBorn-1 install page: sixteen step keys light up as firmware is written to '
            'a simulated FM-1 synthesizer. Nothing real is written.">\n'
            f"<style>\n{css}{re.sub('^@font-face.*', '', (D / 'install' / 'install.css').read_text(), flags=re.M)}</style>")
page = swap(page, '<p class="says" id="says"', '<p class="says">Preview: the FM-1 here is simulated, and nothing is written.</p>\n  <p class="says" id="says"')
inst = plain("install/install.js")
inst = swap(inst, "location.hash.slice(1)", '"preview"')
inst = swap(inst, "!!navigator.requestMIDIAccess && !/Android|iPhone|iPad/.test(navigator.userAgent)", "true")
inst = swap(inst, "await navigator.requestMIDIAccess({ sysex: true })", '(await new Promise((r) => setTimeout(r, 600)), new FakeFM1(ours.image, ours.product).access)')
a, b = inst.index("async function download"), inst.index("async function open")
inst = inst[:a] + """async function download(file) {
  if (file !== "firmware") throw new Error("not in the preview");
  const raw = new Uint8Array(609795).map((_, i) => i * 31);
  for (let i = 0; i < 20; i++) raw[i * 48 + 47] = i < 8 ? "FM-1_900".charCodeAt(i) + i + 1 : 0x7D;
  return new Response(raw, { headers: { "x-sha256": await hex(raw), "x-product": "FM-1_900", "x-version": "BETA 3" } });
}

""" + inst[b:]
fake = re.sub(r"^import .*\n", "", (Path(__file__).parent / "test" / "fake-fm1.js").read_text(), flags=re.M).replace("export class", "class")
fake = "\nconst { FakeFM1 } = (() => {" + fake + "return { FakeFM1 };\n})();\n"
page = swap(page, '<script type="module" src="install.js"></script>',
            '<script type="module">\n' + plain("install/fm1pkg.js") + plain("install/fm1ota.js") + fake + inst + "</script>")
(OUT / "install.html").write_text(page)

E = Path(__file__).resolve().parent / "editor"
js = subprocess.run(["npx", "--no-install", "esbuild", str(E / "editor.js"), "--bundle", "--format=esm", "--charset=utf8"], cwd=E.parent, check=True, capture_output=True, text=True).stdout
js = swap(js, 'fetch("x0x.wasm").then((r) => {\n    if (!r.ok) throw new Error(`HTTP ${r.status}`);\n    return r.arrayBuffer();\n  })',
          "Uint8Array.from(atob(WASM), (c) => c.charCodeAt(0)).buffer")
page = swap((E / "index.html").read_text(), '<link rel="stylesheet" href="../src/style.css">\n<link rel="stylesheet" href="editor.css">\n<link rel="stylesheet" href="touch.css">',
            '<meta name="claude:search" content="A step sequencer for a groovebox: grids for two drum machines and two bass lines, '
            'with sound, undo and a working drawing of the FM-1 synthesizer. It sets the groove the ReBorn-1 website preview plays.">\n'
            f"<style>\n{css}{re.sub('^@font-face.*', '', (E / 'editor.css').read_text(), flags=re.M)}{(E / 'touch.css').read_text()}</style>")
wasm64 = base64.b64encode((D / "x0x.wasm").read_bytes()).decode()
page = swap(page, '<script type="module" src="editor.js"></script>', f'<script type="module">\nconst WASM = "{wasm64}";\n' + js.replace("</script", "<\\/script") + "</script>")
page = swap(page, '<header class="bar">\n', '<header class="bar">\n  <a href="index.html">Back to the site</a>\n')
if len(sys.argv) > 3:                                # the firmware's commit, to compare with the owner's FM-1
    page = swap(page, "Start again from the site's groove</button>\n", f"Start again from the site's groove</button>\n  <p>Firmware build {sys.argv[3]}</p>\n")
(OUT / "editor.html").write_text(page)

M = D / "manual"
play = subprocess.run(["npx", "--no-install", "esbuild", str(M.resolve() / "play.js"), "--bundle", "--format=esm", "--charset=utf8"], cwd=E.parent, check=True, capture_output=True, text=True).stdout
work = subprocess.run(["npx", "--no-install", "esbuild", str(M.resolve() / "worklet.js"), "--bundle", "--format=esm", "--charset=utf8"], cwd=E.parent, check=True, capture_output=True, text=True).stdout
play = swap(play, 'fetch("../x0x.wasm").then((r) => {\n  if (!r.ok) throw new Error("x0x.wasm " + r.status);\n  return r.arrayBuffer();\n})',
            "Promise.resolve(Uint8Array.from(atob(WASM), (c) => c.charCodeAt(0)).buffer)")
play = swap(play, 'addModule("worklet.js")', 'addModule(URL.createObjectURL(new Blob([WORKLET], { type: "text/javascript" })))')
work = work.replace("\\", "\\\\").replace("`", "\\`").replace("${", "\\${")
play = f'const WASM = "{wasm64}";\nconst WORKLET = `{work}`;\n{play}'
mcss = f"<style>\n{css}{re.sub('^@font-face.*', '', (M / 'manual.css').read_text(), flags=re.M)}</style>"
for f, to, what, script, text in (
        ("index.html", "manual.html", "The quick guide to a groovebox firmware: ten steps from an empty FM-1 synthesizer to a short song, each played for you on a working drawing of it.", "play.js", play),
        ("full.html", "manual-full.html", "The full manual of a groovebox firmware for the FM-1 synthesizer: every button, page, effect and setting, with a search and pictures of the screens.", "full.js", (M / "full.js").read_text())):
    page = re.sub(r'<link rel="preload".*\n', "", (M / f).read_text())
    page = swap(page, '<link rel="stylesheet" href="../style.css">\n<link rel="stylesheet" href="manual.css">', f'<meta name="claude:search" content="{what}">\n{mcss}')
    page = re.sub(r'(src|href)="(img/[^"]+)"', lambda m: f'{m[1]}="{data("manual/" + m[2])}"', page)
    for a, b in (("../install/#stock", "install.html"), ("../#beta", "index.html#beta"), ("../", "index.html"), ("./", "manual.html")):
        page = page.replace(f'href="{a}"', f'href="{b}"')
    page = page.replace('href="full.html', 'href="manual-full.html')
    page = swap(page, f'<script type="module" src="{script}"></script>', '<script type="module">\n' + text.replace("</script", "<\\/script") + "</script>")
    (OUT / to).write_text(page)
for f in ("index.html", "install.html", "editor.html", "manual.html", "manual-full.html"):
    print(OUT / f, (OUT / f).stat().st_size, "bytes")
