"""Turns raw OpenStreetMap downloads (Tenkasi - Courtallam) into one compact game file.

  python -I -X utf8 process_osm.py <raw_dir> <out_json>

Inputs (in <raw_dir>, from the Overpass API; data (c) OpenStreetMap contributors, ODbL):
  roads.json  water_land.json  buildings.json  landmarks.json  temple_outline.json  falls_area.json
Output: Content/World/tenkasi_world.json  (cm, game axes: +X east-ish, +Y south-ish, rotated so the safehouse gate faces a real road)

What is REAL: road centre lines and classes, water bodies, farmland/orchard/wood outlines, the temple outline,
bus stands, falls, and the 43 building outlines that OpenStreetMap has for this area.
What is GENERATED (and marked "g"): filler houses along roads. OpenStreetMap has almost no building outlines here,
so these are NOT real buildings. Positions of the tea stall, Mama's field and the safehouse are story choices on real roads/fields.
"""
import json, math, random, sys, heapq, os

RAW, OUT = sys.argv[1], sys.argv[2]
rng = random.Random(2026)

def load(name):
    with open(os.path.join(RAW, name), encoding='utf-8') as f:
        return json.load(f)['elements']

roads_raw, wl_raw, bld_raw, lm_raw = load('roads.json'), load('water_land.json'), load('buildings.json'), load('landmarks.json')
temple_raw = load('temple_outline.json')[0]
falls_raw = load('falls_area.json')

LAT0, LON0 = 8.9568107, 77.3076995        # temple centre = local origin
R_EARTH = 6378137.0
KX = math.pi / 180.0 * R_EARTH * math.cos(math.radians(LAT0))
KY = math.pi / 180.0 * R_EARTH

def proj(lat, lon):                        # metres: x east, y south
    return ((lon - LON0) * KX, -(lat - LAT0) * KY)

def geom(el):
    return [proj(p['lat'], p['lon']) for p in el['geometry']]

WIDTH = {'trunk': 12, 'primary': 11, 'secondary': 9, 'tertiary': 8, 'unclassified': 6, 'residential': 5.5,
         'living_street': 4.5, 'service': 3.5, 'track': 3.5, 'pedestrian': 2.5, 'footway': 2, 'path': 1.8}
DRIVABLE = {'trunk', 'primary', 'secondary', 'tertiary', 'unclassified', 'residential', 'living_street', 'service'}

roads = []
for r in roads_raw:
    h = r['tags'].get('highway')
    if h in WIDTH and len(r.get('geometry', [])) >= 2:
        roads.append({'id': r['id'], 'cls': h, 'w': WIDTH[h], 'name': r['tags'].get('name', ''), 'pts': geom(r)})

# ------------------------------------------------------------------ polygons
def closed(pts): return len(pts) >= 4 and math.dist(pts[0], pts[-1]) < 0.5
water, farm, orchard, wood, streams = [], [], [], [], []
for e in wl_raw:
    t, g = e['tags'], geom(e) if e.get('geometry') else []
    if len(g) < 2: continue
    if t.get('natural') == 'water' and closed(g): water.append(g[:-1])
    elif t.get('landuse') == 'farmland' and closed(g): farm.append(g[:-1])
    elif t.get('landuse') == 'orchard' and closed(g): orchard.append(g[:-1])
    elif (t.get('natural') == 'wood' or t.get('landuse') == 'forest') and closed(g): wood.append(g[:-1])
    elif t.get('waterway') in ('river', 'stream', 'canal'): streams.append({'w': 7.0 if t['waterway'] == 'river' else 3.0, 'pts': g})
real_buildings = [geom(b)[:-1] for b in bld_raw if len(b.get('geometry', [])) >= 4 and closed(geom(b))]
temple_poly = geom(temple_raw)[:-1]

def centroid(poly): return (sum(p[0] for p in poly) / len(poly), sum(p[1] for p in poly) / len(poly))
def area(poly):
    return abs(sum(poly[i][0] * poly[(i + 1) % len(poly)][1] - poly[(i + 1) % len(poly)][0] * poly[i][1] for i in range(len(poly)))) / 2
