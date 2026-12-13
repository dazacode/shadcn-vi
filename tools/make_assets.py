"""Draws shadcn-vi's textures and embeds them in include/shadcn_vi/assets.hpp.

Pure Python 3, no packages:  python -I tools/make_assets.py [--png DIR]

  corner_fill_r{R}_{tl,tr,bl,br}   a quarter disc of radius R px (white, anti-aliased): the corners of a filled
                                   rounded rectangle, tinted by draw_image
  corner_ring_r{R}_{...}           the same corner as a 1 px ring: the corners of a 1 px border
  corner_mask_r{R}_{...}           white OUTSIDE the quarter disc: painted over an image's corners to round it
  shadow_corner_{...}, shadow_edge_{t,b,l,r}
                                   a soft drop shadow, 9-slice (outside the box only)
  icon_{name}_{16,20,24}           Lucide-style icons (24-unit grid, 2-unit round strokes) for 16/20/24 px

Every texture is drawn at twice the size it covers on a 1920x1080 screen (a 1 px border is 2 texels), so the
renderer's bilinear filter averages exactly 2x2 texels at 1080p. --png also writes the PNGs to DIR to look at.
"""
import math, os, re, struct, sys, zlib

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
HEADER = os.path.join(ROOT, 'include', 'shadcn_vi', 'assets.hpp')

RADII = [2, 3, 4, 5, 6, 8, 10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 32]   # must match kCornerRadii in core.hpp
ICON_SIZES = [16, 20, 24, 32]                                   # must match kIconSizes in core.hpp
SHADOW_EXTENT, SHADOW_RADIUS = 24, 12                         # px outside the box, corner radius it was drawn for
SS = 4                                                        # supersampling per axis on edges


def png_bytes(w, h, alpha_rows):
    """A white RGBA PNG whose alpha is alpha_rows[y][x] in 0..1."""
    def chunk(tag, data):
        return struct.pack('>I', len(data)) + tag + data + struct.pack('>I', zlib.crc32(tag + data) & 0xffffffff)
    raw = bytearray()
    for row in alpha_rows:
        raw.append(0)
        for a in row:
            raw += bytes((255, 255, 255, max(0, min(255, int(a * 255 + 0.5)))))
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0))
            + chunk(b'IDAT', zlib.compress(bytes(raw), 9)) + chunk(b'IEND', b''))


def coverage(w, h, sdf, px):
    """Anti-aliased coverage of the shape sdf(x, y) <= 0 (x, y in texels, y down; sdf in texels).
    Texels well inside or outside take the centre value; texels near the edge are supersampled SS x SS, each
    sample with a one-sample linear ramp, so edges get SS*SS+ levels."""
    rows = []
    for j in range(h):
        row = []
        for i in range(w):
            d = sdf(i + 0.5, j + 0.5)
            if d > 1.0:
                row.append(0.0)
            elif d < -1.0:
                row.append(1.0)
            else:
                acc = 0.0
                for sj in range(SS):
                    for si in range(SS):
                        ds = sdf(i + (si + 0.5) / SS, j + (sj + 0.5) / SS) * SS
                        acc += max(0.0, min(1.0, 0.5 - ds))
                row.append(acc / (SS * SS))
        rows.append(row)
    return rows


def flip(rows, fx, fy):
    rows = [list(reversed(r)) if fx else list(r) for r in rows]
    return list(reversed(rows)) if fy else rows


# --- corners ----------------------------------------------------------------------------------------------------
def corner_set(r):
    """Top-left corner of a box with radius r px, at 2x: n = 2r texels; the circle's centre is the texture's
    bottom-right corner."""
    n = 2 * r
    disc = lambda x, y: math.hypot(n - x, n - y) - n
    inner = lambda x, y: math.hypot(n - x, n - y) - (n - 2)        # 1 px = 2 texels
    fill = coverage(n, n, disc, n)
    hole = coverage(n, n, inner, n)
    ring = [[max(0.0, f - k) for f, k in zip(fr, kr)] for fr, kr in zip(fill, hole)]
    mask = [[1.0 - f for f in fr] for fr in fill]
    out = {}
    for kind, rows in (('fill', fill), ('ring', ring), ('mask', mask)):
        for name, fx, fy in (('tl', 0, 0), ('tr', 1, 0), ('bl', 0, 1), ('br', 1, 1)):
            out['corner_%s_r%d_%s' % (kind, r, name)] = (n, n, flip(rows, fx, fy))
    return out


