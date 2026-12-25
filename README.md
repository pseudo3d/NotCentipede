# NotCentipede

A Claude-assisted port (yes, this is made with AI) of Ambrosia Software's Apeiron (classic Mac OS, 1995) to modern systems, written in C11 on SDL3. It targets Windows x64 first, with macOS and Linux built from the same code. See [PERMISSION.md](PERMISSION.md). It is still in a "beta" state and is not a 100% done version of the game you played years ago. (See "Known Issues" at the bottom).

**No game data is included.** You need your own copy of Apeiron 1.0.3.
Players using a packaged build only need [docs/PLAYING.md](docs/PLAYING.md),
which ships in the package as README.txt.

## Getting the game data

The extractor reads your copy and writes the six data files the port needs
(`Apeiron.rsrc`, `Apeiron_Sprites.rsrc`, `Apeiron_Sounds.rsrc`,
`Apeiron_Titles.rsrc`, `Apeiron_Music.rsrc`, `Apeiron_Scores.rsrc`):

```
python tools/extract/apeiron_extract.py <source> data
```

`<source>` can be:

- a Mac disk image containing the game (HFS or HFS+, as used by SheepShaver
  and Basilisk II; the emulator must not be running, since it locks the image),
- a folder copied out of SheepShaver or Basilisk II onto the host (resource
  forks are in the hidden `.rsrc` folder next to each file), or
- a folder of `.rsrc` files from an earlier extraction.

Optionally, copy the Geneva and Chicago fonts from a Mac OS system disk too.
The title screen's small print uses Geneva 9 and the dialogs use Chicago 12;
without them those fall back to Apeiron's own New York font:

```
python tools/extract/apeiron_extract.py --fonts <system-disk-image> data
```

High scores and settings start from your copy's `Apeiron Scores` file and are
saved to the port's own file (on Windows, `%APPDATA%\Ambrosia Software\Apeiron`),
so the extracted data is never modified.

## Building

Windows (Visual Studio 2022+ or Build Tools with the C++ workload):

```
scripts\build-windows.cmd Release
```

CMake fetches SDL3 (pinned to release 3.4.22) on the first build. The C
runtime is linked statically, so `apeiron.exe` runs on any 64-bit Windows 10
or 11 without extra installs.

macOS 11 or later, universal (Apple silicon and Intel), with the Xcode
command line tools and CMake 3.24+:

```
scripts/build-macos.sh Release
```

This builds an ad-hoc-signed `build/macos-Release/Apeiron.app`. Linux builds
with plain CMake (`cmake -S . -B build/linux && cmake --build build/linux`)
given SDL3's usual development packages.

## Packaging

```
scripts\package-windows.cmd        (on Windows)
scripts/build-macos.sh package     (on macOS)
```

Each writes a zip to `build/package/` holding the game, the extractor
(`extract/`), the player guide as README.txt and PERMISSION.txt. The
scripts stop if anything that looks like game data (`.rsrc`, `.dsk`,
`.img`, `.hfs`) ends up in the package.

Without a data folder on the command line, the game looks for a `data`
folder beside the program (beside `Apeiron.app` on macOS), then in its
preferences folder, and shows a message saying where to put it if neither
exists.

## Tools

| Path | What it does |
| --- | --- |
| `apeiron` (built) | The game: `apeiron [<data-folder>]` (default: a `data` folder beside it, then in the preferences folder). Intro (click to skip), title screen with the hall of fame, sound and music settings, and Play, Instructions, Clear Scores, About and Quit (keys P, I, C, Z, A, Q, and X for a hidden tribute; Escape also quits). Controls sets mouse speed, key speed and the movement and fire keys (defaults A/D/W/S and Space; the arrow keys, mouse button and a gamepad always work). Instructions: click or press a key for the next page, Escape to go back. In play: mouse, arrows/WASD or a gamepad to move, button or Space to fire, Caps Lock or P to pause (the original's cheat codes are typed while paused with Caps Lock; a cheated game is kept out of the hall of fame), Escape to end the game. F11 or Alt+Enter toggles full screen. Test options, which never save scores or settings: `--no-intro`; `--autoplay` (scripted input, straight into a game); `--test-extras` (timed creatures within seconds); `--test-powers` (every power-up); `--test-gameover` (game over with a high score); `--snapshot <frames> <out.ppm>` (save the screen after that many game frames and exit); `--type-while-paused <text>` (start a game, type the text into the cheat codes and report the result); `--screen-snapshot <frames> <out.ppm>` (the same, counting frames of the intro, title and game-over screens); `--screen <title\|clear\|entry\|gameover\|intro\|logo\|help1\|help2\|help3\|about\|zappa\|controls> <out.ppm>` (draw one screen and exit). |
| `apeiron-viewer` (built) | Tests a data folder: pictures and palettes, level backgrounds, sounds and music, input, and the sprite engine (Tab switches mode). `--dump` writes every `PICT`/`ppat` as an image, `--dump-sounds` every `snd ` as a WAV, `--snapshot <mode> <frames> <out.ppm>` runs a mode and saves the screen. |
| `tools/re/RecoverPefFunctions.java` | Ghidra script: creates functions reached only through PEF function pointers and names them from traceback tables. |
| `tools/re/ppm_montage.py` | Stacks PPM images into one PNG (for looking at sprite sheets side by side). |
| `tools/re/snd_survey.py` | Lists the format, rate and length of each `snd ` resource. |
| `tools/extract/` | Read-only HFS, HFS+ and resource-fork readers, and the data extractor. |
| `tools/re/pef.py` | Lists the sections, imports and exports of a PowerPC PEF executable. |
| `tools/re/DumpDecompiled.java` | Ghidra headless script: decompiles every function to one C file. |
| `tools/re/DumpRange.java` | Ghidra headless script: disassembles an address range and a jump table, for code the decompiler can't recover. |
| `tools/re/normalize_toc.py` | Rewrites the decompile's TOC-relative globals to `G_<address>` names. |
| `tools/re/pict_survey.py` | Lists the QuickDraw opcodes used by each `PICT`. |
| `tools/re/ppm2png.py` | Converts the viewer's PPM dumps to PNG. |

See [docs/PORTING.md](docs/PORTING.md) for how the port is put together and
how to repeat the reverse-engineering steps.

## Known Issues
Essentially this is a public beta, hence the "0.1" version.

- There is no full screen mode yet, only windowed mode
- Some of the in-game instructions can look blurry when loading
- The GUI also looks a bit blurry.
- No pause screen comes up (but it will pause, hit Caps Lock or P)
- SheepShaver has a different alpha than what the game's code actually has, so it will look a bit different. I haven't tested this with Basilisk II.
- Only version 1.0.3 is accepted, though I haven't checked if it can extract 1.0.2 or earlier.
- Not easy to set up unless you already have it set up in a Mac emulator.