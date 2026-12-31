# Brogue for PocketBook

A roguelike for your e-reader: walk down 26 floors of a dungeon that is different every time, take the Amulet of
Yendor and bring it back to daylight. You have one life, so think before you tap.

This is an unofficial port of [Brogue: Community Edition](https://github.com/tmewett/BrogueCE) 1.16 to PocketBook
readers. The game is complete; the screen and the controls were made anew for touch and electronic paper. It needs
no account and shows no advertisements.

| | | |
|:-:|:-:|:-:|
| <img src="docs/screenshots/play.png" width="260" alt="A cave with a lake, a chasm and a sleeping kobold"> | <img src="docs/screenshots/level.png" width="260" alt="The map of the whole level"> | <img src="docs/screenshots/pack.png" width="260" alt="The list of carried items"> |
| Playing | The whole level | The pack |
| <img src="docs/screenshots/item.png" width="260" alt="The description of a dagger with buttons"> | <img src="docs/screenshots/guide.png" width="260" alt="A short guide for new players"> | <img src="docs/screenshots/languages.png" width="260" alt="The list of languages"> |
| What an item does | A guide for beginners | Six languages |

## What it offers

- **Made for paper.** Large type, high contrast, no animations. Lava, fire, chasms, traps and gas have their own
  patterns, so you can tell them apart without colours.
- **Made for fingers.** Everything with a rounded frame is a button.
- **Six languages.** English, Czech, French, German, Slovak and Spanish. The first start follows the language of the
  reader.
- **You can stop at any time.** Closing the game saves it, and it opens where you left.
- **Easy to install and update.** From the reader itself with [Market](https://github.com/misko903/pocketbook-market), or by cable.

## Installation

You need a PocketBook with firmware 6.x. One package fits all: it holds a program for readers with an Allwinner
processor and one for readers with the RK3566 (InkPad One, Verta, PocketBook Q), and picks the right one at the start.
The game is tested on the Verse Pro (PB634). The program for the RK3566 has only been run in an emulator, never on a
real reader. If you try another model, please [tell how it went](https://github.com/misko903/brogue-pocketbook/issues).

### With Market, straight from the reader

[Market](https://github.com/misko903/pocketbook-market) is a free, open-source and unofficial catalogue of
applications for PocketBook readers, by the author of this port. Once it is on the reader, no cable is needed:

1. Install Market as described in [its repository](https://github.com/misko903/pocketbook-market).
2. Connect the reader to Wi-Fi, open Market and choose Brogue.
3. Install and start it from there.

Market downloads the same package as below from this repository and installs it only when its size and SHA-256 agree
with the signed catalogue.

### By cable

1. Download `brogue-pocketbook.zip` from the [latest release](https://github.com/misko903/brogue-pocketbook/releases/latest).
2. Connect the reader by USB and unpack the zip to its root, so that the folder `applications` joins the one there.
3. Disconnect the reader and open `brogue` in Applications.

## Updating

Your saved game stays in all three cases.

| Way | How |
|---|---|
| From the game | **Menu > Check for updates**. It looks at the releases on GitHub only when you ask, and compares the SHA-256 of the package with the one stated by GitHub. If the new program does not start, the previous one returns at the next start. |
| From Market | Market offers the new version as soon as it is in its catalogue, which may be a little later than here. |
| By cable | Unpack the new zip over the old files, as in the installation. |

## Controls

| To do this | Do that |
|---|---|
| Walk | Tap a place |
| Attack | Tap a monster |
| Learn what something is | Hold a finger on it |
| See what all the signs on the map mean | **Menu > What the signs mean** |
| Explore the level and pick up items | **Explore** |
| Go to the way down | **Stairs** |
| Use, equip, drop or throw an item | **Pack**, then tap the item |
| Switch between the close view and the whole level | **Map** |
| Recover from wounds | **Menu > Rest until better** |
| Close a window | **Close** or the Back button |
| Save and quit | **Menu > Save and exit** or the Home button |

The keys of the reader work too:

| Key | On the map | In a window |
|---|---|---|
| Next page | Explore | Next page, or next item in the pack |
| Previous page | The whole level and back | Previous page or item |
| Menu | Opens the menu | Closes it |
| Back | | Closes it |
| Home | Saves and quits | Saves and quits |

A short guide opens in the first new game. Later it is in **Menu > How to play**.

What the patterns mean: lava is black with white waves, fire is black with a white flame, a chasm is dark with light
dots, a known trap has a black frame and gas is hatched.
When the reader is in its dark mode (firmware 6.8 or newer), the game is dark too and black and white change places.

## Questions

**How do I change the language?** Menu > Language. A new language is one text file with the ending `.lang`, see
[docs/translating.md](docs/translating.md). Corrections of the present ones are welcome too.

**Where are my games?** In `system/brogue/` on the reader. The log is `system/brogue.log`; please attach it when you
report a problem.

## Building

```sh
git clone --recursive https://github.com/misko903/brogue-pocketbook
cd brogue-pocketbook
cmake -B build && cmake --build build && ctest --test-dir build
```

This builds and tests the game on a PC. The two builds for the readers, with the SDK of PocketBook for Allwinner and
with the compiler of Zig for the RK3566, are in [.github/workflows/build.yml](.github/workflows/build.yml). The engine is Brogue CE, a submodule in `engine`; the
changes for the reader are in `patches`.

## Thanks and licenses

Brogue is by Brian Walker, Brogue CE by its maintainers and contributors. This port is not made or endorsed by them or
by PocketBook. License: AGPL-3.0 (`LICENSE`).

Icon: Brogue CE from [Arcticons](https://github.com/Arcticons-Team/Arcticons), CC BY-SA 4.0, adapted
(`assets/ICON-LICENSE`). Font: DejaVu Sans Mono (`assets/DejaVu-LICENSE`). Font rendering: stb_truetype (public domain). Zip: miniz (MIT).
Certificates: Mozilla's list from curl.se (MPL-2.0).