def shadow_set():
    """A soft shadow round a box of radius SHADOW_RADIUS, reaching SHADOW_EXTENT px out. 1x (it is blurry).
    Corner piece: (E + R) square, the box corner at (E, E); edge pieces: E deep, 4 texels along."""
    E, R = SHADOW_EXTENT, SHADOW_RADIUS
    sigma, mid = E / 6.0, E * 0.4

    def alpha(d):   # d: px outside the (rounded) box edge; ~1 at the edge (it meets the filled box), ~0 at E
        return 0.5 * math.erfc((d - mid) / (sigma * math.sqrt(2)))

    n = E + R
    corner = []
    for j in range(n):
        row = []
        for i in range(n):
            x, y = i + 0.5, j + 0.5
            cx, cy = E + R, E + R                                   # the radius' centre
            dx, dy = max(0.0, cx - x), max(0.0, cy - y)
            d = math.hypot(dx, dy) - R
            row.append(alpha(d))
        corner.append(row)
    edge_t = [[alpha(E - (j + 0.5))] * 4 for j in range(E)]        # top edge: fades upward
    out = {}
    for name, fx, fy in (('tl', 0, 0), ('tr', 1, 0), ('bl', 0, 1), ('br', 1, 1)):
        out['shadow_corner_' + name] = (n, n, flip(corner, fx, fy))
    out['shadow_edge_t'] = (4, E, edge_t)
    out['shadow_edge_b'] = (4, E, flip(edge_t, 0, 1))
    edge_l = [[edge_t[i][0] for i in range(E)] for _ in range(4)]   # left edge: fades leftward
    out['shadow_edge_l'] = (E, 4, edge_l)
    out['shadow_edge_r'] = (E, 4, flip(edge_l, 1, 0))
    return out


# --- icons: a small SVG subset (path M L H V A Z, polygon, line, circle, rect) --------------------------------------
NUM = re.compile(r'[MmLlHhVvAaZz]|[-+]?(?:\d+\.\d*|\.\d+|\d+)(?:[eE][-+]?\d+)?')


def arc_points(x1, y1, rx, ry, phi, large, sweep, x2, y2):
    """SVG arc (endpoint form) to points, after SVG 1.1 F.6.5."""
    if rx == 0 or ry == 0:
        return [(x2, y2)]
    cp, sp = math.cos(math.radians(phi)), math.sin(math.radians(phi))
    dx, dy = (x1 - x2) / 2, (y1 - y2) / 2
    x1p, y1p = cp * dx + sp * dy, -sp * dx + cp * dy
    rx, ry = abs(rx), abs(ry)
    lam = (x1p / rx) ** 2 + (y1p / ry) ** 2
    if lam > 1:
        rx, ry = rx * math.sqrt(lam), ry * math.sqrt(lam)
    num = rx * rx * ry * ry - rx * rx * y1p * y1p - ry * ry * x1p * x1p
    den = rx * rx * y1p * y1p + ry * ry * x1p * x1p
    co = math.sqrt(max(0.0, num / den)) * (-1 if large == sweep else 1)
    cxp, cyp = co * rx * y1p / ry, -co * ry * x1p / rx
    cx = cp * cxp - sp * cyp + (x1 + x2) / 2
    cy = sp * cxp + cp * cyp + (y1 + y2) / 2

    def ang(ux, uy, vx, vy):
        a = math.atan2(ux * vy - uy * vx, ux * vx + uy * vy)
        return a
    t1 = ang(1, 0, (x1p - cxp) / rx, (y1p - cyp) / ry)
    dt = ang((x1p - cxp) / rx, (y1p - cyp) / ry, (-x1p - cxp) / rx, (-y1p - cyp) / ry)
    if not sweep and dt > 0:
        dt -= 2 * math.pi
    elif sweep and dt < 0:
        dt += 2 * math.pi
    steps = max(4, int(abs(dt) / math.radians(4)))
    pts = []
    for k in range(1, steps + 1):
        t = t1 + dt * k / steps
        x, y = rx * math.cos(t), ry * math.sin(t)
        pts.append((cp * x - sp * y + cx, sp * x + cp * y + cy))
    return pts


