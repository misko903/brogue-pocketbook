#!/bin/sh
# Firmware 6.11 and newer refuses system libraries that ask for an executable stack (libinkview.so)
# in other than PocketBook's own applications; allow them, then start the program.
D=/mnt/ext1/applications/brogue
# After an update brogue.old is the previous program. It comes back when the new one is missing or did not
# confirm its first start (it then deletes update.pending, see src/update.h).
if [ -f "$D/brogue.old" ]; then
  if [ ! -f "$D/brogue" ]; then
    mv "$D/brogue.old" "$D/brogue"
  elif [ -f "$D/update.pending" ]; then
    if [ -f "$D/update.tried" ]; then
      mv -f "$D/brogue.old" "$D/brogue"
      rm -f "$D/update.pending" "$D/update.tried"
    else
      : > "$D/update.tried"
    fi
  fi
fi
export GLIBC_TUNABLES="${GLIBC_TUNABLES}${GLIBC_TUNABLES:+:}glibc.rtld.execstack=2"
exec "$D/brogue"
