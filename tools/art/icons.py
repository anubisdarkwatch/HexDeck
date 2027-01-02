"""Draw the tool icons added in HEXDECK 2.0 in the style of the original six:
bevelled gold, black enamel inlays, chevrons and faceted rubies.

    pip install numpy scipy pillow
    python3 icons.py OUTDIR          # one 198 x 198 PNG per icon
"""
import sys
from math import cos, sin, pi
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from scipy.ndimage import distance_transform_edt, gaussian_filter

SIZE, S = 198, 4
N = SIZE * S
rng = np.random.default_rng(7)
brush = gaussian_filter(rng.normal(size=(N, N)), (1.2, 26))
brush /= np.abs(brush).max()
GOLD = np.array([(0, 34, 14, 2), (.16, 92, 46, 4), (.32, 158, 88, 6), (.46, 206, 140, 34), (.60, 240, 184, 62),
                 (.74, 255, 214, 92), (.88, 255, 236, 158), (1, 255, 252, 226)], float)


def lut(t):
    t = np.clip(t, 0, 1)
    return np.stack([np.interp(t, GOLD[:, 0], GOLD[:, k]) for k in (1, 2, 3)], -1)


class Icon:
    def __init__(self):
        self.rgb = np.zeros((N, N, 3))

    def mask(self, draw):
        im = Image.new('L', (N, N))
        draw(ImageDraw.Draw(im))
        return np.asarray(im) > 127

    def over(self, color, alpha):
        self.rgb = self.rgb * (1 - alpha[..., None]) + color * alpha[..., None]

    def shadow(self, m, r=9, amount=.85):
        a = gaussian_filter(m.astype(float), r * S / 4)
        self.over(np.zeros(3), np.clip(a * 1.3, 0, 1) * amount)

    def gold(self, m, bevel=5, tone=0., dome=False):
        """Bevelled metal: the edge distance gives a height, its slope the light."""
        self.shadow(m)
        d = distance_transform_edt(m)
        t = np.clip(d / (bevel * S), 0, 1)
        h = np.sin(t * pi / 2) if dome else t * t * (3 - 2 * t)
        h = gaussian_filter(h * bevel * S, 1.6)
        gy, gx = np.gradient(h)
        nz = 1 / np.sqrt(gx * gx + gy * gy + 1)
        nx, ny = -gx * nz, -gy * nz
        lit = -(nx * .45 + ny * .80)
        yy, xx = np.mgrid[0:N, 0:N] / N
        face = .47 + .16 * np.sin((xx * 1.1 + yy * 1.5) * 5.2 + .6) + brush * .10
        v = face * nz + (1 - nz) * .30 + lit * .62 + tone
        v += np.exp(-((d / S - 1.1) / .8) ** 2) * np.clip(lit + .25, 0, 1) * .5
        c = lut(v)
        rim = np.clip(d / (1.1 * S), 0, 1)
        self.over(c * (.35 + .65 * rim[..., None]), m.astype(float))

    def enamel(self, m):
        d = distance_transform_edt(m)
        yy = np.mgrid[0:N, 0:N][0] / N
        base = 9 + 16 * np.clip(1 - d / (7 * S), 0, 1) * (yy > .5) + 10 * np.exp(-((yy - .28) / .12) ** 2)
        c = np.stack([base * 1.1, base, base], -1)
        inner = np.clip(d / (2.2 * S), 0, 1)
        self.over(c * inner[..., None], m.astype(float))

    def glow(self, m, r=5, strength=1.):
        a = gaussian_filter(m.astype(float), r * S / 2) * 2.2 * strength
        self.rgb = np.minimum(255, self.rgb + np.clip(a, 0, 1)[..., None] * np.array([190, 14, 14]))
        core = gaussian_filter(m.astype(float), 1.5)
        self.over(np.array([255, 52, 40.]), np.clip(core, 0, 1))

    def ruby(self, cx, cy, r, ring=4.5, facets=8):
        yy, xx = np.mgrid[0:N, 0:N]
        x, y = (xx / S - cx), (yy / S - cy)
        q = np.hypot(x, y)
        if ring:
            self.gold(q < r + ring, ring * .55, dome=True)
            self.enamel(q < r + .9)
        a = np.arctan2(y, x)
        sector = 2 * pi / facets
        k = np.floor(a / sector).astype(int) % facets
        half = np.floor(a / (sector / 2)).astype(int) % (2 * facets)
        noise = np.random.default_rng(3).uniform(-1, 1, 2 * facets)
        u = q / r
        apothem = u * np.cos((a % sector) - sector / 2)
        table = apothem < .50
        direction = -(np.cos(a) * .5 + np.sin(a) * .85)
        v = np.where(table, .52 + .20 * (-(x + y) / r) + .16 * np.sin(7 * x / r + 3 * y / r),
                     .42 + .30 * direction + .20 * noise[half])
        v = np.where((~table) & (apothem < .56), v + .25, v)
        crown = (np.abs((a % (sector / 2)) - 0) * q < .55) & ~table
        v = np.where(crown, v + .16, v)
        v += .30 * np.clip(y / r, 0, 1) ** 2 * (u < .92)
        v = np.clip(v, 0, 1)[..., None]
        c = np.where(v < .5, np.array([58, 0, 4]) + (np.array([196, 10, 20]) - np.array([58, 0, 4])) * v * 2,
                     np.array([196, 10, 20]) + (np.array([255, 120, 104]) - np.array([196, 10, 20])) * (v * 2 - 1))
        self.over(c, np.clip((r - q) * S / 2, 0, 1))
        spark = np.exp(-(((x + r * .32) / (r * .17)) ** 2 + ((y + r * .40) / (r * .10)) ** 2))
        self.over(np.array([255, 236, 226.]), np.clip(spark, 0, 1) * .95)
        halo = np.exp(-np.clip(q - r, 0, None) / (r * .30)) * (q > r) * .10
        self.rgb = np.minimum(255, self.rgb + halo[..., None] * np.array([255, 20, 16]))

    def save(self, path):
        im = Image.fromarray(np.clip(self.rgb, 0, 255).astype('uint8')).resize((SIZE, SIZE), Image.LANCZOS)
        im = im.filter(ImageFilter.UnsharpMask(1.0, 60, 0))
        im.save(path)
        return im


