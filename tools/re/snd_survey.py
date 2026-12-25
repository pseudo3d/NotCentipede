"""Survey 'snd ' resources: format, commands and sampled-sound header.

Usage: python snd_survey.py <file.rsrc> [...]
"""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "extract"))
import rsrc  # noqa: E402

ENC = {0x00: "std", 0xFF: "ext", 0xFE: "cmp"}


def header_offset(d):
    fmt = struct.unpack_from(">H", d, 0)[0]
    if fmt == 1:
        nmod = struct.unpack_from(">H", d, 2)[0]
        o = 4 + 6 * nmod
    elif fmt == 2:
        o = 4
    else:
        return fmt, None, []
    ncmd = struct.unpack_from(">H", d, o)[0]
    cmds = []
    hdr = None
    for i in range(ncmd):
        cmd, p1, p2 = struct.unpack_from(">HhI", d, o + 2 + 8 * i)
        cmds.append("%04X" % cmd)
        if cmd & 0x7FFF in (0x50, 0x51):  # soundCmd, bufferCmd
            hdr = p2
    return fmt, hdr, cmds


def describe(d):
    fmt, h, cmds = header_offset(d)
    if h is None:
        return "format %d cmds=%s (no sound header)" % (fmt, cmds)
    ptr, length, rate, loop_s, loop_e, enc, base = struct.unpack_from(">IIIIIBB", d, h)
    rate_hz = rate / 65536.0
    if enc == 0x00:
        frames, ch, bits = length, 1, 8
        extra = ""
    else:
        ch = length
        frames = struct.unpack_from(">I", d, h + 22)[0]
        bits = struct.unpack_from(">H", d, h + 48)[0] if enc == 0xFF else 0
        extra = ""
        if enc == 0xFE:
            fmt_code = d[h + 40:h + 44].decode("mac_roman")
            extra = " codec=%s" % fmt_code
    loop = " loop=%d-%d" % (loop_s, loop_e) if loop_e > loop_s else ""
    return "fmt%d %s %dch %dbit %.1fHz frames=%d (%.2fs)%s%s cmds=%s" % (
        fmt, ENC.get(enc, "%02X" % enc), ch, bits, rate_hz, frames, frames / rate_hz if rate_hz else 0,
        loop, extra, ",".join(cmds))


def main():
    for path in sys.argv[1:]:
        print("==", os.path.basename(path))
        for r in rsrc.parse(open(path, "rb").read()):
            if r["type"] == "snd ":
                print("  snd %5d %-24s %s" % (r["id"], repr(r["name"]), describe(r["data"])))


if __name__ == "__main__":
    main()
