# Apotris PSP

Native PSP port of [Apotris](https://apotris.com) 4.2.0 by Akouzoukos and
contributors, the block-stacking game originally made for the Game Boy Advance.

This is a fork of [dadcapgamer/apotrisPSP](https://github.com/dadcapgamer/apotrisPSP),
the native PSP port of Apotris 4.1.0. All of the PSP port is their work; this
fork merges upstream [Apotris v4.2.0](https://gitea.com/akouzoukos/apotris) into it.

The new online multiplayer of 4.2.0 is not available on PSP ("Multi Battle" is
hidden). The 4.2.0 build has so far only been tested in the PPSSPP emulator.

## PSP view

The game logic is Apotris's; what you see is drawn for the PSP's 480x272
screen, in the style of Metris: pixel-exact block textures and a real font
([Nunito](https://github.com/googlefonts/nunito), SIL OFL, `psp-font/OFL.txt`)
for the game, menus, pause and results. Big Mode, CPU Battle, Zone, the skin
and colour editors and the QR code pages still use the original pixel art.
Skin and background settings only affect those.

## Install

Download the zip from [Releases](../../releases) and copy the `APOTRIS` folder
into `PSP/GAME/` on the Memory Stick. Everything is linked into the
`EBOOT.PBP`; there are no other files to copy.

Save data is written to `PSP/SAVEDATA/APOTRIS/`.

## Controls

- D-pad or analog stick: move / menu navigation
- Cross: confirm / rotate right
- Circle or Square: cancel / rotate left
- L or R: hold (all controls are rebindable in-game)
- Start: pause
- Select: secondary menu action

## Build

Requires the [PSPDEV](https://pspdev.github.io/) toolchain (with SDL2 and
libxmp-lite) and Python 3.

```sh
git clone https://github.com/Linkyrex/apotrisPSP.git
cd apotrisPSP
git submodule update --init
export PSPDEV=~/pspdev
export PATH="$PSPDEV/bin:$PATH"
make -j4
make package
```

`make package` writes `psp-package/APOTRIS/`, ready to copy to the PSP.

## Port notes

- The game renders its 240x160 playfield in software and presents it at
  408x272 with pillarboxing.
- Sound effects are mixed into `sceAudio` by `source/psp_audio.cpp`; music is
  played by libxmp-lite. Both are packed into the EBOOT at build time by the
  scripts in `tools/`.
- Tilengine is an unmodified upstream submodule. The PSP changes to it live in
  `patches/tilengine-psp.patch`, which the Makefile applies automatically.
- Do not add `--gc-sections` to `LDFLAGS`: it strips the PSP import stubs and
  the game crashes before `main`.

This repository contains only what the PSP build needs. For the full game and
its other platforms, see the [upstream project](https://gitea.com/akouzoukos/apotris).

## License

AGPL-3.0, the same as upstream Apotris. See `LICENSE`.