# ---- shape helpers, in icon pixels ----
def P(pts): return [(x * S, y * S) for x, y in pts]
def poly(d, pts, f=255): d.polygon(P(pts), fill=f)
def disc(d, x, y, r, f=255): d.ellipse([(x - r) * S, (y - r) * S, (x + r) * S, (y + r) * S], fill=f)
def oval(d, x, y, a, b, f=255): d.ellipse([(x - a) * S, (y - b) * S, (x + a) * S, (y + b) * S], fill=f)
def line(d, pts, w, f=255):
    d.line(P(pts), fill=f, width=round(w * S), joint='curve')
    for x, y in (pts[0], pts[-1]): disc(d, x, y, w / 2, f)
def rot(pts, a, cx=99, cy=99):
    c, s = cos(a), sin(a)
    return [(cx + (x - cx) * c - (y - cy) * s, cy + (x - cx) * s + (y - cy) * c) for x, y in pts]
def ngon(cx, cy, r, n, a=0): return [(cx + r * cos(a + 2 * pi * k / n), cy + r * sin(a + 2 * pi * k / n)) for k in range(n)]
def curve(p0, p1, p2, n=24):
    return [((1 - t) ** 2 * p0[0] + 2 * t * (1 - t) * p1[0] + t * t * p2[0],
             (1 - t) ** 2 * p0[1] + 2 * t * (1 - t) * p1[1] + t * t * p2[1]) for t in np.linspace(0, 1, n)]
def mirror(pts): return [(198 - x, y) for x, y in pts]


def chevrons(ic, cx, y, w, n=3, gap=7, thick=2.6, up=False):
    s = -1 if up else 1
    for k in range(n):
        yy = y + k * gap * s
        ic.gold(ic.mask(lambda d: d.line(P([(cx - w, yy), (cx, yy + w * .75 * s), (cx + w, yy)]), fill=255, width=round(thick * S), joint='curve')), 1.3)


def channel():
    ic = Icon()
    ic.gold(ic.mask(lambda d: poly(d, [(14, 184), (22, 170), (176, 170), (184, 184)])), 4)
    ic.enamel(ic.mask(lambda d: poly(d, [(28, 180), (32, 175), (166, 175), (170, 180)])))
    for x, top, gem in ((34, 104, 0), (66, 66, 0), (99, 16, 1), (132, 50, 0), (164, 90, 0)):
        w = 13.5
        body = [(x - w, 170), (x - w + 2.5, top + 20), (x, top), (x + w - 2.5, top + 20), (x + w, 170)]
        ic.gold(ic.mask(lambda d: poly(d, body)), 4.5)
        i = 5.2
        ic.enamel(ic.mask(lambda d: poly(d, [(x - w + i, 164), (x - w + i + 2, top + 28), (x + w - i - 2, top + 28), (x + w - i, 164)])))
        if gem: ic.ruby(x, top + 44, 7.5, 3)
        chevrons(ic, x, 134 if not gem else 108, 5, 3 if 170 - top > 85 else 2, 8, 2.2, True)
        ic.glow(ic.mask(lambda d: line(d, [(x, 160), (x, 146)], 2)), 4, .7)
    return ic


