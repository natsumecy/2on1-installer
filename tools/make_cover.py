"""Cover for the READMEs and the GitHub social preview (1280x640): the 2on1 mark (two stacked tiles,
the back one a rainbow outline in the cursor's colours with a soft glow, as in tools/icon.py) beside
the name and the tagline. Original artwork; font: Archivo (SIL OFL).
usage: make_cover.py <out dir> [--font Archivo.ttf]   writes cover-dark.png and cover-light.png"""
import os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter

FONT = os.path.expanduser('~/Library/Fonts/Archivo[wdth,wght].ttf')
W, H, SS = 1280, 640, 2                       # drawn at 2x, then reduced
ANCH = np.array([[0xCC, 0xF7, 0xFF], [0x88, 0x77, 0xFF], [0xFF, 0xCC, 0xCC], [0x00, 0x66, 0xFF],
                 [0xCC, 0xF7, 0xFF]], np.float32)
NAME, TAG = '2on1 UI', 'Next-gen system UI, running on first-gen hardware.'

w, h = W * SS, H * SS
yy, xx = np.mgrid[0:h, 0:w].astype(np.float32) + 0.5


def rr(x, y, bw, bh, r):                      # coverage of a rounded rect
    cx, cy = x + bw / 2, y + bh / 2
    qx, qy = np.abs(xx - cx) - (bw / 2 - r), np.abs(yy - cy) - (bh / 2 - r)
    d = np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - r
    return np.clip(0.5 - d, 0, 1)


def rainbow(x, y, s):
    cx, cy = x + s / 2, y + s / 2
    deg = np.degrees(np.arctan2(yy - cy, xx - cx)) % 360
    k = (deg // 90).astype(int)
    f = (deg / 90 - k)[..., None]
    return ANCH[k] + (ANCH[k + 1] - ANCH[k]) * f


def over(dst, col, a):
    a = a[..., None]
    return dst * (1 - a) + col * a


def blur(a, r):
    return np.asarray(Image.fromarray((a * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(r)),
                      np.float32) / 255


def font(size, wght):
    f = ImageFont.truetype(FONT, size)
    try:
        f.set_variation_by_axes([wght, 100])
    except Exception:
        pass
    return f


def cover(light):
    t = (yy / h)[..., None]
    top, bot = ((246, 246, 248), (228, 228, 234)) if light else ((40, 40, 46), (14, 14, 17))
    img = np.array(top, np.float32) * (1 - t) + np.array(bot, np.float32) * t
    fg = np.array((22, 22, 26) if light else (246, 246, 248), np.float32)
    sub = (96, 96, 104) if light else (160, 160, 168)

    fname, ftag = font(132 * SS, 640), font(30 * SS, 400)
    d = ImageDraw.Draw(Image.new('L', (1, 1)))
    nl, nt, nr, nb = d.textbbox((0, 0), NAME, font=fname)
    tl, tt, tr, tb = d.textbbox((0, 0), TAG, font=ftag)
    s = 8.2 * SS                               # mark unit: 34 units wide, as in icon.py
    mark, gap = 34 * s, 76 * SS
    text_w = max(nr - nl, tr - tl)
    ox = (w - (mark + gap + text_w)) / 2
    oy = (h - mark) / 2

    bx, by, bw, br = ox + 11 * s, oy, 23 * s, 7 * s
    fx, fy, fw, fr = ox, oy + 11 * s, 23 * s, 7 * s
    cut = rr(ox - 3 * s, oy + 8 * s, 29 * s, 29 * s, 9 * s)
    back = np.clip(rr(bx, by, bw, bw, br) - rr(bx + 3.2 * s, by + 3.2 * s, bw - 6.4 * s, bw - 6.4 * s, br - 3.2 * s), 0, 1) * (1 - cut)
    col = rainbow(bx, by, bw)
    img = over(img, col, blur(back, 34 * SS / 2) * (0.45 if light else 0.55))
    img = over(img, col, back)
    front = rr(fx, fy, fw, fw, fr)
    sh = blur(rr(fx, fy + 0.8 * s, fw, fw, fr), 26 * SS / 2) * (0.3 if light else 0.6)
    img = over(img, np.zeros(3, np.float32), sh * (1 - front))
    img = over(img, fg, front)

    out = Image.fromarray(np.clip(img, 0, 255).astype(np.uint8))
    dr = ImageDraw.Draw(out)
    tx = ox + mark + gap
    block = (nb - nt) + 34 * SS + (tb - tt)
    ty = (h - block) / 2
    dr.text((tx - nl, ty - nt), NAME, font=fname, fill=tuple(int(c) for c in fg))
    dr.text((tx - tl + 4 * SS, ty + (nb - nt) + 34 * SS - tt), TAG, font=ftag, fill=sub)
    return out.resize((W, H), Image.LANCZOS)


if __name__ == '__main__':
    args = sys.argv[1:]
    if '--font' in args:
        i = args.index('--font'); FONT = args[i + 1]; del args[i:i + 2]
    outdir = args[0] if args else 'docs'
    os.makedirs(outdir, exist_ok=True)
    for light in (False, True):
        cover(light).save(os.path.join(outdir, 'cover-light.png' if light else 'cover-dark.png'), optimize=True)
