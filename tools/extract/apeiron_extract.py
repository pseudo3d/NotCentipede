"""Extract the Apeiron data files from a user's own copy of the game.

The port never ships Apeiron's assets. This tool reads them from a copy the
user supplies and writes each file's resource fork to an output folder that
the game loads at runtime.

Sources accepted:
  * a Mac disk image (.dsk/.img/.hfs), classic HFS or HFS+ (including an HFS
    wrapper around HFS+), with no partition map;
  * a host folder copied out of SheepShaver/Basilisk II, where resource forks
    live in a hidden ".rsrc" subfolder next to each file;
  * a folder of plain "<name>.rsrc" files (for example from an earlier run).

Usage:
  python apeiron_extract.py <source> <output-folder>
  python apeiron_extract.py --fonts <system-source> <output-folder>

The second form copies the Geneva and Chicago font suitcases from a Mac OS
system disk (or a copied System Folder). They are optional: the title screen
and dialogs use them, and fall back to Apeiron's own New York font without.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import hfs  # noqa: E402
import hfsplus  # noqa: E402
import rsrc  # noqa: E402

# Files the game needs, by Finder name. "required" ones must be present.
WANTED = {
    "Apeiron": True,
    "Apeiron Sprites": True,
    "Apeiron Sounds": True,
    "Apeiron Titles": True,
    "Apeiron Music": False,
    "Apeiron Scores": False,
}

# System fonts the title screen (Geneva 9) and dialogs (Chicago 12) use.
FONTS = {"Geneva": False, "Chicago": False}


def out_name(name):
    return name.replace(" ", "_") + ".rsrc"


def from_image(path, wanted):
    """Yield (name, resource_fork_bytes) for wanted files in a disk image."""
    with open(path, "rb") as f:
        f.seek(1024)
        mdb = f.read(162)
    if mdb[:2] == b"BD" and mdb[124:126] != b"H+":
        vol = hfs.HFS(path)
        for e in vol.catalog():
            if e["kind"] == "file" and e["name"] in wanted:
                yield e["name"], e["type"], vol.fork_bytes(e["cnid"], 0xFF, e["rext"], e["rlen"])
    else:
        vol = hfsplus.HFSPlus(path)
        for e in vol.catalog():
            if e["kind"] == "file" and e["name"] in wanted:
                yield e["name"], e["type"], vol.fork(e["cnid"], 0xFF, e["rfork"])


def from_folder(path, wanted):
    for root, dirs, files in os.walk(path):
        dirs[:] = [d for d in dirs if d not in (".rsrc", ".finf")]
        for fn in files:
            name = fn[:-5] if fn.endswith(".rsrc") else fn
            alt = name.replace("_", " ")
            key = name if name in wanted else alt if alt in wanted else None
            if key is None:
                continue
            side = os.path.join(root, ".rsrc", fn)
            src = side if os.path.isfile(side) else os.path.join(root, fn) if fn.endswith(".rsrc") else None
            if src:
                with open(src, "rb") as f:
                    yield key, None, f.read()


def main():
    args = sys.argv[1:]
    fonts = bool(args) and args[0] == "--fonts"
    if fonts:
        args = args[1:]
    if len(args) != 2:
        raise SystemExit(__doc__)
    src, out = args
    wanted = FONTS if fonts else WANTED
    found = {}
    items = from_folder(src, wanted) if os.path.isdir(src) else from_image(src, wanted)
    for name, ftype, data in items:
        if not data:
            continue
        if name == "Apeiron" and ftype not in (None, "APPL"):
            continue
        if fonts and ftype not in (None, "FFIL"):
            continue
        rsrc.parse(data)  # raises if the fork is not a valid resource fork
        found.setdefault(name, data)
    missing = [n for n, req in wanted.items() if req and n not in found]
    if fonts and not found:
        missing = list(wanted)
    if missing:
        raise SystemExit("not found in %s: %s" % (src, ", ".join(missing)))
    os.makedirs(out, exist_ok=True)
    for name, data in found.items():
        with open(os.path.join(out, out_name(name)), "wb") as f:
            f.write(data)
        print("%-16s %8d bytes -> %s" % (name, len(data), out_name(name)))


if __name__ == "__main__":
    main()