def finder():
    ic = Icon()
    ring = lambda a, b: ic.mask(lambda d: (disc(d, 99, 99, a), disc(d, 99, 99, b, 0)))
    ic.gold(ring(80, 58), 5)
    ic.enamel(ring(74.5, 63.5))
    for k in range(4):
        a = k * pi / 2
        for da in (-.16, 0, .16):
            ic.gold(ic.mask(lambda d: poly(d, rot([(97.6, 25.5), (100.4, 25.5), (100.4, 34.5), (97.6, 34.5)], a + pi / 4 + da))), 1.2)
        ic.gold(ic.mask(lambda d: poly(d, rot([(88, 6), (110, 6), (114, 24), (105, 38), (99, 72), (93, 38), (84, 24)], a))), 4.5)
        ic.enamel(ic.mask(lambda d: poly(d, rot([(94, 13), (104, 13), (106, 24), (99, 40), (92, 24)], a))))
        ic.glow(ic.mask(lambda d: poly(d, rot([(97, 19), (101, 19), (99, 32)], a))), 3, .8)
    ic.gold(ring(44, 37), 3, dome=True)
    ic.ruby(99, 99, 20, 6)
    return ic


def drone():
    ic = Icon()
    ends = [(44, 50), (154, 50), (44, 150), (154, 150)]
    for x, y in ends:
        ic.gold(ic.mask(lambda d: line(d, [(99, 100), (x, y)], 15)), 5)
        ic.enamel(ic.mask(lambda d: line(d, [(99 + (x - 99) * .42, 100 + (y - 100) * .42), (99 + (x - 99) * .66, 100 + (y - 100) * .66)], 4.5)))
    for k, (x, y) in enumerate(ends):
        ic.gold(ic.mask(lambda d: (disc(d, x, y, 37), disc(d, x, y, 28, 0))), 4.2)
        ic.enamel(ic.mask(lambda d: disc(d, x, y, 28)))
        a = .5 + k * pi / 2 * (1 if k in (0, 3) else -1)
        for s in (0, pi):
            blade = [(x + 2, y - 3), (x + 13, y - 7), (x + 25, y - 4), (x + 25, y + 1), (x + 12, y + 3), (x + 2, y + 3)]
            ic.gold(ic.mask(lambda d: poly(d, rot(blade, a + s, x, y))), 2.2)
        ic.ruby(x, y, 4.6, 2.6, 6)
    body = [(99, 52), (121, 74), (121, 122), (99, 150), (77, 122), (77, 74)]
    ic.gold(ic.mask(lambda d: poly(d, body)), 6)
    ic.enamel(ic.mask(lambda d: poly(d, [(99, 63), (113, 78), (113, 119), (99, 137), (85, 119), (85, 78)])))
    chevrons(ic, 99, 122, 8, 2, 7, 2.2)
    ic.ruby(99, 97, 14, 4.5)
    return ic


def bee():
    ic = Icon()
    for flip in (0, 1):
        f = mirror if flip else (lambda p: p)
        upper = curve((92, 78), (60, 20), (18, 30)) + curve((18, 30), (4, 66), (60, 92)) + [(92, 90)]
        lower = curve((90, 92), (44, 88), (26, 118)) + curve((26, 118), (44, 142), (88, 108))
        for w, k in ((lower, .74), (upper, .76)):
            cx, cy = np.mean(w, 0)
            ic.gold(ic.mask(lambda d: poly(d, f(w))), 4.5)
            inner = [(cx + (x - cx) * k, cy + (y - cy) * k) for x, y in w]
            ic.enamel(ic.mask(lambda d: poly(d, f(inner))))
        for a, b in (((80, 78), (30, 44)), ((78, 84), (28, 66)), ((74, 100), (40, 118))):
            ic.gold(ic.mask(lambda d: line(d, f([a, b]), 2.6)), 1.3)
    for flip in (0, 1):
        f = mirror if flip else (lambda p: p)
        ic.gold(ic.mask(lambda d: line(d, f(curve((94, 42), (84, 26), (72, 16))), 3.6)), 1.8)
        ic.gold(ic.mask(lambda d: disc(d, *f([(71, 15)])[0], 4.4)), 2.2, dome=True)
    abdomen = curve((99, 88), (134, 104), (99, 188)) + curve((99, 188), (64, 104), (99, 88))
    m = ic.mask(lambda d: poly(d, [(x * 1.0, y) for x, y in abdomen]))
    m |= ic.mask(lambda d: oval(d, 99, 124, 22, 34))
    ic.gold(m, 13, dome=True)
    for y in (116, 131, 146, 160):
        band = ic.mask(lambda d: d.line(P(curve((70, y - 5), (99, y + 7), (128, y - 5))), fill=255, width=round(6.4 * S), joint='curve'))
        ic.enamel(band & (distance_transform_edt(m) > 3.2 * S))
    ic.gold(ic.mask(lambda d: oval(d, 99, 82, 20, 21)), 10, dome=True)
    ic.ruby(99, 82, 9.5, 3)
    ic.gold(ic.mask(lambda d: oval(d, 99, 52, 15, 13)), 7, dome=True)
    for x in (90, 108): ic.ruby(x, 51, 4.4, 1.6, 6)
    return ic


