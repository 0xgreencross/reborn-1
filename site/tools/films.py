#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The tutorial films for the manual, made small for the web:

  python3 tools/films.py TUTORIALS_JSON WIDE_FOLDER OUT [SLUG ...]

TUTORIALS_JSON is the video team's list (video-room/films/tutorials.json), WIDE_FOLDER has tutorial-SLUG-wide.mp4. Every film
named (or every one that is there) becomes OUT/SLUG.mp4 and its still OUT/SLUG.jpg, and its line goes into tools/manual/films.json,
from which tools/manual/build.py puts it into its section and onto the page that lists them all. A film whose original
hasn't changed is left alone. The films are too big for the repository: OUT is outside it, and build.sh takes them from there ($FILMS)."""
import hashlib
import json
import re
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
LIST = HERE / "manual" / "films.json"
team, wide, out, only = json.loads(Path(sys.argv[1]).read_text()), Path(sys.argv[2]), Path(sys.argv[3]), sys.argv[4:]
out.mkdir(parents=True, exist_ok=True)
have = {f["slug"]: f for f in json.loads(LIST.read_text())} if LIST.exists() else {}
ids = set(re.findall(r'id="([\w-]+)"', (HERE.parent / "src/manual/full.html").read_text()))
slug = lambda t: re.sub(r"[^a-z0-9]+", "-", t.lower().replace("'", "")).strip("-")
run = lambda *a: subprocess.run(a, check=True, capture_output=True, text=True).stdout
for t in team:
    s = t.get("slug") or slug(t["title"])
    if gone := [x for x in t["sec"] if x not in ids]:
        print(f"{t['n']} {t['title']}: the manual has no section {', '.join(gone)}")
    src = wide / f"tutorial-{s}-wide.mp4"
    if (only and s not in only) or not src.exists():
        continue
    sha = hashlib.sha256(src.read_bytes()).hexdigest()
    mp4, jpg = out / f"{s}.mp4", out / f"{s}.jpg"
    if have.get(s, {}).get("from") != sha or not mp4.exists() or not jpg.exists():
        run("ffmpeg", "-v", "error", "-y", "-i", str(src), "-vf", "scale=-2:1080", "-c:v", "libx264", "-preset", "slow", "-crf", "28", "-pix_fmt", "yuv420p",
            "-c:a", "aac", "-b:a", "128k", "-movflags", "+faststart", "-map_metadata", "-1", str(mp4))
        run("ffmpeg", "-v", "error", "-y", "-ss", "2", "-i", str(src), "-frames:v", "1", "-vf", "scale=960:540:flags=lanczos", "-q:v", "4", str(jpg))
    v = json.loads(run("ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries", "stream=width,height:format=duration", "-of", "json", str(mp4)))
    if (v["streams"][0]["width"], v["streams"][0]["height"]) != (1920, 1080):
        raise SystemExit(f"{src}: not 16:9")
    have[s] = {"slug": s, "n": t["n"], "title": t["title"], "sec": [x for x in t["sec"] if x in ids], "seconds": round(float(v["format"]["duration"])),
               "since": int(t["flag"]) if t.get("flag", "").isdigit() else 0, "from": sha}
    print(f"{s}: {mp4.stat().st_size / 1e6:.1f} MB, still {jpg.stat().st_size >> 10} KB, {have[s]['seconds']} s")
LIST.write_text(json.dumps(sorted(have.values(), key=lambda f: f["n"]), indent=1, ensure_ascii=False) + "\n")
print(len(have), "films,", f"{sum(p.stat().st_size for p in out.iterdir()) / 1e6:.0f} MB")