def parse_path(d):
    """Subpaths as (points, closed)."""
    toks = NUM.findall(d)
    subs, pts, closed = [], [], False
    x = y = sx = sy = 0.0
    i, cmd = 0, None

    def num():
        nonlocal i
        v = float(toks[i]); i += 1
        return v
    while i < len(toks):
        if toks[i].isalpha():
            cmd = toks[i]; i += 1
        c = cmd
        if c in 'Zz':
            if pts:
                subs.append((pts, True))
            pts, x, y = [], sx, sy
            continue
        rel = c.islower()
        C = c.upper()
        if C == 'M':
            if pts:
                subs.append((pts, False))
            nx, ny = num(), num()
            x, y = (x + nx, y + ny) if rel else (nx, ny)
            sx, sy, pts = x, y, [(x, y)]
            cmd = 'l' if rel else 'L'
        elif C == 'L':
            nx, ny = num(), num()
            x, y = (x + nx, y + ny) if rel else (nx, ny)
            pts.append((x, y))
        elif C == 'H':
            n = num(); x = x + n if rel else n; pts.append((x, y))
        elif C == 'V':
            n = num(); y = y + n if rel else n; pts.append((x, y))
        elif C == 'A':
            rx, ry, phi, la, sw, nx, ny = num(), num(), num(), num(), num(), num(), num()
            ex, ey = (x + nx, y + ny) if rel else (nx, ny)
            pts += arc_points(x, y, rx, ry, phi, int(la), int(sw), ex, ey)
            x, y = ex, ey
        else:
            raise ValueError('unsupported path command ' + c)
    if pts:
        subs.append((pts, False))
    return subs


def seg_dist(px, py, ax, ay, bx, by):
    dx, dy = bx - ax, by - ay
    L = dx * dx + dy * dy
    k = 0.0 if L == 0 else max(0.0, min(1.0, ((px - ax) * dx + (py - ay) * dy) / L))
    return math.hypot(px - ax - k * dx, py - ay - k * dy)


class Shape:
    """Signed distance (24-unit grid) of one SVG element: stroke 2 units, round caps and joins; filled when asked."""

    def __init__(self, kind, args, fill):
        self.kind, self.fill, self.half = kind, fill, 1.0
        if kind == 'wpath':                 # a stroke of another width: (d, width)
            args, width = args
            self.half = width / 2
        if kind == 'solid':                 # a filled polygon with rounded corners: (points, radius)
            args, self.round = args
        if kind in ('path', 'wpath', 'polygon', 'line', 'solid'):
            if kind in ('path', 'wpath'):
                subs = parse_path(args)
            elif kind in ('polygon', 'solid'):
                v = [float(t) for t in args.split()]
                subs = [(list(zip(v[0::2], v[1::2])), True)]
            else:
                x1, y1, x2, y2 = args
                subs = [([(x1, y1), (x2, y2)], False)]
            self.segs, self.polys = [], []
            for pts, closed in subs:
                p = pts + [pts[0]] if closed else pts
                self.segs += [(p[k][0], p[k][1], p[k + 1][0], p[k + 1][1]) for k in range(len(p) - 1)]
                if closed:
                    self.polys.append(pts)
        else:
            self.args = args

    def stroke(self, x, y):
        if self.kind == 'circle':
            cx, cy, r = self.args
            return abs(math.hypot(x - cx, y - cy) - r) - 1
        if self.kind == 'rect':
            return abs(self.rect_sd(x, y)) - 1
        return min(seg_dist(x, y, *s) for s in self.segs) - self.half

    def rect_sd(self, x, y):
        rx, ry, w, h, r = self.args
        cx, cy = rx + w / 2, ry + h / 2
        qx, qy = abs(x - cx) - w / 2 + r, abs(y - cy) - h / 2 + r
        return math.hypot(max(qx, 0), max(qy, 0)) + min(max(qx, qy), 0) - r

    def inside(self, x, y):
        hit = False
        for pts in self.polys:
            for k in range(len(pts)):
                (x1, y1), (x2, y2) = pts[k], pts[(k + 1) % len(pts)]
                if (y1 > y) != (y2 > y) and x < (x2 - x1) * (y - y1) / (y2 - y1) + x1:
                    hit = not hit
        return hit

    def sd(self, x, y):
        if self.kind == 'solid':            # the polygon grown by its radius: rounded corners, no stroke
            d = min(seg_dist(x, y, *s) for s in self.segs)
            return (-d if self.inside(x, y) else d) - self.round
        if self.kind == 'srect':            # a solid rounded rect: (x, y, w, h, r)
            return self.rect_sd(x, y)
        s = self.stroke(x, y)
        if not self.fill:
            return s
        if self.kind == 'circle':
            cx, cy, r = self.args
            return math.hypot(x - cx, y - cy) - r - 1
        if self.kind == 'rect':
            return self.rect_sd(x, y) - 1
        return min(s, -s - 2) if self.inside(x, y) else s   # inside the polygon: covered