def shield():
    ic = Icon()
    def outline(k, top=0):
        half = [(99, 14 + top)] + curve((99, 14 + top), (130, 32), (166, 32)) + curve((166, 32), (172, 128), (99, 186))
        pts = half + [(198 - x, y) for x, y in reversed(half)]
        return [(99 + (x - 99) * k, 98 + (y - 98) * k) for x, y in pts]
    ic.gold(ic.mask(lambda d: poly(d, outline(1))), 7)
    ic.enamel(ic.mask(lambda d: poly(d, outline(.82))))
    ic.gold(ic.mask(lambda d: (poly(d, outline(.76)), poly(d, outline(.725), 0))), 1.6)
    # Winged sun over a lock.
    for flip in (0, 1):
        f = mirror if flip else (lambda p: p)
        for k in range(3):
            ic.gold(ic.mask(lambda d: poly(d, f([(86, 58 + 7 * k), (48 + 9 * k, 50 + 7 * k), (52 + 9 * k, 55.5 + 7 * k), (86, 63.5 + 7 * k)]))), 1.7)
    ic.ruby(99, 63, 11, 4)
    ic.gold(ic.mask(lambda d: (d.arc([82 * S, 88 * S, 116 * S, 126 * S], 180, 360, fill=255, width=6 * S), d.rectangle([82 * S, 106 * S, 88 * S, 116 * S], fill=255), d.rectangle([110 * S, 106 * S, 116 * S, 116 * S], fill=255))), 3)
    ic.gold(ic.mask(lambda d: d.rounded_rectangle([75 * S, 112 * S, 123 * S, 146 * S], 5 * S, fill=255)), 4.5)
    ic.enamel(ic.mask(lambda d: d.rounded_rectangle([81 * S, 118 * S, 117 * S, 140 * S], 3 * S, fill=255)))
    ic.glow(ic.mask(lambda d: (disc(d, 99, 126, 4), poly(d, [(97.4, 127), (100.6, 127), (102.5, 137), (95.5, 137)]))), 5, .9)
    return ic


def scarab():
    ic = Icon()
    for flip in (0, 1):
        f = mirror if flip else (lambda p: p)
        legs = (((74, 84), (44, 78), (40, 46), (52, 30)), ((66, 118), (38, 112), (22, 124)), ((72, 146), (48, 158), (38, 184)))
        for leg in legs:
            ic.gold(ic.mask(lambda d: line(d, f(list(leg)), 8)), 3.4)
            for x, y in f(list(leg))[1:-1]:
                ic.gold(ic.mask(lambda d: disc(d, x, y, 5.6)), 2.8, dome=True)
    body = ic.mask(lambda d: oval(d, 99, 126, 43, 54))
    ic.gold(body, 8)
    d0 = distance_transform_edt(body)
    for sgn in (-1, 1):
        wing = ic.mask(lambda d: d.pieslice([(99 - 37) * S, 80 * S, (99 + 37) * S, 174 * S], -78 if sgn > 0 else 102 + 0, 86 if sgn > 0 else 258, fill=255))
        side = np.mgrid[0:N, 0:N][1] / S
        wing &= (side > 101.6) if sgn > 0 else (side < 96.4)
        wing &= d0 > 6 * S
        ic.enamel(wing)
        for k, r in enumerate((.80, .60, .40)):
            arc = curve((99 + sgn * 4, 100 + 8 * k), (99 + sgn * 46 * r, 104 + 8 * k), (99 + sgn * 12 * (r + .4), 166 - 9 * k))
            ic.gold(ic.mask(lambda d: line(d, arc, 2.4)), 1.2)
    ic.gold(ic.mask(lambda d: d.pieslice([64 * S, 60 * S, 134 * S, 118 * S], 180, 360, fill=255)), 6, dome=True)
    ic.enamel(ic.mask(lambda d: d.pieslice([73 * S, 69 * S, 125 * S, 107 * S], 194, 346, fill=255)))
    chevrons(ic, 99, 74, 7, 2, 6, 2.2)
    ic.gold(ic.mask(lambda d: poly(d, [(84, 62), (80, 50), (90, 53), (94, 44), (99, 52), (104, 44), (108, 53), (118, 50), (114, 62)])), 4)
    ic.ruby(99, 27, 15, 5)
    return ic


