"""Makes Content/World/city_life.json: named landmarks (real OpenStreetMap places) and background people for every city.

Landmarks sit at the road point nearest their real position (a stand-in structure plus a name board, not an accurate model).
People are placed along real roads near the landmarks and the city centre: standing, sitting or walking short back-and-forth paths.
Inputs: data/osm_raw/poi/<city>.json (Overpass 'out center' of named places), Content/World/<city>_world.json, tenkasi_world.json.
Data (c) OpenStreetMap contributors (ODbL).

usage: python -I -X utf8 tools/build_city_life.py <poi_dir>
"""
import json
import math
import os
import random
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WD = os.path.join(ROOT, 'Content', 'World')
POI = sys.argv[1]
R_EARTH = 6378137.0
CITIES = {   # name: (lat, lon) of the city's local origin (same as build_city.py)
    'tirunelveli': (8.7312, 77.7083), 'madurai': (9.9195, 78.1188), 'sivaganga': (9.8487, 78.4870),
    'virudhunagar': (9.5822, 77.9537), 'kalasalingam': (9.5668, 77.6896), 'thoothukudi': (8.7642, 78.1348),
    'kanyakumari': (8.0793, 77.5499),
}
BODIES = ['multidao_12', 'multidao_03', 'multidao_11', 'multidao_02', 'multidao_07', 'multidao_19', 'multidao_23', 'multidao_10', 'dito', 'bento']
tw = json.load(open(os.path.join(WD, 'tenkasi_world.json'), encoding='utf-8'))
ANG = math.radians(tw['source']['rotationDeg'])


# Hand-placed landmarks that the automatic pass misses. Positions are real OpenStreetMap coordinates (looked up by name).
# They stand exactly at their real position (no snapping to a road). There is no sea in the game map: the Vivekananda Rock
# Memorial and the Thiruvalluvar Statue therefore stand on plain ground where the real ones stand in the water.
EXTRAS = {
    'kalasalingam': [('Kalasalingam University', 'campus', 9.57579, 77.68161), ('Kalasalingam Auditorium', 'block', 9.57469, 77.67772)],
    'kanyakumari': [('Vivekananda Rock Memorial', 'tower', 8.0781, 77.55536), ('Thiruvalluvar Statue', 'statue', 8.07775, 77.554),
                    ('Sunrise Point', 'monument', 8.07937, 77.55134)],
    'madurai': [('Madurai Junction', 'shelter', 9.91955, 78.11022), ('Periyar Bus Stand', 'shelter', 9.91605, 78.11117),
                ('Mattuthavani Bus Stand', 'shelter', 9.94409, 78.15604)],
    'thoothukudi': [('Our Lady of Snows Basilica', 'tower', 8.79949, 78.15666), ('Tuticorin Port', 'block', 8.75575, 78.17776)],
}


def local_cm(lat, lon, lat0, lon0):
    x = (lon - lon0) * math.pi / 180 * R_EARTH * math.cos(math.radians(lat0))
    y = -(lat - lat0) * math.pi / 180 * R_EARTH
    c, s = math.cos(ANG), math.sin(ANG)
    return ((x * c + y * s) * 100.0, (-x * s + y * c) * 100.0)


def ascii_name(tags):
    for k in ('name:en', 'name'):
        n = tags.get(k)
        if n and all(ord(ch) < 128 for ch in n):
            return n
    return None


def kind_of(t):
    if t.get('amenity') == 'bus_station':
        return 'shelter', 3
    if t.get('railway') == 'station':
        return 'shelter', 3
    if t.get('amenity') == 'place_of_worship':
        return 'tower', 2 + (3 if 'wikidata' in t else 0)
    if t.get('tourism') or t.get('historic') or t.get('man_made') or t.get('harbour'):
        return 'monument', 4 + (2 if 'wikidata' in t else 0)
    if t.get('amenity') in ('university', 'college', 'hospital'):
        return 'block', 2 + (2 if 'wikidata' in t else 0)
    return None, 0


def road_points(city_json, ox, oy):
    pts = []
    for r in city_json['roads']:
        if r['c'] in ('residential', 'tertiary', 'secondary', 'primary', 'unclassified', 'living_street', 'service'):
            p = [(x + ox, y + oy) for x, y in r['p']]
            for i in range(len(p) - 1):
                pts.append((p[i], p[i + 1], r['w']))
    return pts


def nearest_on_roads(segs, x, y):
    best = (1e18, None)
    for a, b, w in segs:
        dx, dy = b[0] - a[0], b[1] - a[1]
        L2 = dx * dx + dy * dy
        if L2 == 0:
            continue
        t = max(0.0, min(1.0, ((x - a[0]) * dx + (y - a[1]) * dy) / L2))
        px, py = a[0] + t * dx, a[1] + t * dy
        d = math.hypot(x - px, y - py)
        if d < best[0]:
            best = (d, (px, py, math.degrees(math.atan2(dy, dx)), w))
    return best


