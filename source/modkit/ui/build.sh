#!/bin/sh
# Builds the window's files into ../app/ui
set -e
cd "$(dirname "$0")"
rm -rf ../app/ui; mkdir -p ../app/ui
npx esbuild src/app.js --bundle --minify --target=chrome123 --legal-comments=eof --outfile=../app/ui/app.js --log-level=warning
cp index.html app.css icon.png licenses.txt ../app/ui/
cp node_modules/@fontsource-variable/overpass/files/overpass-latin-wght-normal.woff2 ../app/ui/overpass.woff2
cp node_modules/@fontsource-variable/overpass-mono/files/overpass-mono-latin-wght-normal.woff2 ../app/ui/overpass-mono.woff2
