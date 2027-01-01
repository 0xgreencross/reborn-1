#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""site/dist as GitHub Pages serves it at reborn.greencross.art, into an empty folder:

  python3 site/pages.py FOLDER

GitHub Pages sends no headers of ours, so the rules in src/_headers go into each page. The sign-ups stay on
Netlify (src/api.js)."""
import re
import shutil
import sys
from pathlib import Path

HOST, API = "reborn.greencross.art", "https://reborn-1.netlify.app"
dist, out = Path(__file__).resolve().parent / "dist", Path(sys.argv[1])
if [p for p in out.glob("*") if p.name != ".git"]:
    raise SystemExit(f"{out} is not empty")
shutil.copytree(dist, out, dirs_exist_ok=True, ignore=shutil.ignore_patterns("_headers"))
for film in set(re.findall(r'films/[\w-]+\.(?:mp4|jpg)', "".join(p.read_text() for p in (out / "manual").glob("*.html")))):
    if not (out / "manual" / film).exists():
        raise SystemExit(f"manual/{film} is missing: see tools/films.py")
for p in (out / "manual/films").glob("*"):       # one that waits for a later beta
    if f"films/{p.name}" not in (out / "manual/videos.html").read_text():
        p.unlink()
csp = re.search(r"Content-Security-Policy: (.+)", (dist / "_headers").read_text())[1]
csp = csp.replace("; frame-ancestors 'none'", "") + f"; connect-src 'self' {API}"  # a page can't set frame-ancestors
for page in out.rglob("*.html"):
    if re.fullmatch(r"google[0-9a-f]{16}\.html", page.name):        # Search Console's proof that the site is ours: it stays as Google gave it
        continue
    html, first = page.read_text(), '<meta charset="utf-8">\n'
    if html.count(first) != 1:
        raise SystemExit(f"{page}: no place for the rules")
    page.write_text(html.replace(first, first + f"""<meta http-equiv="Content-Security-Policy" content="{csp}">
<meta name="referrer" content="no-referrer">
"""))
(out / "CNAME").write_text(HOST + "\n")
(out / ".nojekyll").touch()
print(f"{out}: {sum(1 for p in out.rglob('*') if p.is_file())} files")
