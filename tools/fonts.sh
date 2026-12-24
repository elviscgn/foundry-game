#!/bin/sh
# Gets the game's two fonts from Fontshare. They are free to use, but their licence does not let us pass the files on:
# https://www.fontshare.com/licenses/itf-ffl
set -e
cd "$(dirname "$0")/../assets/fonts"
echo "Getting the fonts from fontshare.com (ITF Free Font License)"
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
curl -fsSL -o "$T/clash.zip" https://api.fontshare.com/v2/fonts/download/clash-display
unzip -qjo "$T/clash.zip" '*/TTF/ClashDisplay-Variable.ttf' -d "$T"
curl -fsSLg -o "$T/switzer.css" 'https://api.fontshare.com/v2/css?f[]=switzer@500,600'
for w in 500 600; do
    url=$(awk -v w="$w;" '/url\(/ && /woff2/ { u = $0 } /font-weight/ && $2 == w { print u }' "$T/switzer.css" | sed "s/.*url('\([^']*woff2\)').*/\1/")
    curl -fsSL -o "$T/switzer-$w.woff2" "https:$url"
done
mv "$T/ClashDisplay-Variable.ttf" "$T/switzer-500.woff2" "$T/switzer-600.woff2" .