def inside(pt, poly):
    x, y, c = pt[0], pt[1], False
    for i in range(len(poly)):
        x1, y1, x2, y2 = poly[i][0], poly[i][1], poly[(i + 1) % len(poly)][0], poly[(i + 1) % len(poly)][1]
        if (y1 > y) != (y2 > y) and x < (x2 - x1) * (y - y1) / (y2 - y1) + x1: c = not c
    return c

# ------------------------------------------------------------------ landmarks by name
def lm_find(pred):
    for e in lm_raw:
        t = e.get('tags', {})
        if pred(t):
            la = e.get('lat') or e['center']['lat']; lo = e.get('lon') or e['center']['lon']
            return proj(la, lo), t.get('name', '')
    return None, ''
old_bus, _ = lm_find(lambda t: t.get('name') == 'Tenkasi Old Bus Stand')
new_bus, _ = lm_find(lambda t: t.get('name') == 'Tenkasi New Bus Stand')
falls_pt, _ = lm_find(lambda t: t.get('name') == 'Main Falls')
tiger_pt, _ = lm_find(lambda t: t.get('name') == 'Tiger falls')
court_bus, _ = lm_find(lambda t: t.get('amenity') == 'bus_station' and 'Courtallam' not in t.get('name', '') and 8.93 < (t.get('lat') or 8.93) < 8.94 or False)
court_bus = proj(8.93331, 77.27382)
temple_c = centroid(temple_poly)

# ------------------------------------------------------------------ geometry helpers
def seg_dist(p, a, b):
    ax, ay, bx, by = a[0], a[1], b[0], b[1]
    dx, dy = bx - ax, by - ay
    L2 = dx * dx + dy * dy
    t = 0 if L2 == 0 else max(0, min(1, ((p[0] - ax) * dx + (p[1] - ay) * dy) / L2))
    return math.hypot(p[0] - (ax + t * dx), p[1] - (ay + t * dy)), (ax + t * dx, ay + t * dy)

def nearest_on_roads(p, only=None, maxd=1e9):
    best = (maxd, None, None)
    for r in roads:
        if only and r['cls'] not in only: continue
        for i in range(len(r['pts']) - 1):
            d, q = seg_dist(p, r['pts'][i], r['pts'][i + 1])
            if d < best[0]: best = (d, q, r)
    return best

# ------------------------------------------------------------------ choose the safehouse anchor on a real residential road
def make_tf(P0, d, flip):
    a = math.atan2(d[1], d[0]) + (math.pi if flip else 0.0)
    c, s = math.cos(a), math.sin(a)
    def rot(p): return (p[0] * c + p[1] * s, -p[0] * s + p[1] * c)
    R0 = rot(P0)
    def tf(p):
        q = rot(p)
        return ((q[0] - R0[0]) * 100.0 + 600.0, (q[1] - R0[1]) * 100.0 - 1400.0)   # cm; gate (600,-800) faces the road at y=-1400
    return tf, a

RECT = (-1100.0, 2100.0, -1000.0, 1700.0)    # house compound plus margin (cm)
def seg_hits_rect(a, b, rect):
    x0, x1, y0, y1 = rect
    # sample along the segment (segments are short or sampled)
    n = max(2, int(math.dist(a, b) / 50))
    for i in range(n + 1):
        t = i / n; x, y = a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t
        if x0 <= x <= x1 and y0 <= y <= y1: return True
    return False

cands = []
for r in roads:
    if r['cls'] not in ('residential', 'unclassified'): continue
    for i in range(len(r['pts']) - 1):
        a, b = r['pts'][i], r['pts'][i + 1]
        L = math.dist(a, b)
        if L < 60: continue
        mid = ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2)
        dt = math.dist(mid, temple_c)
        if 400 <= dt <= 900: cands.append((abs(dt - 600), r, i, mid, ((b[0] - a[0]) / L, (b[1] - a[1]) / L)))
cands.sort(key=lambda c: c[0])
chosen = None
for _, r, i, mid, d in cands:
    for flip in (False, True):
        tf, ang = make_tf(mid, d, flip)
        ok = True
        # the anchor road must be straight in front of the house
        for p in r['pts']:
            q = tf(p)
            if -1500 <= q[0] <= 2700 and abs(q[1] + 1400) > 160: ok = False
        if not ok: continue
        for o in roads:                       # no other road may cross the compound area (the anchor road is at y=-1400, outside)
            for j in range(len(o['pts']) - 1):
                if seg_hits_rect(tf(o['pts'][j]), tf(o['pts'][j + 1]), RECT): ok = False; break
            if not ok: break
        if not ok: continue
        for poly in water + real_buildings + [temple_poly]:
            if any(RECT[0] <= tf(p)[0] <= RECT[1] and RECT[2] <= tf(p)[1] <= RECT[3] for p in poly): ok = False; break
        if ok: chosen = (r, mid, d, flip); break
    if chosen: break
