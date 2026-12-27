#!/bin/sh
# Plays the route in the simulator and puts the page's files (index.html, guide.json, sheets/) in OUT: publish those as the artifact.
#   tests/guide/build_page.sh OUT
set -e
here=$(cd "$(dirname "$0")" && pwd); out=$1; tmp=$(mktemp -d)
python3 "$here/run.py" "$tmp"
mkdir -p "$out/sheets"
cp "$tmp"/[0-9]*.png "$out/sheets/"; cp "$here/page/index.html" "$out/"
python3 -c 'import json,sys; g=json.load(open(sys.argv[1])); open(sys.argv[2],"w").write("[\n"+",\n".join(map(json.dumps,g))+"\n]\n")' "$tmp/guide.json" "$out/guide.json"
rm -r "$tmp"
