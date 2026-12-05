"""Tenkasi town blockout (greybox, stylised and INSPIRED by the real town; NOT a surveyed map).

Executed by make_safehouse.py after the house is built and checked; it uses that script's globals
(unreal, eas, ues, box, count, sweep, F0). Units in this file are METRES; box() wants cm.
The house compound sits at x -7..17, y -8..12 m; its gate faces south (-Y) at x 3..9.

Layout (all positions are invented, to be replaced once real references are verified):
  Gate lane (x 2..10, y -42..-8)  ->  Main Road (E-W, y -50..-42, x -520..400)
  north side: Tea Shop (x 20..32), market row (x 40..230), neighbour houses
  south side: Bus stand (x -60..-20), Temple with a stepped gopuram (x 40..100), market row (x 110..230)
  far west: Courtallam end = rock hills, a waterfall and a pool (the road ends at x -520)
"""
import random

TOWN_ACTORS = [0]
_mats = {}
_asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
_base_mat = unreal.EditorAssetLibrary.load_asset('/Engine/BasicShapes/BasicShapeMaterial')
unreal.EditorAssetLibrary.make_directory('/Game/Materials/Town')

COLORS = {
    'asphalt': (0.045, 0.045, 0.05), 'pavement': (0.35, 0.33, 0.30), 'grass': (0.12, 0.30, 0.08),
    'white': (0.85, 0.85, 0.82), 'stone': (0.55, 0.50, 0.42), 'temple': (0.62, 0.30, 0.14),
    'templelight': (0.80, 0.62, 0.40), 'gold': (0.90, 0.65, 0.10), 'rock': (0.22, 0.20, 0.17),
    'water': (0.55, 0.75, 0.90), 'trunk': (0.30, 0.20, 0.10), 'leaf': (0.05, 0.28, 0.06),
    'teared': (0.65, 0.12, 0.08), 'wood': (0.35, 0.22, 0.12), 'bus': (0.85, 0.15, 0.12),
    'bus2': (0.10, 0.30, 0.70), 'pole': (0.25, 0.25, 0.27), 'shutter': (0.30, 0.30, 0.32),
    'shop0': (0.80, 0.70, 0.45), 'shop1': (0.55, 0.75, 0.80), 'shop2': (0.85, 0.55, 0.55),
    'shop3': (0.60, 0.80, 0.50), 'shop4': (0.85, 0.80, 0.55), 'shop5': (0.75, 0.60, 0.80),
    'awn0': (0.8, 0.1, 0.1), 'awn1': (0.1, 0.4, 0.8), 'awn2': (0.9, 0.7, 0.1), 'awn3': (0.1, 0.6, 0.3),
    'field': (0.22, 0.17, 0.08), 'crop': (0.18, 0.48, 0.10), 'dirt': (0.35, 0.25, 0.12),
    'house0': (0.85, 0.80, 0.70), 'house1': (0.75, 0.85, 0.80), 'house2': (0.90, 0.75, 0.70),
}


def mat(name):
    if name in _mats:
        return _mats[name]
    mi = None
    try:
        path = '/Game/Materials/Town/MI_%s' % name
        if unreal.EditorAssetLibrary.does_asset_exist(path):
            mi = unreal.EditorAssetLibrary.load_asset(path)
        else:
            mi = _asset_tools.create_asset('MI_%s' % name, '/Game/Materials/Town', unreal.MaterialInstanceConstant,
                                           unreal.MaterialInstanceConstantFactoryNew())
        mi.set_editor_property('parent', _base_mat)
        r, g, b = COLORS[name]
        unreal.MaterialEditingLibrary.set_material_instance_vector_parameter_value(mi, 'Color', unreal.LinearColor(r, g, b, 1.0))
        unreal.EditorAssetLibrary.save_loaded_asset(mi)
    except Exception as e:
        unreal.log_warning('TOWN_MATERIAL_SKIPPED %s: %s' % (name, e))
        mi = None
    _mats[name] = mi
    return mi