if not chosen: sys.exit('no safehouse site found')
anchor_road, anchor_mid, anchor_dir, anchor_flip = chosen
TF, ANG = make_tf(anchor_mid, anchor_dir, anchor_flip)
def G(p): q = TF(p); return (round(q[0]), round(q[1]))
print('safehouse anchor: road', anchor_road['id'], anchor_road['name'] or '(unnamed)', anchor_road['cls'], 'flip', anchor_flip,
      'distance to temple %.0f m' % math.dist(anchor_mid, temple_c))

# ------------------------------------------------------------------ transform everything
g_roads = [{'c': r['cls'], 'w': int(r['w'] * 100), 'n': r['name'], 'p': [G(p) for p in r['pts']]} for r in roads]
g_water = [[G(p) for p in poly] for poly in water]
g_farm = [[G(p) for p in poly] for poly in farm]
g_orchard = [[G(p) for p in poly] for poly in orchard]
g_wood = [[G(p) for p in poly] for poly in wood]
g_streams = [{'w': int(s['w'] * 100), 'p': [G(p) for p in s['pts']]} for s in streams]
g_real = [[G(p) for p in poly] for poly in real_buildings]
g_temple = [G(p) for p in temple_poly]
tc = G(temple_c)

# ------------------------------------------------------------------ road graph (drivable) for routes
def key(p): return (round(p[0] / 10), round(p[1] / 10))
adj, pos = {}, {}
for r in g_roads:
    if r['c'] not in DRIVABLE: continue
    spd = {'trunk': 1.0, 'primary': 1.0, 'secondary': 1.05, 'tertiary': 1.1}.get(r['c'], 1.4)
    for a0, b0 in zip(r['p'], r['p'][1:]):
        # long segments are split into pieces of at most 8 m so any point on a road can be a route start/end
        L0 = math.dist(a0, b0)
        n = max(1, int(math.ceil(L0 / 800.0)))
        pieces = [(a0[0] + (b0[0] - a0[0]) * i / n, a0[1] + (b0[1] - a0[1]) * i / n) for i in range(n + 1)]
        for a, b in zip(pieces, pieces[1:]):
            ka, kb = key(a), key(b)
            if ka == kb: continue
            pos.setdefault(ka, a); pos.setdefault(kb, b)
            w = math.dist(a, b) * spd
            adj.setdefault(ka, []).append((kb, w)); adj.setdefault(kb, []).append((ka, w))
def nearest_node(p):
    return min(pos, key=lambda k: math.dist(pos[k], p))
def dijkstra(src, dst):
    dist, prev, pq = {src: 0.0}, {}, [(0.0, src)]
    while pq:
        d, u = heapq.heappop(pq)
        if u == dst: break
        if d > dist.get(u, 1e18): continue
        for v, w in adj.get(u, []):
            nd = d + w
            if nd < dist.get(v, 1e18): dist[v] = nd; prev[v] = u; heapq.heappush(pq, (nd, v))
    if dst not in prev and dst != src: return None
    path, u = [], dst
    while u != src: path.append(pos[u]); u = prev[u]
    path.append(pos[src]); path.reverse(); return path

def nearest_drivable(pt_g, maxd=1e9):
    best = (maxd, None)
    for r in g_roads:
        if r['c'] not in DRIVABLE: continue
        for a, b in zip(r['p'], r['p'][1:]):
            d, q = seg_dist(pt_g, a, b)
            if d < best[0]: best = (d, q)
    return best

# ------------------------------------------------------------------ story anchors on real places
gate_road_pt = (600, -1400)
gate_node = nearest_node(gate_road_pt)

# Tea stall: on the road nearest the temple entrance, on the side away from the temple
best_edge = None
for i in range(len(g_temple)):
    a, b = g_temple[i], g_temple[(i + 1) % len(g_temple)]
    m = ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2)
    d, q = nearest_drivable(m)
    L = math.dist(a, b)
    if L > 3000 and (best_edge is None or d < best_edge[0]): best_edge = (d, m, a, b, q)
