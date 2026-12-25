# Porting notes

## Source of truth

Apeiron 1.0.3 is a fat binary: PowerPC code in the data fork (PEF) and 68k
code in `CODE` resources. The port follows the PowerPC build, whose compiler
left a traceback table with each function's name; Ghidra recovers about 450
names from them.

To regenerate the decompilation (needs JDK 25+ and Ghidra 12.2+):

```
python tools/extract/hfsplus.py find <disk.dsk> apeiron   # find the app's catalog ID
python tools/extract/hfsplus.py extract <disk.dsk> <id> <out>
analyzeHeadless <project-dir> Apeiron -import <out>/Apeiron.data ^
    -processor PowerPC:BE:32:default -cspec default -scriptPath tools/re ^
    -postScript RecoverPefFunctions.java ^
    -postScript DumpDecompiled.java <out>/Apeiron_ppc.c
```

Force `PowerPC:BE:32:default`: Ghidra's own guess for PEF is an embedded
(VLE) variant and decompiles wrongly. `RecoverPefFunctions.java` creates the
functions Ghidra misses because they're only reached through function
pointers (TVectors: code address + TOC pairs in the data section; TOC is
0x1001C580), which includes every sprite move/frame procedure, and names them
from their traceback tables. With it: 562 functions, 502 named. Decompiler output is derived from the
original program and is kept out of this repository (see `.gitignore`).

## Layers

- `src/platform/` (library `macshim`): what the game needed from Mac OS.
  Only this layer touches SDL.

  | Module | Replaces |
  | --- | --- |
  | `resfile` | Resource Manager (`GetResource`, search chain of open files) |
  | `palette` | `clut` / ColorTable handling |
  | `pict`, `ppat` | `GetPicture`/`DrawPicture`, `GetPixPat` |
  | `blit` | `CopyBits` (copy and transparent), `FillCRect`, `PaintRect` |
  | `video` | the 8-bit 640x480 monitor, `SetEntries` palette changes |
  | `sound` | Sound Manager plus the game's own `ST_*` mixer |
  | `input` | InputSprocket axes and fire, `GetKeys`, key events |
  | `timing` | `TickCount` and the 60 Hz frame wait |
- `src/engine/` (library `apeiron_engine`): `anim`, a port of Ambrosia's
  Animation Tool (`AT*`, `CompositeFrame`, `AnimateFrame`, `CollisionCheck`).
- `src/game/`: the game itself, rewritten from the decompilation with real
  names and structs, calling the engine and `macshim` instead of the Toolbox.
  So far: `sheets`, the sprite sheet table from `LoadApeironSprites`.

A new platform needs only a build script; SDL3 handles the windowing, audio
and input differences.

## What the original does

- **Screen**: 640x480, 8-bit indexed. Palette fades and cycling use
  `SetEntries`, so the port keeps an indexed framebuffer and converts at
  present time.
- **Sprites**: each sheet is one `PICT` in `Apeiron Sprites`, frames laid out
  horizontally with a 1-pixel gutter. `LoadApeironSprites` lists them as
  `CompileSprite(device, pictID, frameCount, frameRect, stride, clut)`;
  `frameRect` is offset by (1,1) and `stride` is the frame width + 1.
- **Transparency**: sprites are drawn with `CopyBits` mode 36 (transparent)
  with the background color white, so white pixels (index 0) are skipped.
- **Play area**: 432x480 at the left of the 640x480 screen
  (`SetRect(&gameArea, 0, 0, 432, 480)`); the side panel (PICT 401, 208x480)
  fills the rest. Sprite coordinates are relative to the play area.
- **Sprites**: 108-byte records (field offsets are noted in `anim.h`) in
  linked lists per layer. Layers, drawn in this order: `'play'` (shooter,
  shots), `'pede'`, `'shrm'` (mushrooms), `'xtra'`, `'expl'`. Positions and
  velocities are 16.16 fixed point. Each frame `AnimateFrame` calls every live
  sprite's move procedure, then its frame procedure if visible, then
  refreshes its bounding box: left = (x+1)>>16, right = left + frame right - 1
  (so a sprite's box is its frame rectangle's right/bottom edges, which for
  the shots, whose frame sits at (7,3), is wider than the visible pixels).
  A sprite marked dead is skipped for one frame and freed on the next.
  `FindFaceRect`: frame n starts (n-1) x frame-right along the sheet; frames
  past the end show frame 1. `CollisionCheck` returns the first visible, live
  sprite in a layer whose box intersects.
- **Drawing**: the original kept a background buffer and a work buffer and
  copied only changed rectangles to the window. The port redraws the whole
  play area each frame (background, then sprites), which looks the same.
