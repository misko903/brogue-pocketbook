# Brogue for PocketBook

An unofficial port of [Brogue: Community Edition](https://github.com/tmewett/BrogueCE) 1.16 to PocketBook
e-readers with firmware 6.x. Tested on the Verse Pro (PB634).

**Install:** unpack the zip to the root of the reader. Applications then has `brogue` and `brogue-test`
(loads a long sample game and measures it). Log: `system/brogue.log`. Saved games: `system/brogue/`.

**Control:** tap a place to walk there or a monster to attack it, hold a finger to see what is there.
Explore, Rest, Search, Stairs (walks to the way down), Pack, Throw, Map and Menu are on the bar. Page buttons
switch between the close view and the whole level, Back closes a window, Home saves and quits.
Everything with a rounded frame is a button. A short guide opens in the first new game; later it is in Menu > How to play.

**Dangers without colours:** lava is black with white waves, fire black with a white flame, a chasm dark with
light dots, a known trap has a black frame and gas is hatched.

**Languages:** English, Czech, French, German, Slovak and Spanish. The first start follows the language of the reader; Menu > Language lists them all.
Another language is one text file, see `docs/translating.md`.

**Updates:** Menu > Check for updates looks at the releases on GitHub (only then, never by itself), downloads
the package over HTTPS and compares its SHA-256 with the one stated by GitHub. When the new program does not
start, the launcher returns the previous one at the next start. The saved game stays.

**Build:** `git clone --recursive`, then `cmake -B build && cmake --build build && ctest --test-dir build`.
The reader build is in `.github/workflows/build.yml`.

Brogue is by Brian Walker, Brogue CE by its maintainers and contributors. License: AGPL-3.0 (`LICENSE`).
Font: DejaVu Sans Mono (`assets/DejaVu-LICENSE.txt`). Font rendering: stb_truetype (public domain). Zip: miniz (MIT).
Certificates: Mozilla's list from curl.se (MPL-2.0).