d_e, ent_mid, ea, eb, ent_road_pt = best_edge
nx, ny = ent_road_pt[0] - ent_mid[0], ent_road_pt[1] - ent_mid[1]; nl = math.hypot(nx, ny) or 1.0
nx, ny = nx / nl, ny / nl                      # from the temple wall towards the road
tea_road = ent_road_pt
tea_side = (nx, ny)                            # the stall stands beyond the road, further from the temple
tea_centre = (tea_road[0] + nx * 1100, tea_road[1] + ny * 1100)
tea_yaw = math.degrees(math.atan2(-ny, -nx))   # front faces the road/temple
# temple gopuram sits on the wall edge facing the road
gop_yaw = math.degrees(math.atan2(ny, nx)) + 180.0   # faces outwards: from the temple towards the road is (nx,ny)

# Courtallam: the road point nearest the Main Falls
fg = G(falls_pt)
d_f, court_road_pt = nearest_drivable(fg)
# hills rise behind the falls, away from the town
hx, hy = fg[0] - tc[0], fg[1] - tc[1]; hl = math.hypot(hx, hy); hx, hy = hx / hl, hy / hl

# Mama's field: a farmland polygon east of the town, 1.4-3 km from the temple, near a drivable road
best_field = None
for poly in g_farm:
    A = area(poly) / 10000.0
    c = centroid(poly)
    dt = math.dist(c, tc) / 100.0
    if A < 0.5 or not (1000 <= dt <= 3500): continue
    dr, rp = nearest_drivable(c)
    # field edge point nearest the road
    edge_pt = min(poly, key=lambda p: nearest_drivable(p)[0])
    de, rpe = nearest_drivable(edge_pt)
    if de > 15000: continue
    score = abs(dt - 1800) + de / 100.0
    if best_field is None or score < best_field[0]: best_field = (score, poly, c, edge_pt, rpe, A, dt)
_, field_poly, field_c, field_edge, field_road_pt, field_ha, field_dist = best_field
fdx, fdy = field_c[0] - field_edge[0], field_c[1] - field_edge[1]; fl = math.hypot(fdx, fdy) or 1.0; fdx, fdy = fdx / fl, fdy / fl
def inside_point(t):
    p = (field_edge[0] + fdx * t, field_edge[1] + fdy * t)
    return p if inside(p, field_poly) else None
stake_pt = None
for t in (6000, 5000, 4000, 3000, 2000, 1500, 1000):
    stake_pt = inside_point(t)
    if stake_pt: break
if not stake_pt: stake_pt = field_c
mama_pt = (stake_pt[0] + 450, stake_pt[1] + 250)
field_marker = inside_point(900) or field_edge

# ------------------------------------------------------------------ routes along real roads (garage gate -> targets)
def route_to(target_pt):
    path = dijkstra(gate_node, nearest_node(target_pt))
    return [[int(p[0]), int(p[1])] for p in path] if path else None
routes = {'TeaShop': route_to(tea_road), 'Courtallam': route_to(court_road_pt), 'MamaField': route_to(field_road_pt)}
for k, v in routes.items():
    L = sum(math.dist(v[i], v[i + 1]) for i in range(len(v) - 1)) / 100.0 if v else -1
    print('route to %-10s %s points, %.0f m' % (k, len(v) if v else None, L))

# ------------------------------------------------------------------ keep-out zones (cm) for filler houses
keepout = []   # (cx, cy, r)
def add_keepout(p, r): keepout.append((p[0], p[1], r))
add_keepout((600, 200), 2300)                         # safehouse compound
for p in (G(old_bus), G(new_bus), tea_centre, fg, court_road_pt, field_road_pt): add_keepout(p, 2500)
add_keepout(tea_centre, 3500)
add_keepout(tc, 1)   # placeholder (temple polygon handled separately)

