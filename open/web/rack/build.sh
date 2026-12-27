#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The rack page as one file to put online: web/rack/build.sh -> build/rack/index.html (and _headers, for the host).
# Web Bluetooth and Web MIDI need https, and the page must not sit in another page's frame.
set -e
cd "$(dirname "$0")/../.."
mkdir -p build/rack
python3 - <<'P'
import base64, re
d = 'web/rack/'
css = re.sub(r'url\(\.\./\.\./(assets/fonts/[^)]+)\)', lambda m: 'url(data:font/ttf;base64,%s)' % base64.b64encode(open(m[1], 'rb').read()).decode(), open(d + 'rack.css').read())
html = open(d + 'index.html').read()
html = html.replace('<link rel="stylesheet" href="rack.css">', '<style>\n' + css + '</style>').replace('<script src="rack.js"></script>', '<script>\n' + open(d + 'rack.js').read() + '</script>')
assert 'rack.css"' not in html and 'src="rack.js' not in html and '../../assets' not in html
open('build/rack/index.html', 'w').write(html)
open('build/rack/_headers', 'w').write('/*\n  X-Robots-Tag: noindex\n  Permissions-Policy: bluetooth=(self), midi=(self)\n  X-Frame-Options: DENY\n  Cache-Control: no-cache\n')
P
echo "rack: build/rack ($(wc -c < build/rack/index.html) B)"