def cb(name, x0, x1, y0, y1, z0, z1, color=None):
    """Box in metres, optional colour."""
    a = box(name, x0 * 100.0, x1 * 100.0, y0 * 100.0, y1 * 100.0, z0 * 100.0, z1 * 100.0)
    if color:
        m = mat(color)
        if m:
            a.static_mesh_component.set_material(0, m)
    TOWN_ACTORS[0] += 1
    return a


# ------------------------------------------------------------------ ground, roads
cb('Town_Grass', -1500, 1500, -1500, 1500, 0, 0.01, 'grass')
cb('Road_Main', -520, 400, -50, -42, 0, 0.03, 'asphalt')
cb('Road_GateLane', 2, 10, -42, -8, 0, 0.03, 'asphalt')
cb('Sidewalk_North', -520, 400, -42, -40, 0, 0.03, 'pavement')
cb('Sidewalk_South', -520, 400, -52, -50, 0, 0.03, 'pavement')
cb('Road_Cap_East', 400, 410, -50, -42, 0, 0.03, 'asphalt')
for i in range(110):   # dashed centre line
    x = -510 + i * 8.0
    cb('RoadDash_%03d' % i, x, x + 3.0, -46.1, -45.9, 0.03, 0.04, 'white')

# ------------------------------------------------------------------ Tea Shop (north side)
cb('TeaShop_Back', 20, 32, -29, -28, 0, 3.4, 'shop4')
cb('TeaShop_WallW', 20, 20.5, -40, -28, 0, 3.4, 'shop4')
cb('TeaShop_WallE', 31.5, 32, -40, -28, 0, 3.4, 'shop4')
cb('TeaShop_Roof', 19.5, 32.5, -41.5, -27.5, 3.4, 3.7, 'teared')
_counter = inter(unreal.TMTeaCounter, 'TeaShop_Counter', 2100.0, 2800.0, -3950.0, -3850.0, 0.0, 100.0)   # the stall's interactable counter
try:
    _wood = mat('wood')
    if _wood:
        _counter.get_editor_property('mesh').set_material(0, _wood)
except Exception as e:
    unreal.log_warning('COUNTER_MATERIAL_SKIPPED: %s' % e)
TOWN_ACTORS[0] += 1
cb('TeaShop_Sign', 20, 32, -41.5, -41.2, 3.7, 4.7, 'teared')
cb('TeaShop_Shelf', 21, 31, -29.6, -29.0, 1.0, 1.1, 'wood')
cb('TeaShop_Kettle', 22, 23, -38.9, -38.2, 1.0, 1.4, 'pole')
for k, sx in enumerate((23.0, 25.0, 27.0)):
    cb('TeaShop_Stool%d' % k, sx, sx + 0.5, -36, -35.5, 0, 0.5, 'wood')

# ------------------------------------------------------------------ market rows
shop_cols = ['shop0', 'shop1', 'shop2', 'shop3', 'shop4', 'shop5']
awn_cols = ['awn0', 'awn1', 'awn2', 'awn3']
rng = random.Random(11)
n = 0
x = 40.0
while x + 9 <= 230:        # north side
    h = rng.choice((5.5, 6.5, 7.5, 9.0))
    if n % 5 == 4:         # alley
        x += 3.0
        n += 1
        continue
    cb('ShopN_%02d' % n, x, x + 9, -38, -28, 0, h, shop_cols[n % 6])
    cb('ShopN_%02d_Shutter' % n, x + 1.5, x + 7.5, -38.1, -38, 0, 2.6, 'shutter')
    cb('ShopN_%02d_Awning' % n, x, x + 9, -40.0, -38.1, 3.0, 3.2, awn_cols[n % 4])
    x += 9.0
    n += 1
x = 110.0
n = 0
while x + 9 <= 230:        # south side
    h = rng.choice((5.5, 6.5, 8.0))
    if n % 5 == 4:
        x += 3.0
        n += 1
        continue
    cb('ShopS_%02d' % n, x, x + 9, -64, -54, 0, h, shop_cols[(n + 2) % 6])
    cb('ShopS_%02d_Shutter' % n, x + 1.5, x + 7.5, -54.1, -54, 0, 2.6, 'shutter')
    cb('ShopS_%02d_Awning' % n, x, x + 9, -54.0, -52.2, 3.0, 3.2, awn_cols[(n + 1) % 4])
    x += 9.0
    n += 1

