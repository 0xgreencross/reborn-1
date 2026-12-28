#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The chapters about playing in docs/MANUAL.md, from the website's full manual (site/tools/manual/full.md), so that the
two never say different things. Run it after site/tools/manual/shots.mjs, then tools/manual_html.py:

  python3 open/tools/manual_md.py

It rewrites the contents and every chapter not in KEEP. Those (installing, MIDI, troubleshooting, the tables, the credits) are
written in MANUAL.md itself and say more than the website does. Its pictures go to docs/img/ww/."""
import base64
import re
import shutil
import sys
from pathlib import Path

SRC = Path(__file__).resolve().parents[1]
SITE = SRC.parent / "site"
sys.path.insert(0, str(SITE / "tools" / "manual"))
import draw  # noqa: E402

DOC, IMG = SRC / "docs" / "MANUAL.md", SRC / "docs" / "img" / "ww"
KEEP = ["Install", "MIDI and USB audio", "Troubleshooting", "Parameters", "Credits"]
SKIP = {"midi", "install", "trouble", "tables"}          # full.md's chapters that KEEP's stand for
# full.md's sections that are in KEEP's chapters, or in MORE
ELSEWHERE = {"usb-audio": "usb-audio", "bluetooth": "bluetooth", "midi-notes": "midi-notes-and-clock", "midi-record": "record-midi-notes",
             "midi-cc": "midi-cc", "drum-settings": "909-and-808-settings", "bass-settings": "303-settings", "midi": "s{MIDI and USB audio}", "feedback": "s{Troubleshooting}"}


def keys(s):
    """[HOME] [K1] [W1] to [W4] -> HOME, KNOB 1, white keys 1 to 4"""
    def run(m):
        kind = {"W": "white key", "B": "black key", "K": "KNOB"}[m[0][1]]
        ns = re.findall(r"\[\w(\d+)\]", m[0])
        if " to " in m[0]:
            said = f"{ns[0]} to {ns[1]}"
        else:
            said = ns[0] if len(ns) == 1 else ", ".join(ns[:-1]) + " and " + ns[-1]
        many = len(ns) > 1 and kind != "KNOB"
        out = f"{kind}{'s' if many else ''} {said}"
        first = not m.string[:m.start()].strip(" |-*\n") or re.search(r"([.:]|\|) $", m.string[:m.start()]) and not re.search(r": $", m.string[:m.start()])
        return out[0].upper() + out[1:] if first else out
    s = re.sub(r"\[([WBK])\d+\](?:(?: to | )\[\1\d+\])*(?!\()", run, s)
    return re.sub(r"\[([A-Z]+[+-]?)\](?!\()", r"\1", s)


def picture(kind, name):
    """a drawing of the website's manual, as a file"""
    if name == "panel":
        svg = draw.panel("data:image/png;base64," + base64.b64encode((SITE / "src/manual/img/live.png").read_bytes()).decode())
    else:
        svg = draw.DIAGRAMS[name]() if kind == "draw" else draw.keymap(name)
    alt = re.search(r'aria-label="([^"]*)"', svg)[1]
    svg = svg.replace("<svg ", '<svg xmlns="http://www.w3.org/2000/svg" font-family="Barlow, system-ui, sans-serif" ', 1)
    (IMG / f"{kind}-{name}.svg").write_text(svg, encoding="utf-8")
    return f'![{alt}](img/ww/{kind}-{name}.svg "{alt.split(":")[0].split(". ")[0]}")'