- **Timing**: 60 Hz `TickCount`; `OpenAnimationTool(..., 2)` makes
  `CompositeFrame` wait 2 ticks per frame, so the game runs at 30 fps.
- **Backgrounds**: `SetLevelBackground` fills the background buffer with
  `ppat` (level + 128) via `FillCRect`, tiled from the buffer's origin.
- **Sound**: a custom mixer (`ST_*`, `StereoMixerProcPPC`) on a Sound Manager
  double buffer. `ST_Open(4, stereo, 22254.5 Hz)`: 16 voices kept in order of
  priority, then combined volume; a new sound takes the first slot it
  outranks, and only the first 4 voices are mixed (the rest keep advancing
  silently). Volumes are 0-128 per side; output is the sum of
  `(sample * vol) >> 7`, clipped to 8 bits. `ST_SimplePlay(snd, priority, vol)`
  plays at the same volume on both sides; music is `StartMusic(start, loop)`,
  priority 50, chaining "Music Start" (snd 1000) into "Music Loop" (snd 1001)
  forever. The volume preference (0-5) sets a master level of 0, 37, 80, 140,
  200 or 255. All 45 sounds are standard 8-bit unsigned mono at 22254.5 Hz.
- **Input**: InputSprocket relative X and Y axes and a fire button.
  `HandleInput` adds the axes to the ship's position each frame, so the
  mouse acts as a trackball. `IsPressed` reads `GetKeys` with Mac key codes
  (Escape, 0x35, aborts a game). The port feeds the axes from the mouse in
  relative mode, arrows/WASD and a gamepad.

## Data files

| File | Contents |
| --- | --- |
| Apeiron | Menus, dialogs, icons, 4 `clut`, 9 `PICT` (about/help), fonts |
| Apeiron Sprites | 29 `PICT` sprite sheets |
| Apeiron Titles | 18 `PICT` title art, 4 `clut`, 14 `ppat` level backgrounds |
| Apeiron Sounds | 42 `snd ` effects |
| Apeiron Music | 2 `snd ` music tracks |
| Apeiron Scores | High scores and settings (`ApPr` 128, layout in `src/game/prefs.h`) |
| Geneva, Chicago (system, optional) | `FOND`/`NFNT` fonts for the title screen's small print and the dialogs |

`PICT` 4000-4002 and 5555 draw text with QuickDraw text opcodes, and 150/153
are version 1 pictures; `src/platform/pict.c` handles both (text through the
bitmap fonts in `text.c`). `tools/re/pict_ops.py` lists a picture's opcodes.

## Pitfalls found so far

- **Sprite procedures.** AnimateFrame calls the procedure at +0x08 every
  frame and the one at +0x0C only while the sprite is visible. The game
  stores its *Frame* (animation) procedures at +0x08 and its *Move*
  procedures at +0x0C, so a hidden sprite animates but stands still.
  Read the two pointers before assuming which is which: the names come
  from the procedures themselves, not from the slots.
- **Globals behind registers.** Ghidra sometimes keeps the TOC in a local
  (`undefined **local_7c`, `ppuVar1`) where `holder + N` counts 4-byte
  words. `normalize_toc.py` handles both forms; check any raw
  `ppuVar1[...]` or `ppuVar1 + N` left in its output by hand.
- **Font numbers.** `TextFont(0)` means Chicago, but Mac OS 8's Chicago
  suitcase numbers its `FOND` 16383. The text code looks a family up by
  its classic number first, then by name.
- **QuickDraw colors.** `ForeColor(n)` takes the old color constants:
  30 white, 33 black, 69 yellow, 205 red (not palette indices).

## Roadmap

