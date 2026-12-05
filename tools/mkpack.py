"""Build the installer's data pack from a stock romfs and a basic build of 2on1 UI.

Pack (little-endian):
  b'2O1P', u32 version (2), u32 managed path count, managed paths (u16 length + path each: every
  file any 2on1 build may install, from 2on1-ui targets.json, removed before installing),
  u32 target count, then per target:
    u16 path length, path ('<tid>/romfs/...'), u8 kind (0 SZS, 1 RAW, 2 ZCMP),
    20 bytes stock SHA-1, 20 bytes expected SHA-1 (SZS/RAW: the output file; ZCMP: its
    decompressed payload), u32 op count, ops:
      u8 type (0 DELTA, 1 TEXTURES), u16 name length, name (file inside the archive; empty
      for RAW/ZCMP), u32 data length, data
DELTA data is a tools/delta.py delta. TEXTURES (a BNTX with stock-derived textures, tools/texops.py):
  u32 delta length, delta from the stock BNTX to a template (the output with those textures
  blanked), u16 count, then per texture: u8 op (source/core/texops.h), u16 name length, name.
--private-textures ships BNTX files as plain deltas instead (console-derived data: testing only,
never publish).

usage: mkpack.py <2on1-ui> <stock-romfs> <basic-out> <out.pack> [--private-textures]
"""
import hashlib, os, struct, sys, zlib

ui, stock, built, dst = sys.argv[1:5]
private = '--private-textures' in sys.argv
sys.path.insert(0, ui)
sys.path.insert(0, os.path.dirname(__file__))
import delta
from texops import OPS
from twoonone.formats import yaz0, sarc, bntx

root = os.path.join(built, 'atmosphere', 'contents')
SZS, RAW, ZCMP = 0, 1, 2


def op(kind, name, data):
    n = name.encode()
    return struct.pack('<BH', kind, len(n)) + n + struct.pack('<I', len(data)) + data


def template(stock_bntx, out_bntx):
    """The output BNTX with its stock-derived textures blanked, and those textures' (name, op)."""
    tpl = bytearray(out_bntx)
    derived = []
    for t in bntx.textures(out_bntx):
        o = OPS.get(t['name'])
        if o is None or bntx.raw(out_bntx, t) == bntx.raw(stock_bntx, bntx.texture(stock_bntx, t['name'])):
            continue
        if o == 4:                                   # start ring atlas: only cell 0 is stock-derived
            bh = 1 << (t['layout'] & 7)
            gw = ((t['w'] + 3) // 4 * 8 + 63) // 64
            for by in range(32):
                for bx in range(32):
                    a = t['data'] + bntx._gob(bx * 8, by, gw, bh)
                    tpl[a:a + 8] = bytes(8)
        else:
            tpl[t['data']:t['data'] + t['size']] = bytes(t['size'])
        derived.append((t['name'], o))
    return bytes(tpl), derived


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
                    tpl, derived = template(b[name], v)
                    dd = delta.encode(b[name], tpl)
                    literal += delta.literal_bytes(dd)
                    body = struct.pack('<I', len(dd)) + dd + struct.pack('<H', len(derived))
                    for n, o in derived:
                        nb = n.encode()
                        body += struct.pack('<BH', o, len(nb)) + nb
                    ops.append(op(1, name, body))
                    continue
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
import json
managed = [e['path'] for e in json.load(open(os.path.join(ui, 'twoonone', 'targets.json')))['archives'] +
           json.load(open(os.path.join(ui, 'twoonone', 'targets.json')))['files']]
mp = b''.join(struct.pack('<H', len(m.encode())) + m.encode() for m in managed)
out = (b'2O1P' + struct.pack('<II', 2, len(managed)) + mp + struct.pack('<I', len(targets)) +
       b''.join(targets))
open(dst, 'wb').write(out)
print('%d targets, %d KB, literal %d KB%s' % (len(targets), len(out) // 1024, literal // 1024,
                                              '  (PRIVATE: contains texture data)' if private else ''))