def people_near(rng, segs, cx, cy, n, spread, out, tag):
    """n people on the roadside within `spread` cm of (cx, cy)."""
    near = [s for s in segs if math.hypot((s[0][0] + s[1][0]) / 2 - cx, (s[0][1] + s[1][1]) / 2 - cy) < spread
            and math.hypot(s[1][0] - s[0][0], s[1][1] - s[0][1]) > 600]
    rng.shuffle(near)
    for s in near[:n]:
        a, b, w = s
        t = rng.uniform(0.2, 0.8)
        x, y = a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t
        yaw = math.atan2(b[1] - a[1], b[0] - a[0])
        side = rng.choice((-1, 1))
        off = w / 2.0 + 90.0
        px, py = x - math.sin(yaw) * off * side, y + math.cos(yaw) * off * side
        pose = rng.choice(('stand', 'stand', 'walk', 'walk', 'sit'))
        e = {'body': rng.choice(BODIES), 'pose': pose, 'x': round(px), 'y': round(py), 'yaw': round(math.degrees(yaw) + (90 * side if pose != 'walk' else 0)), 'tag': tag}
        if pose == 'walk':
            span = rng.uniform(1200, 2400)
            e['toX'], e['toY'] = round(px + math.cos(yaw) * span), round(py + math.sin(yaw) * span)
        out.append(e)


def main():
    life = {'_note': 'Generated by tools/build_city_life.py from OpenStreetMap named places. Landmarks are stand-ins, people are low-poly CC0 stand-ins.', 'cities': {}}
    for city, (lat0, lon0) in CITIES.items():
        cj = json.load(open(os.path.join(WD, city + '_world.json'), encoding='utf-8'))
        ox, oy = cj['placement']
        segs = road_points(cj, ox, oy)
        rng = random.Random(city)
        pois = []
        pp = os.path.join(POI, city + '.json')
        if os.path.exists(pp):
            for e in json.load(open(pp, encoding='utf-8')).get('elements', []):
                t = e.get('tags', {})
                name = ascii_name(t)
                kind, score = kind_of(t)
                lat, lon = e.get('lat', e.get('center', {}).get('lat')), e.get('lon', e.get('center', {}).get('lon'))
                if not name or not kind or lat is None:
                    continue
                lx, ly = local_cm(lat, lon, lat0, lon0)
                pois.append((score, name, kind, lx + ox, ly + oy))
        pois.sort(key=lambda p: -p[0])
        marks, seen = [], set()
        for name, kind, lat, lon in EXTRAS.get(city, []):
            lx, ly = local_cm(lat, lon, lat0, lon0)
            x, y = lx + ox, ly + oy
            d, hit = nearest_on_roads(segs, x, y)
            rx, ry = (hit[0], hit[1]) if hit else (x, y + 3000)
            seen.add(name)
            marks.append({'name': name, 'kind': kind, 'x': round(x), 'y': round(y), 'yaw': round(math.degrees(math.atan2(ry - y, rx - x))),
                          'rx': x, 'ry': y, 'roadX': round(rx), 'roadY': round(ry), 'fixed': True, 'roadDist': round(d)})
        for score, name, kind, x, y in pois:
            if name in seen or any(math.hypot(x - m['rx'], y - m['ry']) < 40000 for m in marks):
                continue
            d, hit = nearest_on_roads(segs, x, y)
            if hit is None or d > 25000:   # more than 250 m from any road of the data: skip
                continue
            seen.add(name)
            px, py, yaw, w = hit
            # stand-in sits beside the road, on the side facing the real position
            side = 1 if ((x - px) * -math.sin(math.radians(yaw)) + (y - py) * math.cos(math.radians(yaw))) >= 0 else -1
            off = w / 2.0 + 700.0
            sx, sy = px - math.sin(math.radians(yaw)) * off * side, py + math.cos(math.radians(yaw)) * off * side
            marks.append({'name': name, 'kind': kind, 'x': round(sx), 'y': round(sy), 'yaw': round(yaw), 'rx': x, 'ry': y, 'roadX': round(px), 'roadY': round(py)})
            if len(marks) >= 6 + len(EXTRAS.get(city, [])):
                break
        people = []
        for m in marks:
            if m.get('roadDist', 0) < 25000:
                people_near(rng, segs, m['roadX'], m['roadY'], 5, 4000, people, m['name'])
        # city centre: the road point nearest the local origin
        d, hit = nearest_on_roads(segs, ox, oy)
        if hit:
            people_near(rng, segs, hit[0], hit[1], 12, 12000, people, 'centre')
        for m in marks:
            m.pop('rx'); m.pop('ry')
        life['cities'][city] = {'landmarks': marks, 'people': people}
        print(city, len(marks), 'landmarks', len(people), 'people:', ', '.join(m['name'] for m in marks))
    # Tenkasi keeps its hand-placed story places; add background people around the real temple/bus-stand anchors
    ten = json.load(open(os.path.join(WD, 'tenkasi_world.json'), encoding='utf-8'))
    segs = road_points(ten, 0, 0)
    rng = random.Random('tenkasi')
    people = []
    for key in ('oldBusStand', 'newBusStand', 'teaCentre'):
        a = ten['anchors'].get(key)
        if a:
            ax, ay = (a['x'], a['y']) if isinstance(a, dict) else (a[0], a[1])
            people_near(rng, segs, ax, ay, 6, 5000, people, key)
    life['cities']['tenkasi'] = {'landmarks': [], 'people': people}
    print('tenkasi', len(people), 'people')
    json.dump(life, open(os.path.join(WD, 'city_life.json'), 'w', encoding='utf-8'), separators=(',', ':'))


main()
