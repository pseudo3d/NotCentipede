# Playing Apeiron (port)

This is a port of Apeiron, the 1995 Macintosh arcade game by Andrew Welch
and Ambrosia Software, to modern computers. It was made with Andrew Welch's
permission (see PERMISSION.txt).

**The game's graphics, sounds and music are not included.** You supply them
from your own copy of the original Apeiron 1.0.3, with the extractor in the
`extract` folder.

## 1. Get the game data

You need:

- Your copy of Apeiron 1.0.3, in one of these forms:
  - a Mac disk image (`.dsk`, `.img` or `.hfs`) that holds the Apeiron
    folder, such as the disk you use with SheepShaver or Basilisk II;
  - the Apeiron folder copied out of SheepShaver or Basilisk II to your PC
    through the emulator's shared folder. The extractor reads the hidden
    `.rsrc` folder the emulator keeps beside the files.
- Python 3 (free from python.org; macOS may already have it). On Windows,
  tick "Add python.exe to PATH" when installing.

Then extract the data. You only do this once.

**Windows.** Open a Command Prompt in this folder, the one holding
`apeiron.exe`, and run:

```
python extract\apeiron_extract.py "C:\path\to\your\disk.dsk" data
```

**macOS.** Open Terminal, `cd` to this folder, and run:

```
python3 extract/apeiron_extract.py ~/path/to/your/disk.dsk data
```

Replace the path with your disk image or copied folder. The extractor writes
the game's files into a new `data` folder here, and tells you if anything is
missing.

**Optional fonts.** The title screen and dialogs use the classic Mac fonts
Geneva and Chicago. Apeiron doesn't include them, but a Mac OS system disk
does. If you have one, such as SheepShaver's system disk, run the extractor
again with `--fonts` in front of the paths, for example:

```
python extract\apeiron_extract.py --fonts "C:\path\to\system-disk.dsk" data
```

Without them the game uses Apeiron's own New York font instead.

## 2. Play

The game looks for the `data` folder in these places, in order:

1. next to the game: beside `apeiron.exe`, or beside `Apeiron.app` on macOS;
2. in your preferences folder, as a folder named `data`:
   - Windows: `%APPDATA%\Ambrosia Software\Apeiron\data`
   - macOS: `~/Library/Application Support/Ambrosia Software/Apeiron/data`

You can also start the game with the data folder's path as its first
argument.

**Windows:** double-click `apeiron.exe`. The program isn't code-signed, so
if Windows shows "Windows protected your PC", click **More info**, then
**Run anyway**. It only asks the first time.

**macOS:** the app isn't signed by a registered Apple developer, so the
first time you open it macOS refuses. Open System Settings, go to Privacy &
Security, and click **Open Anyway** next to the message about Apeiron (on
macOS 14 and earlier, Control-click the app and choose Open instead).

On macOS, a downloaded app is run from a hidden temporary location until you
move it, so the game can't see a `data` folder beside it. Either drag
`Apeiron.app` into another folder (such as Applications) first, or put the
`data` folder in the preferences folder above, which always works.

## Controls

| Action | Keys |
| --- | --- |
| Move | Mouse, arrow keys, W A S D, or a gamepad |
| Fire | Mouse button, Space, or a gamepad button |
| Pause | Caps Lock (as in the original) or P |
| Full screen | F11 or Alt+Enter |
| End the game | Escape (on the title screen, Escape quits) |

On the title screen, the **Controls** button sets the mouse speed, the key
speed and the keys. Instructions, About and the sound settings work as in
the original.

## Where your scores are kept

High scores and settings are saved in
`%APPDATA%\Ambrosia Software\Apeiron` on Windows, and in
`~/Library/Application Support/Ambrosia Software/Apeiron` on macOS. Your
extracted data files are never changed.
