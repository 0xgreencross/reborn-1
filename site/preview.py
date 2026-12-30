#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The pages and the pattern editor as one HTML file each, for looking at a design before it is live:  python3 site/preview.py site/dist OUT_DIR [FM1_BUILD]
Nothing is sent, and the install page has a simulated FM-1 and an empty file for its firmware."""
import base64
import json
import re
import subprocess
import sys
from pathlib import Path

D = Path(sys.argv[1])
CONTROL = "https://reborn.greencross.art/control/"      # (it needs Bluetooth or MIDI, which a preview may not use)
FEEDBACK = "https://reborn.greencross.art/feedback/"
KIND = {".png": "image/png", ".jpg": "image/jpeg", ".woff2": "font/woff2", ".wasm": "application/wasm", ".svg": "image/svg+xml"}


def data(f):
    return f"data:{KIND[Path(f).suffix]};base64," + base64.b64encode((D / f).read_bytes()).decode()


def bundle(f, *how):
    return subprocess.run(["npx", "--no-install", "esbuild", str(Path(f).resolve()), "--bundle", "--format=esm", "--charset=utf8", *how], cwd=Path(__file__).resolve().parent, check=True, capture_output=True, text=True).stdout


def swap(text, a, b):
    if text.count(a) != 1:
        raise SystemExit(f"{a[:60]!r}: {text.count(a)} times, want 1")
    return text.replace(a, b)


def dressed(page, script, at="", patch=lambda js: js, wasm=False, worklet=True):
    """A page (in the folder `at` of the site) with the skins in it, and its script, patched, in one piece with the pictures of the other skins."""
    up = "../" if at else ""
    page = re.sub(r'<link rel="canonical".*?<link rel="icon" href="[^"]*favicon.ico"[^>]*>\n', "", page, flags=re.S)      # what's for search engines and social networks
    page = re.sub(r'<link rel="apple-touch-icon".*?<!-- /head\.py -->\n', "", page, flags=re.S).replace("<!-- head.py -->\n", "")
    page = swap(page, f'href="{up}icon.svg"', f'href="{data("icon.svg")}"')
    sheet = re.sub(r"url\(\.\./(fonts/[^)]+)\)", lambda m: f"url({data(m[1])})", (D / "skins" / "skins.css").read_text())
    page = swap(page, f'<link rel="stylesheet" href="{up}skins/skins.css">\n<script src="{up}skins/first.js"></script>',
                f"<style>\n{sheet}</style>\n<script>{(D / 'skins' / 'first.js').read_text()}</script>")
    text = patch((D / at / script).read_text())
    if wasm:
        text = swap(text, f'fetch("{up}reborn-1.wasm").then((r) => {{ if (!r.ok) throw new Error("reborn-1.wasm " + r.status); return r.arrayBuffer(); }})',
                    "Promise.resolve(Uint8Array.from(atob(WASM), (c) => c.charCodeAt(0)).buffer)")
    if wasm and worklet:
        text = swap(text, 'addModule("worklet.js")', 'addModule(URL.createObjectURL(new Blob([WORKLET], { type: "text/javascript" })))')
    here = D / at / "_preview.js"
    here.write_text(text)
    try:
        js = bundle(here)
    finally:
        here.unlink()
    stills = {str(p.relative_to(D)): data(p.relative_to(D)) for p in sorted((D / "img").glob("**/*.png"))}
    if at == "manual":
        stills |= {str(p.relative_to(D / at)): data(p.relative_to(D)) for p in sorted((D / at / "img").glob("*/*.png"))}
        stills["img/live.png"] = data("manual/img/live.png")
    js = f"globalThis.STILLS = {json.dumps(stills)};\n{js}"
    if wasm:
        js = f'const WASM = "{base64.b64encode((D / "reborn-1.wasm").read_bytes()).decode()}";\n{js}'
    if wasm and worklet:
        work = bundle(D / at / "worklet.js").replace("\\", "\\\\").replace("`", "\\`").replace("${", "\\${")
        js = f'const WORKLET = `{work}`;\n{js}'
    js = js.replace("</script", "<\\/script")
    return swap(page, f'<script type="module" src="{script}"></script>', f'<script type="module">\n{js}</script>')


OUT = Path(sys.argv[2])
OUT.mkdir(exist_ok=True)


html = (D / "index.html").read_text().replace('href="install/#stock"', 'href="install.html"').replace('href="manual/"', 'href="manual.html"').replace('href="manual/full.html"', 'href="manual-full.html"').replace('href="play/"', 'href="editor.html"').replace('href="feedback/"', f'href="{FEEDBACK}"').replace('href="control/"', f'href="{CONTROL}"').replace('src="img/control.jpg"', f'src="{data("img/control.jpg")}"')
css = re.sub(r"url\((fonts/[^)]+)\)", lambda m: f"url({data(m[1])})", (D / "style.css").read_text())
html = re.sub(r'<link rel="preload".*\n', "", html)
html = html.replace('<link rel="stylesheet" href="style.css">',
                    '<meta name="robots" content="noindex">\n<meta name="claude:search" content="A design preview of the ReBorn-1 website: a landing page '
                    'for groovebox firmware, with a working FM-1 synthesizer you can play in the page, its machines, USB recording, performance pads and a beta sign-up.">\n'
                    f"<style>\n{css}</style>")


def quiet(site):                                     # nothing is sent
    return site[:site.index('$("signup").addEventListener')] + """$("signup").addEventListener("submit", (e) => {
  e.preventDefault();
  $("signed").innerHTML = 'This is a design preview, so nothing was sent. <a href="install.html">See the install page</a>';
});
$("signup").querySelector("button").disabled = false;
"""


html = dressed(html, "site.js", patch=quiet, wasm=True)
(OUT / "index.html").write_text(html)

page = (D / "install" / "index.html").read_text().replace('href="../"', 'href="index.html"').replace('href="../feedback/"', f'href="{FEEDBACK}"')
page = swap(page, '<link rel="stylesheet" href="../style.css">\n<link rel="stylesheet" href="install.css">',
            '<meta name="claude:search" content="A design preview of the ReBorn-1 install page: sixteen step keys light up as firmware is written to '
            'a simulated FM-1 synthesizer. Nothing real is written.">\n'
            f"<style>\n{css}{re.sub('^@font-face.*', '', (D / 'install' / 'install.css').read_text(), flags=re.M)}</style>")
page = swap(page, '<p class="says" id="says"', '<p class="says">Preview: the FM-1 here is simulated, and nothing is written.</p>\n  <p class="says" id="says"')


def simulated(inst):
    inst = swap(inst, "location.hash.slice(1)", '"preview"')
    inst = swap(inst, "!!navigator.requestMIDIAccess && !/Android|iPhone|iPad/.test(navigator.userAgent)", "true")
    inst = swap(inst, "await navigator.requestMIDIAccess({ sysex: true })", '(await new Promise((r) => setTimeout(r, 600)), new FakeFM1(ours.image, ours.product).access)')
    a, b = inst.index("async function download"), inst.index("async function open")
    return 'import { FakeFM1 } from "./_fake.js";\n' + inst[:a] + """async function download(file) {
  if (file !== "firmware") throw new Error("not in the preview");
  const raw = new Uint8Array(609795).map((_, i) => i * 31);
  for (let i = 0; i < 20; i++) raw[i * 48 + 47] = i < 8 ? "FM-1_900".charCodeAt(i) + i + 1 : 0x7D;
  release = { sha256: await hex(raw), product: "FM-1_900", version: "BETA" };
  return { data: raw.buffer };
}

