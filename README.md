# Apotris PSP Edition: a block-stacking puzzle game for the Sony PSP

A free PSP homebrew version of [Apotris](https://apotris.com) 4.2.0, the
falling-block puzzle game by akouzoukos and contributors, originally made for
the Game Boy Advance. Runs natively on a PSP with custom firmware: no emulator,
no ROM.

**[Download the latest release](https://github.com/Linkyrex/apotrisPSP/releases/latest)**

| | |
|---|---|
| ![Apotris PSP Edition start screen](docs/title.png) | ![Gameplay on PSP with hold, ghost piece and next queue](docs/game.png) |
| ![PSP settings screen with themes](docs/look.png) | ![Color editor](docs/editor.png) |

## What is new in the PSP Edition

The game itself is Apotris and its logic is unchanged. This edition is about how
it looks and handles on a PSP:

- Everything on screen is drawn for the PSP's 480x272 display: sharp block
  textures and a real font, in every mode, in menus, pause and results
- New start screen and XMB art
- Themes: **Neon** (default), Metris, Midnight, Paper, Sunset, Mono, Apotris
  (the original piece colors) and your own
- Seven skins (Gloss, Flat, Bevel, Outline, Dot, Round, Full), plus your own:
  copy one in the skin editor and paint on it
- Moving backgrounds that answer to your play (Stars, Bokeh, Waves, Horizon,
  Blocks), or a plain one
- Playfield styles: Solid, Glass, 3D, Neon and Open
- A separate menu theme, if you like the menus different from the game
- A color editor for pieces, background, playfield and the menu colors
- One clear settings screen (Game, Handling, Look, Sound, Controls) with a line
  of help for every setting
- PSP controls: hold on L or R, rotate on Circle or Square, analog stick
- Updated from 4.1.0 to Apotris 4.2.0

The PSP port this builds on is the work of dadcapgamer. The new online
multiplayer of 4.2.0 is not available on PSP.

## Game modes

Marathon, Sprint, Dig, Ultra, Blitz, Combo, Survival, Classic, Master, Death,
Zen, CPU Battle and Training, with Zone and Big Mode.

## Install on a PSP

You need a PSP with custom firmware.

1. Download the zip from
   [Releases](https://github.com/Linkyrex/apotrisPSP/releases/latest).
2. Copy the `APOTRIS` folder into `PSP/GAME/` on the Memory Stick.
3. Start it from *Game → Memory Stick*.

Saves are written to `PSP/SAVEDATA/APOTRIS/`.

## Controls

| PSP | Action |
|---|---|
| D-pad, analog stick | move, soft drop, hard drop |
| Cross, Circle | rotate right (in menus: confirm, back) |
| Square, Triangle | rotate left |
| L or R | hold |
| Start | pause |

Every game control can be put on any button, and one action can have several
(Settings → Controls). The analog stick works like the D-pad and can be
switched off. Start and Home stay as they are.

## Build

Needs the PSPDEV toolchain (with SDL2 and libxmp-lite) and Python 3.

```sh
git clone https://github.com/Linkyrex/apotrisPSP.git
cd apotrisPSP
git submodule update --init
make -j4
make package
```

## More PSP ports

- [The Minish Cap for PSP](https://github.com/Linkyrex/minish-cap-psp)
- [Pokémon Mystery Dungeon: Red Rescue Team for PSP](https://github.com/Linkyrex/pmd-red-psp)
- [Extras for the Pokémon FireRed PSP port](https://github.com/Linkyrex/firered-psp-extras)

## Credits and license

Apotris by akouzoukos and contributors. PSP port by dadcapgamer; PSP Edition by
Linkyrex. Music by supernao, substance, schmid, Nikku4211, kb-zip, curt cool,
Basq, xtd, panther and karl. Font: Nunito (SIL OFL, `psp-font/OFL.txt`).
AGPL-3.0, the same as Apotris: see `LICENSE`.
