"""Builds one city's game files from raw OpenStreetMap + Google Open Buildings downloads.

  python -I -X utf8 build_city.py <name> <lat> <lon> <spacing_factor> <raw_osm_dir> <buildings_json> <tenkasi_world_json> <out_dir>

Writes <out_dir>/<name>_world.json (roads, water, farmland, orchards, woods, placement) and <name>_world.tmb (buildings).
The city's own frame: origin = (lat, lon), axes rotated by the same angle as Tenkasi's frame so every city shares one compass.
The city is PLACED in the world at Tenkasi's temple + (real offset to this city) x spacing_factor (shortened distances).
Data (c) OpenStreetMap contributors (ODbL); building outlines Google Open Buildings v3 (CC BY 4.0 / ODbL). Heights are guesses.
"""
import json, math, os, random, sys

NAME, LAT, LON, FACTOR = sys.argv[1], float(sys.argv[2]), float(sys.argv[3]), float(sys.argv[4])
RAW, BLD, TENKASI, OUT = sys.argv[5], sys.argv[6], sys.argv[7], sys.argv[8]
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import tmb

tw = json.load(open(TENKASI, encoding='utf-8'))
ANG = math.radians(tw['source']['rotationDeg'])
T_LAT0, T_LON0 = tw['source']['lat0'], tw['source']['lon0']
TC = tw['temple']['centre']
R_EARTH = 6378137.0

def proj(lat, lon, lat0, lon0):                      # metres: x east, y south
    return ((lon - lon0) * math.pi / 180 * R_EARTH * math.cos(math.radians(lat0)), -(lat - lat0) * math.pi / 180 * R_EARTH)
def rot(p):
    c, s = math.cos(ANG), math.sin(ANG)
    return (p[0] * c + p[1] * s, -p[0] * s + p[1] * c)
def local_cm(lat, lon):
    r = rot(proj(lat, lon, LAT, LON)); return (r[0] * 100.0, r[1] * 100.0)

# where the city sits in the world (Tenkasi frame, cm): the real offset from the Tenkasi temple, shortened by the factor
d = rot(proj(LAT, LON, T_LAT0, T_LON0))
PLACE = (round(TC[0] + d[0] * 100.0 * FACTOR), round(TC[1] + d[1] * 100.0 * FACTOR))
print('%s: real offset from Tenkasi temple %.1f km, placed %.1f km away (factor %.3f) at %s' % (NAME, math.hypot(*d) / 1000, math.hypot(d[0], d[1]) * FACTOR / 1000, FACTOR, PLACE))

def load(fn): return json.load(open(os.path.join(RAW, fn), encoding='utf-8'))['elements']
roads_raw, land_raw = load('%s_roads.json' % NAME), load('%s_land.json' % NAME)
WIDTH = {'trunk': 12, 'primary': 11, 'secondary': 9, 'tertiary': 8, 'unclassified': 6, 'residential': 5.5, 'living_street': 4.5, 'service': 3.5,
         'track': 3.5, 'pedestrian': 2.5, 'footway': 2, 'path': 1.8}
DRIVABLE = {'trunk', 'primary', 'secondary', 'tertiary', 'unclassified', 'residential', 'living_street', 'service'}
def pts(el): return [tuple(round(v) for v in local_cm(p['lat'], p['lon'])) for p in el['geometry']]
roads = []
for r in roads_raw:
    h = r['tags'].get('highway')
    if h in WIDTH and len(r.get('geometry', [])) >= 2:
        roads.append({'c': h, 'w': int(WIDTH[h] * 100), 'p': pts(r)})
print('roads', len(roads), 'points', sum(len(r['p']) for r in roads))

def closed(p): return len(p) >= 4 and math.dist(p[0], p[-1]) < 50
water, farm, orchard, wood, streams = [], [], [], [], []
for e in land_raw:
    t = e['tags']
    if not e.get('geometry') or len(e['geometry']) < 2: continue
    g = pts(e)
    if t.get('natural') == 'water' and closed(g): water.append(g[:-1])
    elif t.get('landuse') == 'farmland' and closed(g): farm.append(g[:-1])
    elif t.get('landuse') == 'orchard' and closed(g): orchard.append(g[:-1])
    elif (t.get('natural') == 'wood' or t.get('landuse') == 'forest') and closed(g): wood.append(g[:-1])
    elif t.get('waterway') in ('river', 'stream', 'canal'): streams.append({'w': 700 if t['waterway'] == 'river' else 300, 'p': g})
print('water', len(water), 'farm', len(farm), 'orchard', len(orchard), 'wood', len(wood), 'streams', len(streams))

def inside(pt, poly):
    x, y, c = pt[0], pt[1], False
    for i in range(len(poly)):
        x1, y1, x2, y2 = poly[i][0], poly[i][1], poly[(i + 1) % len(poly)][0], poly[(i + 1) % len(poly)][1]
        if (y1 > y) != (y2 > y) and x < (x2 - x1) * (y - y1) / (y2 - y1) + x1: c = not c
    return c