# ------------------------------------------------------------------ generated filler houses along roads in the town core and Courtallam
CORE = [(tc, 2300 * 100 / 100.0 * 100), (fg, 90000)]       # radii in cm: 2.3 km around the temple (230000) and 0.9 km around the falls
CORE = [(tc, 230000.0), (fg, 90000.0)]
cell = 3000
grid = {}
def gridpush(kind, item, x, y): grid.setdefault((int(x // cell), int(y // cell)), []).append((kind, item))
road_segs = []
for r in g_roads:
    for a, b in zip(r['p'], r['p'][1:]):
        road_segs.append((a, b, r['w']))
        mx, my = (a[0] + b[0]) / 2, (a[1] + b[1]) / 2
        gridpush('r', (a, b, r['w']), mx, my)
def near_road(p, clearance, skip=None):
    gx, gy = int(p[0] // cell), int(p[1] // cell)
    for ix in (gx - 1, gx, gx + 1):
        for iy in (gy - 1, gy, gy + 1):
            for kind, it in grid.get((ix, iy), []):
                if kind != 'r': continue
                a, b, w = it
                if seg_dist(p, a, b)[0] < w / 2 + clearance: return True
    return False
real_boxes = [centroid(b) for b in g_real]
def blocked_by_polys(p):
    for poly in g_water + [g_temple] + g_real:
        if inside(p, poly): return True
    for c in keepout:
        if math.hypot(p[0] - c[0], p[1] - c[1]) < c[2]: return True
    return False
fillers, occ = [], {}
colors = 6
def occ_ok(x, y, r):
    gx, gy = int(x // 1500), int(y // 1500)
    for ix in (gx - 1, gx, gx + 1):
        for iy in (gy - 1, gy, gy + 1):
            for (ox, oy, orad) in occ.get((ix, iy), []):
                if math.hypot(x - ox, y - oy) < r + orad: return False
    return True
for r in g_roads:
    if r['c'] not in ('residential', 'tertiary', 'primary', 'secondary', 'unclassified', 'living_street'): continue
    pts = r['p']
    for i in range(len(pts) - 1):
        a, b = pts[i], pts[i + 1]
        L = math.dist(a, b)
        if L < 300: continue
        mx, my = (a[0] + b[0]) / 2, (a[1] + b[1]) / 2
        if not any(math.hypot(mx - c[0], my - c[1]) < rad for c, rad in CORE): continue
        tx, ty = (b[0] - a[0]) / L, (b[1] - a[1]) / L
        nx_, ny_ = -ty, tx
        yaw = math.degrees(math.atan2(ty, tx))
        steps = int(L // 1300)
        for s in range(steps):
            t = (s + 0.5) * 1300 / L
            cx, cy = a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t
            for side in (-1, 1):
                if rng.random() > 0.72: continue
                bw, bd = rng.uniform(600, 1050), rng.uniform(600, 1050)
                off = r['w'] / 2 + 450 + bd / 2
                px, py = cx + nx_ * off * side, cy + ny_ * off * side
                if blocked_by_polys((px, py)): continue
                rad = math.hypot(bw, bd) / 2
                if near_road((px, py), 250 + rad * 0.55): continue
                if not occ_ok(px, py, rad * 0.9): continue
                h = rng.choices([350, 650, 1000], weights=[60, 30, 10])[0]
                fillers.append([round(px), round(py), round(bw), round(bd), round(yaw * 10) / 10, h, rng.randrange(colors)])
                occ.setdefault((int(px // 1500), int(py // 1500)), []).append((px, py, rad * 0.9))
print('real building outlines:', len(g_real), ' generated filler houses:', len(fillers))

# ------------------------------------------------------------------ real footprints (Google Open Buildings, detected from satellite images)
footprints = []
fp_stats = {}
GOB = sys.argv[3] if len(sys.argv) > 3 else None
if GOB and os.path.exists(GOB):
    with open(GOB, encoding='utf-8') as f:
        gob = json.load(f)
    fp_rng = random.Random(77)
    osm_polys = g_real
    ax, ay = A_hill = (hx, hy)
    def in_hill_zone(p):
        dx, dy = p[0] - fg[0], p[1] - fg[1]
        along = dx * hx + dy * hy; perp = -dx * hy + dy * hx
        return 2000 <= along <= 32000 and abs(perp) <= 32000
    zones = [((600, 200), 2300), (tuple(tea_centre), 3500), (tuple(G(old_bus)), 2500), (tuple(G(new_bus)), 2500), (tuple(stake_pt), 2500), (tuple(mama_pt), 2500)]
    cnt = {'in': 0, 'tiny': 0, 'zone': 0, 'osm_overlap': 0, 'road': 0, 'water': 0, 'temple': 0, 'hill': 0, 'ok': 0, 'complex': 0}
    # road lookup grid (drivable roads and footpaths alike block a house)
    rgrid = {}
    for r in g_roads:
        for a, b in zip(r['p'], r['p'][1:]):
            for cx in range(int(min(a[0], b[0]) // 3000) - 0, int(max(a[0], b[0]) // 3000) + 1):
                for cy in range(int(min(a[1], b[1]) // 3000) - 0, int(max(a[1], b[1]) // 3000) + 1):
                    rgrid.setdefault((cx, cy), []).append((a, b, r['w'] if r['c'] in DRIVABLE else 120))
    def hits_road(pt, scale, extra=0.0):
        # real lanes are narrower than the drawn ribbons and houses stand right at the edge, so only a building
        # whose outline is clearly ON the road centre line (inside 'scale' x the half width) is dropped
        gx, gy = int(pt[0] // 3000), int(pt[1] // 3000)
        for ix in (gx - 1, gx, gx + 1):
            for iy in (gy - 1, gy, gy + 1):
                for a, b, w in rgrid.get((ix, iy), []):
                    if seg_dist(pt, a, b)[0] < (w / 2) * scale + extra: return True
        return False
    def poly_dist(p, poly):
        best = 1e18
        for i in range(len(poly)):
            d = seg_dist(p, poly[i], poly[(i + 1) % len(poly)])[0]
            if d < best: best = d
        return best
    def blocks_road(poly, margin_drive=200.0, margin_foot=40.0):
        """True if a drivable road (with room for a car) or a footpath runs through or too close to the building outline."""
        xs = [p[0] for p in poly]; ys = [p[1] for p in poly]
        x0, x1, y0, y1 = min(xs) - 300, max(xs) + 300, min(ys) - 300, max(ys) + 300
        seen = set()
        for cx in range(int(x0 // 3000), int(x1 // 3000) + 1):
            for cy in range(int(y0 // 3000), int(y1 // 3000) + 1):
                for a, b, w in rgrid.get((cx, cy), []):
                    if id(a) in seen and id(b) in seen: continue
                    if max(a[0], b[0]) < x0 or min(a[0], b[0]) > x1 or max(a[1], b[1]) < y0 or min(a[1], b[1]) > y1: continue
                    seen.add(id(a)); seen.add(id(b))
                    margin = margin_drive if w > 200 else margin_foot
                    L = math.dist(a, b)
                    n = max(1, int(L // 70))
                    for k in range(n + 1):
                        t = k / n; p = (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t)
                        if p[0] < x0 or p[0] > x1 or p[1] < y0 or p[1] > y1: continue
                        if inside(p, poly) or poly_dist(p, poly) < margin: return True
        return False
    for b in gob['buildings']:
        cnt['in'] += 1
        ring = b['r'][:-1] if b['r'][0] == b['r'][-1] else b['r']
        if len(ring) < 3: continue
        if len(ring) > 40: cnt['complex'] += 1; continue
        poly = [G(proj(p[1], p[0])) for p in ring]
        c = centroid(poly)
        a_m2 = b['a']
        if a_m2 < 8: cnt['tiny'] += 1; continue
        if any(math.hypot(c[0] - zc[0], c[1] - zc[1]) < zr for zc, zr in zones): cnt['zone'] += 1; continue
        if in_hill_zone(c): cnt['hill'] += 1; continue
        if inside(c, g_temple): cnt['temple'] += 1; continue
        if any(inside(c, w) for w in g_water): cnt['water'] += 1; continue
        if any(inside(c, o) for o in osm_polys): cnt['osm_overlap'] += 1; continue
        if blocks_road(poly): cnt['road'] += 1; continue
        # height is a GUESS from the footprint area (the data has no heights)
        if a_m2 < 25: h = 300
        elif a_m2 < 60: h = fp_rng.choice([300, 350, 350, 400])
        elif a_m2 < 150: h = fp_rng.choice([350, 400, 650, 650])
        elif a_m2 < 400: h = fp_rng.choice([650, 650, 1000])
        else: h = fp_rng.choice([700, 1000, 1000])
        footprints.append([1 + fp_rng.randrange(6), h] + [int(v) for p in poly for v in p])
        cnt['ok'] += 1
    # OpenStreetMap outlines (class 0) are added too, unless a road runs through them
    osm_added = 0
    for poly in g_real:
        if blocks_road(poly): cnt['road'] += 1; continue
        footprints.append([0, 700] + [int(c) for p in poly for c in p]); osm_added += 1
    cnt['osm_added'] = osm_added
    fp_stats = cnt
    print('satellite footprints: scanned %(in)d, kept %(ok)d; dropped: tiny %(tiny)d, near story places %(zone)d, behind the falls %(hill)d, inside temple %(temple)d, in water %(water)d, on OSM outlines %(osm_overlap)d, overlapping roads %(road)d, too complex %(complex)d' % cnt)
    fillers = []     # the generated houses are replaced by the real outlines
    g_real = []

# ------------------------------------------------------------------ binary building file
tmb_name = None
if footprints:
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import tmb
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    tmb_path = os.path.splitext(OUT)[0] + '.tmb'
    t_total, t_cells, t_size = tmb.write_tmb(tmb_path, footprints)
    tmb_name = os.path.basename(tmb_path)
    print('wrote %s: %d buildings in %d squares, %.1f KB' % (tmb_path, t_total, t_cells, t_size / 1024))

# ------------------------------------------------------------------ write
world = {
    '_note': 'Generated by tools/process_osm.py from OpenStreetMap (c) OpenStreetMap contributors, ODbL. Units cm. '
             'Real: roads, water, farmland, orchards, wood, temple outline, 43 building outlines. Generated: filler houses (g).',
    'source': {'lat0': LAT0, 'lon0': LON0, 'anchorRoad': anchor_road['id'], 'rotationDeg': round(math.degrees(ANG), 2)},
    'roads': g_roads, 'streams': g_streams, 'water': g_water, 'farm': g_farm, 'orchard': g_orchard, 'wood': g_wood,
    'realBuildings': g_real, 'fillerHouses': fillers,
    'cityName': 'Tenkasi', 'placement': [0, 0],
    **({'footprintsFile': tmb_name, 'footprintNote': 'class 0 = OpenStreetMap outline, 1-6 = Google Open Buildings v3 (satellite-detected, confidence >= 0.65); heights are guesses from the footprint area; stored in the .tmb file (see tools/tmb.py)'} if tmb_name else {}),
    'temple': {'poly': g_temple, 'centre': [round(tc[0]), round(tc[1])], 'entranceMid': [round(ent_mid[0]), round(ent_mid[1])],
               'outwardX': round(nx, 4), 'outwardY': round(ny, 4)},
    'anchors': {
        'gateRoad': list(gate_road_pt),
        'teaRoad': [round(tea_road[0]), round(tea_road[1])], 'teaCentre': [round(tea_centre[0]), round(tea_centre[1])], 'teaYaw': round(tea_yaw, 2),
        'oldBusStand': list(G(old_bus)), 'newBusStand': list(G(new_bus)),
        'templeGate': [round(ent_mid[0]), round(ent_mid[1])], 'templeOut': [round(nx, 4), round(ny, 4)], 'templeCentre': [round(tc[0]), round(tc[1])],
        'falls': list(fg), 'courtallamRoad': [round(court_road_pt[0]), round(court_road_pt[1])], 'courtallamBus': list(G(court_bus)),
        'hillDirX': round(hx, 4), 'hillDirY': round(hy, 4),
        'fieldEdge': [round(field_edge[0]), round(field_edge[1])], 'fieldRoad': [round(field_road_pt[0]), round(field_road_pt[1])],
        'fieldMarker': [round(field_marker[0]), round(field_marker[1])], 'stake': [round(stake_pt[0]), round(stake_pt[1])], 'mama': [round(mama_pt[0]), round(mama_pt[1])],
        'fieldHectares': round(field_ha, 2), 'fieldDistanceM': round(field_dist),
    },
    'routes': routes,
}
os.makedirs(os.path.dirname(OUT), exist_ok=True)
with open(OUT, 'w', encoding='utf-8') as f:
    json.dump(world, f, separators=(',', ':'))
print('wrote', OUT, os.path.getsize(OUT) // 1024, 'KB')
print('tea stall at', world['anchors']['teaCentre'], 'yaw', world['anchors']['teaYaw'], '| falls', world['anchors']['falls'], '| field', world['anchors']['stake'], '(%.1f ha, %d m from the temple)' % (field_ha, field_dist))