# neighbour houses along the lane and west side (solid boxes)
for i, (hx0, hx1, hy0, hy1, hh, col) in enumerate([
        (-60, -40, -36, -16, 4.5, 'house0'), (-36, -16, -36, -16, 6.0, 'house1'), (14, 18, -36, -20, 4.0, 'house2'),
        (-60, -40, -12, 8, 5.0, 'house2'), (22, 40, -26, -12, 4.5, 'house0'), (-130, -110, -36, -16, 5.0, 'house1'),
        (-100, -80, -36, -16, 4.5, 'house2'), (-200, -180, -36, -16, 6.5, 'house0'), (-260, -240, -36, -16, 5.0, 'house1')]):
    cb('House_%d' % i, hx0, hx1, hy0, hy1, 0, hh, col)

# ------------------------------------------------------------------ bus stand (south side, flat: no steps)
cb('BusStand_Apron', -60, -20, -90, -52, 0, 0.04, 'pavement')
cb('BusStand_Roof', -58, -22, -64, -56, 4.0, 4.3, 'bus2')
for k, px in enumerate((-58, -46, -34, -23)):
    cb('BusStand_Post%d' % k, px, px + 0.4, -64, -63.6, 0, 4.0, 'pole')
cb('BusStand_Bench', -52, -28, -60.5, -60.0, 0, 0.5, 'wood')
cb('Bus_A', -56, -44, -84, -81.5, 0, 3.2, 'bus')
cb('Bus_B', -40, -28, -78, -75.5, 0, 3.2, 'bus2')
cb('BusStand_Office', -58, -46, -92, -88, 0, 3.5, 'shop0')

# ------------------------------------------------------------------ temple (stylised, inspired by the real Kasi Viswanathan temple)
cb('Temple_Plaza', 40, 100, -62, -52, 0, 0.04, 'stone')
cb('Temple_Courtyard', 40, 100, -150, -62, 0, 0.04, 'stone')
WALL_T, WALL_HT = 1.0, 5.0
cb('Temple_WallS', 40, 100, -150, -149, 0, WALL_HT, 'templelight')
cb('Temple_WallW', 40, 41, -150, -62, 0, WALL_HT, 'templelight')
cb('Temple_WallE', 99, 100, -150, -62, 0, WALL_HT, 'templelight')
cb('Temple_WallN_W', 40, 58, -63, -62, 0, WALL_HT, 'templelight')
cb('Temple_WallN_E', 82, 100, -63, -62, 0, WALL_HT, 'templelight')
# gopuram: passage x 66..74, then tapering tiers
cb('Gopuram_BaseL', 58, 66, -66, -58, 0, 7.0, 'temple')
cb('Gopuram_BaseR', 74, 82, -66, -58, 0, 7.0, 'temple')
cb('Gopuram_Lintel', 66, 74, -66, -58, 7.0, 11.5, 'temple')
z = 11.5
for t in range(9):
    half_w = 12.0 - 1.15 * t
    half_d = 4.0 - 0.32 * t
    cb('Gopuram_Tier%d' % t, 70 - half_w, 70 + half_w, -62 - half_d, -62 + half_d, z, z + 4.2, 'temple')
    cb('Gopuram_Ledge%d' % t, 70 - half_w - 0.5, 70 + half_w + 0.5, -62 - half_d - 0.4, -62 + half_d + 0.4, z + 4.2, z + 4.5, 'templelight')
    z += 4.5
cb('Gopuram_Crown', 66, 74, -63.5, -60.5, z, z + 2.2, 'gold')
for k in range(5):
    cb('Gopuram_Kalasam%d' % k, 66.8 + k * 1.6, 67.6 + k * 1.6, -62.4, -61.6, z + 2.2, z + 3.6, 'gold')
