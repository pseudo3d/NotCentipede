"""List the opcodes of a PICT resource (version 1 or 2).

Usage: python -I pict_ops.py <file.rsrc> <id> [max]
"""
import struct
import sys
import os

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "extract"))
import rsrc  # noqa: E402

# Fixed data sizes for version 2 opcodes (None = special handling).
FIXED = {0x00: 0, 0x01: None, 0x03: 2, 0x04: 1, 0x05: 2, 0x06: 4, 0x07: 4, 0x08: 2, 0x09: 8, 0x0A: 8,
         0x0B: 4, 0x0C: 4, 0x0D: 2, 0x0E: 4, 0x0F: 4, 0x10: 8, 0x11: 1, 0x15: 2, 0x16: 2, 0x1A: 6,
         0x1B: 6, 0x1C: 0, 0x1D: 6, 0x1E: 0, 0x1F: 6, 0x20: 8, 0x21: 4, 0x22: 6, 0x23: 2,
         0x30: 8, 0x31: 8, 0x32: 8, 0x33: 8, 0x34: 8, 0x38: 0, 0x39: 0, 0x3A: 0, 0x3B: 0, 0x3C: 0,
         0x40: 8, 0x41: 8, 0x42: 8, 0x43: 8, 0x44: 8, 0x48: 0, 0x49: 0, 0x4A: 0, 0x4B: 0, 0x4C: 0,
         0x50: 8, 0x51: 8, 0x52: 8, 0x53: 8, 0x54: 8, 0x58: 0, 0x59: 0, 0x5A: 0, 0x5B: 0, 0x5C: 0,
         0x60: 12, 0x61: 12, 0x62: 12, 0x63: 12, 0x64: 12, 0x68: 4, 0x69: 4, 0x6A: 4, 0x6B: 4, 0x6C: 4,
         0xA0: 2, 0x02FF: 2, 0x0C00: 24, 0x00FF: 0}
NAMES = {0x01: "Clip", 0x03: "TxFont", 0x04: "TxFace", 0x05: "TxMode", 0x07: "PnSize", 0x08: "PnMode",
         0x09: "PnPat", 0x0A: "FillPat", 0x0D: "TxSize", 0x0E: "FgColor", 0x0F: "BkColor", 0x1A: "RGBFgCol",
         0x1B: "RGBBkCol", 0x1E: "DefHilite", 0x1F: "OpColor", 0x20: "Line", 0x21: "LineFrom",
         0x22: "ShortLine", 0x23: "ShortLineFrom", 0x28: "LongText", 0x29: "DHText", 0x2A: "DVText",
         0x2B: "DHDVText", 0x2C: "fontName", 0x2E: "glyphState", 0x30: "frameRect", 0x31: "paintRect",
         0x32: "eraseRect", 0x34: "fillRect", 0x38: "frameSameRect", 0x40: "frameRRect", 0x41: "paintRRect",
         0x50: "frameOval", 0x51: "paintOval", 0x60: "frameArc", 0x70: "framePoly", 0x71: "paintPoly",
         0x80: "frameRgn", 0x81: "paintRgn", 0x90: "BitsRect", 0x91: "BitsRgn", 0x98: "PackBitsRect",
         0x99: "PackBitsRgn", 0xA0: "ShortComment", 0xA1: "LongComment", 0xFF: "End", 0x0C00: "HeaderOp",
         0x1101: "Version1", 0x02FF: "Version"}


def walk(d, limit):
    p = 10
    v2 = d[10:12] == b"\x00\x11"
    p = 12 if v2 else 12  # v1: 0x1101 at 10; v2: 0x0011 0x02FF
    if v2:
        p = 14
    out = []
    while p < len(d) and len(out) < limit:
        if v2:
            if p & 1:
                p += 1
            op = struct.unpack_from(">H", d, p)[0]
            p += 2
        else:
            op = d[p]
            p += 1
        start = p
        name = NAMES.get(op, "%04x" % op)
        info = ""
        if op == 0xFF:
            out.append((start, name, ""))
            break
        if op in (0x01, 0x70, 0x71, 0x72, 0x73, 0x74, 0x80, 0x81, 0x82, 0x83, 0x84):
            n = struct.unpack_from(">H", d, p)[0]
            p += n
        elif op == 0x28:
            info = "at %s" % (struct.unpack_from(">hh", d, p),)
            n = d[p + 4]
            info += " %r" % d[p + 5:p + 5 + n].decode("mac_roman")
            p += 5 + n
        elif op in (0x29, 0x2A):
            n = d[p + 1]
            info = "d=%d %r" % (d[p], d[p + 2:p + 2 + n].decode("mac_roman"))
            p += 2 + n
        elif op == 0x2B:
            n = d[p + 2]
            info = "dh=%d dv=%d %r" % (d[p], d[p + 1], d[p + 3:p + 3 + n].decode("mac_roman"))
            p += 3 + n
        elif op in (0x2C, 0xA1, 0x2E):
            if op == 0xA1:
                n = struct.unpack_from(">H", d, p + 2)[0]
                p += 4 + n
            else:
                n = struct.unpack_from(">H", d, p)[0]
                if op == 0x2C:
                    info = "%d %r" % (struct.unpack_from(">h", d, p + 2)[0], d[p + 5:p + 5 + d[p + 4]].decode("mac_roman"))
                p += 2 + n
        elif op in (0x90, 0x91, 0x98, 0x99):
            out.append((start, name, "(bitmap; stop listing)"))
            break
        elif op in FIXED and FIXED[op] is not None:
            n = FIXED[op]
            if not v2 and op in (0x03, 0x05, 0x08, 0x0D, 0x15, 0x16, 0x23):
                pass
            raw = d[p:p + n]
            if op in (0x03, 0x0D, 0x05):
                info = str(struct.unpack_from(">h", raw)[0])
            elif op == 0x04:
                info = str(raw[0])
            elif op in (0x1A, 0x1B):
                info = str(struct.unpack_from(">HHH", raw))
            elif op in (0x30, 0x31, 0x32, 0x34, 0x40, 0x41, 0x50, 0x51):
                info = str(struct.unpack_from(">hhhh", raw))
            elif op == 0x20:
                info = str(struct.unpack_from(">hhhh", raw))
            elif op == 0x07:
                info = str(struct.unpack_from(">hh", raw))
            p += n
        else:
            out.append((start, name, "(unknown size; stop)"))
            break
        out.append((start, name, info))
    return out


def main():
    path, rid = sys.argv[1], int(sys.argv[2])
    limit = int(sys.argv[3]) if len(sys.argv) > 3 else 400
    for r in rsrc.parse(open(path, "rb").read()):
        if r["type"] == "PICT" and r["id"] == rid:
            d = r["data"]
            print("PICT %d size %d frame %s" % (rid, len(d), struct.unpack_from(">hhhh", d, 2)))
            for off, name, info in walk(d, limit):
                print("  %6d %-14s %s" % (off, name, info))


if __name__ == "__main__":
    main()
