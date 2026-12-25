"""Survey QuickDraw PICT opcodes used in resource files.

Usage: python pict_survey.py <file.rsrc> [...]

Prints, per PICT: version, frame, and opcode sequence (bitmap opcodes with
their pixel depth). Stops a picture at the first opcode it can't size.
"""
import collections
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "extract"))
import rsrc  # noqa: E402

# Fixed-size opcode payload lengths (PICT v2), excluding the opcode word.
FIXED = {0x0000: 0, 0x001E: 0, 0x0001: None, 0x0003: 2, 0x0004: 1, 0x0005: 2, 0x0007: 4, 0x0008: 2,
         0x0009: 8, 0x000A: 8, 0x000B: 4, 0x000C: 4, 0x000D: 2, 0x000F: 4, 0x0010: 8, 0x0011: 1,
         0x001A: 6, 0x001B: 6, 0x001D: 6, 0x001F: 6, 0x0020: 8, 0x0021: 4, 0x0022: 6, 0x0023: 2,
         0x0030: 8, 0x0031: 8, 0x0032: 8, 0x0033: 8, 0x0034: 8, 0x0038: 0, 0x0039: 0, 0x003A: 0,
         0x003B: 0, 0x003C: 0, 0x0C00: 24, 0x00A0: 2, 0x02FF: 2}


def pixmap_rows(b, o, rowbytes, top, bottom, packed):
    h = bottom - top
    if rowbytes < 8 or not packed:
        return o + h * rowbytes
    for _ in range(h):
        if rowbytes > 250:
            n = struct.unpack_from(">H", b, o)[0]; o += 2
        else:
            n = b[o]; o += 1
        o += n
    return o


def bits_op(b, o, op):
    if op in (0x9A, 0x9B):
        o += 4  # baseAddr
    rb = struct.unpack_from(">H", b, o)[0]
    is_pixmap = bool(rb & 0x8000)
    rb &= 0x3FFF
    top, left, bottom, right = struct.unpack_from(">hhhh", b, o + 2)
    o += 10
    depth = 1
    if is_pixmap:
        pack_type = struct.unpack_from(">h", b, o + 2)[0]
        depth = struct.unpack_from(">h", b, o + 18)[0]
        o += 36
        if op in (0x90, 0x91, 0x98, 0x99):
            ctsize = struct.unpack_from(">H", b, o + 6)[0] + 1
            o += 8 + 8 * ctsize
    else:
        pack_type = 0
    o += 8 + 8 + 2  # src, dst, mode
    if op in (0x91, 0x99, 0x9B):
        rlen = struct.unpack_from(">H", b, o)[0]; o += rlen
    packed = op in (0x98, 0x99, 0x9A, 0x9B) and pack_type != 1
    o = pixmap_rows(b, o, rb, top, bottom, packed)
    return o, "%02X(d%d,%dx%d)" % (op, depth, right - left, bottom - top)


def survey(data):
    frame = struct.unpack_from(">hhhh", data, 2)
    o = 10
    if data[o:o + 2] == b"\x00\x11":
        ver = "v2" if data[o + 2] == 2 else "v1?"
        o += 4
    elif data[o:o + 2] == b"\x11\x01":
        return "v1", frame, ["(v1 not surveyed)"]
    else:
        return "?", frame, ["bad header"]
    ops = []
    while o + 2 <= len(data):
        if o & 1:
            o += 1
        op = struct.unpack_from(">H", data, o)[0]; o += 2
        if op == 0x00FF:
            ops.append("END"); break
        if op in (0x90, 0x91, 0x98, 0x99, 0x9A, 0x9B):
            o, s = bits_op(data, o, op); ops.append(s); continue
        if op == 0x0001:
            n = struct.unpack_from(">H", data, o)[0]; o += n; ops.append("clip"); continue
        if op in (0x00A1,):
            n = struct.unpack_from(">H", data, o + 2)[0]; o += 4 + n; ops.append("longcomment"); continue
        if op in FIXED:
            o += FIXED[op]; ops.append("%04X" % op); continue
        if 0x0100 <= op <= 0x7FFF:
            o += (op >> 8) * 2; ops.append("res%04X" % op); continue
        ops.append("UNKNOWN %04X @%d" % (op, o - 2)); break
    return ver, frame, ops


def main():
    totals = collections.Counter()
    for path in sys.argv[1:]:
        print("==", os.path.basename(path))
        for r in rsrc.parse(open(path, "rb").read()):
            if r["type"] != "PICT":
                continue
            ver, frame, ops = survey(r["data"])
            c = collections.Counter(x for x in ops)
            totals.update(x.split("(")[0] for x in ops)
            summary = ", ".join("%s x%d" % (k, v) if v > 1 else k for k, v in c.items())
            print("  PICT %5d %s frame=%s  %s" % (r["id"], ver, frame, summary))
    print("opcode totals:", dict(totals))


if __name__ == "__main__":
    main()