""" + inst[b:]


fake = D / "install" / "_fake.js"
fake.write_text((Path(__file__).parent / "test" / "fake-fm1.js").read_text())
page = dressed(page, "install.js", "install", simulated)
fake.unlink()
(OUT / "install.html").write_text(page)

E = D / "play"
page = re.sub(r'<link rel="preload".*\n', "", (E / "index.html").read_text())
page = swap(page, '<link rel="stylesheet" href="../style.css">\n<link rel="stylesheet" href="editor.css">\n<link rel="stylesheet" href="touch.css">\n',
            '<meta name="claude:search" content="A step sequencer for a groovebox: grids for two drum machines and two bass lines, '
            'with sound, undo and a working drawing of the FM-1 synthesizer. The online version of the ReBorn-1 firmware.">\n'
            f"<style>\n{css}{re.sub('^@font-face.*', '', (E / 'editor.css').read_text(), flags=re.M)}{(E / 'touch.css').read_text()}</style>\n")
page = swap(page, '<link rel="stylesheet" href="dress.css">\n', "")
for a, b in (("../#beta", "index.html#beta"), ("../manual/full.html", "manual-full.html"), ("../manual/", "manual.html"), ("../", "index.html")):
    page = page.replace(f'href="{a}"', f'href="{b}"')
page = dressed(page, "editor.js", "play", wasm=True, worklet=False)
page = swap(page, 'new URL("pour.js", import.meta.url)', 'URL.createObjectURL(new Blob([POUR], { type: "text/javascript" }))')
page = swap(page, "const WASM = ", f"const POUR = {json.dumps((E / 'pour.js').read_text())};\nconst WASM = ")
page = swap(page, "</head>", f"<style>\n{(E / 'dress.css').read_text()}</style>\n</head>")
if len(sys.argv) > 3:                                # the firmware's commit, to compare with the owner's FM-1
    page = swap(page, "Start again from the site's groove</button>\n", f"Start again from the site's groove</button>\n  <p>Firmware build {sys.argv[3]}</p>\n")
(OUT / "editor.html").write_text(page)

M = D / "manual"
mcss = f"<style>\n{css}{re.sub('^@font-face.*', '', (M / 'manual.css').read_text(), flags=re.M)}</style>"
for f, to, what, script in (
        ("index.html", "manual.html", "The quick guide to a groovebox firmware: ten steps from an empty FM-1 synthesizer to a short song, each played for you on a working drawing of it.", "play.js"),
        ("full.html", "manual-full.html", "The full manual of a groovebox firmware for the FM-1 synthesizer: every button, page, effect and setting, with a search and pictures of the screens.", "full.js")):
    page = re.sub(r'<link rel="preload".*\n', "", (M / f).read_text())
    page = swap(page, '<link rel="stylesheet" href="../style.css">\n<link rel="stylesheet" href="manual.css">', f'<meta name="claude:search" content="{what}">\n{mcss}')
    page = re.sub(r'(src|href)="(img/[^"]+)"', lambda m: f'{m[1]}="{data("manual/" + m[2])}"', page)
    page = page.replace('src="../img/control.jpg"', f'src="{data("img/control.jpg")}"')
    for a, b in (("../install/#stock", "install.html"), ("../play/", "editor.html"), ("../control/", CONTROL), ("../feedback/", FEEDBACK), ("../#beta", "index.html#beta"), ("../", "index.html"), ("./", "manual.html")):
        page = page.replace(f'href="{a}"', f'href="{b}"')
    page = page.replace('href="full.html', 'href="manual-full.html')
    page = dressed(page, script, "manual", wasm=script == "play.js")
    (OUT / to).write_text(page)
for f in ("index.html", "install.html", "editor.html", "manual.html", "manual-full.html"):
    print(OUT / f, (OUT / f).stat().st_size, "bytes")