# inner temple: sanctum, mandapam pillars, flag mast
cb('Sanctum_Base', 62, 78, -125, -107, 0, 7.0, 'templelight')
cb('Sanctum_Tower1', 64, 76, -123, -109, 7.0, 11.0, 'temple')
cb('Sanctum_Tower2', 66.5, 73.5, -121, -111, 11.0, 14.0, 'temple')
cb('Sanctum_Kalasam', 68.5, 71.5, -117, -115, 14.0, 16.0, 'gold')
for row in range(4):
    for col in range(6):
        px = 52 + col * 7.2
        py = -75 - row * 6.0
        cb('Mandapam_Pillar_%d_%d' % (row, col), px, px + 0.7, py, py + 0.7, 0, 4.0, 'stone')
cb('Mandapam_Roof', 50, 90, -100, -73, 4.0, 4.4, 'templelight')
cb('Flagmast', 69.6, 70.4, -103, -102.2, 0, 16.0, 'gold')

# ------------------------------------------------------------------ street lights and signs
for i in range(24):
    lx = -500 + i * 40.0
    for side, ly in (('N', -40.5), ('S', -51.5)):
        if 20 <= lx <= 34 and side == 'N':
            continue
        cb('Pole_%s_%02d' % (side, i), lx, lx + 0.25, ly, ly + 0.25, 0, 6.0, 'pole')
        cb('Lamp_%s_%02d' % (side, i), lx - 0.4, lx + 0.7, ly - 0.1, ly + 0.35, 6.0, 6.25, 'white')
cb('Sign_Tirunelveli', 395, 399, -53, -52.6, 0, 3.5, 'bus2')   # east end: road to Tirunelveli (future)
cb('Sign_Courtallam', -519, -515, -53, -52.6, 0, 3.5, 'bus2')

# ------------------------------------------------------------------ Courtallam end: hills, waterfall, pool
for k in range(5):   # steps rising to the west; the lowest/widest step touches the waterfall face at x=-541
    cb('Hill_W%d' % k, -700, -541 - 40 * k, -400 + 30 * k, 300 - 30 * k, 0, 100.0 + 30.0 * k, 'rock')
cb('Falls_Water', -541, -538.5, -51, -41, 6.0, 95.0, 'water')
cb('Falls_Pool', -541, -521, -57, -35, 0, 0.03, 'water')   # flat: a taller pool would block the capsule sweep
cb('Falls_Rocks', -548, -540, -62, -30, 0, 8.0, 'rock')
cb('Ridge_North', -700, 400, 300, 340, 0, 55.0, 'rock')
cb('Ridge_North2', -700, 400, 340, 380, 0, 90.0, 'rock')

# ------------------------------------------------------------------ Thaluk Mama's field (south of the east end of Main Road; Chapter 1)
cb('Field_Soil', 280, 380, -150, -56, 0.01, 0.03, 'field')
for i in range(15):          # crop rows run north-south, leaving a 12 m corridor (x 324..336) down the middle
    cb('Crop_W_%02d' % i, 283 + i * 2.8, 283.8 + i * 2.8, -148, -60, 0, 0.6, 'crop')
    cb('Crop_E_%02d' % i, 338 + i * 2.8, 338.8 + i * 2.8, -148, -60, 0, 0.6, 'crop')
cb('Field_Track', 328, 332, -56, -150, 0.03, 0.045, 'dirt')
cb('Field_Sign', 334, 336, -55, -54.6, 0, 2.5, 'wood')   # beside the track, not on it
cb('MamaHut_Walls', 340, 352, -142, -132, 0, 2.8, 'shop4')
cb('MamaHut_Roof', 339, 353, -143, -131, 2.8, 3.1, 'teared')

# ------------------------------------------------------------------ palms (deterministic scatter, away from roads and buildings)
EXCLUDE = [(276, 384, -152, -52),(-540, 410, -56, -24), (-66, 46, -40, 14), (-62, 22, -95, -50), (36, 105, -155, -50), (105, 235, -66, -26),
           (-270, -170, -40, -12), (-135, -75, -40, -12), (-12, 45, -38, 14), (-10, 20, -12, 14)]