def main():
    old = DOC.read_text(encoding="utf-8")
    head, rest = old.split("## Contents\n", 1)
    chapters = {}
    for part in re.split(r"^(?=## \d+\. )", rest, flags=re.M)[1:]:
        title, body = part.split("\n", 1)
        chapters[title.split(". ", 1)[1]] = re.sub(r"\n---\s*$", "", body.strip())
    shutil.rmtree(IMG, ignore_errors=True)
    IMG.mkdir(parents=True)
    out, ids = [("Install", chapters["Install"])], dict(ELSEWHERE)
    for part in re.split(r"^(?=# )", (SITE / "tools/manual/full.md").read_text(encoding="utf-8"), flags=re.M)[1:]:
        line, body = part.split("\n", 1)
        title, cid, _ = (x.strip() for x in line[2:].split("|"))
        if cid in SKIP:
            continue
        ids[cid] = f"s{len(out) + 1}"
        body = re.sub(r"^!when .*\n|^!end\n", "", body, flags=re.M)
        lines, i, new = body.strip().split("\n"), 0, []
        while i < len(lines):
            ln = lines[i]
            if m := re.match(r"!screen (\S+) \| (.*)", ln):
                shutil.copy(SITE / f"src/manual/img/{m[1]}.png", IMG / f"{m[1]}.png")
                new += ["", f"![{m[2]}](img/ww/{m[1]}.png)", ""]
                while i + 1 < len(lines) and (p := re.match(r"\d+,\d+ (.*)", lines[i + 1])):
                    new.append("- " + p[1])
                    i += 1
                new.append("")
            elif m := re.match(r"!photo (\S+) \| (.*)", ln):
                shutil.copy(SITE / f"src/img/{m[1]}.jpg", IMG / f"{m[1]}.jpg")
                new += ["", f"![{m[2]}](img/ww/{m[1]}.jpg)", ""]
            elif m := re.match(r"!(draw|keys) (\S+)", ln):
                new += ["", picture(m[1], m[2]), ""]
            elif m := re.match(r"## (.*?)(?: \{([\w-]+)\})?$", ln):
                new.append(f"### {m[1]}" + (f" {{#{m[2]}}}" if m[2] else ""))
                new.append("")
            elif ln.startswith("### "):
                new += [f"**{ln[4:]}**", ""]
            else:
                new.append(ln)
            i += 1
        body = re.sub(r"\n{3,}", "\n\n", "\n".join(keys(x) for x in new))
        if cid == "find":
            body = "\n".join(x for x in body.split("\n") if "Play this FM-1" not in x).replace(" If you've never played ReBorn-1 before, start with [the quick guide](./).", "")
        if cid == "settings":                        # what only this manual says
            body += "\n\n" + (SRC / "docs" / "MORE.md").read_text(encoding="utf-8").strip()
        out.append((title, body))
    out += [(t, chapters[t]) for t in KEEP[1:]]
    number = {t: i for i, (t, _) in enumerate(out, 1)}
    text = head + "## Contents\n\n" + "\n".join(f"{i}. {t}" for t, i in number.items()) + "\n\n---\n\n" + \
        "\n\n---\n\n".join(f"## {i}. {t}\n\n{b.strip()}" for i, (t, b) in enumerate(out, 1)) + "\n"

    def link(m):
        to = ids.get(m[1], m[1])
        return "](#" + re.sub(r"s\{(.*)\}", lambda k: f"s{number[k[1]]}", to) + ")"
    text = re.sub(r"\]\(#([\w-]+)\)", link, text)
    text = text.replace("](../play/)", "](https://reborn.greencross.art/play/)")     # (a page of the website, not a file beside this one)
    text = text.replace("](../feedback/)", "](https://reborn.greencross.art/feedback/)")
    text = text.replace("](../control/)", "](https://reborn.greencross.art/control/)")
    text = text.replace("This website wears", "The website wears")
    if left := re.findall(r"^!.{0,30}|\[[A-Z]\d+\]", re.sub(r"^!\[", "", text, flags=re.M), flags=re.M):
        raise SystemExit(f"not turned into Markdown: {left[:5]}")
    DOC.write_text(text, encoding="utf-8")
    print(f"docs/MANUAL.md: {len(text)} bytes, {len(list(IMG.iterdir()))} pictures")


if __name__ == "__main__":
    main()
