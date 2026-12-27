#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The package for ReBorn-1's testers: a folder and its .zip, everything in it opened from the disk.

  tools/make_beta.py PACKAGE.fwsc OUT_DIR           (the version is x0x.h's X0X_VERSION)

  START HERE.html          what it is, installing, first beat, what to test, how to report
  Install ReBorn-1.html    the installer with the firmware inside it, and the way back to M-VAVE's (Chrome, Edge)
  Manual.html              docs/MANUAL.md, its pictures inside
  Back up.html
  Feedback form.txt
  more/                    the firmware file, the source it was built from (git archive of HEAD: the GPL asks for it),
                           the licences

The pages come from web/ and docs/, which call the firmware X0X, as the project it is built on: the testers' copies
say ReBorn-1 wherever the firmware itself is meant."""
import base64
import hashlib
import html
import json
import re
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

SRC = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(SRC / "web"))
from make_site import product_of, strip_module  # noqa: E402

UPSTREAM = "charlesvestal.github.io/fm1-x0x"
INSTALL, MANUAL, BACKUP = "Install ReBorn-1.html", "Manual.html", "Back up.html"


def read(*p):
    return SRC.joinpath(*p).read_text(encoding="utf-8")


def once(s, a, b):
    if s.count(a) != 1:
        raise SystemExit(f"{a!r}: {s.count(a)} times, want 1")
    return s.replace(a, b)


def renamed(s):
    """X0X -> ReBorn-1 where it names the firmware; not in code (const X0X, x0x_*), URLs or the credits' "built on" """
    s = re.sub(r"\b[Aa]n X0X\b", lambda m: m[0][0] + " ReBorn-1", s)
    s = re.sub(r"(?<=\\n)X0X\b", "ReBorn-1", s)                     # (after a \n in a string)
    return re.sub(r"(?<![\w./-])X0X(?![\w/\"]|\s*=)", "ReBorn-1", s)


def links(s):
    """the pages' links to each other, as files beside them"""
    q = lambda f: f.replace(" ", "%20")
    for a, f in (("../manual/", MANUAL), ("../backup/", BACKUP), ("../\"", "START HERE.html\"")):
        s = s.replace('href="' + a, 'href="' + q(f))
    for a, f in (("install/", INSTALL), ("backup/", BACKUP), ("manual/", MANUAL)):
        s = s.replace(f"https://{UPSTREAM}/{a}", q(f))
    return s


def installer(raw, version):
    page = read("web", "x0x_installer.html")
    lib = strip_module(read("web", "fm1pkg.js")) + "\n" + strip_module(read("web", "fm1ota.js"))
    meta = json.dumps({"version": version, "product": product_of(raw),
                       "pkg": "data:application/octet-stream;base64," + base64.b64encode(raw).decode()})
    page = links(page)
    page = re.sub(r"X0X is built on Felucca", "ReBorn-1 is built on X0X by Charles Vestal and on Felucca", page)
    page = once(page, "github.com/charlesvestal/fm1-x0x<span", "X0X's; ReBorn-1's is in this folder's \"more\"<span")
    page = renamed(page)
    page = page.replace("the manual's Credits", "The manual's Credits")
    return once(once(page, "/*LIB*/", lib), "/*META*/", meta)


def manual(tmp):
    md = read("docs", "MANUAL.md")
    head, title, credits = re.split(r"^(## \d+\. Credits)$", md, maxsplit=1, flags=re.M)
    # what is only X0X's: its emulator, news page, translation, command line and issue tracker
    head = re.sub(r"To see what changed in this version.*?\n\n", "", head, flags=re.S)
    head = re.sub(r"This manual is also in Japanese.*?\n\n", "", head, flags=re.S)
    head = re.sub(r"To try X0X before you install it.*?\n\n", "", head, flags=re.S)
    head = re.sub(r"<details><summary>Install from the command line</summary>.*?</details>\n", "", head, flags=re.S)
    head = head.replace("window and [open an issue](https://github.com/charlesvestal/fm1-x0x/issues).",
                        "window and send it with your report.")
    if "/issues" in head or "/emu/" in head:
        raise SystemExit("the manual still points testers at X0X's own pages")
    head = renamed(links(head))
    credits = once(credits, "X0X is free software", "ReBorn-1 is built on **X0X** by Charles Vestal. It is free software")
    credits = once(credits, "X0X is not affiliated", "ReBorn-1 is not affiliated")
    md = tmp / "MANUAL.md"
    md.write_text(head + title + credits, encoding="utf-8")
    out = tmp / "manual.html"
    subprocess.run([sys.executable, str(SRC / "tools" / "manual_html.py"), str(md), str(out)], check=True, capture_output=True)
    page = out.read_text(encoding="utf-8")
    page = page.replace("<title>X0X", "<title>ReBorn-1").replace("%2520", "%20")
    page = page.replace("ReBorn-1 for X0X, groovebox", "ReBorn-1, groovebox").replace("<title>ReBorn-1 · X0X", "<title>Manual · ReBorn-1")
    page = re.sub(r'<a class="home"[^>]*>X0X</a>\n?', "", page)

    def inline(m):
        f = SRC / "docs" / m[1]
        kind = "image/svg+xml" if f.suffix == ".svg" else "image/png"
        data = renamed(f.read_text(encoding="utf-8")).encode() if f.suffix == ".svg" else f.read_bytes()
        return f'src="data:{kind};base64,{base64.b64encode(data).decode()}"'
    page = re.sub(r'src="(img/[^"]+)"', inline, page)
    if 'src="img/' in page:
        raise SystemExit("a picture of the manual is not inside it")
    return page


def main(pkg, out):
    raw = Path(pkg).read_bytes()
    if b"FELUCCA-LOADER-1" not in raw:
        raise SystemExit(f"{pkg}: no update loader in it")
    version = re.search(r'#define X0X_VERSION "([^"]+)"', read("firmware", "src", "app", "x0x.h"))[1]
    slug = version.lower().replace(" ", "-")
    dst = Path(out) / f"ReBorn-1-{slug}"
    if dst.exists():
        shutil.rmtree(dst)
    (dst / "more" / "licences").mkdir(parents=True)
    commit = subprocess.run(["git", "rev-parse", "HEAD"], cwd=SRC, check=True, capture_output=True, text=True).stdout.strip()
    (dst / INSTALL).write_text(installer(raw, version), encoding="utf-8")
    tmp = dst / "tmp"
    tmp.mkdir()
    (dst / MANUAL).write_text(manual(tmp), encoding="utf-8")
    shutil.rmtree(tmp)
    page = links(read("web", "backup", "index.html"))
    for a in ("const X0X =", "startsWith(X0X)", "DECLINED, X0X, DELAY"):   # its constant of that name: code, not a name to change
        page = once(page, a, a.replace("X0X", "X0X_ID"))
    (dst / BACKUP).write_text(renamed(page).replace("on the Install page", "with Install ReBorn-1.html")
                            .replace("in ReBorn-1's repository", "in the source, in the folder \"more\""), encoding="utf-8")
    for a, b in (("start.html", "START HERE.html"), ("feedback.txt", "Feedback form.txt")):
        t = read("web", "beta", a)
        t = t.replace("__VERSION__", html.escape(version)).replace("__FILE__", f"reborn-1-{slug}.fwsc")
        (dst / b).write_text(t, encoding="utf-8")
    more = dst / "more"
    (more / f"reborn-1-{slug}.fwsc").write_bytes(raw)
    subprocess.run(["git", "archive", "--format=zip", f"--prefix=reborn-1-{slug}-source/", "-o",
                    str((more / f"reborn-1-{slug}-source.zip").resolve()), "HEAD", "LICENSE", "LICENSING.md", "README.md",
                    "BUILDING.md", "build.sh", "assets", "docs", "firmware", "host", "tests", "tools", "web"], cwd=SRC, check=True)
    for f, n in ((SRC / "LICENSE", "GPL-3.0.txt"), (SRC / "LICENSING.md", "LICENSING.md"),
                 (SRC / "assets" / "fonts" / "Barlow-OFL.txt", "Barlow-OFL.txt"),
                 (SRC / "assets" / "fonts" / "Terminus-LICENSE.txt", "Terminus-LICENSE.txt"),
                 *((f, f.name) for f in sorted((SRC / "assets" / "licences").iterdir()))):
        shutil.copy(f, more / "licences" / n)
    (more / "BUILD.txt").write_text(f"ReBorn-1 {version}\nBuilt from commit {commit}\nSHA-256 of reborn-1-{slug}.fwsc:\n"
                                    f"{hashlib.sha256(raw).hexdigest()}\n", encoding="utf-8")
    z = dst.with_suffix(".zip")
    z.unlink(missing_ok=True)
    with zipfile.ZipFile(z, "w", zipfile.ZIP_DEFLATED) as f:
        for p in sorted(dst.rglob("*")):
            if p.is_file():
                f.write(p, p.relative_to(dst.parent))
    print(f"{z}: {z.stat().st_size} B, {version}, firmware {len(raw)} B, identity {product_of(raw)}")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(*sys.argv[1:3])