def alarm():
    ic = Icon()
    tri = lambda k: [(99, 104 - 90 * k), (99 + 88 * k, 104 + 70 * k), (99 - 88 * k, 104 + 70 * k)]
    ic.gold(ic.mask(lambda d: (poly(d, tri(1)))), 8)
    ic.enamel(ic.mask(lambda d: poly(d, [(99, 44), (163, 162), (35, 162)])))
    # Courses of the pyramid.
    for y in (100, 122, 143):
        half = (y - 44) / 118 * 64 - 5
        ic.gold(ic.mask(lambda d: (d.line(P([(99 - half, y), (99 - 17, y)]), fill=255, width=2 * S), d.line(P([(99 + 17, y), (99 + half, y)]), fill=255, width=2 * S))), 1, -.12)
    for x, y0, y1 in ((66, 122, 143), (132, 122, 143), (52, 143, 160), (146, 143, 160), (76, 143, 160), (122, 143, 160), (78, 100, 122), (120, 100, 122)):
        ic.gold(ic.mask(lambda d: d.line(P([(x, y0), (x, y1)]), fill=255, width=round(1.8 * S))), 1, -.12)
    bar = [(90, 72), (108, 72), (103.5, 126), (94.5, 126)]
    ic.gold(ic.mask(lambda d: poly(d, [(84.5, 66), (113.5, 66), (107, 132), (91, 132)])), 3.2)
    ic.enamel(ic.mask(lambda d: poly(d, bar)))
    ic.glow(ic.mask(lambda d: poly(d, [(93.5, 76), (104.5, 76), (101.3, 122), (96.7, 122)])), 7, 1)
    ic.ruby(99, 147, 8.5, 3.6)
    for flip in (0, 1):
        f = mirror if flip else (lambda p: p)
        for k, r in enumerate((20, 33)):
            arc = [(99 - 30 - r * cos(t) * .9, 40 - r * sin(t)) for t in np.linspace(-.35, .75, 14)]
            ic.gold(ic.mask(lambda d: line(d, f(arc), 5.4 - k)), 2.4)
    ic.enamel(ic.mask(lambda d: poly(d, [(40, 166), (158, 166), (161, 170), (37, 170)])))
    return ic


def lan():
    ic = Icon()
    ic.gold(ic.mask(lambda d: d.line(P([(126, 126), (178, 178)]), fill=255, width=27 * S)), 7, dome=True)
    ic.enamel(ic.mask(lambda d: d.line(P([(144, 144), (166, 166)]), fill=255, width=12 * S)))
    for k in range(3):
        c = 147 + 7.5 * k
        ic.gold(ic.mask(lambda d: d.line(P([(c + 6, c - 6), (c - 6, c + 6)]), fill=255, width=round(2.4 * S))), 1.2)
    ic.gold(ic.mask(lambda d: disc(d, 177, 177, 14)), 7, dome=True)
    ic.gold(ic.mask(lambda d: disc(d, 82, 82, 70)), 7)
    ic.enamel(ic.mask(lambda d: disc(d, 82, 82, 57)))
    ic.gold(ic.mask(lambda d: (disc(d, 82, 82, 53), disc(d, 82, 82, 50.5, 0))), 1.2)
    nodes = [(82, 46), (113, 68), (105, 110), (59, 110), (51, 68)]
    for x, y in nodes:
        ic.gold(ic.mask(lambda d: line(d, [(82, 82), (x, y)], 3)), 1.5)
    for x, y in nodes: ic.ruby(x, y, 5.4, 3, 6)
    ic.gold(ic.mask(lambda d: poly(d, ngon(82, 82, 19, 6, pi / 6))), 4)
    ic.ruby(82, 82, 9, 2)
    return ic


def gps():
    ic = Icon()
    band = lambda a, b, w: ic.mask(lambda d: (oval(d, 99, 158, a, b), oval(d, 99, 158, a - w, b - w * .55, 0)))
    ic.gold(band(80, 27, 9), 3.4)
    ic.gold(band(50, 15, 7), 2.6)
    for a in range(0, 360, 45):
        t = a * pi / 180
        ic.ruby(99 + 75.5 * cos(t), 158 + 24.5 * sin(t), 3.0, 2.0, 6)
    pin = [(99 + 52 * cos(t), 62 + 52 * sin(t)) for t in np.linspace(pi * .90, pi * 2.10, 60)]
    pin += curve(pin[-1], (142, 102), (99, 162)) + curve((99, 162), (56, 102), pin[0])
    ic.gold(ic.mask(lambda d: poly(d, pin)), 8)
    ic.enamel(ic.mask(lambda d: disc(d, 99, 62, 40)))
    for k in range(16):
        a = k * pi / 8
        r0, r1 = (30, 37.5) if k % 4 else (27, 38)
        ic.gold(ic.mask(lambda d: line(d, [(99 + r0 * cos(a), 62 + r0 * sin(a)), (99 + r1 * cos(a), 62 + r1 * sin(a))], 2 if k % 4 else 3.4)), 1.2)
    ic.ruby(99, 62, 17, 5)
    chevrons(ic, 99, 116, 9, 3, 8, 2.6)
    return ic


