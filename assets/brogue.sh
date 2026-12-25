#!/bin/sh
# One package for every reader: starts the program built for the libraries this one has. RK3566 has hard-float ones, the
# older chips soft-float ones. A program whose libraries do not load cannot even answer --check.
D=/mnt/ext1/applications/brogue
if [ -e /lib/ld-linux-armhf.so.3 ] && "$D/brogue-rk3566" --check 2>/dev/null; then
  exec "$D/brogue-rk3566" "$@"
fi
exec "$D/brogue-allwinner" "$@"
