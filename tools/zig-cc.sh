#!/bin/sh
# The compiler for cmake/rk3566.cmake: clang and glibc of Zig (pip install ziglang==0.15.2). It links against the version
# of glibc that is asked for; a common cross compiler would need the newest one, which a reader does not have.
exec python3 -m ziglang cc -target arm-linux-gnueabihf.2.23 -mcpu=cortex_a55 "$@"
