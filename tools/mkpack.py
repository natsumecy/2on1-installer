"""Build the installer's data pack from a stock romfs and a basic build of 2on1 UI.

Pack (little-endian):
  b'2O1P', u32 version (3), u32 managed path count, managed paths (u16 length + path each: every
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
Then (version 3) the Pro section: u32 entry count, per entry: u16 path length, path, u8 Pro mask
(tools/texops.py PRO_*), 20 bytes SHA-1 of the output file a reference full build gives, u32 op
count, ops as above (they replace the basic ops of the same archive members). An entry's
TEXTURES ops may name op 16 (TEXOP_NS2): pixels drawn on the console from the user's successor
icons (source/core/ns2art.c); the template has them blanked, the pack carries none of them.
--private-textures ships BNTX files as plain deltas instead (console-derived data: testing only,
never publish).

usage: mkpack.py <2on1-ui> <stock-romfs> <basic-out> <out.pack> [--full <full-out>] [--private-textures]
"""
import hashlib, os, struct, sys, zlib

ui, stock, built, dst = sys.argv[1:5]
private = '--private-textures' in sys.argv
full = sys.argv[sys.argv.index('--full') + 1] if '--full' in sys.argv else None
sys.path.insert(0, ui)
sys.path.insert(0, os.path.dirname(__file__))
import delta
from texops import OPS, NS2, TEXOP_NS2, TEXOP_HUD, HUD_TEX, PRO_ICONS, PRO_HUD, hud_member, hud_texture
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


def graft(base, donor, names):
    """`base` BNTX with textures `names` (header and data) taken from `donor`."""
    if not names:
        return base
    rep = {}
    for n in names:
        t = bntx.texture(donor, n)
        rep[n] = (bntx.raw(donor, t), t['w'], t['h'], t['layout'] & 7, t['fmt'], t['comp'])
    out = bytearray(bntx.repack(base, rep))
    for n in names:
        o, d = bntx.texture(out, n)['brti'], bntx.texture(donor, n)['brti']
        assert out[o + 0x16:o + 0x18] == donor[d + 0x16:d + 0x18]                    # mip count
        out[o + 0x10:o + 0x38] = donor[d + 0x10:d + 0x38]
        out[o + 0x54:o + 0x60] = donor[d + 0x54:d + 0x60]
    return bytes(out)


def tex_key(b, t):
    o = t['brti']
    return bytes(b[o + 0x10:o + 0x38]) + bytes(b[o + 0x54:o + 0x60]) + bntx.raw(b, t)