def seg_dist(p, a, b):
    ax, ay, bx, by = a[0], a[1], b[0], b[1]; dx, dy = bx - ax, by - ay; L2 = dx * dx + dy * dy
    t = 0 if L2 == 0 else max(0, min(1, ((p[0] - ax) * dx + (p[1] - ay) * dy) / L2))
    return math.hypot(p[0] - (ax + t * dx), p[1] - (ay + t * dy))

# road centre-line sample points (every 150 cm) with the clearance each needs: 2 m for cars on drivable roads, 40 cm for footpaths
GRID = 2000
sgrid = {}
for r in roads:
    margin = 200.0 if r['c'] in DRIVABLE else 40.0
    for a, b in zip(r['p'], r['p'][1:]):
        L = math.dist(a, b); n = max(1, int(L // 150))
        for k in range(n + 1):
            t = k / n; q = (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t)
            sgrid.setdefault((int(q[0] // GRID), int(q[1] // GRID)), []).append((q[0], q[1], margin))
print('road sample points', sum(len(v) for v in sgrid.values()))

def blocks_road(poly):
    xs = [p[0] for p in poly]; ys = [p[1] for p in poly]
    x0, x1, y0, y1 = min(xs) - 250, max(xs) + 250, min(ys) - 250, max(ys) + 250
    for cx in range(int(x0 // GRID), int(x1 // GRID) + 1):
        for cy in range(int(y0 // GRID), int(y1 // GRID) + 1):
            for qx, qy, m in sgrid.get((cx, cy), ()):
                if qx < x0 or qx > x1 or qy < y0 or qy > y1: continue
                if inside((qx, qy), poly): return True
                best = 1e18
                for i in range(len(poly)):
                    dd = seg_dist((qx, qy), poly[i], poly[(i + 1) % len(poly)])
                    if dd < best: best = dd
                    if best < m: return True
    return False

gob = json.load(open(BLD, encoding='utf-8'))['buildings']
rng = random.Random(abs(hash(NAME)) % 100000 if False else sum(map(ord, NAME)))
footprints = []; cnt = {'in': 0, 'tiny': 0, 'complex': 0, 'water': 0, 'road': 0, 'ok': 0}
for b in gob:
    cnt['in'] += 1
    ring = b['r'][:-1] if b['r'][0] == b['r'][-1] else b['r']
    if len(ring) < 3: continue
    if len(ring) > 40: cnt['complex'] += 1; continue
    if b['a'] < 8: cnt['tiny'] += 1; continue
    poly = [tuple(round(v) for v in local_cm(p[1], p[0])) for p in ring]
    cx = sum(p[0] for p in poly) / len(poly); cy = sum(p[1] for p in poly) / len(poly)
    if any(inside((cx, cy), w) for w in water): cnt['water'] += 1; continue
    if blocks_road(poly): cnt['road'] += 1; continue
    a = b['a']
    if a < 25: h = 300
    elif a < 60: h = rng.choice([300, 350, 350, 400])
    elif a < 150: h = rng.choice([350, 400, 650, 650])
    elif a < 400: h = rng.choice([650, 650, 1000])
    else: h = rng.choice([700, 1000, 1000])
    footprints.append([1 + rng.randrange(6), h] + [v for p in poly for v in p]); cnt['ok'] += 1
print('buildings: scanned %(in)d, kept %(ok)d; dropped: tiny %(tiny)d, complex %(complex)d, in water %(water)d, on or too close to a road %(road)d' % cnt)

os.makedirs(OUT, exist_ok=True)
tmb_path = os.path.join(OUT, '%s_world.tmb' % NAME)
t_total, t_cells, t_size = tmb.write_tmb(tmb_path, footprints)
print('wrote %s: %d buildings in %d squares, %.1f MB' % (tmb_path, t_total, t_cells, t_size / 1e6))
world = {'_note': 'Generated by tools/build_city.py. Units cm, frame shared with Tenkasi. Buildings in the .tmb file.',
         'cityName': NAME.capitalize(), 'placement': list(PLACE), 'source': {'lat0': LAT, 'lon0': LON, 'spacingFactor': FACTOR},
         'roads': roads, 'streams': streams, 'water': water, 'farm': farm, 'orchard': orchard, 'wood': wood,
         'footprintsFile': os.path.basename(tmb_path), 'anchors': {'centre': [0, 0]}, 'routes': {}}
jp = os.path.join(OUT, '%s_world.json' % NAME)
json.dump(world, open(jp, 'w', encoding='utf-8'), separators=(',', ':'))
print('wrote %s: %.1f MB' % (jp, os.path.getsize(jp) / 1e6))
