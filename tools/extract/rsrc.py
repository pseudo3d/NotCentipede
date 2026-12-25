"""Classic Mac resource fork reader.

Usage:
  python -I rsrc.py list    <file.rsrc>
  python -I rsrc.py extract <file.rsrc> <TYPE> <outdir>
"""
import os
import struct
import sys


def parse(b):
    doff, moff, dlen, mlen = struct.unpack_from(">IIII", b, 0)
    m = b[moff:moff + mlen]
    tl_off, nl_off = struct.unpack_from(">HH", m, 24)
    ntypes = struct.unpack_from(">H", m, tl_off)[0] + 1
    out = []
    for i in range(ntypes):
        t, n, ref = struct.unpack_from(">4sHH", m, tl_off + 2 + 8 * i)
        for j in range(n + 1):
            rid, noff, attr_off = struct.unpack_from(">hHI", m, tl_off + ref + 12 * j)
            attrs, off = attr_off >> 24, attr_off & 0xFFFFFF
            name = None
            if noff != 0xFFFF:
                nl = m[nl_off + noff]
                name = m[nl_off + noff + 1:nl_off + noff + 1 + nl].decode("mac_roman")
            ln = struct.unpack_from(">I", b, doff + off)[0]
            out.append(dict(type=t.decode("mac_roman"), id=rid, name=name, attrs=attrs,
                            data=b[doff + off + 4:doff + off + 4 + ln]))
    return out


def main():
    cmd, path = sys.argv[1], sys.argv[2]
    rs = parse(open(path, "rb").read())
    if cmd == "list":
        from collections import OrderedDict
        by = OrderedDict()
        for r in rs:
            by.setdefault(r["type"], []).append(r)
        for t, items in by.items():
            total = sum(len(r["data"]) for r in items)
            print("%-4s x%-4d %8d bytes" % (t, len(items), total))
        for r in rs:
            if r["type"] in ("CODE", "cfrg", "SIZE", "vers"):
                print("  %s %d %r len=%d attrs=%#x" % (r["type"], r["id"], r["name"], len(r["data"]), r["attrs"]))
    elif cmd == "extract":
        t, outdir = sys.argv[3], sys.argv[4]
        os.makedirs(outdir, exist_ok=True)
        for r in rs:
            if r["type"] == t:
                fn = os.path.join(outdir, "%s_%d.bin" % (t.strip(), r["id"]))
                open(fn, "wb").write(r["data"])
                print(fn, len(r["data"]))


if __name__ == "__main__":
    main()