def ns2_template(b, only):
    """BNTX with the successor-derived pixels (tools/texops.py NS2) of textures `only` blanked, and
    their (op, name)."""
    tpl = bytearray(b)
    names = []
    for t in bntx.textures(b):
        if t['name'] not in only:
            continue
        fmt = t['fmt'] >> 8
        bpe, div = {0x1d: (8, 4), 0x1c: (16, 4), 0x1e: (16, 4), 0x0b: (4, 1)}[fmt]
        cells = NS2[t['name']]
        if cells is None:
            tpl[t['data']:t['data'] + t['size']] = bytes(t['size'])
        else:
            cols, which = cells
            bh = 1 << (t['layout'] & 7)
            gw = ((t['w'] + div - 1) // div * bpe + 63) // 64
            for c in which:
                for by in range(16):
                    for bx in range(16):
                        x, y = (c % cols) * 16 + bx, (c // cols) * 16 + by
                        a = t['data'] + bntx._gob(x * bpe, y, gw, bh)
                        tpl[a:a + bpe] = bytes(bpe)
        names.append((TEXOP_NS2, t['name']))
    return bytes(tpl), names


pro = []
if full:
    from twoonone.patches import digits as _digits

    def pro_template(b, names):
        """`b` with the successor-derived pixels of textures `names` blanked (icons) or replaced by
        2on1-ui's digit correction (HUD digits: the console adds its rendering), and the ops."""
        tpl, ops = ns2_template(b, [n for n in names if n in NS2])
        tpl = bytearray(tpl)
        for n in names:
            if n == HUD_TEX:
                t = bntx.texture(b, n)
                assert t['fmt'] == 0x0201, t                               # R8
                sw = bntx.swizzle(_digits.correction(t['w'], t['h']).tobytes(), t['w'], t['h'], 1, 1 << (t['layout'] & 7))
                assert len(sw) <= t['size']
                tpl[t['data']:t['data'] + t['size']] = sw.ljust(t['size'], b'\0')
                ops.append((TEXOP_HUD, n))
        return bytes(tpl), ops

    froot = os.path.join(full, 'atmosphere', 'contents')
    for d, _, fs in sorted(os.walk(root)):
        for f in sorted(fs):
            rel = os.path.relpath(os.path.join(d, f), root)
            if not f.endswith('.szs') or not os.path.exists(os.path.join(froot, rel)):
                continue
            sraw = open(os.path.join(stock, rel), 'rb').read()
            sd = yaz0.decompress(sraw)
            st, bs = sarc.read(sd), sarc.read(yaz0.decompress(open(os.path.join(root, rel), 'rb').read()))
            fu = sarc.read(yaz0.decompress(open(os.path.join(froot, rel), 'rb').read()))
            if bs == fu:
                continue
            # every full-build change of this archive, by Pro feature
            change = {}                                   # member -> {group: [texture names] or True}
            for name in sorted(bs):
                if fu[name] == bs[name]:
                    continue
                if name.endswith('.bntx'):
                    tb = {t['name']: t for t in bntx.textures(bs[name])}
                    tf = {t['name']: t for t in bntx.textures(fu[name])}
                    assert set(tb) == set(tf), rel
                    for n in tf:
                        if tex_key(fu[name], tf[n]) != tex_key(bs[name], tb[n]):
                            change.setdefault(name, {}).setdefault(PRO_HUD if hud_texture(n) else PRO_ICONS, []).append(n)
                else:
                    change[name] = {PRO_HUD if hud_member(name) else PRO_ICONS: True}
            have = 0
            for g in change.values():
                for k in g:
                    have |= k
            for mask in range(1, 4):
                if mask & ~have or not mask & have:
                    continue
                variant, ops = dict(bs), []
                for name, groups in change.items():
                    chosen = [k for k in groups if k & mask]
                    if not chosen:
                        continue
                    if name.endswith('.bntx'):
                        names = [n for k in chosen for n in groups[k]]
                        all_changed = sum(len(x) for x in groups.values())
                        v = fu[name] if len(names) == all_changed else graft(bs[name], fu[name], names)
                        tb = {t['name']: t for t in bntx.textures(bs[name])}
                        tf = {t['name']: t for t in bntx.textures(fu[name])}
                        for t in bntx.textures(v):            # chosen textures as the full build, the rest basic
                            n = t['name']
                            ref = (fu[name], tf[n]) if n in names else (bs[name], tb[n])
                            assert tex_key(v, t) == tex_key(*ref), (rel, n)
                        variant[name] = v
                        tpl, derived = pro_template(v, names)
                        dd = delta.encode(st[name], tpl)
                        literal += delta.literal_bytes(dd)
                        body = struct.pack('<I', len(dd)) + dd + struct.pack('<H', len(derived))
                        for o, n in derived:
                            nb = n.encode()
                            body += struct.pack('<BH', o, len(nb)) + nb
                        ops.append(op(1, name, body))
                    else:
                        variant[name] = fu[name]
                        dd = delta.encode(st[name], fu[name])
                        literal += delta.literal_bytes(dd)
                        ops.append(op(0, name, dd))
                expect = yaz0.compress(sarc.repack(sd, variant), sraw[:16])
                p = rel.encode()
                pro.append(struct.pack('<H', len(p)) + p + bytes([mask]) + hashlib.sha1(expect).digest() +
                           struct.pack('<I', len(ops)) + b''.join(ops))
                print('pro %s: %s, %d members' % ({1: 'icons', 2: 'hud', 3: 'icons+hud'}[mask], rel, len(ops)))

out = (b'2O1P' + struct.pack('<II', 3, len(managed)) + mp + struct.pack('<I', len(targets)) +
       b''.join(targets) + struct.pack('<I', len(pro)) + b''.join(pro))
open(dst, 'wb').write(out)
print('%d targets, %d KB, literal %d KB%s' % (len(targets), len(out) // 1024, literal // 1024,
                                              '  (PRIVATE: contains texture data)' if private else ''))
