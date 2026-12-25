"""Rewrite Ghidra's PowerPC decompilation so every global has one name.

PEF code reaches globals through the TOC register (r2). Ghidra keeps r2 only
until the first call, after which it reloads it from a stack slot it can't
track, so the same global shows up as DAT_<addr>, as holder[0xN] or as
*(T *)(holder + 0xOFF), where "holder" is a variable Ghidra never assigns.
This script rewrites all three to G_<addr> (TOC + offset), function by function.

Usage: python normalize_toc.py <in.c> <out.c> [toc_hex]   (default TOC 1001c580)
"""
import re
import sys

TOC = int(sys.argv[3], 16) if len(sys.argv) > 3 else 0x1001C580
FUNC_SPLIT = re.compile(r"^// ===== ", re.M)


def g(addr):
    return "G_%08x" % addr


def normalize_function(body):
    # Variables that hold the TOC: declared locals never assigned in the body,
    # and pointers assigned from the TOC symbol or from another holder.
    holders = set()
    if re.search(r"\bunaff_r2\b", body):
        holders.add("unaff_r2")  # r2 itself, when Ghidra does keep it
    # (declared as "undefined **local_7c;" too: no space between the stars and the name)
    for m in re.finditer(r"^\s+(?:undefined\d?|int|uint)\s*\**\s*(local_[0-9a-f]+);", body, re.M):
        name = m.group(1)
        if not re.search(r"\b%s\s*=[^=]" % name, body):
            holders.add(name)
    changed = True
    while changed:
        changed = False
        for m in re.finditer(r"\b(\w+)\s*=\s*(&\.TVect::SndGetInfo|\w+);", body):
            dst, src = m.group(1), m.group(2)
            if dst not in holders and (src == "&.TVect::SndGetInfo" or src in holders):
                # only if every assignment to dst is from a holder/TOC
                assigns = re.findall(r"\b%s\s*=\s*([^;=][^;]*);" % re.escape(dst), body)
                if all(a.strip() in holders or a.strip() == "&.TVect::SndGetInfo" for a in assigns):
                    holders.add(dst)
                    changed = True
    if not holders:
        return body, 0
    hv = "|".join(sorted(map(re.escape, holders), key=len, reverse=True))
    n = 0
    # Holders typed as pointers to pointers ("undefined **"): "holder + N"
    # without an (int) cast counts 4-byte words, not bytes.
    wordptr = {h for h in holders
               if h.startswith("ppu") or re.search(r"\*\*\s*%s;" % re.escape(h), body)}

    def scale(cast, name):
        return 1 if cast or name not in wordptr else 4

    def deref(m):
        nonlocal n
        n += 1
        t, off = m.group(1), int(m.group(4), 16) * scale(m.group(2), m.group(3))
        return "%s/*%s*/" % (g(TOC + off), t.strip())

    # *(type *)(holder + 0xOFF)  and  *(type *)((int)holder + 0xOFF)
    body = re.sub(r"\*\(([\w\s]+?\*)\)\((\(int\))?(%s) \+ 0x([0-9a-f]+)\)" % hv, deref, body)

    def index(m):
        nonlocal n
        n += 1
        return g(TOC + 4 * int(m.group(2), 16))

    # holder[0xN]  (word index)
    body = re.sub(r"\b(%s)\[0x([0-9a-f]+)\]" % hv, index, body)

    def addr(m):
        nonlocal n
        n += 1
        return "&" + g(TOC + int(m.group(3), 16) * scale(m.group(1), m.group(2)))

    # (int)holder + 0xOFF  or  holder + 0xOFF  (an address)
    body = re.sub(r"(\(int\))?\b(%s) \+ 0x([0-9a-f]+)\b" % hv, addr, body)
    # plain holder (the TOC itself)
    body = re.sub(r"\(\*\*\)\(?(%s)\)?" % hv, "TOC", body)
    return body, n


def main():
    src = open(sys.argv[1], encoding="utf-8").read()
    # Absolute globals: DAT_/_DAT_/uRam/iRam/cRam/sRam/puRam/piRam/PTR_ prefixes.
    src = re.sub(r"\b_?(?:DAT|uRam|iRam|cRam|sRam|puRam|piRam|ppuRam|bRam)_?([0-9a-f]{8})(?:_\d)?\b",
                 lambda m: "G_" + m.group(1), src)
    parts = FUNC_SPLIT.split(src)
    out = [parts[0]]
    total = 0
    for p in parts[1:]:
        body, n = normalize_function(p)
        total += n
        out.append(body)
    open(sys.argv[2], "w", encoding="utf-8").write("// ===== ".join(out))
    print("rewrote %d TOC-relative references" % total)


if __name__ == "__main__":
    main()
