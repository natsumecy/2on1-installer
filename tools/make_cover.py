"""Cover / NRO icon for 2on1 UI: the "2 UI on 1" lockup in the successor's look (dark Bg, the turning
rainbow cursor ring). Original artwork; font: Archivo (SIL OFL), from the system font folder.
usage: make_cover.py <out dir> [--font Archivo.ttf]"""
import math, os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont

FONT = os.path.expanduser('~/Library/Fonts/Archivo[wdth,wght].ttf')
BG = (28, 28, 28)                     # successor Bg (dark)
PLATE = (46, 46, 46)                  # BgPlate
# successor cursor anchors (2on1-ui twoonone/patches/cursor.py), clockwise from +x, y down
ANCH = [(0xCC, 0xF7, 0xFF), (0x88, 0x77, 0xFF), (0xFF, 0xCC, 0xCC), (0x00, 0x66, 0xFF)]


def font(size, wght=900, wdth=100):
    f = ImageFont.truetype(FONT, size)
    try:
        f.set_variation_by_axes([wght, wdth])          # Archivo axes: Weight, Width
    except Exception:
        pass
    return f


def conic(w, h, phase=0.0):
    yy, xx = np.mgrid[0:h, 0:w].astype(float)
    a = (np.degrees(np.arctan2((yy + .5 - h / 2) / (h / 2), (xx + .5 - w / 2) / (w / 2))) - phase) % 360
    k = (a // 90).astype(int)
    f = (a / 90 - k)[..., None]
    t = np.array(ANCH + ANCH[:1], float)
    return (t[k] * (1 - f) + t[k + 1] * f).astype(np.uint8)


def rrect_mask(w, h, box, r, ss=4):
    m = Image.new('L', (w * ss, h * ss), 0)
    x0, y0, x1, y1 = box
    ImageDraw.Draw(m).rounded_rectangle((x0 * ss, y0 * ss, x1 * ss - 1, y1 * ss - 1), r * ss, fill=255)
    return np.array(m.resize((w, h), Image.LANCZOS), float) / 255


def text_layer(S, x2, ui_box, on1_box, two_h):
    """White lockup on transparent: '2' of cap height two_h at left x2; UI / on 1 fitted into boxes."""
    ss = 2
    L = Image.new('L', (S * ss, S * ss), 0)
    d = ImageDraw.Draw(L)

    def fit(text, box, size_guess):
        x0, y0, x1, y1 = [v * ss for v in box]
        f = font(size_guess * ss)
        l, t, r, b = d.textbbox((0, 0), text, font=f)
        sc = min((x1 - x0) / (r - l), (y1 - y0) / (b - t))
        f = font(max(8, int(size_guess * ss * sc)))
        l, t, r, b = d.textbbox((0, 0), text, font=f)
        # stretch-justify: draw so the ink box's left/top edges land on the box
        d.text((x0 - l, y1 - b), text, font=f, fill=255)

    f2 = font(int(two_h * ss * 1.38))
    l, t, r, b = d.textbbox((0, 0), '2', font=f2)
    sc = two_h * ss / (b - t)
    f2 = font(int(two_h * ss * 1.38 * sc))
    l, t, r, b = d.textbbox((0, 0), '2', font=f2)
    cy = S * ss / 2
    d.text((x2 * ss - l, cy - (b - t) / 2 - t), '2', font=f2, fill=255)
    fit('UI', ui_box, 200)
    fit('on 1', on1_box, 120)
    return np.array(L.resize((S, S), Image.LANCZOS), float) / 255


def compose(S, variant):
    img = np.zeros((S, S, 3), float) + BG
    u = S / 704                                         # reference proportions (704 wide)
    two = text_layer(S, 62 * u, (412 * u, 183 * u, 640 * u, 355 * u), (412 * u, 400 * u, 640 * u, 530 * u), 360 * u)
    white = np.array([255, 255, 255], float)
    if variant == 'ring':           # HOME's focused icon: plate + rainbow ring around the whole tile
        pad, t, r = 22 * u, 12 * u, 60 * u
        outer = rrect_mask(S, S, (pad, pad, S - pad, S - pad), r)
        inner = rrect_mask(S, S, (pad + t, pad + t, S - pad - t, S - pad - t), r - t)
        img = img * (1 - inner[..., None]) + np.array(PLATE, float) * inner[..., None]
        ring = (outer - inner)[..., None]
        img = img * (1 - ring) + conic(S, S, 40) * ring
        img = img * (1 - two[..., None]) + white * two[..., None]
    elif variant == 'rainbow2':     # the "2" filled with the cursor gradient
        x0, x1 = int(40 * u), int(380 * u)                 # gradient box around the "2"
        y0, y1 = int(S / 2 - 200 * u), int(S / 2 + 200 * u)
        g = np.zeros((S, S, 3)) + white
        g[y0:y1, x0:x1] = conic(x1 - x0, y1 - y0, 40)
        col = g
        img = img * (1 - two[..., None]) + col * two[..., None]
    elif variant == 'uiring':       # "UI" focused like a successor button: ring around the right column
        x0, y0, x1, y1 = 392 * u, 163 * u, 660 * u, 375 * u
        t, r = 10 * u, 34 * u
        outer = rrect_mask(S, S, (x0, y0, x1, y1), r)
        inner = rrect_mask(S, S, (x0 + t, y0 + t, x1 - t, y1 - t), r - t)
        img = img * (1 - inner[..., None]) + np.array(PLATE, float) * inner[..., None]
        ring = (outer - inner)[..., None]
        img = img * (1 - ring) + conic(S, S, 40) * ring
        img = img * (1 - two[..., None]) + white * two[..., None]
    else:                           # plain, successor dark Bg
        img = img * (1 - two[..., None]) + white * two[..., None]
    return Image.fromarray(np.clip(img + .5, 0, 255).astype(np.uint8))


if __name__ == '__main__':
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    for v in ('plain', 'ring', 'rainbow2', 'uiring'):
        im = compose(1024, v)
        im.save(os.path.join(out, f'cover-{v}.png'))
        im.resize((256, 256), Image.LANCZOS).save(os.path.join(out, f'icon-{v}.jpg'), quality=95)
    print('ok')
