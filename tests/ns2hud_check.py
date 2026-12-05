"""host_ns2hud frames against Pillow: ns2hud_check.py <2on1-ui> <font .bfarc.zs> <outdir>"""
import sys
import numpy as np
sys.path.insert(0, sys.argv[1])
from twoonone.patches import digits
fr = digits.frames(digits.font_from_archive(open(sys.argv[2], 'rb').read()))
bad = 0
for d in range(10):
    got = np.fromfile('%s/frame%d.raw' % (sys.argv[3], d), np.uint8).reshape(720, 480)
    ref = np.asarray(fr[d])
    diff = got != ref
    if diff.any():
        bad += 1
        print('digit', d, 'differs:', diff.sum(), 'px, max', np.abs(got.astype(int) - ref).max())
print('ALL IDENTICAL' if not bad else '%d differ' % bad)