def guard():
    # A temple gate watched by a ruby sun, with a lamp burning in the doorway.
    ic = Icon()
    ic.gold(ic.mask(lambda d: poly(d, [(12, 186), (20, 172), (178, 172), (186, 186)])), 4)
    for flip in (0, 1):
        f = mirror if flip else (lambda p: p)
        ic.gold(ic.mask(lambda d: poly(d, f([(20, 172), (30, 62), (74, 62), (78, 172)]))), 6)
        ic.enamel(ic.mask(lambda d: poly(d, f([(29, 164), (37, 72), (67, 72), (70, 164)]))))
        ic.gold(ic.mask(lambda d: poly(d, f([(24, 64), (30, 50), (75, 50), (79, 64)]))), 3.4)
        chevrons(ic, *(f([(52, 88)])[0]), 9, 3, 8, 2.4)
        ic.ruby(*f([(51, 131)])[0], 7.5, 3)
        ic.glow(ic.mask(lambda d: line(d, f([(50, 150), (50, 158)]), 2.4)), 4, .7)
    ic.gold(ic.mask(lambda d: poly(d, [(70, 80), (128, 80), (131, 98), (67, 98)])), 3.6)
    ic.enamel(ic.mask(lambda d: poly(d, [(80, 98), (118, 98), (118, 172), (80, 172)])))
    ic.gold(ic.mask(lambda d: poly(d, [(91, 172), (94, 146), (86, 138), (112, 138), (104, 146), (107, 172)])), 3)
    ic.glow(ic.mask(lambda d: poly(d, curve((99, 108), (112, 126), (99, 137)) + curve((99, 137), (86, 126), (99, 108)))), 7, 1)
    for flip in (0, 1):
        f = mirror if flip else (lambda p: p)
        for k in range(3):
            ic.gold(ic.mask(lambda d: poly(d, f([(82, 24 + 8 * k), (26 + 13 * k, 13 + 9 * k), (31 + 13 * k, 20 + 9 * k), (82, 31 + 8 * k)]))), 2)
    ic.ruby(99, 34, 16, 5)
    return ic


def fakeap():
    # A royal mask over a radio mast: one face, several names.
    ic = Icon()
    for k, r in enumerate((62, 79)):
        arc = ic.mask(lambda d: line(d, [(99 - r * cos(t) * 1.08, 74 - r * sin(t)) for t in np.linspace(-.30, .62, 16)], 7 - k))
        ic.gold(arc, 3)
        ic.gold(arc[:, ::-1], 3)
    cloth = curve((99, 12), (152, 14), (150, 74)) + [(162, 150), (128, 164), (70, 164), (36, 150)] + curve((48, 74), (46, 14), (99, 12))
    ic.gold(ic.mask(lambda d: poly(d, cloth)), 7)
    for flip in (0, 1):
        f = mirror if flip else (lambda p: p)
        for k in range(6):
            y = 62 + 15 * k
            ic.enamel(ic.mask(lambda d: poly(d, f([(56 - 1.9 * k, y), (69, y + 3), (69, y + 9.5), (54.6 - 1.9 * k, y + 7)]))))
    face = curve((99, 40), (136, 38), (132, 86)) + curve((132, 86), (126, 128), (99, 140)) + curve((99, 140), (72, 128), (66, 86)) + curve((66, 86), (62, 38), (99, 40))
    ic.gold(ic.mask(lambda d: poly(d, face)), 13, .04, dome=True)
    for flip in (0, 1):
        f = mirror if flip else (lambda p: p)
        eye = curve((74, 82), (84, 71), (95, 83)) + curve((95, 83), (84, 91), (74, 82))
        ic.enamel(ic.mask(lambda d: poly(d, f(eye))))
        ic.glow(ic.mask(lambda d: disc(d, *f([(85, 81.5)])[0], 3)), 5, 1)
        ic.enamel(ic.mask(lambda d: line(d, f(curve((72, 72), (82, 63), (95, 70))), 3.2)))
        ic.enamel(ic.mask(lambda d: line(d, f([(74, 84), (68, 89)]), 2.6)))
    ic.gold(ic.mask(lambda d: poly(d, [(97, 78), (101, 78), (106, 102), (92, 102)])), 3, .06)
    ic.enamel(ic.mask(lambda d: line(d, curve((88, 114), (99, 119), (110, 114)), 3)))
    ic.gold(ic.mask(lambda d: poly(d, [(93, 134), (105, 134), (103, 180), (99, 188), (95, 180)])), 3.6)
    chevrons(ic, 99, 146, 4, 4, 8, 1.8)
    for x in (62, 80, 118, 136): ic.ruby(x, 154 - abs(x - 99) * .06, 4.2, 2.2, 6)
    ic.ruby(99, 26, 9.5, 4)
    return ic


