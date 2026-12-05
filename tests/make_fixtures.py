"""Write host-test fixtures: for each archive of a basic build, the stock .szs, the expected
.szs and one op per changed file (D = delta from tools/delta.py, R = whole replacement, used for
textures until they are generated in C). Output contains console files: keep it out of the repo.

usage: make_fixtures.py <2on1-ui> <stock-romfs> <basic-out> <fixture dir>
"""
import os, sys
ui, stock, built, dst = sys.argv[1:5]
sys.path.insert(0, ui)
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'tools'))
import delta
from twoonone.formats import yaz0, sarc

root = os.path.join(built, 'atmosphere', 'contents')
ids = []
for d, _, fs in sorted(os.walk(root)):
    for f in sorted(fs):
        if not f.endswith('.szs'):
            continue
        rel = os.path.relpath(os.path.join(d, f), root)
        aid = rel.replace('/', '_')
        out = os.path.join(dst, aid)
        os.makedirs(out, exist_ok=True)
        s = open(os.path.join(stock, rel), 'rb').read()
        e = open(os.path.join(root, rel), 'rb').read()
        open(os.path.join(out, 'stock.szs'), 'wb').write(s)
        open(os.path.join(out, 'expect.szs'), 'wb').write(e)
        a, b = sarc.read(yaz0.decompress(e)), sarc.read(yaz0.decompress(s))
        ops = []
        for k, (name, v) in enumerate(a.items()):
            if b.get(name) == v:
                continue
            fn = 'f%d' % k
            if name.endswith('.bntx'):
                open(os.path.join(out, fn), 'wb').write(v); ops.append('R %s\t%s' % (name, fn))
            else:
                open(os.path.join(out, fn), 'wb').write(delta.encode(b[name], v)); ops.append('D %s\t%s' % (name, fn))
        open(os.path.join(out, 'ops.txt'), 'w').write(''.join(o + '\n' for o in ops))
        ids.append(aid)
open(os.path.join(dst, 'list.txt'), 'w').write(''.join(i + '\n' for i in ids))
print(len(ids), 'archives')
