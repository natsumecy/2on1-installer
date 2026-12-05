"""Compares host_ns2art's output with 2on1-ui's own functions on the same successor inputs.
usage: ns2art_check.py <2on1-ui> <inputs folder (ns2-nav/png)> <host_ns2art outdir> <stock romfs>"""
import os, sys
import numpy as np
ui, inputs, out, stock = sys.argv[1:5]
sys.path.insert(0, ui)
from twoonone import build
build._configure_inputs(inputs, stock)
from twoonone import config
from twoonone.patches import ns2_icons, header_icons, notification
from twoonone.patches.navanim import album, ctrl, news, power, shop, splay, vgc

png = lambda n: os.path.join(inputs, 'ns2-nav/png', n)
def raw(n, shape):
    return np.fromfile(os.path.join(out, n), np.uint8).reshape(shape)
bad = 0
def check(name, got, ref):
    global bad
    ref = np.asarray(ref, np.uint8)
    if got.shape != ref.shape or (got != ref).any():
        bad += 1
        d = np.abs(got.astype(int) - ref.astype(int)) if got.shape == ref.shape else None
        print('DIFF', name, got.shape, ref.shape, '' if d is None else '%d px, max %d' % ((d > 0).sum(), d.max()))
    else:
        print('ok  ', name)
for i, (npy, (p, *box)) in enumerate(ns2_icons.ICONS.items()):
    check('icon ' + npy, raw('icon%d.raw' % i, (56, 64)), ns2_icons.render(png(p), *box))
check('ctrl cell0', raw('ctrl0.raw', (64, 64)), ctrl.atlas()[:64, :64])
check('album cell0', raw('pvr0.raw', (64, 64)), album.original_cell())
check('news cell0', raw('news0.raw', (64, 64)), news.original_cell())
check('news final', raw('newsfin.raw', (64, 64)), news.final_filled())
for i, c in enumerate(vgc.cells()):
    check('vgc %d' % i, raw('vgc.raw', (15, 64, 64))[i], c)
for i, c in enumerate(power.cells(power.GAP_OPEN)):
    check('power %d' % i, raw('pwr.raw', (11, 64, 64))[i], c)
sa = shop.atlas()
for i in range(6):
    x, y = (i % 2) * 64, (i // 2) * 64
    check('shop %d' % i, raw('shop.raw', (6, 64, 64))[i], sa[y:y + 64, x:x + 64])
for i, c in enumerate(splay.cells()):
    check('splay %d' % i, raw('splay.raw', (23, 64, 64))[i], c)
check('nso', raw('nso.raw', (112, 128)), ns2_icons.render_centred(png('Icon80Nso_A.png'), 84, 128, 112))
for n, ic, sp in (('hdr_set', 'Set', 48.0), ('hdr_ctrl', 'Ctrl', 49.0), ('hdr_album', 'Album', 52.0)):
    check(n, raw(n + '.raw', (64, 64)), header_icons.render(png('Icon80%s_A.png' % ic), sp))
check('news header', raw('ntf.raw', (83, 42)), notification.header_icon_alpha(png('Icon80News_A.png')))
print('%s' % ('ALL IDENTICAL' if not bad else '%d DIFFER' % bad))
sys.exit(1 if bad else 0)
