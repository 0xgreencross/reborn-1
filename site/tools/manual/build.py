#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The two manual pages, src/manual/index.html (the quick guide) and full.html, from quick.md and full.md beside this file:

  node site/tools/manual/shots.mjs && python3 site/tools/manual/build.py

The text is Markdown (headings, paragraphs, lists, tables, > notes, links, **bold**) with these additions:
  [HOME] [K1] [W5] [B7]       a button, a knob, a white or a black key, drawn as on the FM-1
  # Title | id | colour       a chapter, with its faceplate's colour (a class of manual.css)
  ## Title {id}               a section; {id} only where something links to it
  !screen NAME | alt          a screen of shots.json, beside the section; lines "x,y text" after it number points on it
  !draw NAME, !keys NAME      a drawing of draw.py, across the page
  !step SCREEN | alt | presses     a step of the quick guide: its screen, and what "Show me" does (steps.js)
  !press b1,w1,w5             the keys to press, lit
  !when TEXT ... !end         only if the firmware's screens (open/firmware/src/app/ui.c) have this text: words for a feature that is on its way"""
import json
import re
from html import escape
from pathlib import Path

import draw

HERE = Path(__file__).resolve().parent
OUT = HERE.parents[1] / "src" / "manual"
VERSION = re.search(r'#define X0X_VERSION "BETA ([\d.]+)', (HERE.parents[2] / "open/firmware/src/app/x0x.h").read_text())
# the films that are ready (../films.py); one that shows something newer than this firmware waits
FILMS = [f for f in json.loads((HERE / "films.json").read_text()) if not VERSION or f["since"] <= float(VERSION[1])]
BUTTONS = "FX SEL ENV LFO EDIT GLO HOME SAVE ARP SEQ PLAY REC OCT- OCT+".split()
KNOBS = "MASTER SELECT PRESETS ALGORITHM".split()


def chip(m):
    n = m[1]
    if n in BUTTONS:
        return f'<kbd class="b">{n}</kbd>'
    if n in KNOBS:
        return f'<kbd class="k">{n}</kbd>'
    if n[0] == "K":
        return f'<kbd class="k">KNOB {n[1:]}</kbd>'
    return f'<kbd class="{n[0].lower()}k"><span class="sr">{"white" if n[0] == "W" else "black"} key </span>{n[1:]}</kbd>'


CHIP = re.compile(r"\[((?:" + "|".join(re.escape(b) for b in BUTTONS + KNOBS) + r"|K[1-4]|[WB]\d+))\](?!\()")


def inline(s):
    s = escape(s, quote=False)
    s = re.sub(r"`([^`]+)`", r"<code>\1</code>", s)
    s = CHIP.sub(chip, s)
    s = re.sub(r"\[([^\]]+)\]\(([^)]+)\)", r'<a href="\2">\1</a>', s)
    s = re.sub(r"\*\*([^*]+)\*\*", r"<b>\1</b>", s)
    s = re.sub(r"(?<=</kbd>)([.,;:)]+)", r"\1", s)
    return s.replace("FM-1", '<span class="nb">FM-1</span>').replace("ReBorn-1", '<span class="nb">ReBorn-1</span>')


def slug(s):
    return re.sub(r"[^a-z0-9]+", "-", CHIP.sub(r"\1", s).lower()).strip("-")


def screen(name, alt, points=()):
    if not (OUT / "img" / f"{name}.png").exists():
        raise SystemExit(f"no screen {name}")
    dots = "".join(f'<i style="left:{float(x) / 2.4:.1f}%;top:{float(y) / 2.4:.1f}%">{i}</i>' for i, (x, y, _) in enumerate(points, 1))
    key = f'<ol class="points">{"".join(f"<li>{inline(p)}</li>" for _, _, p in points)}</ol>' if points else ""
    return f'<figure class="shot{" big" if points else ""}"><div class="lcd"><div><img src="img/{name}.png" width="240" height="240" loading="lazy" alt="{escape(alt, True)}">{dots}</div></div>{key}</figure>'


def film(f, more=""):
    """a still that the page's script (films.js) turns into the film when it's pressed; without the script it's a link to the film"""
    return (f'<figure class="film"><a href="films/{f["slug"]}.mp4"><img src="films/{f["slug"]}.jpg" width="960" height="540" loading="lazy" alt=""><b><span class="sr">Watch: </span>{escape(f["title"])}</b> '
            f'<span>{f["seconds"] // 60}:{f["seconds"] % 60:02d}</span></a>{more}</figure>')


