"""Compares source/core/pilimg.c with Pillow: python pilimg_check.py <host_pilimg> <workdir>"""
import random, struct, subprocess, sys, os
import numpy as np
from PIL import Image
exe, work = sys.argv[1], sys.argv[2]
rng = random.Random(1)
cases, refs = [], []
F = {0: Image.BOX, 1: Image.BICUBIC, 2: Image.LANCZOS}
def img(w, h):
    kind = rng.random()
    a = np.zeros((h, w), np.uint8)
    if kind < 0.4:
        a = np.frombuffer(rng.randbytes(w * h), np.uint8).reshape(h, w).copy()
    else:  # shapes: thresholded blobs like icon alphas
        yy, xx = np.mgrid[0:h, 0:w]
        for _ in range(rng.randint(1, 5)):
            cx, cy, r = rng.uniform(0, w), rng.uniform(0, h), rng.uniform(2, max(w, h) / 2)
            a[(xx - cx) ** 2 + (yy - cy) ** 2 < r * r] = 255 if rng.random() < .7 else rng.randint(0, 255)
    return a
for i in range(600):
    iw, ih = rng.randint(1, 160), rng.randint(1, 160)
    a = img(iw, ih); im = Image.fromarray(a, 'L')
    kind = rng.choice([0, 0, 0, 1, 2])
    box = [0.0] * 4; m = [0.0] * 6; hasbox = 0; flt = rng.randint(0, 2)
    ow, oh = rng.randint(1, 1300 if rng.random() < .2 else 200), rng.randint(1, 200)
    w = [0, 0, ow, oh]
    if kind == 0:
        if rng.random() < .5:
            x0, y0 = rng.uniform(-5, iw / 2), rng.uniform(-5, ih / 2)
            if rng.random() < .5: x0, y0 = round(x0), round(y0)
            box = [x0, y0, rng.uniform(x0 + .5, iw), rng.uniform(y0 + .5, ih)]
            box = [max(0.0, box[0]), max(0.0, box[1]), min(float(iw), box[2]), min(float(ih), box[3])]
            if box[2] <= box[0] or box[3] <= box[1]: box = [0, 0, iw, ih]
            hasbox = 1
        r = im.resize((ow, oh), F[flt], box=tuple(box) if hasbox else None)
        if rng.random() < .5:
            x0, y0 = rng.randint(0, ow - 1), rng.randint(0, oh - 1)
            w = [x0, y0, rng.randint(x0 + 1, ow), rng.randint(y0 + 1, oh)]
        refs.append(np.asarray(r)[w[1]:w[3], w[0]:w[2]].tobytes())
    elif kind == 1:
        ang = rng.uniform(-3.2, 3.2); s = rng.uniform(.1, 3)
        import math
        c, sn = math.cos(ang) * s, math.sin(ang) * s
        m = [c, -sn, rng.uniform(-50, 50), sn, c, rng.uniform(-50, 50)]
        refs.append(im.transform((ow, oh), Image.AFFINE, m, Image.BICUBIC).tobytes())
    else:
        x0, y0 = rng.randint(-20, iw), rng.randint(-20, ih)
        w = [x0, y0, x0 + rng.randint(1, 60), y0 + rng.randint(1, 60)]
        ow, oh = w[2] - w[0], w[3] - w[1]
        refs.append(im.crop(tuple(w)).tobytes())
    cases.append(struct.pack('<11i', kind, iw, ih, ow, oh, flt, *w, hasbox) + struct.pack('<4d', *box) + struct.pack('<6d', *m) + a.tobytes())
cp, op = os.path.join(work, 'pil_cases.bin'), os.path.join(work, 'pil_out.bin')
open(cp, 'wb').write(b''.join(cases))
subprocess.run([exe, cp, op], check=True)
out = open(op, 'rb').read(); pos = 0; bad = 0
for i, r in enumerate(refs):
    got = out[pos:pos + len(r)]; pos += len(r)
    if got != r:
        bad += 1
        if bad <= 5:
            d = np.abs(np.frombuffer(got, np.uint8).astype(int) - np.frombuffer(r, np.uint8))
            print('case', i, 'kind', struct.unpack('<i', cases[i][:4])[0], 'diff px', (d > 0).sum(), 'max', d.max())
print(f'{len(refs) - bad}/{len(refs)} identical')
sys.exit(1 if bad else 0)
