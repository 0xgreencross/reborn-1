#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Pauses a beta on the published pages:  tools/pause.py LIVE PREVIOUS OUT [none]

LIVE is the published folder as it is now, PREVIOUS the published folder of the beta before it, OUT an empty folder. The
install page then gives the beta before, or with "none" no beta at all: only the manual, the backup page, the source and
M-VAVE's own firmware. Every change must fit exactly once, or nothing is written. Publishing LIVE again, or the next
beta, ends the pause. test/paused.mjs tries the result."""
import json, shutil, sys
from pathlib import Path

live, before, out = map(Path, sys.argv[1:4])
none = sys.argv[4:] == ["none"]
now, old = (json.loads((d / "install/beta/release.json").read_text()) for d in (live, before))
V, W = now["version"], old["version"]
BOX = (f'<p class="which" id="paused" style="margin-bottom:18px"><b>{V} is paused.</b> In busy projects, the sound can drop out while the send effect SLOT C is on. '
       f"Your project isn't harmed. We're about to release a fix. If you have {V}, stay on it and turn SLOT C off for now: press FX until you "
       "see SLOT C, and turn KNOB 1 to OFF.</p>")
edits = {
    "index.html": [('    <p id="offer">', f'    {BOX}\n    <p id="offer">'),
                   ("and you get your own install link, right here.</p>", "and you get your own install link, right here. "
                    + ("There's no beta to install until the fix is out. Your link will work then." if none else f"Until the fix is out, it installs {W}.") + "</p>")],
    "install/index.html": [("    <h1>Install</h1>\n", f"    <h1>Install</h1>\n    {BOX}\n")],
    "versions/index.html": [('    <p class="newest">The newest beta</p>', '    <p class="newest">Paused</p>'),
                            ("    <h3>A faster sound engine, and many fixes</h3>\n", f"    {BOX}\n    <h3>A faster sound engine, and many fixes</h3>\n"),
                            (" In our heaviest test, with every effect slot full, all 22 drums hitting at once and both 303s playing, three FM-1s stayed under 92&nbsp;% load and nothing dropped out.", "")],
    "manual/full.html": [(" In our heaviest test, with every effect slot full, this didn't happen.", "")],
}
if none:
    edits["install/install.js"] = [
        ('const raw = new Uint8Array((await download("firmware")).data);', '''await download("manual");                                  // says whether the link works, and loads release.json
    if (!release.files.firmware) {
      remember(key);
      $("tell").href = `../feedback/#${key}`;
      $("next").hidden = false;
      lead("There's no beta to install right now.", "Your link works. Open it again when the fix is out.");
      return;
    }
    const raw = new Uint8Array((await download("firmware")).data);''')]
else:
    edits["install/index.html"].append(("An update keeps your ReBorn-1 project, but back it up first: a beta can go wrong.",
        f"An update keeps your ReBorn-1 project, but back it up first: a beta can go wrong. Don't install {W} over {V}, because your project would sound different."))

pages = {}
for name, changes in edits.items():
    t = (live / name).read_text()
    for a, b in changes:
        if t.count(a) != 1: sys.exit(f"{name}: found {t.count(a)} times, nothing written: {a[:70]}")
        t = t.replace(a, b)
    pages[name] = t
shutil.copytree(live, out, dirs_exist_ok=False, ignore=shutil.ignore_patterns(".git"))
for name, t in pages.items(): (out / name).write_text(t)
if none:
    (out / "install/beta" / now["files"].pop("firmware")["path"]).unlink()
    (out / "install/beta/release.json").write_text(json.dumps(now))
else:
    shutil.rmtree(out / "install/beta"); shutil.copytree(before / "install/beta", out / "install/beta")
print(out, "no beta" if none else W)