prng = random.Random(5)
placed = 0
tries = 0
while placed < 70 and tries < 2000:
    tries += 1
    px = prng.uniform(-500, 380)
    py = prng.uniform(-260, 130)
    if any(a - 4 <= px <= b + 4 and c - 4 <= py <= d + 4 for a, b, c, d in EXCLUDE):
        continue
    hh = prng.uniform(7.0, 11.0)
    cb('Palm_%02d_Trunk' % placed, px, px + 0.5, py, py + 0.5, 0, hh, 'trunk')
    cb('Palm_%02d_Crown' % placed, px - 2.2, px + 2.7, py - 2.2, py + 2.7, hh, hh + 1.1, 'leaf')
    placed += 1

unreal.log('TOWN_BUILT actors=%d palms=%d (this is a stylised blockout)' % (TOWN_ACTORS[0], placed))

# ------------------------------------------------------------------ walkability / driveability verification
for _d in doors:
    _d.set_open(True)
town_results = []


def town_walk(name, pts):
    ok = True
    for a, b in zip(pts, pts[1:]):
        if sweep(a, b):
            unreal.log('TOWN_CHECK FAIL %s blocked between %s and %s' % (name, a, b))
            ok = False
    unreal.log('TOWN_CHECK %s %s' % ('ok  ' if ok else 'FAIL', name))
    town_results.append(ok)


def town_blocked(name, a, b):
    ok = bool(sweep(a, b))
    unreal.log('TOWN_CHECK %s control: %s' % ('ok  ' if ok else 'FAIL', name))
    town_results.append(ok)


# every coordinate below is centimetres, capsule centre z = F0
town_walk('gate -> lane -> main road', [(600, -700, F0), (600, -1500, F0), (600, -4400, F0)])
town_walk('main road -> Tea Shop interior (through the open front)', [(2950, -4600, F0), (2950, -3500, F0), (2950, -3000, F0)])
town_walk('main road -> front of the tea counter', [(2450, -4600, F0), (2450, -4300, F0), (2450, -4040, F0)])
town_walk('main road -> bus stand (between the bus and the last post)', [(-2550, -4600, F0), (-2550, -6000, F0), (-2550, -8500, F0)])
town_walk('main road -> temple plaza -> under gopuram -> courtyard -> mandapam', [
    (7000, -4600, F0), (7000, -5800, F0), (7000, -6800, F0), (7000, -8000, F0), (7000, -9500, F0), (7000, -10000, F0)])
town_walk('market street east (north pavement, 190 m)', [(4000, -4150, F0), (23000, -4150, F0)])
town_walk('market street east (road centre to the east end)', [(600, -4600, F0), (39000, -4600, F0)])
town_walk('main road west to Courtallam waterfall pool (520 m)', [(600, -4600, F0), (-30000, -4600, F0), (-52000, -4600, F0)])
town_walk('Courtallam pool shore', [(-52000, -4600, F0), (-52500, -4600, F0)])
town_walk('road -> field track -> survey stake spot', [(33000, -4600, F0), (33000, -6200, F0), (33000, -9500, F0), (33000, -9700, F0)])
town_walk('field corridor -> where Mama stands', [(33000, -9500, F0), (33500, -9500, F0), (33500, -9650, F0)])
town_blocked('crop rows block (west block)', (32000, -8000, F0), (30000, -8000, F0))
town_blocked('tea shop back wall blocks', (2950, -3000, F0), (2950, -2600, F0))
town_blocked('temple south wall blocks', (7000, -14000, F0), (7000, -15500, F0))
town_blocked('waterfall rocks block', (-53500, -4600, F0), (-55500, -4600, F0))
unreal.log('TOWN_RESULT %s (%d checks)' % ('PASS' if all(town_results) else 'FAIL', len(town_results)))
for _d in doors:
    _d.set_open(False)
