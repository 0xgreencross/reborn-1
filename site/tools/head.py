#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""What search engines and social networks read of each page, written into the pages, and sitemap.xml, robots.txt and the
web app manifest. The one place for titles, descriptions and cards:

  python3 tools/head.py          (then tools/manual/build.py; the pictures come from tools/cards.mjs)

Each page has the block between its viewport and its stylesheets; run again, it's replaced."""
import json
import re
from datetime import date
from html import escape
from pathlib import Path

SITE, SRC = Path(__file__).resolve().parents[1], Path(__file__).resolve().parents[1] / "src"
HOME = "https://reborn.greencross.art/"
NAME = "ReBorn-1"
FILMS = """# films for Instagram's servers, which must be let in: only the search engines stay out
User-agent: Googlebot
User-agent: Googlebot-Video
User-agent: Bingbot
User-agent: DuckDuckBot
User-agent: YandexBot
User-agent: Baiduspider
User-agent: Applebot
Disallow: /film/

"""
# page: its address, title, description, card, what the card shows, the title on the card's link if shorter
PAGES = {
    "src/index.html": ("", "ReBorn-1: groovebox firmware for the M-VAVE FM-1",
        "Free firmware that turns the M-VAVE FM-1 into a groovebox: 909 and 808 drums, two 303 bass lines and a USB channel for each. Play it in your browser.",
        "reborn-1", "The FM-1 running ReBorn-1, under the name in large pixel letters"),
    "src/play/index.html": ("play/", "Play ReBorn-1 online: 909, 808 and two 303s in your browser",
        "Make a groove without an FM-1. Two drum machines and two acid bass lines, with every step, sound and effect on one page. Works on phones, tablets and computers.",
        "play", "The word PLAY, one letter in each of ReBorn-1's four skins, over four screens of the FM-1"),
    "tools/manual/quick.html": ("manual/", "ReBorn-1 quick guide: your first song in ten steps",
        "Your first beat, bass line and song on ReBorn-1 in ten steps, with a working FM-1 in the page that shows you each one.",
        "guide", "Ten steps to a song, beside the FM-1's step screen"),
    "tools/manual/full.html": ("manual/full.html", "ReBorn-1 manual: every button, screen and effect",
        "The full ReBorn-1 manual: every button, screen, effect and setting of the groovebox firmware for the M-VAVE FM-1.",
        "manual", "The manual, beside the back of ReBorn-1's rack with its cables"),
    "tools/manual/videos.html": ("manual/videos.html", "ReBorn-1 videos: learn the groovebox by watching",
        "Short videos that show ReBorn-1 on the M-VAVE FM-1 button by button: beats, bass lines, arpeggios, songs, effects and settings, a minute or less each.",
        "watch", "A still of a ReBorn-1 video, with the FM-1 and its screen side by side"),
    "../open/web/rack/index.html": ("control/", "Control your FM-1 from a phone, tablet or computer",
        "ReBorn-1 on one big screen: the mixer, both 303s, 909, 808, effects, song and punch-ins. Connects to your FM-1 by Bluetooth or USB from the browser.",
        "control", "The control page's mixer with a strip for each part, under the words ALL OF IT IN REACH"),
    "src/versions/index.html": ("versions/", "ReBorn-1 version history: what changed in each beta",
        "Every public beta of ReBorn-1, the groovebox firmware for the M-VAVE FM-1: what is new, what was fixed, and when it came out.",
        "reborn-1", "The FM-1 running ReBorn-1, under the name in large pixel letters"),
    "src/install/index.html": ("install/", "Install ReBorn-1", None, "reborn-1", "The FM-1 running ReBorn-1, under the name in large pixel letters"),
    "src/feedback/index.html": ("feedback/", "Feedback on ReBorn-1", None, "reborn-1", "The FM-1 running ReBorn-1, under the name in large pixel letters"),
    "src/unsubscribe/index.html": ("unsubscribe/", "Emails from ReBorn-1", None, "reborn-1", "The FM-1 running ReBorn-1, under the name in large pixel letters"),
}
ORG = {"@type": "Organization", "name": NAME, "url": HOME, "logo": HOME + "icon-512.png"}


