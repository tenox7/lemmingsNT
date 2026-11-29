# Lemmings NT

A port of Lemmings video game to Windows NT so it can run on RISC.

| Menu | Fun 7 | Fun 22 |
|---|---|---|
| ![Menu on NT 3.1 MIPS](screenshot-menu.png) | ![Fun 7 on NT 3.1 MIPS](screenshot-level.png) | ![Fun 22 on NT 3.1 MIPS](screenshot-beast.png) |

## Status

All 120 DOS levels: Fun, Tricky, Taxing and Mayhem. Menu, level codes, sound effects.
Progress is saved in `lemmings.ini` next to the exe.

| CPU | Windows NT |
|---|---|
| x86 | 3.1 and later |
| MIPS | 3.1 and later |
| Alpha | 3.1 and later |
| PowerPC | 3.51 and later |

## Keys

| Key | Action |
|---|---|
| F1 / F2 | Release rate down / up |
| F3 to F10 | Climber, floater, bomber, blocker, builder, basher, miner, digger |
| F11 or P | Pause |
| F12 twice | Nuke (or double-click the nuke button) |
| F | Fast forward |
| Left / Right | Scroll. In the level preview: earlier or later level |
| Esc | End level, back to menu, quit |

## Build

The game data is not in git. The exes in Releases have it built in.
To build, put the DOS Lemmings files in `data/`. `lemmings.rc` lists them.

| Target | Command |
|---|---|
| NT 4.0 SDK | `nmake` |
| NT 3.1 SDK (x86, MIPS, Alpha) | `nmake -f makefile.nt31` |
| [PINT 4.0](https://github.com/tenox7/PINT) SDK (ARM) | `docker run --rm -v msvc-arm32:/opt/msvc -v "$PWD":/src tenox7/pint40sdk nmake -f makefile.pint` |

## Prior Art

- https://github.com/AaronKelley/LemmixPlayer
- https://github.com/carlotacb/Lemmings
- https://github.com/tomsoftware/Lemmings.ts