def convert(text):
    """-> (html of the chapters, [(id, title, colour, [(id, section)])])"""
    out, toc, lines, i = [], [], text.split("\n"), 0
    sec = None                                       # the open section: [heading html, its screens, its body]
    ids, placed = set(), []

    def new_id(s, given=None):
        a = given or slug(s)
        while a in ids:
            a += "-2"
        ids.add(a)
        return a

    def close():
        nonlocal sec
        if sec:
            head, figs, body, cls = sec
            films = [film(f) for f in FILMS if f["sec"][0] == (re.search(r'id="([\w-]+)"', head) or [0, 0])[1]]
            if films:
                placed.extend(films)
                body.append(f'<div class="films">{"".join(films)}</div>\n')
            inner = head + "".join(body)
            if figs:
                inner = f'<div class="words">{inner}</div><div class="figs">{"".join(figs)}</div>'
                cls += " with"
            out.append(f'<section class="sec{cls}">{inner}</section>\n')
        sec = None

    while i < len(lines):
        ln = lines[i]
        if not ln.strip() or ln.startswith("%%"):
            i += 1
            continue
        if ln.startswith("# "):
            close()
            if toc:
                out.append("</div></article>\n")
            title, cid, colour = (x.strip() for x in ln[2:].split("|"))
            ids.add(cid)
            toc.append((cid, title, colour, []))
            out.append(f'<article class="ch {colour}" id="{cid}"><header><h2>{inline(title)}</h2></header><div class="in">\n')
            sec = ["", [], [], " first"]
        elif ln.startswith("## "):
            close()
            m = re.match(r"## (.*?)(?: \{([\w-]+)\})?$", ln)
            sid = new_id(m[1], m[2])
            toc[-1][3].append((sid, m[1]))
            sec = [f'<h3 id="{sid}">{inline(m[1])}</h3>\n', [], [], ""]
        elif ln.startswith("### "):
            sec[2].append(f"<h4>{inline(ln[4:])}</h4>\n")
        elif ln.startswith("!screen "):
            name, alt = (x.strip() for x in ln[8:].split("|", 1))
            pts = []
            while i + 1 < len(lines) and (m := re.match(r"(\d+),(\d+) (.*)", lines[i + 1])):
                pts.append(m.groups())
                i += 1
            sec[2 if pts else 1].append(screen(name, alt, pts))
        elif ln.startswith("!photo "):
            name, alt = (x.strip() for x in ln[7:].split("|", 1))
            sec[2].append(f'<figure class="wide photo"><img src="../img/{name}.jpg" width="1280" height="800" loading="lazy" alt="{escape(alt, True)}"></figure>\n')
        elif ln.startswith(("!draw ", "!keys ")):
            kind, name = ln.split()
            sec[2].append(f'<figure class="wide" tabindex="0">{(draw.DIAGRAMS[name]() if kind == "!draw" else draw.keymap(name)) if name != "panel" else draw.panel("img/live.png")}</figure>\n')
        elif ln.startswith("|"):
            rows = []
            while i < len(lines) and lines[i].startswith("|"):
                rows.append([c.strip() for c in lines[i].strip().strip("|").split("|")])
                i += 1
            i -= 1
            head, body = rows[0], rows[2:]
            h = "".join(f'<th scope="col">{inline(c)}</th>' for c in head)
            b = "".join('<tr><th scope="row">' + inline(r[0]) + "</th>" + "".join(f"<td>{inline(c)}</td>" for c in r[1:]) + "</tr>\n" for r in body)
            if toc[-1][0] == "find":
                sec[2].append('<p class="seek" hidden><label for="seek">Search this table</label><input id="seek" type="search" autocomplete="off"></p>\n<p id="none" hidden>Nothing here matches. Try another word, or look in the contents.</p>\n')
            sec[2].append(f'<div class="table"><table><thead><tr>{h}</tr></thead><tbody>{b}</tbody></table></div>\n')
        elif re.match(r"(- |\d+\. )", ln):
            tag = "ul" if ln[0] == "-" else "ol"
            items = []
            while i < len(lines) and lines[i].strip():
                m = re.match(r"(?:- |\d+\. )(.*)", lines[i])
                if m:
                    items.append(m[1])
                else:
                    items[-1] += " " + lines[i].strip()
                i += 1
            sec[2].append(f"<{tag}>" + "".join(f"<li>{inline(x)}</li>" for x in items) + f"</{tag}>\n")
        else:
            note = ln.startswith("> ")
            para = []
            while i < len(lines) and lines[i].strip() and not lines[i].startswith(("#", "!", "|")):
                para.append(lines[i][2:] if note else lines[i])
                i += 1
            i -= 1
            sec[2].append(f'<p class="note-box">{inline(" ".join(para))}</p>\n' if note else f"<p>{inline(' '.join(para))}</p>\n")
        i += 1
    close()
    out.append("</div></article>\n")
    html = "".join(out)
    if len(placed) != (len(FILMS) if "arp-play" in ids else 0):
        raise SystemExit(f"{len(placed)} of {len(FILMS)} films have a section")
    for a in re.findall(r'href="#([\w-]+)"', html):
        if a not in ids:
            raise SystemExit(f"link to #{a}: there is no such section")
    return html, toc


