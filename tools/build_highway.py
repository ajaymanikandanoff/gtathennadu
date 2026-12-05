"""Builds the SHORTENED highway between two cities of the game map (agreed plan: docs/11_Multi_City_Map_Plan.md).

The real roads of both cities are used as they are. The gap between them is a generated road: a smooth curve (not the
survey of the real highway) that leaves one city on a main road pointing towards the other and joins the other city's
main road. Candidate exits are tried until the curve crosses no 300 m square that holds buildings (outside 500 m of the
two junctions). Output: Content/World/highway_<a>_<b>.json (same format as a city file, no buildings).

usage: python tools/build_highway.py tenkasi tirunelveli
"""
import json
import math
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WD = os.path.join(ROOT, 'Content', 'World')
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import tmb  # noqa: E402

MAIN = ('trunk', 'primary', 'secondary')
CELL = 30000


def load(city):
    j = json.load(open(os.path.join(WD, city + '_world.json'), encoding='utf-8'))
    ox, oy = j.get('placement', [0, 0])
    roads = [(r['c'], [(x + ox, y + oy) for x, y in r['p']]) for r in j['roads']]
    _, cell, cells = tmb.read_tmb_header(os.path.join(WD, city + '_world.tmb'))
    occupied = {(c[0], c[1]) for c in cells}
    return roads, (ox, oy), occupied


def candidates(roads, toward, centre, limit=60):
    """Main-road points ranked by how far out they lie towards the other city, and pointing that way."""
    dx, dy = toward[0] - centre[0], toward[1] - centre[1]
    d = math.hypot(dx, dy)
    ux, uy = dx / d, dy / d
    out = []
    for cls, p in roads:
        if cls not in MAIN:
            continue
        for i in range(1, len(p) - 1):
            x, y = p[i]
            along = (x - centre[0]) * ux + (y - centre[1]) * uy
            tx, ty = p[i + 1][0] - p[i - 1][0], p[i + 1][1] - p[i - 1][1]
            tl = math.hypot(tx, ty) or 1.0
            tx, ty = tx / tl, ty / tl
            if tx * ux + ty * uy < 0:
                tx, ty = -tx, -ty
            if tx * ux + ty * uy < 0.3:
                continue
            out.append((along + 150000 * (tx * ux + ty * uy), (x, y), (tx, ty)))
    out.sort(key=lambda c: -c[0])
    keep = []
    for c in out:
        if all(math.hypot(c[1][0] - k[1][0], c[1][1] - k[1][1]) > 50000 for k in keep):
            keep.append(c)
        if len(keep) >= limit:
            break
    return keep


def hermite(p0, t0, p1, t1, n):
    out = []
    for i in range(n + 1):
        s = i / n
        h00, h10, h01, h11 = 2 * s ** 3 - 3 * s ** 2 + 1, s ** 3 - 2 * s ** 2 + s, -2 * s ** 3 + 3 * s ** 2, s ** 3 - s ** 2
        out.append((h00 * p0[0] + h10 * t0[0] + h01 * p1[0] + h11 * t1[0], h00 * p0[1] + h10 * t0[1] + h01 * p1[1] + h11 * t1[1]))
    return out


def make_path(A, ta, B, tb):
    L = math.hypot(B[0] - A[0], B[1] - A[1])
    pts = hermite(A, (ta[0] * L, ta[1] * L), B, (tb[0] * L, tb[1] * L), max(40, int(L / 20000)))
    out = []
    n = len(pts)
    for i, (x, y) in enumerate(pts):
        if 0 < i < n - 1:
            dx, dy = pts[i + 1][0] - pts[i - 1][0], pts[i + 1][1] - pts[i - 1][1]
            dl = math.hypot(dx, dy) or 1.0
            nx, ny = -dy / dl, dx / dl
            s = i / (n - 1)
            w = math.sin(math.pi * s) * (math.sin(s * 23.0) * 450 + math.sin(s * 7.0) * 600)
            x, y = x + nx * w, y + ny * w
        out.append((round(x), round(y)))
    return out


def clear_of_buildings(path, A, B, cities):
    """True if no point of the path (beyond 500 m of either junction) lies in a 300 m square that holds buildings."""
    for k in range(len(path) - 1):
        # sample every 100 m along each segment
        (x0, y0), (x1, y1) = path[k], path[k + 1]
        steps = max(1, int(math.hypot(x1 - x0, y1 - y0) / 10000))
        for s in range(steps + 1):
            x, y = x0 + (x1 - x0) * s / steps, y0 + (y1 - y0) * s / steps
            if math.hypot(x - A[0], y - A[1]) < 50000 or math.hypot(x - B[0], y - B[1]) < 50000:
                continue
            for (ox, oy), occ in cities:
                if (math.floor((x - ox) / CELL), math.floor((y - oy) / CELL)) in occ:
                    return False
    return True


def main(a, b, others):
    ra, pa, oa = load(a)
    rb, pb, ob = load(b)
    cities = [(pa, oa), (pb, ob)]
    for o in others:
        _, po, oo = load(o)
        cities.append((po, oo))
    ca = candidates(ra, pb, pa)
    cb = candidates(rb, pa, pb)
    pairs = sorted(((-math.hypot(x[1][0] - y[1][0], x[1][1] - y[1][1]), x, y) for x in ca for y in cb), key=lambda t: -t[0])
    chosen = None
    for _, ea, eb in pairs:
        A, ta, B = ea[1], ea[2], eb[1]
        tb = (-eb[2][0], -eb[2][1])   # the candidate tangent points away from city b's centre; we arrive travelling into it
        path = make_path(A, ta, B, tb)
        if clear_of_buildings(path, A, B, cities):
            chosen = (A, B, path)
            break
    if not chosen:
        raise SystemExit('no clear highway found between %s and %s' % (a, b))
    A, B, out = chosen
    out = [list(p) for p in out]
    length = sum(math.hypot(out[i + 1][0] - out[i][0], out[i + 1][1] - out[i][1]) for i in range(len(out) - 1))
    doc = {
        '_note': 'Generated shortened highway between %s and %s (tools/build_highway.py). Not the real route: a smooth curve joining the two cities\' real main roads.' % (a, b),
        'cityName': 'Highway %s-%s' % (a.capitalize(), b.capitalize()),
        'placement': [0, 0],
        'source': {'generated': 'tools/build_highway.py'},
        'roads': [{'c': 'trunk', 'w': 1000, 'n': 'Highway', 'p': out}],
        'streams': [], 'water': [], 'farm': [], 'orchard': [], 'wood': [],
        'anchors': {}, 'routes': {},
        'length_cm': round(length),
    }
    path = os.path.join(WD, 'highway_%s_%s.json' % (a, b))
    json.dump(doc, open(path, 'w', encoding='utf-8'), separators=(',', ':'))
    print('highway', a, b, 'from', A, 'to', B, 'length km %.1f' % (length / 100000.0), 'points', len(out))


if __name__ == '__main__':
    # usage: build_highway.py a b [other cities whose buildings must also be avoided ...]
    main(sys.argv[1], sys.argv[2], sys.argv[3:])
