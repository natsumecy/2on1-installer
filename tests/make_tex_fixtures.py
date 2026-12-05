"""Fixtures for host_tex: per archive with stock-derived textures, stock.bntx + expect.bntx and
a list of (texture, op). Console-derived: keep out of the repo.
usage: make_tex_fixtures.py <2on1-ui> <stock-romfs> <basic-out> <dir>"""
import os, sys
ui, stock, built, dst = sys.argv[1:5]
sys.path.insert(0, ui); sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'tools'))
from texops import OPS
from twoonone.formats import yaz0, sarc, bntx
root = os.path.join(built, 'atmosphere', 'contents')
lines = []
for d, _, fs in sorted(os.walk(root)):
    for f in sorted(fs):
        if not f.endswith('.szs'):
            continue
        rel = os.path.relpath(os.path.join(d, f), root)
        a = sarc.read(yaz0.decompress(open(os.path.join(root, rel), 'rb').read()))
        b = sarc.read(yaz0.decompress(open(os.path.join(stock, rel), 'rb').read()))
        k = 'timg/__Combined.bntx'
        if k not in a or a[k] == b.get(k):
            continue
        names = [t['name'] for t in bntx.textures(a[k]) if t['name'] in OPS
                 and bntx.raw(a[k], t) != bntx.raw(b[k], bntx.texture(b[k], t['name']))]
        if not names:
            continue
        aid = rel.replace('/', '_')
        os.makedirs(os.path.join(dst, aid), exist_ok=True)
        open(os.path.join(dst, aid, 'stock.bntx'), 'wb').write(b[k])
        open(os.path.join(dst, aid, 'expect.bntx'), 'wb').write(a[k])
        lines += ['%s\t%s\t%d' % (aid, n, OPS[n]) for n in names]
open(os.path.join(dst, 'list.txt'), 'w').write(''.join(l + '\n' for l in lines))
print(len(lines), 'textures')