SPEAKER = ('path', 'M11 4.702a.705.705 0 0 0-1.203-.498L6.413 7.587A1.4 1.4 0 0 1 5.416 8H3a1 1 0 0 0-1 1v6'
                   'a1 1 0 0 0 1 1h2.416a1.4 1.4 0 0 1 .997.413l3.383 3.384A.705.705 0 0 0 11 19.298z')
# name: [(kind, args)], filled?  (filled: the media glyphs, drawn like Lucide with className="fill-current")
ICONS = {
    'play': ([('polygon', '6 3 20 12 6 21 6 3')], True),
    'pause': ([('rect', (6, 4, 4, 16, 1)), ('rect', (14, 4, 4, 16, 1))], True),
    'skip-forward': ([('polygon', '5 4 15 12 5 20 5 4'), ('line', (19, 5, 19, 19))], True),
    'skip-back': ([('polygon', '19 20 9 12 19 4 19 20'), ('line', (5, 19, 5, 5))], True),
    'shuffle': ([('path', 'm18 14 4 4-4 4'), ('path', 'm18 2 4 4-4 4'),
                 ('path', 'M2 18h1.973a4 4 0 0 0 3.3-1.7l5.454-7.6a4 4 0 0 1 3.3-1.7H22'),
                 ('path', 'M2 6h1.972a4 4 0 0 1 3.6 2.2'),
                 ('path', 'M22 18h-6.041a4 4 0 0 1-3.3-1.8l-.359-.45')], False),
    'repeat': ([('path', 'm17 2 4 4-4 4'), ('path', 'M3 11v-1a4 4 0 0 1 4-4h14'),
                ('path', 'm7 22-4-4 4-4'), ('path', 'M21 13v1a4 4 0 0 1-4 4H3')], False),
    'repeat-1': ([('path', 'm17 2 4 4-4 4'), ('path', 'M3 11v-1a4 4 0 0 1 4-4h14'),
                  ('path', 'm7 22-4-4 4-4'), ('path', 'M21 13v1a4 4 0 0 1-4 4H3'),
                  ('path', 'M11 10h1v4')], False),
    'volume': ([SPEAKER], False),
    'volume-1': ([SPEAKER, ('path', 'M16 9a5 5 0 0 1 0 6')], False),
    'volume-2': ([SPEAKER, ('path', 'M16 9a5 5 0 0 1 0 6'), ('path', 'M19.364 18.364a9 9 0 0 0 0-12.728')], False),
    'volume-x': ([SPEAKER, ('line', (22, 9, 16, 15)), ('line', (16, 9, 22, 15))], False),
    'music': ([('path', 'M9 18V5l12-2v13'), ('circle', (6, 18, 3)), ('circle', (18, 16, 3))], False),
    'check': ([('path', 'M20 6 9 17l-5-5')], False),
    'x': ([('path', 'M18 6 6 18'), ('path', 'm6 6 12 12')], False),
    # SF Symbols-style solid glyphs (play.fill, pause.fill, backward.fill, forward.fill, speaker.fill,
    # speaker.wave.3.fill): filled shapes with rounded corners, not strokes.
    'play-fill': ([('solid', ('8 5.5 19 12 8 18.5', 2.0))], False),
    'pause-fill': ([('srect', (5.5, 3.5, 4.5, 17, 1.5)), ('srect', (14, 3.5, 4.5, 17, 1.5))], False),
    'forward-fill': ([('solid', ('2.5 7 11.5 12 2.5 17', 1.5)), ('solid', ('12 7 21 12 12 17', 1.5))], False),
    'backward-fill': ([('solid', ('21.5 7 12.5 12 21.5 17', 1.5)), ('solid', ('12 7 3 12 12 17', 1.5))], False),
    'speaker-fill': ([('solid', ('7.5 9.5 11.5 9.5 16.5 5 16.5 19 11.5 14.5 7.5 14.5', 1.0))], False),
    'speaker-wave-3-fill': ([('solid', ('3 9.5 7 9.5 12 5 12 19 7 14.5 3 14.5', 1.0)),
                             ('wpath', ('M15.18 9.75A3.5 3.5 0 0 1 15.18 14.25', 1.8)),
                             ('wpath', ('M17.48 7.82A6.5 6.5 0 0 1 17.48 16.18', 1.8)),
                             ('wpath', ('M19.78 5.89A9.5 9.5 0 0 1 19.78 18.11', 1.8))], False),
    'radio': ([('path', 'M16.247 7.761a6 6 0 0 1 0 8.478'), ('path', 'M19.075 4.933a10 10 0 0 1 0 14.134'),
               ('path', 'M4.925 19.067a10 10 0 0 1 0-14.134'), ('path', 'M7.753 16.239a6 6 0 0 1 0-8.478'),
               ('circle', (12, 12, 2))], False),
}