def quick_steps(text):
    """quick.md's steps: blocks that begin with '!step colour | screen | alt | presses'"""
    out = []
    for n, block in enumerate(re.split(r"^!step ", text, flags=re.M)[1:], 1):
        head, title, *body = block.strip().split("\n")
        colour, name, alt, do = (x.strip() for x in head.split("|"))
        inner = ""
        for p in "\n".join(body).strip().split("\n\n"):
            if p.startswith("!press "):
                inner += f'<figure class="pressed">{draw.press(p[7:].split(","))}</figure>\n'
            else:
                inner += f"<p>{inline(p.replace(chr(10), ' '))}</p>\n"
        img = f'<img src="img/{name}.png" width="240" height="240" loading="lazy" alt="{escape(alt, True)}">'
        out.append(f'<section class="step {colour}" id="step-{n}" data-do="{escape(do, True)}"><div class="do">\n<h2><span>{n}</span>{inline(title.lstrip("# "))}</h2>\n'
                   f'<div class="how"><div class="words">{inner}<button class="go show" type="button" hidden><span>Show me</span></button></div>'
                   f'<figure class="lcd">{img}</figure></div>\n</div></section>\n')
    return "".join(out)


def source(name):
    ui = (HERE.parents[2] / "open/firmware/src/app/ui.c").read_text()

    def when(m):
        has = f'"{m[1]}"' in ui
        print(f"{name}: {m[1]} is {'in' if has else 'NOT in'} this firmware, so its text is {'in' if has else 'left out'}")
        return m[2] if has else ""
    return re.sub(r"^!when (.*)\n((?:.*\n)*?)!end\n", when, (HERE / name).read_text(), flags=re.M)


def page(name, template, **parts):
    html = (HERE / template).read_text()
    for k, v in parts.items():
        html = html.replace("{{" + k + "}}", v)
    left = re.findall(r"\{\{\w+\}\}", html)
    if left:
        raise SystemExit(f"{name}: {left}")
    (OUT / name).write_text(html)
    print(f"{name}: {len(html)} bytes")


def main():
    quick = source("quick.md")
    steps, rest = quick.split("\n%% after the steps\n")
    after, _ = convert(rest)
    page("index.html", "quick.html", steps=quick_steps(steps), after=after, panel=draw.panel("img/live.png"))
    body, toc = convert(source("full.md"))
    nav = "".join(f'<li class="{c}"><a href="#{a}">{escape(t)}</a><ul>' + "".join(f'<li><a href="#{b}">{CHIP.sub(chr(92) + "1", escape(s))}</a></li>' for b, s in subs) + "</ul></li>\n" for a, t, c, subs in toc)
    page("full.html", "full.html", body=body, contents=nav)
    chapters = ""
    for cid, title, colour, subs in toc:
        name, mine = dict(subs), [f for f in FILMS if f["sec"][0] in dict(subs)]
        if mine:
            chapters += f'<article class="ch {colour}" id="{cid}"><header><h2>{inline(title)}</h2></header><div class="in films">\n' + "\n".join(
                film(f, "<figcaption>Read: " + ", ".join(f'<a href="full.html#{x}">{inline(name.get(x) or next(n[x] for _, _, _, ss in toc if x in (n := dict(ss))))}</a>' for x in f["sec"]) + "</figcaption>") for f in mine) + "\n</div></article>\n"
    page("videos.html", "videos.html", body=chapters)


main()
