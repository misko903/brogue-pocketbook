# Brogue for PocketBook (probe)

An unofficial port of [Brogue: Community Edition](https://github.com/tmewett/BrogueCE) 1.16 to PocketBook
e-readers with firmware 6.x. This is a first probe for the Verse Pro, not a finished game.

**Install:** unpack the zip to the root of the reader. Applications then has `brogue` and `brogue-test`
(loads a long sample game and measures it). Log: `system/brogue.log`. Saved games: `system/brogue/`.

**Control:** tap a place to walk there or a monster to attack it, hold a finger to see what is there.
Explore, Rest, Search, Stairs (walks to the way down), Pack, Throw, Map and Menu are on the bar. Page buttons
switch between the close view and the whole level, Back closes a window, Home saves and quits.

**Dangers without colours:** lava is black with white waves, fire black with a white flame, a chasm dark with
light dots, a known trap has a black frame and gas is hatched.

**Build:** `git clone --recursive`, then `cmake -B build && cmake --build build && ctest --test-dir build`.
The reader build is in `.github/workflows/build.yml`.

Brogue is by Brian Walker, Brogue CE by its maintainers and contributors. License: AGPL-3.0 (`LICENSE`).
Font: DejaVu Sans Mono (`assets/DejaVu-LICENSE.txt`). Font rendering: stb_truetype (public domain).
