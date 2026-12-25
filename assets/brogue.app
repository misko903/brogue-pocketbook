#!/bin/sh
# Firmware 6.11 and newer refuses system libraries that ask for an executable stack (libinkview.so)
# in other than PocketBook's own applications; allow them, then start the program.
D=/mnt/ext1/applications/brogue
# After an update *.old are the previous programs. All of them come back when a new one is missing or did not
# confirm its first start (it then deletes update.pending, see src/update.h).
back=
for f in brogue brogue-allwinner brogue-rk3566; do
  if [ -f "$D/$f.old" ] && [ ! -f "$D/$f" ]; then back=1; fi
done
if [ -z "$back" ] && [ -f "$D/brogue.old" ] && [ -f "$D/update.pending" ]; then
  if [ -f "$D/update.tried" ]; then back=1; else : > "$D/update.tried"; fi
fi
if [ -n "$back" ]; then
  for f in brogue-allwinner brogue-rk3566 brogue; do
    if [ -f "$D/$f.old" ]; then mv -f "$D/$f.old" "$D/$f"; fi
  done
  rm -f "$D/update.pending" "$D/update.tried"
fi
export GLIBC_TUNABLES="${GLIBC_TUNABLES}${GLIBC_TUNABLES:+:}glibc.rtld.execstack=2"
exec "$D/brogue"
