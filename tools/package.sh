#!/bin/sh
# Packs build-arm/brogue into brogue-pocketbook.zip; unpack it to the root of the reader.
set -e
rm -rf dist brogue-pocketbook.zip
mkdir -p dist/applications/brogue
cp -r assets/lang dist/applications/brogue/
cp assets/brogue.app dist/applications/
cp build-arm/brogue assets/*.ttf assets/cacert.pem assets/DejaVu-LICENSE.txt assets/MDI-LICENSE.txt assets/icon*.bmp LICENSE README.md dist/applications/brogue/
chmod 755 dist/applications/*.app dist/applications/brogue/brogue
(cd dist && zip -qr ../brogue-pocketbook.zip applications)
