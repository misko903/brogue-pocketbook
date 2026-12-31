#!/bin/sh
# Packs the programs for both kinds of readers, build-arm and build-rk3566, into brogue-pocketbook.zip;
# unpack it to the root of the reader.
set -e
rm -rf dist brogue-pocketbook.zip
mkdir -p dist/applications/brogue
cp -r assets/lang dist/applications/brogue/
cp assets/brogue.app dist/applications/
cp assets/brogue.sh dist/applications/brogue/brogue
cp build-arm/brogue-allwinner build-rk3566/brogue-rk3566 assets/*.ttf assets/cacert.pem assets/DejaVu-LICENSE assets/icon*.bmp assets/ICON-LICENSE LICENSE dist/applications/brogue/
cp README.md dist/applications/brogue/README
# The reader shows every file of a known kind as a book, wherever it is; .txt and .md are such kinds.
if find dist -type f | grep -iE '\.(txt|md|pdf|epub|fb2|html?|xhtml|rtf|docx?|djvu?|chm|tcr|mobi|prc|azw3?|zip|cb[rzt]|acsm|mp3|ogg|m4[ab])$'; then
    echo 'these would be shown as books' >&2
    exit 1
fi
chmod 755 dist/applications/*.app dist/applications/brogue/brogue*
(cd dist && zip -qr ../brogue-pocketbook.zip applications)