1. Platform layer and viewer: resources, palettes, PICT, indexed screen. **Done.**
2. `ppat` backgrounds, `snd ` decoding and an SDL3 audio mixer, input, 60 Hz timing. **Done.**
3. Sprite engine: sheets, layers, transparent blits, collision. **Done.**
4. Game logic (`src/game/game.c`, `apeiron` executable). **Done**, apart from the items noted:
   - **Done:** game state, StartLevel's level setup, the mushroom field,
     the shooter (movement, tilt, mushroom blocking), shots, shots
     damaging and plucking mushrooms, scum splashes, floating points,
     score counting, extra lives, the bonus countdown, music.
     The centipede: PedeMoveProc (heads steer, bodies replay their
     leader's recorded path), PedeFrameProc, poison mushrooms, splitting
     when shot, the side feed (HandleSideFeed). Wave end
     (CountOffShrooms, TallyBonus), player death and restart, game over.
     The creatures (`src/game/creatures.c`): fleas, the scorpion, the
     gecko, yummies and their seven power-ups (MakeInvincible's shield,
     WasteShrooms and the rest; the jump table was decoded with
     `tools/re/DumpRange.java`), multipliers, fodder, psychedelic mode
     and its palette cycling, uprooted mushrooms, ricochets, the death
     flash and flak.
     The side panel (`src/game/panel.c`): score, bonus, lives, wave
     and the power-up icons, drawn as UpdateScore and UpdateWeapons do.
     Pausing (PauseGame): Caps Lock, as the original, or P.
   - The new-game fade-in and game over moved to step 5.
   - Normalize the decompile first: `tools/re/normalize_toc.py` rewrites
     every TOC-relative reference (`DAT_…`, `holder[0xN]`, `unaff_r2 + off`)
     to a `G_<address>` name, which is what `game.h` comments refer to.
5. Title screen, intro, high scores, preferences (`src/game/screens.c`,
   `prefs.c`; `src/platform/text.c` draws `NFNT` bitmap fonts, `cicn.c`
   color icons). **In progress:**
   - **Done:** ApeironIntro (both logos, the palette cycling), FunkyFade
     and the palette fades, UpdateTitleScreen, TitleClick with
     TrackCIcon, the volume and music selectors (SetPrefs), the title
     keys (P, Q, Z), NewGame's fade-in, GameOver (picture, animation,
     sounds), EnterHighScore and ClearScores as drawn dialogs.
     Instructions (DoHelp, AboutWindowUpdate/Click, CreateSprites,
     MakeCoin and the demo frame procedures) and About (DoAbout,
     AboutFilter, DrawCredit). The X key's tribute dialog (ZappaTribute,
     DLOG 162 with PICT 5555).
   - **Not needed:** the per-wave fade. StartLevel calls InitOnTheFlyFade,
     but nothing ever steps the fade it prepares: every load of the Monitor
     Tool's state (TOC slot 0x980, G_1001cf00) is inside OpenMonitorTool,
     the palette routines or InitOnTheFlyFade itself, and no interrupt
     task touches it. So the original shows no fade there.
   - Cheat codes (DoKey while paused, `cheat_key` in creatures.c): keys
     typed while paused go through ROT13 into a ten-key buffer, newest
     first, and are compared with STR# 132 read backwards. The jump table
     at G_1001d344 was decoded with `DumpRange.java`: HECTOR +5 lives,
     SQUISH rapid fire, NALA shield, MORRISON +11 waves (ends the wave),
     NICE BOX follow shots, DJARUM ghost, USMC +5000 bonus, NUKE EM clears
     the mushrooms, PERNTS +50000 points, SCUMDOG clears the "cheated"
     mark, SNAPPLE keep power-ups. A cheated game (G_da3e) gets no
     hall-of-fame entry. Ghidra prints the buffer update in the wrong order
     (store, then shift); the instructions shift first.
   - Controls: the original opened InputSprocket's configuration. The port
     has its own dialog (mouse speed, key speed, five rebindable keys),
     saved in `Apeiron Port Settings.txt` next to the scores
     (`src/game/settings.c`).
   **Step 5 is done.**
6. Packaging. **Done for Windows; the macOS script is written but not yet
   run on a Mac.**
   - `scripts/package-windows.cmd`: Release build with the static C runtime
     (no VC++ redistributable; depends only on Windows system DLLs), the game
     linked as a GUI program (test options still print when stdout is
     redirected), zipped with Windows' own `tar` so paths use forward
     slashes. Checked end to end: unzip, extract from Beta.dsk with the
     packaged extractor, start with no arguments.
   - `scripts/build-macos.sh [Release|Debug|package]`: universal
     arm64+x86_64, deployment target 11.0, `Apeiron.app` from
     `scripts/macos/Info.plist.in`, ad-hoc `codesign`, zipped with `ditto`.
     First things to check on a real Mac: it compiles with clang's warnings,
     `lipo -info` lists both architectures, the data folder beside the app
     is found once the app has been moved (App Translocation hides it in a
     downloaded copy until then), and pausing with Caps Lock works.
   - Data lookup (`find_data` in `src/game/main.c`): argv[1] if it isn't an
     option, else `<base>/data` (macOS: `<bundle>/../data`, then
     `Contents/Resources/data`), else `<pref path>/data`; otherwise a message
     box listing where to put it.
   - Not done: a Developer ID signature and notarization for macOS, which
     need a paid Apple developer account; a Windows code signature.
