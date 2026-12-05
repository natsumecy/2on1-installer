"""Build the installer's data pack from a stock romfs and a basic build of 2on1 UI.

Pack (little-endian):
  b'2O1P', u32 version (1), u32 target count, then per target:
    u16 path length, path ('<tid>/romfs/...'), u8 kind (0 SZS, 1 RAW, 2 ZCMP),
    20 bytes stock SHA-1, 20 bytes expected SHA-1 (SZS/RAW: the output file; ZCMP: its
    decompressed payload), u32 op count, ops:
      u8 type (0 DELTA, 1 TEXTURES), u16 name length, name (file inside the archive; empty
      for RAW/ZCMP), u32 data length, data
DELTA data is a tools/delta.py delta. Textures (type 1) are generated on the console; until then
--private-textures ships them as deltas, which carries console-derived data: such a pack is for
testing only and must never be published.

usage: mkpack.py <2on1-ui> <stock-romfs> <basic-out> <out.pack> [--private-textures]
"""
import hashlib, os, struct, sys, zlib

ui, stock, built, dst = sys.argv[1:5]
private = '--private-textures' in sys.argv
sys.path.insert(0, ui)
sys.path.insert(0, os.path.dirname(__file__))
import delta
from twoonone.formats import yaz0, sarc

root = os.path.join(built, 'atmosphere', 'contents')
SZS, RAW, ZCMP = 0, 1, 2


def op(kind, name, data):
    n = name.encode()
    return struct.pack('<BH', kind, len(n)) + n + struct.pack('<I', len(data)) + data


targets, literal = [], 0
for d, _, fs in sorted(os.walk(root)):
    for f in sorted(fs):
        if f == 'fsmitm.flag':
            continue
        rel = os.path.relpath(os.path.join(d, f), root)
        s = open(os.path.join(stock, rel), 'rb').read()
        e = open(os.path.join(root, rel), 'rb').read()
        ops = []
        if f.endswith('.szs'):
            kind, expect = SZS, e
            a, b = sarc.read(yaz0.decompress(e)), sarc.read(yaz0.decompress(s))
            for name, v in a.items():
                if b.get(name) == v:
                    continue
                if name.endswith('.bntx') and not private:
                    raise SystemExit('textures need the on-console generator (or --private-textures)')
                dd = delta.encode(b[name], v)
                literal += delta.literal_bytes(dd)
                ops.append(op(0, name, dd))
        elif s[:4] == b'ZCMP':
            kind = ZCMP
            ds, de = zlib.decompress(s[0x80:]), zlib.decompress(e[0x80:])
            dd = delta.encode(ds, de)
            literal += delta.literal_bytes(dd)
            ops.append(op(0, '', dd))
            expect = de
        else:
            kind, expect = RAW, e
            dd = delta.encode(s, e)
            literal += delta.literal_bytes(dd)
            ops.append(op(0, '', dd))
        p = rel.encode()
        targets.append(struct.pack('<H', len(p)) + p + bytes([kind]) + hashlib.sha1(s).digest() +
                       hashlib.sha1(expect).digest() + struct.pack('<I', len(ops)) + b''.join(ops))
out = b'2O1P' + struct.pack('<II', 1, len(targets)) + b''.join(targets)
open(dst, 'wb').write(out)
print('%d targets, %d KB, literal %d KB%s' % (len(targets), len(out) // 1024, literal // 1024,
                                              '  (PRIVATE: contains texture data)' if private else ''))