def camera():
    # The eye of Horus as a roadside lens: a ruby iris on a post.
    ic = Icon()
    ic.gold(ic.mask(lambda d: poly(d, [(88, 118), (110, 118), (114, 180), (84, 180)])), 4)
    ic.enamel(ic.mask(lambda d: poly(d, [(94, 124), (104, 124), (107, 174), (91, 174)])))
    chevrons(ic, 99, 134, 4.5, 4, 9, 2)
    ic.gold(ic.mask(lambda d: poly(d, [(58, 190), (68, 177), (130, 177), (140, 190)])), 3.6)
    # The falcon's cheek marks: a straight tear and a long curl.
    ic.gold(ic.mask(lambda d: poly(d, [(66, 104), (80, 110), (70, 148), (58, 158)])), 4)
    curl = curve((112, 110), (128, 148), (160, 146), 30) + curve((160, 146), (182, 142), (176, 124), 16) + curve((176, 124), (168, 112), (158, 124), 14)
    ic.gold(ic.mask(lambda d: line(d, curl, 9)), 3.6)
    brow = curve((8, 60), (92, -6), (190, 44)) + curve((190, 58), (92, 18), (14, 72))
    ic.gold(ic.mask(lambda d: poly(d, brow)), 5)
    lid = curve((6, 84), (84, 16), (190, 80)) + curve((190, 92), (104, 144), (6, 84))
    ic.gold(ic.mask(lambda d: poly(d, lid)), 6)
    ic.enamel(ic.mask(lambda d: poly(d, curve((26, 83), (88, 36), (166, 82)) + curve((166, 86), (104, 126), (26, 83)))))
    # Lens rings with aperture notches.
    ic.gold(ic.mask(lambda d: disc(d, 97, 80, 33)), 4, dome=True)
    ic.enamel(ic.mask(lambda d: disc(d, 97, 80, 27)))
    for k in range(12):
        a = k * pi / 6
        ic.gold(ic.mask(lambda d: line(d, [(97 + 23.5 * cos(a), 80 + 23.5 * sin(a)), (97 + 26 * cos(a), 80 + 26 * sin(a))], 2)), 1.2)
    ic.ruby(97, 80, 16, 4.5)
    ic.glow(ic.mask(lambda d: line(d, [(40, 83), (56, 83)], 2.4)), 4, .8)
    ic.glow(ic.mask(lambda d: line(d, [(138, 83), (152, 83)], 2.4)), 4, .8)
    return ic


def fpv():
    # A watching screen with two aerials: a pyramid under a ruby sun, drawn in picture lines.
    ic = Icon()
    for s in (-1, 1):
        ic.gold(ic.mask(lambda d: line(d, [(99 + s * 6, 66), (99 + s * 48, 20)], 7)), 3.2, dome=True)
    ic.gold(ic.mask(lambda d: oval(d, 99, 62, 25, 13)), 5, dome=True)
    for s in (-1, 1): ic.ruby(99 + s * 50, 18, 9, 4)
    ic.gold(ic.mask(lambda d: (poly(d, [(56, 164), (76, 164), (66, 190), (40, 190)]), poly(d, [(142, 164), (122, 164), (132, 190), (158, 190)]))), 4)
    box = lambda x, y, r: (lambda d: d.rounded_rectangle([x * S, y * S, (198 - x) * S, (234 - y) * S], r * S, fill=255))
    ic.gold(ic.mask(box(12, 62, 22)), 8)
    ic.enamel(ic.mask(box(26, 76, 13)))
    ic.gold(ic.mask(lambda d: (box(30, 80, 10)(d), d.rounded_rectangle([32.6 * S, 82.6 * S, 165.4 * S, 151.4 * S], 8 * S, fill=0))), 1.3)
    yy = np.mgrid[0:N, 0:N][0] / S
    lines = (yy % 6.4) < 4.1
    ic.gold(ic.mask(lambda d: poly(d, [(99, 92), (145, 147), (53, 147)])) & lines, 1.8)
    ic.glow(ic.mask(lambda d: (line(d, [(40, 147), (50, 147)], 2.2), line(d, [(148, 147), (158, 147)], 2.2))), 4, .8)
    ic.ruby(99, 104, 11, 4)
    return ic


def crowd():
    # Three royal heads that are all the same one, under the waves they send.
    ic = Icon()
    def head(cx, cy, k):
        at = lambda pts: [(cx + x * k, cy + y * k) for x, y in pts]
        hood = lambda d: (oval(d, cx, cy - 22 * k, 29 * k, 30 * k), poly(d, at([(-29, -24), (29, -24), (42, 40), (24, 46), (-24, 46), (-42, 40)])))
        ic.gold(ic.mask(hood), 5 * k)
        yy = np.mgrid[0:N, 0:N][0] / S
        rows = ((yy - cy) % (9 * k)) < 3.2 * k
        inner = ic.mask(lambda d: (oval(d, cx, cy - 22 * k, 25 * k, 26 * k), poly(d, at([(-25, -24), (25, -24), (37, 37), (22, 42), (-22, 42), (-37, 37)]))))
        ic.enamel(inner & rows)
        ic.gold(ic.mask(lambda d: oval(d, cx, cy - 7 * k, 19 * k, 25 * k)), 4 * k, dome=True)
        ic.enamel(ic.mask(lambda d: oval(d, cx, cy - 7 * k, 15 * k, 21 * k)))
        ic.glow(ic.mask(lambda d: (oval(d, cx - 7 * k, cy - 10 * k, 4 * k, 2.4 * k), oval(d, cx + 7 * k, cy - 10 * k, 4 * k, 2.4 * k))), 4, .9)
        ic.gold(ic.mask(lambda d: poly(d, at([(-5, 19), (5, 19), (3, 40), (-3, 40)]))), 2)
        ic.ruby(cx, cy - 46 * k, 6.5 * k, 3)
    for r in (34, 50, 66):
        ic.glow(ic.mask(lambda d: d.arc([(99 - r) * S, (78 - r) * S, (99 + r) * S, (78 + r) * S], 232, 308, fill=255, width=int(3 * S))), 4, .7)
    head(45, 138, .92); head(153, 138, .92); head(99, 128, 1.18)
    return ic


