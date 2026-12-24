#!/bin/sh
# Firmware 6.11 and newer refuses system libraries that ask for an executable stack (libinkview.so)
# in other than PocketBook's own applications; allow them, then start the program.
export GLIBC_TUNABLES="${GLIBC_TUNABLES}${GLIBC_TUNABLES:+:}glibc.rtld.execstack=2"
exec /mnt/ext1/applications/brogue/brogue --test-load