def icon(elements, filled, px):
    n = 2 * px                     # texels
    k = 24.0 / n                   # units per texel
    shapes = [Shape(kind, args, filled) for kind, args in elements]
    sdf = lambda x, y: min(s.sd(x * k, y * k) for s in shapes) / k
    return n, n, coverage(n, n, sdf, n)


def main():
    png_dir = sys.argv[sys.argv.index('--png') + 1] if '--png' in sys.argv else None
    tex = {}
    for r in RADII:
        tex.update(corner_set(r))
    tex.update(shadow_set())
    for name, (els, filled) in ICONS.items():
        for px in ICON_SIZES:
            tex['icon_%s_%d' % (name, px)] = icon(els, filled, px)
    blobs = {name: png_bytes(w, h, rows) for name, (w, h, rows) in sorted(tex.items())}
    if png_dir:
        os.makedirs(png_dir, exist_ok=True)
        for name, b in blobs.items():
            open(os.path.join(png_dir, name + '.png'), 'wb').write(b)
    out = ['// Generated by tools/make_assets.py: do not edit. White-on-transparent PNGs (tinted by draw_image).',
           '// Icon shapes follow Lucide (https://lucide.dev, ISC licence); see README.md.',
           '#pragma once', '#include <cstddef>', '', 'namespace shadcn_vi::assets {', '',
           'struct Asset {', '    const char* name;', '    const unsigned char* data;', '    std::size_t size;', '};', '']
    for name, b in blobs.items():
        ident = 'k_' + re.sub(r'[^0-9A-Za-z]', '_', name)
        out.append('inline constexpr unsigned char %s[%d] = {' % (ident, len(b)))
        out += ['    ' + ','.join(str(v) for v in b[i:i + 28]) + ',' for i in range(0, len(b), 28)]
        out.append('};')
    out += ['', 'inline constexpr Asset kAll[] = {']
    for name, b in blobs.items():
        out.append('    {"%s", k_%s, %d},' % (name, re.sub(r'[^0-9A-Za-z]', '_', name), len(b)))
    out += ['};', '', '}  // namespace shadcn_vi::assets', '']
    os.makedirs(os.path.dirname(HEADER), exist_ok=True)
    open(HEADER, 'w', newline='\n').write('\n'.join(out))
    total = sum(len(b) for b in blobs.values())
    print('%d textures, %d bytes of PNG -> %s' % (len(blobs), total, os.path.relpath(HEADER, ROOT)))


if __name__ == '__main__':
    main()
