#!/bin/sh
# Packs the programs for both kinds of readers, build-arm and build-rk3566, into brogue-pocketbook.zip;
# unpack it to the root of the reader.
set -e
rm -rf dist brogue-pocketbook.zip
mkdir -p dist/applications/brogue
cp -r assets/lang dist/applications/brogue/
cp assets/brogue.app dist/applications/
cp assets/brogue.sh dist/applications/brogue/brogue
cp build-arm/brogue-allwinner build-rk3566/brogue-rk3566 assets/*.ttf assets/cacert.pem assets/DejaVu-LICENSE assets/icon*.bmp assets/ICON-LICENSE LICENSE README.md dist/applications/brogue/
# The reader shows files with these endings among the books, wherever they are.
books=$(find dist -type f | grep -iE '\.(txt|pdf|epub|fb2|html?|rtf|docx?|djvu?|chm|mobi|prc|azw3?|acsm|tcr|cb[rz]|zip|tar|lua)$' || true)
if [ -n "$books" ]; then echo "These files would be shown among the books:" "$books" >&2; exit 1; fi
chmod 755 dist/applications/*.app dist/applications/brogue/brogue*
(cd dist && zip -qr ../brogue-pocketbook.zip applications)
