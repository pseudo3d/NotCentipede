"""PEF (Preferred Executable Format) container summary: sections, imports, exports.

Usage: python -I pef.py <file>
"""
import struct
import sys

KINDS = {0: "code", 1: "unpackedData", 2: "patternInitData", 3: "constant", 4: "loader",
         5: "debug", 6: "executableData", 7: "exception", 8: "traceback"}
SYMCLASS = {0: "code", 1: "data", 2: "tvect", 3: "toc", 4: "glue"}


def cstr(b, o):
    e = b.index(b"\0", o)
    return b[o:e].decode("mac_roman")


def main():
    b = open(sys.argv[1], "rb").read()
    assert b[:8] == b"Joy!peff", b[:8]
    arch = b[8:12].decode()
    nsec, ninst = struct.unpack_from(">HH", b, 32)
    print("architecture=%s sections=%d instantiated=%d" % (arch, nsec, ninst))
    loader = None
    for i in range(nsec):
        name_off, addr, total, unpacked, clen, coff, kind, share, align, _ = struct.unpack_from(
            ">iIIIIIBBBB", b, 40 + 28 * i)
        print("  section %d %-15s container=%7d unpacked=%7d offset=%#x" % (
            i, KINDS.get(kind, kind), clen, unpacked, coff))
        if kind == 4:
            loader = b[coff:coff + clen]
    L = loader
    (main_s, main_o, init_s, init_o, term_s, term_o, nlib, nsym, nrel, rel_off,
     str_off, hash_off, hash_pow, nexp) = struct.unpack_from(">iIiIiIIIIIIIII", L, 0)
    print("main=sec%d+%#x init=sec%d+%#x term=sec%d+%#x" % (main_s, main_o, init_s, init_o, term_s, term_o))
    print("imported libraries=%d symbols=%d exports=%d" % (nlib, nsym, nexp))
    sym_base = 56 + 24 * nlib
    for i in range(nlib):
        noff, oldv, curv, cnt, first, opts = struct.unpack_from(">IIIIIB", L, 56 + 24 * i)
        weak = " (weak)" if opts & 0x40 else ""
        print("\n[%s]%s %d symbols" % (cstr(L, str_off + noff), weak, cnt))
        names = []
        for j in range(first, first + cnt):
            v = struct.unpack_from(">I", L, sym_base + 4 * j)[0]
            cls = SYMCLASS.get((v >> 24) & 0x0F, "?")
            w = "?" if v & 0x80000000 else ""
            n = cstr(L, str_off + (v & 0xFFFFFF))
            names.append(n + w + ("" if cls == "tvect" else "[%s]" % cls))
        print("  " + ", ".join(names))
    if nexp:
        # export symbol table follows hash table and key table
        hash_n = 1 << hash_pow
        key_off = hash_off + 4 * hash_n
        exp_off = key_off + 4 * nexp
        print("\nexports:")
        for k in range(nexp):
            key = struct.unpack_from(">I", L, key_off + 4 * k)[0]
            ln = key >> 16
            cls_name, val, sec = struct.unpack_from(">IIh", L, exp_off + 10 * k)
            noff = cls_name & 0xFFFFFF
            n = L[str_off + noff:str_off + noff + ln].decode("mac_roman")
            print("  %s sec%d+%#x" % (n, sec, val))


if __name__ == "__main__":
    main()
