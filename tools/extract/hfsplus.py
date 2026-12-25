"""Minimal read-only HFS+ reader (handles an HFS wrapper with embedded HFS+).

Usage:
  python -I hfsplus.py find    <image> <substring>
  python -I hfsplus.py list    <image> [path-prefix]
  python -I hfsplus.py extract <image> <cnid> <outdir>
"""
import os
import struct
import sys


def be(fmt, b, o=0):
    return struct.unpack_from(">" + fmt, b, o)


class HFSPlus:
    def __init__(self, path):
        self.f = open(path, "rb")
        self.base = 0
        mdb = self.read(1024, 162)
        if mdb[0:2] == b"BD":
            if mdb[124:126] != b"H+":
                raise SystemExit("plain HFS volume without embedded HFS+; use hfs.py")
            blksz = be("I", mdb, 20)[0]
            alblst = be("H", mdb, 28)[0]
            start, _ = be("HH", mdb, 126)
            self.base = alblst * 512 + start * blksz
        vh = self.read(self.base + 1024, 512)
        if vh[0:2] not in (b"H+", b"HX"):
            raise SystemExit("no HFS+ volume header (got %r)" % vh[0:2])
        self.blksz = be("I", vh, 40)[0]
        self.overflow = {}
        self.xt = self.fork(3, 0, vh[192:272], use_overflow=False)
        self._load_overflow()
        self.ct = self.fork(4, 0, vh[272:352])

    def read(self, off, n):
        self.f.seek(off)
        return self.f.read(n)

    @staticmethod
    def exts(b):
        return [be("II", b, i) for i in range(0, 64, 8)]

    def fork(self, cnid, ftype, forkdata, use_overflow=True):
        length = be("Q", forkdata, 0)[0]
        total = be("I", forkdata, 12)[0]
        ex = [e for e in self.exts(forkdata[16:80]) if e[1]]
        if use_overflow:
            have = sum(c for _, c in ex)
            while have < total:
                more = self.overflow.get((ftype, cnid, have))
                if not more:
                    break
                ex += [e for e in more if e[1]]
                have = sum(c for _, c in ex)
        out = bytearray()
        for s, c in ex:
            out += self.read(self.base + s * self.blksz, c * self.blksz)
        if len(out) < length:
            print("warning: cnid %d fork %d short (%d < %d)" % (cnid, ftype, len(out), length), file=sys.stderr)
        return bytes(out[:length])

    @staticmethod
    def leaves(tree):
        node_size = be("H", tree, 32)[0]
        node = be("I", tree, 24)[0]
        while node:
            nd = tree[node * node_size:(node + 1) * node_size]
            flink = be("I", nd, 0)[0]
            kind = be("b", nd, 8)[0]
            nrecs = be("H", nd, 10)[0]
            if kind != -1:
                break
            offs = [be("H", nd, node_size - 2 * (i + 1))[0] for i in range(nrecs + 1)]
            for i in range(nrecs):
                yield nd[offs[i]:offs[i + 1]]
            node = flink

    def _load_overflow(self):
        for r in self.leaves(self.xt):
            klen, ftype, _, fid, sb = be("HBBII", r, 0)
            self.overflow[(ftype, fid, sb)] = self.exts(r[2 + klen:2 + klen + 64])

    def catalog(self):
        for r in self.leaves(self.ct):
            klen, parent, nlen = be("HIH", r, 0)
            name = r[8:8 + 2 * nlen].decode("utf-16-be")
            d = r[2 + klen:]
            t = be("h", d, 0)[0]
            if t == 1:
                yield dict(kind="dir", parent=parent, name=name, cnid=be("I", d, 8)[0])
            elif t == 2:
                yield dict(kind="file", parent=parent, name=name, cnid=be("I", d, 8)[0],
                           type=d[48:52].decode("mac_roman"), creator=d[52:56].decode("mac_roman"),
                           finfo=d[48:64], dfork=d[88:168], rfork=d[168:248],
                           dlen=be("Q", d, 88)[0], rlen=be("Q", d, 168)[0])

    def entries(self):
        es = list(self.catalog())
        dirs = {e["cnid"]: e for e in es if e["kind"] == "dir"}
        for e in es:
            parts, p = [e["name"]], e["parent"]
            while p in dirs and p != 1:
                parts.append(dirs[p]["name"])
                p = dirs[p]["parent"]
            e["path"] = ":".join(reversed(parts))
        return es


def show(e):
    if e["kind"] == "file":
        return "file cnid=%d %s/%s data=%d rsrc=%d  %s" % (e["cnid"], e["type"], e["creator"], e["dlen"], e["rlen"], e["path"])
    return "dir  cnid=%d  %s" % (e["cnid"], e["path"])


def main():
    cmd, image = sys.argv[1], sys.argv[2]
    v = HFSPlus(image)
    if cmd == "find":
        n = sys.argv[3].lower()
        for e in v.entries():
            if n in e["name"].lower():
                print(show(e))
    elif cmd == "list":
        pre = sys.argv[3] if len(sys.argv) > 3 else ""
        for e in v.entries():
            if e["path"].startswith(pre):
                print(show(e))
    elif cmd == "extract":
        cnid, outdir = int(sys.argv[3]), sys.argv[4]
        os.makedirs(outdir, exist_ok=True)
        for e in v.catalog():
            if e["kind"] == "file" and e["cnid"] == cnid:
                safe = "".join(c if c.isalnum() or c in " ._-" else "_" for c in e["name"])
                for suffix, data in ((".data", v.fork(cnid, 0, e["dfork"])),
                                     (".rsrc", v.fork(cnid, 0xFF, e["rfork"])),
                                     (".finf", e["finfo"])):
                    with open(os.path.join(outdir, safe + suffix), "wb") as o:
                        o.write(data)
                print("extracted %s (%s/%s) data=%d rsrc=%d" % (e["name"], e["type"], e["creator"], e["dlen"], e["rlen"]))
                return
        raise SystemExit("cnid not found")


if __name__ == "__main__":
    main()