def about(at, title, says, card):
    """the page for machines (schema.org)"""
    page = {"url": HOME + at, "name": title, "description": says, "image": f"{HOME}social/{card}.jpg", "inLanguage": "en"}
    if at == "":
        return [{"@type": "WebSite", "name": NAME, "alternateName": ["ReBorn 1", "ReBorn-1 firmware"], "url": HOME, "inLanguage": "en", "publisher": ORG},
                {"@type": "SoftwareApplication", "name": NAME, "url": HOME, "description": says, "image": f"{HOME}social/{card}.jpg",
                 "applicationCategory": "MultimediaApplication", "operatingSystem": "M-VAVE FM-1", "isAccessibleForFree": True,
                 "license": "https://www.gnu.org/licenses/gpl-3.0.html", "offers": {"@type": "Offer", "price": "0", "priceCurrency": "USD"}}]
    trail = [("ReBorn-1", "")] + ([("Quick guide", "manual/")] if at in ("manual/full.html", "manual/videos.html") else []) + [({"play/": "Play online", "control/": "Control page", "manual/": "Quick guide", "versions/": "Version history", "manual/videos.html": "Videos"}.get(at, "Manual"), at)]
    crumbs = {"@type": "BreadcrumbList", "itemListElement": [{"@type": "ListItem", "position": i, "name": n, "item": HOME + a} for i, (n, a) in enumerate(trail, 1)]}
    if at == "play/":
        return [{"@type": "WebApplication", **page, "applicationCategory": "MultimediaApplication", "operatingSystem": "Any", "browserRequirements": "Needs JavaScript and WebAssembly",
                 "isAccessibleForFree": True, "offers": {"@type": "Offer", "price": "0", "priceCurrency": "USD"}}, crumbs]
    if at == "control/":
        return [{"@type": "WebApplication", **page, "applicationCategory": "MultimediaApplication", "operatingSystem": "Any", "browserRequirements": "Needs Web Bluetooth or Web MIDI, and an FM-1 with ReBorn-1",
                 "isAccessibleForFree": True, "offers": {"@type": "Offer", "price": "0", "priceCurrency": "USD"}}, crumbs]
    return [{"@type": "TechArticle", "headline": title, **page, "publisher": ORG}, crumbs]


for f, (at, title, says, card, alt) in PAGES.items():
    up = "../" if at else ""
    e = lambda s: escape(s, True)
    lines = ["<!-- head.py -->", f"<title>{e(title)}</title>"]
    lines.append(f'<meta name="description" content="{e(says)}">' if says else '<meta name="robots" content="noindex">')
    lines += [f'<link rel="canonical" href="{HOME}{at}">',
              f'<link rel="icon" href="{up}favicon.ico" sizes="48x48">', f'<link rel="icon" href="{up}icon.svg" type="image/svg+xml">',
              f'<link rel="apple-touch-icon" href="{up}apple-touch-icon.png">', f'<link rel="manifest" href="{up}site.webmanifest">',
              '<meta name="theme-color" content="#bfc4cc">',
              '<meta property="og:type" content="website">', f'<meta property="og:site_name" content="{NAME}">', f'<meta property="og:url" content="{HOME}{at}">',
              f'<meta property="og:title" content="{e(title)}">',
              f'<meta property="og:description" content="{e(says or "Free firmware that turns the M-VAVE FM-1 into a groovebox.")}">',
              f'<meta property="og:image" content="{HOME}social/{card}.jpg">', '<meta property="og:image:type" content="image/jpeg">',
              '<meta property="og:image:width" content="1200">', '<meta property="og:image:height" content="630">',
              f'<meta property="og:image:alt" content="{e(alt)}">', '<meta name="twitter:card" content="summary_large_image">']
    if says:
        lines.append('<script type="application/ld+json">' + json.dumps({"@context": "https://schema.org", "@graph": about(at, title, says, card)}, ensure_ascii=False).replace("<", "\\u003c") + "</script>")
    lines.append("<!-- /head.py -->")
    p, block = SITE / f, "\n".join(lines) + "\n"
    s = p.read_text(encoding="utf-8")
    if "<!-- head.py -->" in s:
        s = re.sub(r"<!-- head\.py -->.*?<!-- /head\.py -->\n", lambda m: block, s, flags=re.S)
    else:
        s = re.sub(r'<title>.*?</title>\n|<meta name="description".*?>\n|<meta name="robots".*?>\n|<link rel="icon".*?>\n', "", s)
        s, n = re.subn(r'(<meta name="viewport"[^>]*>\n)', lambda m: m[1] + block, s, count=1)
        if n != 1:
            raise SystemExit(f"{f}: no place for it")
    p.write_text(s, encoding="utf-8")
    if says and not (30 <= len(title) <= 65 and 100 <= len(says) <= 160):
        print(f"{f}: title {len(title)}, description {len(says)} letters: a search result cuts at about 60 and 155")

urls = "".join(f"  <url><loc>{HOME}{at}</loc><lastmod>{date.today()}</lastmod></url>\n" for at, _, says, _, _ in PAGES.values() if says)
(SRC / "sitemap.xml").write_text(f'<?xml version="1.0" encoding="UTF-8"?>\n<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">\n{urls}</urlset>\n')
(SRC / "robots.txt").write_text(FILMS + f"User-agent: *\nAllow: /\n\nSitemap: {HOME}sitemap.xml\n")
(SRC / "site.webmanifest").write_text(json.dumps({
    "name": "ReBorn-1", "short_name": "ReBorn-1", "description": PAGES["src/play/index.html"][2], "id": "/play/", "start_url": "/play/", "scope": "/",
    "display": "standalone", "background_color": "#15171a", "theme_color": "#15171a",
    "icons": [{"src": "/icon-192.png", "sizes": "192x192", "type": "image/png"}, {"src": "/icon-512.png", "sizes": "512x512", "type": "image/png"},
              {"src": "/icon-maskable-512.png", "sizes": "512x512", "type": "image/png", "purpose": "maskable"}]}, indent=1) + "\n")
