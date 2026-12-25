"""Minimal read-only HFS (classic, 'BD') reader.

Usage:
  python -I hfs.py find  <image> <substring>
  python -I hfs.py extract <image> <cnid> <outdir>
"""
import os
import struct
import sys

MAC = "mac_roman"


class HFS:
    def __init__(self, path):
        self.f = open(path, "rb")
        mdb = self.read(1024, 162)
        if mdb[0:2] != b"BD":
            raise SystemExit("not a classic HFS volume (signature %r)" % mdb[0:2])
        self.blksz = struct.unpack(">I", mdb[20:24])[0]
        self.alblst = struct.unpack(">H", mdb[28:30])[0]
        n = mdb[36]
        self.volname = mdb[37:37 + n].decode(MAC)
        self.xt_size = struct.unpack(">I", mdb[130:134])[0]
        self.xt_ext = self._ext(mdb[134:146])
        self.ct_size = struct.unpack(">I", mdb[146:150])[0]
        self.ct_ext = self._ext(mdb[150:162])
        self.overflow = {}
        self.xt = self.fork_bytes(3, 0, self.xt_ext, self.xt_size, use_overflow=False)
        self._load_overflow()
        self.ct = self.fork_bytes(4, 0, self.ct_ext, self.ct_size)

    def read(self, off, n):
        self.f.seek(off)
        return self.f.read(n)

    @staticmethod
    def _ext(b):
        return [struct.unpack(">HH", b[i:i + 4]) for i in range(0, 12, 4)]

    def fork_bytes(self, cnid, fork, extents, length, use_overflow=True):
        exts = [e for e in extents if e[1]]
        if use_overflow:
            have = sum(c for _, c in exts)
            while have * self.blksz < length:
                more = self.overflow.get((fork, cnid, have))
                if not more:
                    break
                exts += [e for e in more if e[1]]
                have = sum(c for _, c in exts)
        out = bytearray()
        for start, count in exts:
            out += self.read(self.alblst * 512 + start * self.blksz, count * self.blksz)
        if len(out) < length:
            print("warning: cnid %d fork %d short (%d < %d)" % (cnid, fork, len(out), length), file=sys.stderr)
        return bytes(out[:length])

    @staticmethod
    def leaf_records(tree):
        hdr = tree[14:14 + 106]
        node_size = struct.unpack(">H", hdr[18:20])[0]
        node = struct.unpack(">I", hdr[10:14])[0]  # first leaf
        while node:
            nd = tree[node * node_size:(node + 1) * node_size]
            flink, _, ntype, _, nrecs = struct.unpack(">IIbBH", nd[:12])
            if ntype != -1:
                break
            for i in range(nrecs):
                o = struct.unpack(">H", nd[node_size - 2 * (i + 1):node_size - 2 * i])[0]
                o2 = struct.unpack(">H", nd[node_size - 2 * (i + 2):node_size - 2 * (i + 1)])[0]
                yield nd[o:o2]
            node = flink

    def _load_overflow(self):
        for rec in self.leaf_records(self.xt):
            klen = rec[0]
            fork, fid, sb = struct.unpack(">BIH", rec[1:8])
            d = rec[(klen + 2) & ~1:]
            self.overflow[(fork, fid, sb)] = self._ext(d[:12])

    def catalog(self):
        for rec in self.leaf_records(self.ct):
            klen = rec[0]
            if klen == 0:
                continue
            parid = struct.unpack(">I", rec[2:6])[0]
            nl = rec[6]
            name = rec[7:7 + nl].decode(MAC)
            d = rec[(klen + 2) & ~1:]
            t = d[0]
            if t == 1:
                yield dict(kind="dir", parent=parid, name=name, cnid=struct.unpack(">I", d[6:10])[0])
            elif t == 2:
                yield dict(
                    kind="file", parent=parid, name=name,
                    type=d[4:8].decode(MAC), creator=d[8:12].decode(MAC),
                    finfo=d[4:20],
                    cnid=struct.unpack(">I", d[20:24])[0],
                    dlen=struct.unpack(">I", d[26:30])[0],
                    rlen=struct.unpack(">I", d[36:40])[0],
                    dext=self._ext(d[74:86]), rext=self._ext(d[86:98]),
                )

    def paths(self):
        entries = list(self.catalog())
        dirs = {e["cnid"]: e for e in entries if e["kind"] == "dir"}

        def path(e):
            parts = [e["name"]]
            p = e["parent"]
            while p in dirs and p != 1:
                parts.append(dirs[p]["name"])
                p = dirs[p]["parent"]
            return ":".join(reversed(parts))

        for e in entries:
            e["path"] = path(e)
        return entries


def main():
    cmd, image = sys.argv[1], sys.argv[2]
    v = HFS(image)
    if cmd == "find":
        needle = sys.argv[3].lower()
        for e in v.paths():
            if needle in e["name"].lower():
                if e["kind"] == "file":
                    print("file cnid=%d %s/%s data=%d rsrc=%d  %s" % (
                        e["cnid"], e["type"], e["creator"], e["dlen"], e["rlen"], e["path"]))
                else:
                    print("dir  cnid=%d  %s" % (e["cnid"], e["path"]))
    elif cmd == "list":
        prefix = sys.argv[3] if len(sys.argv) > 3 else ""
        for e in v.paths():
            if e["path"].startswith(prefix):
                extra = " %s/%s data=%d rsrc=%d cnid=%d" % (e["type"], e["creator"], e["dlen"], e["rlen"], e["cnid"]) if e["kind"] == "file" else ""
                print("%s %s%s" % (e["kind"], e["path"], extra))
    elif cmd == "extract":
        cnid, outdir = int(sys.argv[3]), sys.argv[4]
        os.makedirs(outdir, exist_ok=True)
        for e in v.catalog():
            if e["kind"] == "file" and e["cnid"] == cnid:
                safe = "".join(c if c.isalnum() or c in " ._-" else "_" for c in e["name"])
                with open(os.path.join(outdir, safe + ".data"), "wb") as o:
                    o.write(v.fork_bytes(cnid, 0x00, e["dext"], e["dlen"]))
                with open(os.path.join(outdir, safe + ".rsrc"), "wb") as o:
                    o.write(v.fork_bytes(cnid, 0xFF, e["rext"], e["rlen"]))
                with open(os.path.join(outdir, safe + ".finf"), "wb") as o:
                    o.write(e["finfo"])
                print("extracted %s (%s/%s) data=%d rsrc=%d" % (e["name"], e["type"], e["creator"], e["dlen"], e["rlen"]))
                return
        raise SystemExit("cnid not found")


if __name__ == "__main__":
    main()