def gadget():
    # A pair of spectacles that watches back: a lens with a ruby in it, under a winged sun.
    ic = Icon()
    for s in (-1, 1):
        for k, (reach, drop) in enumerate(((84, 30), (72, 41), (56, 50))):
            ic.gold(ic.mask(lambda d: poly(d, [(99 + s * 12, 26 + k * 4), (99 + s * reach, 20 + k * 11), (99 + s * (reach - 7), drop), (99 + s * 14, 38 + k * 4)])), 3)
    ic.ruby(99, 32, 14, 5)
    # The arms fold back behind the frame.
    for s in (-1, 1):
        ic.gold(ic.mask(lambda d: line(d, [(99 + s * 84, 96), (99 + s * 91, 128), (99 + s * 82, 166)], 8)), 3.4, dome=True)
    ic.gold(ic.mask(lambda d: line(d, curve((80, 104), (99, 84), (118, 104)), 10)), 4, dome=True)
    frame = lambda cx, g: (lambda d: d.rounded_rectangle([(cx - 42 + g) * S, (82 + g) * S, (cx + 42 - g) * S, (152 - g) * S], (30 - g) * S, fill=255))
    for cx in (51, 147):
        ic.gold(ic.mask(frame(cx, 0)), 6)
        ic.enamel(ic.mask(frame(cx, 10)))
        ic.gold(ic.mask(lambda d: (frame(cx, 13)(d), d.rounded_rectangle([(cx - 42 + 14.4) * S, 96.4 * S, (cx + 42 - 14.4) * S, 137.6 * S], 15.6 * S, fill=0))), 1)
    ic.ruby(51, 117, 12, 4.5)
    ic.glow(ic.mask(lambda d: (line(d, [(133, 127), (152, 104)], 3), line(d, [(146, 129), (161, 111)], 2.4))), 4, .8)
    return ic


def room():
    # A keyhole with somebody's ruby eye behind it, on the plate of a temple door.
    ic = Icon()
    ic.gold(ic.mask(lambda d: poly(d, [(99, 6), (140, 26), (150, 44), (150, 158), (140, 174), (99, 192), (58, 174), (48, 158), (48, 44), (58, 26)])), 7)
    ic.enamel(ic.mask(lambda d: poly(d, [(99, 20), (130, 36), (138, 49), (138, 152), (130, 165), (99, 178), (68, 165), (60, 152), (60, 49), (68, 36)])))
    for s in (-1, 1):
        for k, (reach, top) in enumerate(((88, 58), (80, 76), (70, 94))):
            ic.gold(ic.mask(lambda d: poly(d, [(99 + s * 56, 70 + k * 13), (99 + s * reach, top), (99 + s * (reach + 2), top + 9), (99 + s * 56, 79 + k * 13)])), 2.6)
    hole = lambda g: (lambda d: (disc(d, 99, 78, 32 - g), poly(d, [(99 - 12 + g, 96), (99 + 12 - g, 96), (99 + 24 - g, 158 - g), (99 - 24 + g, 158 - g)])))
    ic.gold(ic.mask(hole(0)), 4.5, dome=True)
    ic.enamel(ic.mask(hole(8)))
    ic.ruby(99, 78, 15, 4)
    ic.glow(ic.mask(lambda d: (line(d, [(99, 118), (99, 144)], 3),)), 5, .9)
    ic.gold(ic.mask(lambda d: poly(d, [(99, 24), (107, 33), (99, 42), (91, 33)])), 2.4)
    return ic


ICONS = [('channel', channel), ('finder', finder), ('drone', drone), ('zigbee', bee), ('security', shield),
         ('tracker', scarab), ('deauth', alarm), ('lan', lan), ('gps', gps), ('guard', guard), ('fakeap', fakeap),
         ('camera', camera), ('fpv', fpv), ('crowd', crowd), ('gadget', gadget), ('room', room)]
if __name__ == '__main__':
    out = Path(sys.argv[1]); out.mkdir(parents=True, exist_ok=True)
    only = sys.argv[2:]
    for name, draw in ICONS:
        if not only or name in only: draw().save(out / f'{name}.png')
