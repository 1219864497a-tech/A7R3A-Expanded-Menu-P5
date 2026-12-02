"""最小 ext2 读取器：列目录、按名字提取文件。

不依赖任何外部库（只读，绝不写回镜像）。

    python tools/ext2_extract.py dumps/n15.bin --list /lib
    python tools/ext2_extract.py dumps/n15.bin --find libObj.so viewUnified2.so im.elf --out extracted
"""

from __future__ import annotations

import argparse
import hashlib
import struct
import sys
from pathlib import Path

S_IFMT = 0xF000
S_IFDIR = 0x4000
S_IFREG = 0x8000
S_IFLNK = 0xA000


class Ext2:
    def __init__(self, data: bytes):
        self.d = data
        if len(data) < 2048:
            raise ValueError("镜像太小")
        sb = data[1024:2048]
        self.magic = struct.unpack_from("<H", sb, 56)[0]
        if self.magic != 0xEF53:
            raise ValueError(f"不是 ext2（magic=0x{self.magic:04X}）")
        self.blocks_count = struct.unpack_from("<I", sb, 4)[0]
        self.first_data_block = struct.unpack_from("<I", sb, 20)[0]
        self.bs = 1024 << struct.unpack_from("<I", sb, 24)[0]
        self.bpg = struct.unpack_from("<I", sb, 32)[0]
        self.ipg = struct.unpack_from("<I", sb, 40)[0]
        self.inode_size = struct.unpack_from("<H", sb, 88)[0] or 128
        self.gd_start = (self.first_data_block + 1) * self.bs
        self._per = self.bs // 4

    # ---------------------------------------------------------------- inode
    def _inode_table(self, group: int) -> int:
        off = self.gd_start + group * 32
        return struct.unpack_from("<I", self.d, off + 8)[0]

    def inode(self, n: int) -> tuple[int, int, bytes]:
        g, idx = (n - 1) // self.ipg, (n - 1) % self.ipg
        off = self._inode_table(g) * self.bs + idx * self.inode_size
        raw = self.d[off:off + self.inode_size]
        mode = struct.unpack_from("<H", raw, 0)[0]
        size = struct.unpack_from("<I", raw, 4)[0]
        return mode, size, raw

    def _indirect(self, blk: int) -> list[int]:
        vals = struct.unpack_from("<%dI" % self._per, self.d, blk * self.bs)
        return [v for v in vals if v]

    def _blocks(self, raw: bytes, size: int) -> list[int]:
        ptrs = struct.unpack_from("<15I", raw, 40)
        need = (size + self.bs - 1) // self.bs
        out = [b for b in ptrs[:12] if b]
        if len(out) < need and ptrs[12]:
            out += self._indirect(ptrs[12])
        if len(out) < need and ptrs[13]:
            for b in self._indirect(ptrs[13]):
                out += self._indirect(b)
        return out[:need]

    def read(self, n: int) -> bytes:
        mode, size, raw = self.inode(n)
        if (mode & S_IFMT) == S_IFLNK and size <= 60:
            return raw[40:40 + size]
        if (mode & S_IFMT) == S_IFLNK:
            return self.read(struct.unpack_from("<I", raw, 40)[0])
        return b"".join(self.d[b * self.bs:(b + 1) * self.bs] for b in self._blocks(raw, size))[:size]

    def readdir(self, n: int) -> list[tuple[int, str]]:
        data = self.read(n)
        out, pos = [], 0
        while pos + 8 <= len(data):
            ino = struct.unpack_from("<I", data, pos)[0]
            rec = struct.unpack_from("<H", data, pos + 4)[0]
            nlen = data[pos + 6]
            name = data[pos + 8:pos + 8 + nlen].decode("latin1")
            if ino and name not in (".", ".."):
                out.append((ino, name))
            if rec == 0:
                break
            pos += rec
        return out

    # ---------------------------------------------------------------- walk
    def walk(self, start: int = 2, prefix: str = ""):
        for ino, name in self.readdir(start):
            path = f"{prefix}/{name}"
            mode, size, raw = self.inode(ino)
            kind = mode & S_IFMT
            if kind == S_IFDIR:
                yield path, ino, "dir", 0
                yield from self.walk(ino, path)
            elif kind == S_IFLNK:
                yield path, ino, "link", size
            elif kind == S_IFREG:
                yield path, ino, "file", size


def main(argv: list[str]) -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("image")
    ap.add_argument("--list", default=None, help="列出某个目录，如 /lib")
    ap.add_argument("--find", nargs="*", default=[], help="按文件名精确匹配并提取")
    ap.add_argument("--out", default=None, help="提取到哪里")
    ap.add_argument("--tree", action="store_true", help="统计各目录文件数")
    args = ap.parse_args(argv[1:])

    data = Path(args.image).read_bytes()
    fs = Ext2(data)
    print(f"{args.image}  ext2  block={fs.bs}B  blocks={fs.blocks_count}  inode={fs.inode_size}B")

    if args.tree:
        counts: dict[str, int] = {}
        for path, _ino, kind, size in fs.walk():
            if kind == "file":
                counts[path.rsplit("/", 1)[0]] = counts.get(path.rsplit("/", 1)[0], 0) + 1
        for d in sorted(counts, key=lambda k: -counts[k])[:20]:
            print(f"  {counts[d]:5d}  {d or '/'}")

    if args.list is not None:
        target = args.list.rstrip("/") or "/"
        for path, ino, kind, size in fs.walk():
            parent = path.rsplit("/", 1)[0] or "/"
            if parent == target:
                print(f"  {kind:<5} {size:>10,}  inode={ino:<6} {path.rsplit('/',1)[-1]}")

    if args.find:
        wanted = {w: None for w in args.find}
        hits = []
        for path, ino, kind, size in fs.walk():
            base = path.rsplit("/", 1)[-1]
            if base in wanted and kind != "dir":
                hits.append((path, ino, size))
        outdir = Path(args.out) if args.out else None
        if outdir:
            outdir.mkdir(parents=True, exist_ok=True)
        for path, ino, size in hits:
            name = path.rsplit("/", 1)[-1]
            blob = fs.read(ino)
            digest = hashlib.sha256(blob).hexdigest()
            print(f"  {path}\n      {len(blob):,} B  sha256={digest[:16]}…")
            if outdir:
                dest = outdir / name
                dest.write_bytes(blob)
        print(f"\n命中 {len(hits)} 个")
        if outdir:
            print(f"已提取到 {outdir}")

    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
