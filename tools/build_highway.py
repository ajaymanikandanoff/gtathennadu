"""Builds the SHORTENED highway between two cities of the game map (agreed plan: docs/11_Multi_City_Map_Plan.md).

The real roads of both cities are used as they are. The gap between them is a generated road: a smooth curve (not the
survey of the real highway) that leaves one city on its outermost main road in the direction of the other and joins
the other city's main road. Output: Content/World/highway_<a>_<b>.json (same format as a city file, no buildings).

usage: python tools/build_highway.py tenkasi tirunelveli
"""
import json
import math
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WD = os.path.join(ROOT, 'Content', 'World')
MAIN = ('trunk', 'primary', 'secondary')


def load(city):
    j = json.load(open(os.path.join(WD, city + '_world.json'), encoding='utf-8'))
    ox, oy = j.get('placement', [0, 0])
    roads = [(r['c'], [(x + ox, y + oy) for x, y in r['p']]) for r in j['roads']]
    return j, roads, (ox, oy)


def best_exit(roads, toward, centre, max_r):
    """Main-road point (world cm) nearest the other city's direction, within max_r of this city's centre."""
    dx, dy = toward[0] - centre[0], toward[1] - centre[1]
    d = math.hypot(dx, dy)
    ux, uy = dx / d, dy / d
    best = None
    for cls, p in roads:
        if cls not in MAIN:
            continue
        for i in range(1, len(p) - 1):
            x, y = p[i]
            r = math.hypot(x - centre[0], y - centre[1])
            if r > max_r:
                continue
            along = (x - centre[0]) * ux + (y - centre[1]) * uy
            tx, ty = p[i + 1][0] - p[i - 1][0], p[i + 1][1] - p[i - 1][1]
            tl = math.hypot(tx, ty) or 1.0
            tx, ty = tx / tl, ty / tl
            if tx * ux + ty * uy < 0:
                tx, ty = -tx, -ty
            # prefer far out in the right direction and a road that points that way
            score = along + 150000 * (tx * ux + ty * uy)
            if best is None or score > best[0]:
                best = (score, (x, y), (tx, ty))
    return best


def hermite(p0, t0, p1, t1, n):
    out = []
    for i in range(n + 1):
        s = i / n
        h00, h10, h01, h11 = 2 * s ** 3 - 3 * s ** 2 + 1, s ** 3 - 2 * s ** 2 + s, -2 * s ** 3 + 3 * s ** 2, s ** 3 - s ** 2
        out.append((h00 * p0[0] + h10 * t0[0] + h01 * p1[0] + h11 * t1[0], h00 * p0[1] + h10 * t0[1] + h01 * p1[1] + h11 * t1[1]))
    return out


def main(a, b):
    ja, ra, pa = load(a)
    jb, rb, pb = load(b)
    ca, cb = pa, pb
    # stay inside each city's real data window so the highway never crosses the other city's buildings
    reach = {'tenkasi': 400000, 'tirunelveli': 600000}
    ea = best_exit(ra, cb, ca, reach.get(a, 500000))
    eb = best_exit(rb, ca, cb, reach.get(b, 500000))
    if not ea or not eb:
        raise SystemExit('no main road found to leave a city')
    A, ta = ea[1], ea[2]
    B, tb = eb[1], (-eb[2][0], -eb[2][1])   # at B we arrive travelling towards B's city centre: tangent points into the city
    # eb tangent points away from B's centre towards A; arriving, direction of travel is the opposite way round
    L = math.hypot(B[0] - A[0], B[1] - A[1])
    k = L * 1.0
    t0 = (ta[0] * k, ta[1] * k)
    # arriving at B moving INTO city b means travel direction = -(tangent pointing towards A) = tb
    t1 = (tb[0] * k, tb[1] * k)
    pts = hermite(A, t0, B, t1, max(40, int(L / 20000)))
    # gentle real-looking wobble (zero at both ends), 0..~600 cm either side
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
        out.append([round(x), round(y)])
    doc = {
        '_note': 'Generated shortened highway between %s and %s (tools/build_highway.py). Not the real route: a smooth curve joining the two cities\' real main roads.' % (a, b),
        'cityName': 'Highway %s-%s' % (a.capitalize(), b.capitalize()),
        'placement': [0, 0],
        'source': {'generated': 'tools/build_highway.py'},
        'roads': [{'c': 'trunk', 'w': 1000, 'n': 'Highway', 'p': out}],
        'streams': [], 'water': [], 'farm': [], 'orchard': [], 'wood': [],
        'anchors': {'start': [out[0][0], out[0][1]], 'end': [out[-1][0], out[-1][1]]},
        'routes': {},
        'length_cm': round(sum(math.hypot(out[i + 1][0] - out[i][0], out[i + 1][1] - out[i][1]) for i in range(len(out) - 1))),
    }
    path = os.path.join(WD, 'highway_%s_%s.json' % (a, b))
    json.dump(doc, open(path, 'w', encoding='utf-8'), separators=(',', ':'))
    print('highway', a, b, 'from', A, 'to', B, 'length km %.1f' % (doc['length_cm'] / 100000.0), 'points', len(out))


if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
