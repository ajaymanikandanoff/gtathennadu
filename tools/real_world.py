"""Places the real-map world and the story locations in the map (executed by make_safehouse.py, which provides
unreal, eas, cube, char_id and the house).  Data: Content/World/tenkasi_world.json (made by tools/process_osm.py).

The streets, water, fields and the temple outline are REAL (OpenStreetMap). The tea stall, bus-stand shelters, the temple
tower, the waterfall and Mama's hut are simple stand-ins placed at real spots; they are not accurate models of the real
buildings. Positions of the story places (tea stall, field) are story choices on real roads / a real farmland outline.
"""
import json
import math

WORLD = json.load(open(unreal.Paths.project_dir() + 'Content/World/tenkasi_world.json', encoding='utf-8'))
A = WORLD['anchors']

# ---------------------------------------------------------------- materials (same coloured instances as before)
_asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
_base_mat = unreal.EditorAssetLibrary.load_asset('/Engine/BasicShapes/BasicShapeMaterial')
unreal.EditorAssetLibrary.make_directory('/Game/Materials/Town')
_COL = {
    'grass': (0.07, 0.19, 0.05), 'wood': (0.35, 0.22, 0.12), 'shop4': (0.85, 0.80, 0.55), 'teared': (0.65, 0.12, 0.08),
    'pole': (0.25, 0.25, 0.27), 'rock': (0.22, 0.20, 0.17), 'water': (0.55, 0.75, 0.90), 'stone': (0.55, 0.50, 0.42),
    'temple': (0.62, 0.30, 0.14), 'templelight': (0.80, 0.62, 0.40), 'gold': (0.90, 0.65, 0.10), 'bus': (0.85, 0.15, 0.12),
    'bus2': (0.10, 0.30, 0.70), 'pavement': (0.35, 0.33, 0.30), 'dirt': (0.35, 0.25, 0.12), 'stakered': (0.85, 0.12, 0.10),
}
_mats = {}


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
        r, g, b = _COL[name]
        unreal.MaterialEditingLibrary.set_material_instance_vector_parameter_value(mi, 'Color', unreal.LinearColor(r, g, b, 1.0))
        unreal.EditorAssetLibrary.save_loaded_asset(mi)
    except Exception as e:
        unreal.log_warning('MATERIAL_SKIPPED %s: %s' % (name, e))
    _mats[name] = mi
    return mi


# ---------------------------------------------------------------- local-frame helpers (cm, yaw in degrees like Unreal)
def wp(cx, cy, yaw, lx, ly):
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    return (cx + lx * c - ly * s, cy + lx * s + ly * c)


def rbox(name, cx, cy, yaw, lx0, lx1, ly0, ly1, z0, z1, color=None):
    mx, my = wp(cx, cy, yaw, (lx0 + lx1) / 2.0, (ly0 + ly1) / 2.0)
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(mx, my, (z0 + z1) / 2.0), unreal.Rotator(0, 0, yaw))
    a.set_actor_label(name)
    a.static_mesh_component.set_static_mesh(cube)
    a.set_actor_scale3d(unreal.Vector((lx1 - lx0) / 100.0, (ly1 - ly0) / 100.0, (z1 - z0) / 100.0))
    if color:
        m = mat(color)
        if m:
            a.static_mesh_component.set_material(0, m)
    return a


def rinter(cls, name, cx, cy, yaw, lx0, lx1, ly0, ly1, z0, z1, color=None):
    mx, my = wp(cx, cy, yaw, (lx0 + lx1) / 2.0, (ly0 + ly1) / 2.0)
    a = eas.spawn_actor_from_class(cls, unreal.Vector(mx, my, (z0 + z1) / 2.0), unreal.Rotator(0, 0, yaw))
    a.set_actor_label(name)
    a.set_actor_scale3d(unreal.Vector((lx1 - lx0) / 100.0, (ly1 - ly0) / 100.0, (z1 - z0) / 100.0))
    if color:
        try:
            m = mat(color)
            if m:
                a.get_editor_property('mesh').set_material(0, m)
        except Exception as e:
            unreal.log_warning('INTERACTABLE_MATERIAL_SKIPPED %s: %s' % (name, e))
    return a


def npc(label, npc_id, display, who, x, y, yaw):
    c = eas.spawn_actor_from_class(unreal.TMCharacter, unreal.Vector(x, y, 92), unreal.Rotator(0, 0, yaw))
    c.set_actor_label(label)
    c.set_editor_property('npc_id', npc_id)
    c.set_editor_property('npc_name', unreal.Text(display))
    c.set_editor_property('character_id', char_id(who))
    return c


def road_tangent_yaw(x, y):
    best = (1e18, 0.0)
    for r in WORLD['roads']:
        if r['c'] in ('footway', 'path', 'pedestrian'):
            continue
        p = r['p']
        for i in range(len(p) - 1):
            ax, ay, bx, by = p[i][0], p[i][1], p[i + 1][0], p[i + 1][1]
            dx, dy = bx - ax, by - ay
            L2 = dx * dx + dy * dy
            if L2 == 0:
                continue
            t = max(0.0, min(1.0, ((x - ax) * dx + (y - ay) * dy) / L2))
            d = math.hypot(x - (ax + t * dx), y - (ay + t * dy))
            if d < best[0]:
                best = (d, math.degrees(math.atan2(dy, dx)))
    return best[1]


# ---------------------------------------------------------------- the real map itself (roads, water, fields, buildings) built at game start
world_actor = eas.spawn_actor_from_class(unreal.TMRealWorld, unreal.Vector(0, 0, 0))
world_actor.set_actor_label('RealWorld_TenkasiCourtallam')

# the other cities: each is its own actor placed at the position computed by tools/build_city.py (shortened distances)
import os
for city in ('tirunelveli', 'madurai', 'sivaganga', 'virudhunagar', 'kalasalingam', 'thoothukudi', 'kanyakumari',
             'highway_tenkasi_tirunelveli', 'highway_tirunelveli_thoothukudi', 'highway_tirunelveli_kanyakumari',
             'highway_tenkasi_kalasalingam', 'highway_kalasalingam_virudhunagar', 'highway_virudhunagar_madurai',
             'highway_madurai_sivaganga'):
    jp = unreal.Paths.project_dir() + 'Content/World/%s%s.json' % (city, '' if city.startswith('highway') else '_world')
    if os.path.exists(jp):
        cj = json.load(open(jp, encoding='utf-8'))
        px, py = cj['placement']
        ca = eas.spawn_actor_from_class(unreal.TMRealWorld, unreal.Vector(px, py, 0))
        ca.set_actor_label('RealWorld_%s' % cj['cityName'])
        ca.set_editor_property('data_file', 'World/%s%s.json' % (city, '' if city.startswith('highway') else '_world'))
        ca.set_editor_property('city_name', cj['cityName'])
        unreal.log('CITY_PLACED %s at (%d, %d)' % (cj['cityName'], px, py))

# the ground plane (made huge by make_safehouse.py) gets a grass colour
for a in eas.get_all_level_actors():
    if a.get_actor_label() == 'GroundPlane':
        m = mat('grass')
        if m:
            a.static_mesh_component.set_material(0, m)

# ---------------------------------------------------------------- Rahmath Begum's tea stall (beside the temple, on the real road)
tx, ty = A['teaCentre']
tyaw = A['teaYaw']          # +X of the local frame points towards the road / customers
rbox('Tea_Floor', tx, ty, tyaw, -300, 450, -650, 650, 0, 8, 'pavement')
rbox('Tea_BackWall', tx, ty, tyaw, -320, -300, -650, 650, 0, 340, 'shop4')
rbox('Tea_SideWall_L', tx, ty, tyaw, -300, 300, -660, -640, 0, 340, 'shop4')
rbox('Tea_SideWall_R', tx, ty, tyaw, -300, 300, 640, 660, 0, 340, 'shop4')
rbox('Tea_Roof', tx, ty, tyaw, -350, 450, -700, 700, 340, 370, 'teared')
rbox('Tea_Sign', tx, ty, tyaw, 440, 460, -700, 700, 370, 470, 'teared')
rbox('Tea_Shelf', tx, ty, tyaw, -290, -230, -600, 600, 100, 110, 'wood')
rbox('Tea_Kettle', tx, ty, tyaw, -150, -90, -520, -440, 110, 150, 'pole')
rinter(unreal.TMTeaCounter, 'TeaShop_Counter', tx, ty, tyaw, 100, 200, -600, 350, 0, 100, 'wood')   # opening at the right of the counter
npc('NPC_Rahmath', 'Rahmath', 'Modi', 'afi', *wp(tx, ty, tyaw, 150, 470), tyaw)         # in the gap beside the counter, facing customers
sx, sy = wp(tx, ty, tyaw, 330, 900)
npc('NPC_Sheru', 'Sheru', 'Sheru Bhai', 'ajay', sx, sy, tyaw)                                    # beside the stall

# ---------------------------------------------------------------- AFI's tailoring shop (13 m along the street from the tea stall; the whole box was
# checked against the building footprints: 0 blocked). A stand-in box shop like the tea stall; AFI is a friend and supporting character.
AFI_Y = -2550
rbox('Afi_Floor', tx, ty, tyaw, -350, 500, -3250, -1850, 0, 8, 'pavement')
rbox('Afi_BackWall', tx, ty, tyaw, -370, -350, -3250, -1850, 0, 330, 'shop4')
rbox('Afi_SideWall_L', tx, ty, tyaw, -350, 350, -3260, -3240, 0, 330, 'shop4')
rbox('Afi_SideWall_R', tx, ty, tyaw, -350, 350, -1860, -1840, 0, 330, 'shop4')
rbox('Afi_Roof', tx, ty, tyaw, -400, 500, -3300, -1800, 330, 360, 'teared')
rbox('Afi_Sign', tx, ty, tyaw, 490, 510, -3300, -1800, 360, 460, 'bus2')
rbox('Afi_Table', tx, ty, tyaw, -250, -100, -3100, -2000, 0, 90, 'wood')
rbox('Afi_Machine', tx, ty, tyaw, -230, -130, -2700, -2500, 90, 150, 'pole')
rbox('Afi_ClothRoll', tx, ty, tyaw, -250, -170, -2300, -2150, 90, 130, 'bus')
npc('NPC_Afi', 'Afi', 'AFI', 'afi', *wp(tx, ty, tyaw, 330, AFI_Y), tyaw)                          # in front of the table, facing the street

# ---------------------------------------------------------------- the temple (real outline; tower and sanctum are stand-ins)
poly = WORLD['temple']['poly']
em = WORLD['temple']['entranceMid']
ox, oy = WORLD['temple']['outwardX'], WORLD['temple']['outwardY']
gyaw = math.degrees(math.atan2(oy, ox))             # local +X = outwards, towards the road
gcx, gcy = em[0] - ox * 400, em[1] - oy * 400
for i in range(len(poly)):
    a, b = poly[i], poly[(i + 1) % len(poly)]
    L = math.hypot(b[0] - a[0], b[1] - a[1])
    if L < 100:
        continue
    yaw_e = math.degrees(math.atan2(b[1] - a[1], b[0] - a[0]))
    mx, my = (a[0] + b[0]) / 2.0, (a[1] + b[1]) / 2.0
    if math.hypot(mx - em[0], my - em[1]) < 5:       # the entrance edge: leave a 24 m gap for the gate
        gap = 1200.0
        rbox('Temple_Wall_%d_a' % i, mx, my, yaw_e, -L / 2.0, -gap, -50, 50, 0, 500, 'templelight')
        rbox('Temple_Wall_%d_b' % i, mx, my, yaw_e, gap, L / 2.0, -50, 50, 0, 500, 'templelight')
    else:
        rbox('Temple_Wall_%d' % i, mx, my, yaw_e, -L / 2.0, L / 2.0, -50, 50, 0, 500, 'templelight')
# gopuram: passage 8 m wide, tapering tiers
rbox('Gopuram_BaseL', gcx, gcy, gyaw, -400, 400, -1200, -400, 0, 700, 'temple')
rbox('Gopuram_BaseR', gcx, gcy, gyaw, -400, 400, 400, 1200, 0, 700, 'temple')
rbox('Gopuram_Lintel', gcx, gcy, gyaw, -400, 400, -1200, 1200, 700, 1150, 'temple')
z = 1150.0
for t in range(9):
    hw = 1200.0 - 115.0 * t
    hd = 400.0 - 32.0 * t
    rbox('Gopuram_Tier%d' % t, gcx, gcy, gyaw, -hd, hd, -hw, hw, z, z + 420, 'temple')
    rbox('Gopuram_Ledge%d' % t, gcx, gcy, gyaw, -hd - 40, hd + 40, -hw - 50, hw + 50, z + 420, z + 450, 'templelight')
    z += 450
rbox('Gopuram_Crown', gcx, gcy, gyaw, -150, 150, -400, 400, z, z + 220, 'gold')
tcx, tcy = WORLD['temple']['centre']
rbox('Sanctum_Base', tcx, tcy, gyaw, -800, 800, -700, 700, 0, 700, 'templelight')
rbox('Sanctum_Tower1', tcx, tcy, gyaw, -600, 600, -500, 500, 700, 1100, 'temple')
rbox('Sanctum_Tower2', tcx, tcy, gyaw, -350, 350, -300, 300, 1100, 1400, 'temple')
rbox('Sanctum_Kalasam', tcx, tcy, gyaw, -150, 150, -150, 150, 1400, 1600, 'gold')
fmx, fmy = wp(tcx, tcy, gyaw, 2200, 0)
rbox('Flagmast', fmx, fmy, gyaw, -40, 40, -40, 40, 0, 1600, 'gold')

# ---------------------------------------------------------------- the two bus stands (shelters and two buses at the real positions)
for label, key, c1, c2 in (('OldBusStand', 'oldBusStand', 'bus', 'bus2'), ('NewBusStand', 'newBusStand', 'bus2', 'bus')):
    bx, by = A[key]
    byaw = road_tangent_yaw(bx, by)
    px, py = wp(bx, by, byaw, 0, 1100)               # shelter set back from the road
    rbox(label + '_Roof', px, py, byaw, -1800, 1800, -400, 400, 400, 430, 'bus2')
    for k, lx in enumerate((-1700, -600, 600, 1700)):
        rbox('%s_Post%d' % (label, k), px, py, byaw, lx - 20, lx + 20, -380, -340, 0, 400, 'pole')
    rbox(label + '_Bench', px, py, byaw, -1200, 1200, -150, -100, 0, 50, 'wood')
    rbox(label + '_BusA', px, py, byaw, -2200, -1000, 700, 950, 0, 320, c1)
    rbox(label + '_BusB', px, py, byaw, 600, 1800, 1150, 1400, 0, 320, c2)

# ---------------------------------------------------------------- Courtallam: the falls stand-in, the pool and the hills behind them
fx, fy = A['falls']
hx, hy = A['hillDirX'], A['hillDirY']
hyaw = math.degrees(math.atan2(hy, hx))              # local +X = away from the town, towards the hills
rbox('Falls_Pool', fx, fy, hyaw, 3000, 5400, -1400, 1400, 0, 6, 'water')
rbox('Falls_Water', fx, fy, hyaw, 5460, 5500, -700, 700, 600, 6000, 'water')
rbox('Falls_Rocks', fx, fy, hyaw, 5300, 5700, -1500, 1500, 0, 600, 'rock')
for k in range(5):
    rbox('Hill_%d' % k, fx, fy, hyaw, 5500 + 4000 * k, 5500 + 4000 * k + 4200, -30000 + 2500 * k, 30000 - 2500 * k, 0, 6000 + 2500 * k, 'rock')

# ---------------------------------------------------------------- Thaluk Mama's field (a real farmland outline; hut, stake and Mama are stand-ins)
kx, ky = A['stake']
mx_, my_ = A['mama']
field_yaw = road_tangent_yaw(*A['fieldRoad'])
rbox('MamaHut_Walls', mx_ + 900, my_ - 700, field_yaw, -600, 600, -500, 500, 0, 280, 'shop4')
rbox('MamaHut_Roof', mx_ + 900, my_ - 700, field_yaw, -650, 650, -550, 550, 280, 310, 'teared')
npc('NPC_Mama', 'Mama', 'Thaluk Pulak Thallaki Mama', 'ajay', mx_, my_, math.degrees(math.atan2(ky - my_, kx - mx_)))
stake = eas.spawn_actor_from_class(unreal.TMSurveyStake, unreal.Vector(kx, ky, 75))
stake.set_actor_label('SurveyStake')
stake.set_actor_scale3d(unreal.Vector(0.12, 0.12, 1.5))
stake.set_editor_property('tags', [unreal.Name('SurveyStake')])
try:
    m = mat('stakered')
    if m:
        stake.get_editor_property('mesh').set_material(0, m)
except Exception as e:
    unreal.log_warning('STAKE_MATERIAL_SKIPPED: %s' % e)

# ---------------------------------------------------------------- Chapter 2 places (Namma Ooru): cricket ground, pump house, notice board, festival gate
# Positions come from the real map: the cricket ground is a real farm outline 520 m west of the tea stall with no buildings in
# its map square; the pump house stands on open land beside the real river 580 m north of the tea stall. All stand-ins are simple boxes.
CRICKET = (-102623.0, -19503.0)
rbox('Cricket_Pitch', CRICKET[0], CRICKET[1], 0, -1100, 1100, -150, 150, 0, 4, 'dirt')
for sx_ in (-1100, 1100):
    for k_ in (-30, 0, 30):
        rbox('Cricket_Stump_%d_%d' % (sx_, k_), CRICKET[0], CRICKET[1], 0, sx_ - 4, sx_ + 4, k_ - 3, k_ + 3, 0, 70, 'wood')
npc('NPC_Karthik', 'Karthik', 'Captain Dhoni', 'ajay', CRICKET[0] - 700, CRICKET[1] - 450, 0)
# Chapter 9 epilogue: Doom waits by the far stumps with Jill (both spots checked against the building footprints: 0 blocked)
npc('NPC_Doom', 'Doom', 'Doom', 'ajay', CRICKET[0] + 1300, CRICKET[1], 180)
npc('NPC_JillGround', 'JillGround', 'Jill', 'ajay', CRICKET[0] + 1300, CRICKET[1] - 400, 180)

PUMP = (-39500.0, -80000.0)
rbox('PumpHouse_Walls', PUMP[0], PUMP[1], 0, -300, 300, -250, 250, 0, 300, 'shop4')
rbox('PumpHouse_Roof', PUMP[0], PUMP[1], 0, -340, 340, -290, 290, 300, 330, 'teared')
rbox('PumpHouse_Pipe', PUMP[0], PUMP[1], 0, 300, 1200, -20, 20, 120, 160, 'pole')
rbox('PumpHouse_Valve', PUMP[0], PUMP[1], 0, 1100, 1180, -60, 60, 100, 200, 'stakered')
npc('NPC_Selvam', 'Selvam', 'Clerk Munisaami', 'ajay', PUMP[0] + 500, PUMP[1] + 550, 180)

nbx, nby = A['oldBusStand']
nyaw = road_tangent_yaw(nbx, nby)
nb_x, nb_y = wp(nbx, nby, nyaw, 0, 450)
board = eas.spawn_actor_from_class(unreal.TMSurveyStake, unreal.Vector(nb_x, nb_y, 120))
board.set_actor_label('ForgedNoticeBoard')
board.set_actor_scale3d(unreal.Vector(1.6, 0.08, 1.3))   # wide along the road, facing it
board.set_actor_rotation(unreal.Rotator(0, 0, nyaw), False)
board.set_editor_property('tags', [unreal.Name('ForgedNotice')])
board.set_editor_property('scene_id', unreal.Name('NoticeExamine'))
board.set_editor_property('photo_flag', unreal.Name('Photo_Notice'))
board.set_editor_property('prompt_text', unreal.Text('Read the notice'))

# AC's survey office: across the Old Bus Stand from the notice board (box checked against the building footprints: 0 blocked)
rbox('Survey_Floor', nbx, nby, nyaw, -520, 520, -1750, -850, 0, 8, 'pavement')
rbox('Survey_BackWall', nbx, nby, nyaw, -540, 540, -1770, -1750, 0, 340, 'stone')
rbox('Survey_SideWall_L', nbx, nby, nyaw, -540, -520, -1760, -840, 0, 340, 'stone')
rbox('Survey_SideWall_R', nbx, nby, nyaw, 520, 540, -1760, -840, 0, 340, 'stone')
rbox('Survey_Roof', nbx, nby, nyaw, -580, 580, -1800, -800, 340, 370, 'bus2')
rbox('Survey_Sign', nbx, nby, nyaw, -300, 300, -850, -830, 280, 330, 'templelight')
rbox('Survey_Desk', nbx, nby, nyaw, -400, 400, -1650, -1450, 0, 90, 'wood')
rbox('Survey_MapTable', nbx, nby, nyaw, -300, 300, -1400, -1100, 0, 80, 'stone')
_acx, _acy = wp(nbx, nby, nyaw, -200, -700)
npc('NPC_AC', 'AC', 'AC', 'ajay', _acx, _acy, nyaw + 90)
try:
    bm = mat('templelight')
    if bm:
        board.get_editor_property('mesh').set_material(0, bm)
except Exception as e:
    unreal.log_warning('NOTICE_MATERIAL_SKIPPED: %s' % e)
rbox('NoticeBoard_PostL', nb_x, nb_y, nyaw, -90, -80, -4, 4, 0, 60, 'pole')
rbox('NoticeBoard_PostR', nb_x, nb_y, nyaw, 80, 90, -4, 4, 0, 60, 'pole')

# Chapter 2 (Mama Knows): the old land papers on a cloth near Mama's hut - another reuse of TMSurveyStake (a stand-in box).
papers = eas.spawn_actor_from_class(unreal.TMSurveyStake, unreal.Vector(mx_ + 250, my_ + 350, 40))
papers.set_actor_label('OldLandPapers')
papers.set_actor_scale3d(unreal.Vector(0.55, 0.40, 0.12))
papers.set_editor_property('tags', [unreal.Name('OldPapers')])
papers.set_editor_property('scene_id', unreal.Name('PapersExamine'))
papers.set_editor_property('photo_flag', unreal.Name('Photo_Papers'))
papers.set_editor_property('photo_range', 500.0)
papers.set_editor_property('prompt_text', unreal.Text('Read the old land papers'))
try:
    pm = mat('templelight')
    if pm:
        papers.get_editor_property('mesh').set_material(0, pm)
except Exception as e:
    unreal.log_warning('PAPERS_MATERIAL_SKIPPED: %s' % e)

gate_x, gate_y = em[0] + ox * 1000, em[1] + oy * 1000
npc('NPC_Murugesan', 'Murugesan', 'Aadithya', 'ajay', em[0] + ox * 1800 - oy * 500, em[1] + oy * 1800 + ox * 500, gyaw + 180)

# Chapter 8 (Then Mann): the festival guests wait on the open ground outside the temple gate (local +X outwards, +Y left; every spot was
# checked against the building footprints: 0 blocked). All of them are fictional stand-ins who "came home" for the festival; AFI and AC come as well.
def temple_npc(label, npc_id, display, who, lx, ly):
    npc(label, npc_id, display, who, em[0] + ox * lx - oy * ly, em[1] + oy * lx + ox * ly, gyaw + 180)
temple_npc('NPC_PriyaFest', 'PriyaFest', 'Kaviya', 'afi', 1800, -1500)
temple_npc('NPC_YesudasFest', 'YesudasFest', 'Fisher leader Dr. Diwakar', 'ajay', 1800, 2500)
temple_npc('NPC_BalanFest', 'BalanFest', 'Clerk Balan', 'ajay', 3200, -500)
temple_npc('NPC_AsviFest', 'AsviFest', 'ASVI', 'asvi', 3200, 1500)
temple_npc('NPC_MamaFest', 'MamaFest', 'Thaluk Pulak Thallaki Mama', 'ajay', 4400, -1500)
temple_npc('NPC_VarmanFest', 'VarmanFest', 'Mookaiyan', 'ajay', 4400, 500)
# Mookaiyan's three henchmen (positions checked against the building footprints: 0 blocked); their main boss Doom is only mentioned
temple_npc('NPC_JillFest', 'JillFest', 'Jill', 'ajay', 4400, 1500)
temple_npc('NPC_JungFest', 'JungFest', 'Jung', 'ajay', 5000, 500)
temple_npc('NPC_JakFest', 'JakFest', 'Jak', 'ajay', 4400, -500)
# AFI and AC come to the festival too (spots checked against the building footprints and against the tea stall and Afi's shop: free)
temple_npc('NPC_AfiFest', 'AfiFest', 'AFI', 'afi', 3000, -1500)
temple_npc('NPC_ACFest', 'ACFest', 'AC', 'ajay', 3800, 2000)

# ---------------------------------------------------------------- Chapter 3 places (Madurai Nights)
# Every site below sits beside a REAL Madurai road point (from Content/World/madurai_world.json, checked against the building
# footprints so the stand-ins do not overlap a satellite-detected building). The showroom, theatre and night market are FICTIONAL
# stand-in boxes; their positions are chosen, not copied from real businesses. Frame: game cm, local +X along the road, +Y to its left.
def madurai_site(name, rx, ry, yaw, wd, hx, depth, height, color, roof=None, side=1):
    y0, y1 = side * (wd / 2.0 + 250.0), side * (wd / 2.0 + 250.0 + depth)
    lo, hi = min(y0, y1), max(y0, y1)
    rbox(name + '_Body', rx, ry, yaw, -hx, hx, lo, hi, 0, height, color)
    rbox(name + '_Roof', rx, ry, yaw, -hx - 60, hx + 60, lo - 60, hi + 60, height, height + 40, roof or 'teared')


def madurai_board(name, rx, ry, yaw, wd, lx, z, text, side=1):
    bx, by = wp(rx, ry, yaw, lx, side * (wd / 2.0 + 230.0))
    try:
        tb = eas.spawn_actor_from_class(unreal.TextRenderActor, unreal.Vector(bx, by, z), unreal.Rotator(0, 0, yaw - 90.0 * side))   # Rotator(roll, pitch, yaw)
        tb.set_actor_label(name)
        tc = tb.get_editor_property('text_render')
        tc.set_editor_property('text', unreal.Text(text))
        tc.set_editor_property('world_size', 130.0)
        tc.set_editor_property('horizontal_alignment', unreal.HorizTextAligment.EHTA_CENTER)
        tc.set_editor_property('text_render_color', unreal.Color(255, 240, 200, 255))
    except Exception as e:
        unreal.log_warning('MADURAI_BOARD_SKIPPED %s: %s' % (name, e))


def madurai_npc(label, npc_id, display, who, rx, ry, yaw, wd, lx, side=1):
    x, y = wp(rx, ry, yaw, lx, side * (wd / 2.0 + 150.0))
    return npc(label, npc_id, display, who, x, y, yaw - 90.0 * side)


# arrival: the Periyar bus stand road point of tools/build_city_life.py
M_ARR = (5144261.0, 1744056.0, 72.54, 350.0)
madurai_npc('NPC_Priya', 'Priya', 'Kaviya', 'afi', M_ARR[0], M_ARR[1], M_ARR[2], M_ARR[3], 1500)
# Sri Vengai Motors showroom (fictional)
M_SHOW = (5160134.0, 1763067.0, -123.0, 900.0)
madurai_site('Showroom', *M_SHOW[:2], M_SHOW[2], M_SHOW[3], 1500, 1800, 520, 'stone', 'teared')
madurai_board('Showroom_Sign', M_SHOW[0], M_SHOW[1], M_SHOW[2], M_SHOW[3], 0, 640, 'Sri Vengai Motors (fictional)')
madurai_npc('NPC_Raghavan', 'Raghavan', 'Manager Vishwa', 'ajay', M_SHOW[0], M_SHOW[1], M_SHOW[2], M_SHOW[3], -500)
lx_, ly_ = wp(M_SHOW[0], M_SHOW[1], M_SHOW[2], 700, M_SHOW[3] / 2.0 + 150.0)   # on the pavement strip between the road edge and the showroom wall
ledger = eas.spawn_actor_from_class(unreal.TMSurveyStake, unreal.Vector(lx_, ly_, 85))
ledger.set_actor_label('ShowroomLedger')
ledger.set_actor_scale3d(unreal.Vector(0.8, 0.5, 0.5))
ledger.set_actor_rotation(unreal.Rotator(0, 0, M_SHOW[2]), False)
ledger.set_editor_property('tags', [unreal.Name('ShowroomLedger')])
ledger.set_editor_property('scene_id', unreal.Name('LedgerExamine'))
ledger.set_editor_property('photo_flag', unreal.Name('Photo_Ledger'))
ledger.set_editor_property('photo_range', 500.0)
ledger.set_editor_property('prompt_text', unreal.Text('Read the dispatch ledger'))
try:
    lm = mat('templelight')
    if lm:
        ledger.get_editor_property('mesh').set_material(0, lm)
except Exception as e:
    unreal.log_warning('LEDGER_MATERIAL_SKIPPED: %s' % e)
# Vengai Talkies theatre (fictional)
M_THEA = (5179963.0, 1781012.0, -33.0, 900.0)
madurai_site('Theatre', *M_THEA[:2], M_THEA[2], M_THEA[3], 1800, 2000, 900, 'temple', 'gold')
madurai_board('Theatre_Sign', M_THEA[0], M_THEA[1], M_THEA[2], M_THEA[3], 0, 1000, 'Vengai Talkies (fictional)')
madurai_npc('NPC_Balan', 'Balan', 'Clerk Balan', 'ajay', M_THEA[0], M_THEA[1], M_THEA[2], M_THEA[3], -700)
# night market: a row of stalls beside the chase road (fictional stand-ins)
M_MKT = (5196088.0, 1787047.0, 147.0, 550.0)
for k_ in range(5):
    lx0 = -1800 + k_ * 720
    rbox('Market_Stall_%d' % k_, M_MKT[0], M_MKT[1], M_MKT[2], lx0, lx0 + 420, M_MKT[3] / 2.0 + 250, M_MKT[3] / 2.0 + 650, 0, 230, 'shop4' if k_ % 2 else 'wood')
    rbox('Market_Awning_%d' % k_, M_MKT[0], M_MKT[1], M_MKT[2], lx0 - 40, lx0 + 460, M_MKT[3] / 2.0 + 200, M_MKT[3] / 2.0 + 700, 230, 255, 'teared')
madurai_board('Market_Sign', M_MKT[0], M_MKT[1], M_MKT[2], M_MKT[3], 0, 420, 'Night Market (fictional)')
# the chase: this residential road is straight for 161 m and has no building on it; the pursuers start at its west end
M_CHASE_SPAWN = (5197712.0, 1785986.0)
M_SAFE = (5184417.0, 1794287.0, 149.0, 550.0)
madurai_npc('NPC_PriyaSafe', 'PriyaSafe', 'Kaviya', 'afi', M_SAFE[0], M_SAFE[1], M_SAFE[2], M_SAFE[3], 0)

# ---------------------------------------------------------------- Chapter 4 places (Nellai Chronicles, Tirunelveli)
# Same method as Madurai: every site sits beside a REAL Tirunelveli road point (Content/World/tirunelveli_world.json, checked against the
# building footprints). The Sub-Registrar office, hospital and Collectorate are FICTIONAL stand-in boxes; positions are chosen, not copied.
def nellai_stake(label, tag, scene, photo, prompt, rx, ry, yaw, wd, lx, side=1):
    sx_, sy_ = wp(rx, ry, yaw, lx, side * (wd / 2.0 + 150.0))
    st = eas.spawn_actor_from_class(unreal.TMSurveyStake, unreal.Vector(sx_, sy_, 85))
    st.set_actor_label(label)
    st.set_actor_scale3d(unreal.Vector(0.8, 0.5, 0.5))
    st.set_actor_rotation(unreal.Rotator(0, 0, yaw), False)
    st.set_editor_property('tags', [unreal.Name(tag)])
    st.set_editor_property('scene_id', unreal.Name(scene))
    st.set_editor_property('photo_flag', unreal.Name(photo))
    st.set_editor_property('photo_range', 500.0)
    st.set_editor_property('prompt_text', unreal.Text(prompt))
    try:
        lm = mat('templelight')
        if lm:
            st.get_editor_property('mesh').set_material(0, lm)
    except Exception as e:
        unreal.log_warning('NELLAI_STAKE_MATERIAL_SKIPPED: %s' % e)


N_ARR = (-375088.0, 1974253.0, -29.0, 600.0)          # Nellai Junction road point
madurai_npc('NPC_Kareem', 'Kareem', 'Prabakar', 'ajay', N_ARR[0], N_ARR[1], N_ARR[2], N_ARR[3], 1500)
N_REC = (-342497.0, 2005874.0, 76.0, 550.0)           # Sub-Registrar office (fictional)
madurai_site('Records', *N_REC[:2], N_REC[2], N_REC[3], 1400, 1500, 500, 'stone', 'teared')
madurai_board('Records_Sign', N_REC[0], N_REC[1], N_REC[2], N_REC[3], 0, 560, 'Sub-Registrar Office (fictional)')
madurai_npc('NPC_Gopal', 'Gopal', 'Shyam', 'ajay', N_REC[0], N_REC[1], N_REC[2], N_REC[3], -500)
nellai_stake('NellaiRegister', 'NellaiRegister', 'RegisterExamine', 'Photo_Register', 'Read the old register', N_REC[0], N_REC[1], N_REC[2], N_REC[3], 700)
N_HOS = (-418246.0, 1978525.0, 157.0, 800.0)          # Government Hospital (fictional)
madurai_site('Hospital', *N_HOS[:2], N_HOS[2], N_HOS[3], 2000, 2000, 900, 'stone', 'teared')
madurai_board('Hospital_Sign', N_HOS[0], N_HOS[1], N_HOS[2], N_HOS[3], 0, 700, 'Government Hospital (fictional)')
madurai_npc('NPC_Fathima', 'Fathima', 'Nurse Raakamma', 'afi', N_HOS[0], N_HOS[1], N_HOS[2], N_HOS[3], -500)
nellai_stake('NellaiAdmission', 'NellaiAdmission', 'AdmissionExamine', 'Photo_Admission', 'Read the admission register', N_HOS[0], N_HOS[1], N_HOS[2], N_HOS[3], 700)
N_COL = (-341509.0, 1948792.0, 165.0, 550.0)          # Collectorate (fictional)
madurai_site('Collectorate', *N_COL[:2], N_COL[2], N_COL[3], 2000, 2000, 800, 'temple', 'gold')
madurai_board('Collectorate_Sign', N_COL[0], N_COL[1], N_COL[2], N_COL[3], 0, 900, 'Collectorate (fictional)')
madurai_npc('NPC_Subbiah', 'Subbiah', 'Akilesh', 'ajay', N_COL[0], N_COL[1], N_COL[2], N_COL[3], -500)
nellai_stake('NellaiVisitors', 'NellaiVisitors', 'VisitorsExamine', 'Photo_Visitors', "Read the visitors' register", N_COL[0], N_COL[1], N_COL[2], N_COL[3], 700)
# the chase: this 220 m road has no building on it (0 of 101 samples blocked); the pursuers start at its west end, Kareem's auto waits at its east end
N_ROAD = (-373271.0, 1993223.0)
N_CHASE_SPAWN = (-376284.0, 1993191.0)
N_SAFE = (-357414.0, 1998138.0, 23.3, 900.0)
madurai_npc('NPC_KareemSafe', 'KareemSafe', 'Prabakar', 'ajay', N_SAFE[0], N_SAFE[1], N_SAFE[2], N_SAFE[3], 0)

# ---------------------------------------------------------------- Chapter 5 places (Nambikkai, Kalasalingam University)
# Same method again: sites beside REAL road points of Content/World/kalasalingam_world.json, checked against the building footprints
# (the data has very few buildings there). The gate arch, canteen and lawn are FICTIONAL stand-ins; the auditorium is the real-position
# stand-in block the landmark loop already places. Swapn Point and AFI are NOT used (location / role still unknown).
K_GATE = (3128648.0, 465063.0, 121.8, 550.0)
rbox('Campus_Gate_PillarL', K_GATE[0], K_GATE[1], K_GATE[2], -150, 150, K_GATE[3] / 2.0 + 100, K_GATE[3] / 2.0 + 400, 0, 600, 'stone')
rbox('Campus_Gate_PillarR', K_GATE[0], K_GATE[1], K_GATE[2], -150, 150, -K_GATE[3] / 2.0 - 400, -K_GATE[3] / 2.0 - 100, 0, 600, 'stone')
rbox('Campus_Gate_Arch', K_GATE[0], K_GATE[1], K_GATE[2], -150, 150, -K_GATE[3] / 2.0 - 400, K_GATE[3] / 2.0 + 400, 600, 760, 'temple')
madurai_board('Campus_Gate_Sign', K_GATE[0], K_GATE[1], K_GATE[2], K_GATE[3], 0, 800, 'University Gate (stand-in)')
madurai_npc('NPC_AsviCampus', 'AsviCampus', 'ASVI', 'asvi', K_GATE[0], K_GATE[1], K_GATE[2], K_GATE[3], 1500)
K_CANT = (3135715.0, 453671.0, 121.8, 550.0)           # canteen (fictional), on the right of the road; bench and ASVI on the open left side
madurai_site('Canteen', *K_CANT[:2], K_CANT[2], K_CANT[3], 1200, 1500, 500, 'shop4', 'teared', side=-1)
madurai_board('Canteen_Sign', K_CANT[0], K_CANT[1], K_CANT[2], K_CANT[3], 0, 560, 'Canteen (fictional)', side=-1)
nellai_stake('CampusBench', 'CampusBench', 'BenchExamine', 'Photo_Bench', 'Look at the old bench', K_CANT[0], K_CANT[1], K_CANT[2], K_CANT[3], 700)
madurai_npc('NPC_AsviCanteen', 'AsviCanteen', 'ASVI', 'asvi', K_CANT[0], K_CANT[1], K_CANT[2], K_CANT[3], -500)
K_AUD = (3117128.0, 438372.0, -66.3, 550.0)            # real auditorium stand-in is across the road (right side); people on the left side
madurai_npc('NPC_Prof', 'Prof', 'Prof. Gold King', 'afi', K_AUD[0], K_AUD[1], K_AUD[2], K_AUD[3], -500)
madurai_npc('NPC_AsviAud', 'AsviAud', 'ASVI', 'asvi', K_AUD[0], K_AUD[1], K_AUD[2], K_AUD[3], 500)
K_LAWN = (3119964.0, 479064.0, 121.8, 550.0)          # lawn (fictional): a bench, a lamp, ASVI
rbox('Lawn_Bench_Seat', K_LAWN[0], K_LAWN[1], K_LAWN[2], 300, 360, K_LAWN[3] / 2.0 + 500, K_LAWN[3] / 2.0 + 1100, 45, 60, 'wood')
rbox('Lawn_Bench_Back', K_LAWN[0], K_LAWN[1], K_LAWN[2], 360, 380, K_LAWN[3] / 2.0 + 500, K_LAWN[3] / 2.0 + 1100, 60, 110, 'wood')
rbox('Lawn_Lamp', K_LAWN[0], K_LAWN[1], K_LAWN[2], 700, 730, K_LAWN[3] / 2.0 + 300, K_LAWN[3] / 2.0 + 330, 0, 450, 'pole')
madurai_board('Lawn_Sign', K_LAWN[0], K_LAWN[1], K_LAWN[2], K_LAWN[3], 0, 300, 'Campus lawn (stand-in)')
madurai_npc('NPC_AsviLawn', 'AsviLawn', 'ASVI', 'asvi', K_LAWN[0], K_LAWN[1], K_LAWN[2], K_LAWN[3], 0)

# ---------------------------------------------------------------- Chapter 6 places (The Hidden Network, "Veerankulam")
# Veerankulam is FICTIONAL (the Story Bible's industrial town). It is built on one 906 m road of the real Virudhunagar map data
# (a tertiary road in the south-west of the map window, 0 of 201 samples blocked, 40 m from every named landmark). The warehouse, yard,
# lorries, lit house and every person are fictional stand-ins. Theni is not in the map and is not used.
V_ARR = (3533712.0, 1758234.0, 171.9, 800.0)
madurai_board('Veer_Junction_Sign', V_ARR[0], V_ARR[1], V_ARR[2], V_ARR[3], 0, 300, 'Veerankulam Junction (fictional)')
madurai_npc('NPC_Mani', 'Mani', 'Billa Ram', 'ajay', V_ARR[0], V_ARR[1], V_ARR[2], V_ARR[3], 1500)
V_WARE = (3499326.0, 1761342.0, -152.9, 800.0)
madurai_site('Warehouse', *V_WARE[:2], V_WARE[2], V_WARE[3], 2500, 1200, 700, 'stone', 'teared')
madurai_board('Warehouse_Sign', V_WARE[0], V_WARE[1], V_WARE[2], V_WARE[3], 0, 760, 'Veerankulam Warehouse (fictional)')
madurai_npc('NPC_Durai', 'Durai', 'Aandi Karuppan', 'ajay', V_WARE[0], V_WARE[1], V_WARE[2], V_WARE[3], -700)
nellai_stake('VeerLedger', 'VeerLedger', 'WarehouseExamine', 'Photo_Warehouse', 'Read the account book', V_WARE[0], V_WARE[1], V_WARE[2], V_WARE[3], 700)
V_YARD = (3489639.0, 1744691.0, -106.8, 800.0)
madurai_site('Yard', *V_YARD[:2], V_YARD[2], V_YARD[3], 2000, 800, 450, 'shop4', 'teared')
for k_ in range(2):
    lx0 = -1700 + k_ * 1900
    rbox('Yard_Lorry_%d' % k_, V_YARD[0], V_YARD[1], V_YARD[2], lx0, lx0 + 900, -V_YARD[3] / 2.0 - 650, -V_YARD[3] / 2.0 - 250, 0, 300, 'bus2' if k_ else 'bus')
madurai_board('Yard_Sign', V_YARD[0], V_YARD[1], V_YARD[2], V_YARD[3], 0, 520, 'Dispatch Yard (fictional)')
madurai_npc('NPC_Raja', 'Raja', 'Dispatcher Juvan', 'ajay', V_YARD[0], V_YARD[1], V_YARD[2], V_YARD[3], -700)
nellai_stake('VeerYardLog', 'VeerYardLog', 'YardExamine', 'Photo_Yard', 'Read the lorry log', V_YARD[0], V_YARD[1], V_YARD[2], V_YARD[3], 700)
# the night road: the same road continues south; the pursuers start 30 m north of the player and Balan's lit house is 150 m south
V_ROAD = (3487297.0, 1731951.0)
V_CHASE_SPAWN = (3487649.0, 1734930.0)
V_SAFE = (3486323.0, 1716990.0, -94.7, 800.0)
madurai_site('LitHouse', *V_SAFE[:2], V_SAFE[2], V_SAFE[3], 800, 500, 300, 'templelight', 'teared')
madurai_board('LitHouse_Sign', V_SAFE[0], V_SAFE[1], V_SAFE[2], V_SAFE[3], 0, 380, 'Lit house (fictional)')
madurai_npc('NPC_BalanSafe', 'BalanSafe', 'Clerk Balan', 'ajay', V_SAFE[0], V_SAFE[1], V_SAFE[2], V_SAFE[3], 0)

# ---------------------------------------------------------------- Chapter 7 places (Kadalpuram, Kanyakumari)
# Kadalpuram is FICTIONAL (the Story Bible's coastal harbour). It is built beside REAL road points of Content/World/kanyakumari_world.json,
# each checked against the building footprints (0 blocked). The arrival is at the real Kanniyakumari bus stand road, Sunrise Point and the
# sunset viewpoint are real-position landmarks. The school, net shed, boats and every person are fictional stand-ins. There is no sea or
# terrain yet, so the "coast" is only suggested by the layout.
KN_ARR = (-3332266.0, 2255226.0, 72.5, 350.0)
madurai_board('Kan_Stand_Sign', KN_ARR[0], KN_ARR[1], KN_ARR[2], KN_ARR[3], 0, 300, 'Kanyakumari Bus Stand (stand-in)')
KN_SCH = (-3330097.0, 2271917.0, -101.7, 350.0)
madurai_site('HarbourSchool', *KN_SCH[:2], KN_SCH[2], KN_SCH[3], 1800, 1000, 450, 'shop4', 'teared')
madurai_board('HarbourSchool_Sign', KN_SCH[0], KN_SCH[1], KN_SCH[2], KN_SCH[3], 0, 520, 'Harbour School (fictional)')
madurai_npc('NPC_SisterClara', 'SisterClara', 'Sister Mahi', 'asvi', KN_SCH[0], KN_SCH[1], KN_SCH[2], KN_SCH[3], -500)
KN_HAR = (-3325882.0, 2318768.0, -112.2, 350.0)
madurai_site('NetShed', *KN_HAR[:2], KN_HAR[2], KN_HAR[3], 2000, 800, 450, 'shop4', 'teared')
madurai_board('Harbour_Sign', KN_HAR[0], KN_HAR[1], KN_HAR[2], KN_HAR[3], 0, 520, 'Kadalpuram Harbour (fictional)')
madurai_npc('NPC_Yesudas', 'Yesudas', 'Fisher leader Dr. Diwakar', 'ajay', KN_HAR[0], KN_HAR[1], KN_HAR[2], KN_HAR[3], -700)
nellai_stake('HarbourLease', 'HarbourLease', 'LeaseExamine', 'Photo_Lease', 'Read the harbour lease', KN_HAR[0], KN_HAR[1], KN_HAR[2], KN_HAR[3], 700)
for k_ in range(3):
    bx = -1400 + k_ * 1400
    rbox('Harbour_Boat_%d' % k_, KN_HAR[0], KN_HAR[1], KN_HAR[2], bx, bx + 900, -KN_HAR[3] / 2.0 - 450, -KN_HAR[3] / 2.0 - 250, 0, 120, 'wood')
KN_SUNR = (-3318662.0, 2348474.0, 78.2, 350.0)
madurai_board('Sunrise_Sign', KN_SUNR[0], KN_SUNR[1], KN_SUNR[2], KN_SUNR[3], 0, 300, 'Sunrise Point (real position)')
madurai_npc('NPC_Varman', 'Varman', 'Mookaiyan', 'ajay', KN_SUNR[0], KN_SUNR[1], KN_SUNR[2], KN_SUNR[3], 0)
# Mookaiyan's three henchmen stand behind him on the sunrise road (checked: 0 blocked)
madurai_npc('NPC_Jill', 'Jill', 'Jill', 'ajay', KN_SUNR[0], KN_SUNR[1], KN_SUNR[2], KN_SUNR[3], -600)
madurai_npc('NPC_Jung', 'Jung', 'Jung', 'ajay', KN_SUNR[0], KN_SUNR[1], KN_SUNR[2], KN_SUNR[3], -1200)
madurai_npc('NPC_Jak', 'Jak', 'Jak', 'ajay', KN_SUNR[0], KN_SUNR[1], KN_SUNR[2], KN_SUNR[3], -1800)
madurai_npc('NPC_Joseph', 'Joseph', 'Arunachalam', 'ajay', KN_SUNR[0], KN_SUNR[1], KN_SUNR[2], KN_SUNR[3], 900)
KN_SUNS = (-3416814.0, 2152515.0, -105.0, 800.0)
madurai_board('Sunset_Sign', KN_SUNS[0], KN_SUNS[1], KN_SUNS[2], KN_SUNS[3], 0, 300, 'Sunset Viewpoint (real position)')
madurai_npc('NPC_AsviCoast', 'AsviCoast', 'ASVI', 'asvi', KN_SUNS[0], KN_SUNS[1], KN_SUNS[2], KN_SUNS[3], 0)
madurai_npc('NPC_JosephSunset', 'JosephSunset', 'Arunachalam', 'ajay', KN_SUNS[0], KN_SUNS[1], KN_SUNS[2], KN_SUNS[3], 900)

# ---------------------------------------------------------------- destination and mission pads
# Ids starting "M_" are mission-only pads shown only while a mission step uses them.
for dest_id, x, y, radius in (('TeaShop', A['teaRoad'][0], A['teaRoad'][1], 500.0),
                              ('Courtallam', A['courtallamRoad'][0], A['courtallamRoad'][1], 600.0),
                              ('MamaField', A['fieldMarker'][0], A['fieldMarker'][1], 600.0),
                              ('M_AsviMeet', 600, 330, 450.0), ('M_GarageParking', -250, 300, 320.0),
                              ('M_AfiShop', wp(tx, ty, tyaw, 520, AFI_Y)[0], wp(tx, ty, tyaw, 520, AFI_Y)[1], 500.0),
                              ('M_SurveyOffice', wp(nbx, nby, nyaw, 600, -600)[0], wp(nbx, nby, nyaw, 600, -600)[1], 400.0),
                              ('M_OldBusStand', nbx, nby, 600.0), ('M_TempleGate', gate_x, gate_y, 700.0),
                              ('M_CricketGround', CRICKET[0] - 1500, CRICKET[1], 800.0), ('M_PumpHouse', PUMP[0] + 800, PUMP[1], 700.0),
                              ('M_MaduraiArrival', M_ARR[0], M_ARR[1], 600.0), ('M_Showroom', M_SHOW[0], M_SHOW[1], 800.0),
                              ('M_Theatre', M_THEA[0], M_THEA[1], 800.0), ('M_Market', M_MKT[0], M_MKT[1], 800.0),
                              ('M_ChaseSpawn', M_CHASE_SPAWN[0], M_CHASE_SPAWN[1], 300.0), ('M_Safehouse', M_SAFE[0], M_SAFE[1], 700.0),
                              ('M_NellaiArrival', N_ARR[0], N_ARR[1], 600.0), ('M_Records', N_REC[0], N_REC[1], 800.0),
                              ('M_Hospital', N_HOS[0], N_HOS[1], 800.0), ('M_Collectorate', N_COL[0], N_COL[1], 800.0),
                              ('M_NellaiRoad', N_ROAD[0], N_ROAD[1], 400.0), ('M_NellaiChaseSpawn', N_CHASE_SPAWN[0], N_CHASE_SPAWN[1], 300.0),
                              ('M_NellaiSafe', N_SAFE[0], N_SAFE[1], 700.0),
                              ('M_KalGate', K_GATE[0], K_GATE[1], 600.0), ('M_KalCanteen', K_CANT[0], K_CANT[1], 800.0),
                              ('M_KalAud', K_AUD[0], K_AUD[1], 800.0), ('M_KalLawn', K_LAWN[0], K_LAWN[1], 800.0),
                              ('M_VeerArrival', V_ARR[0], V_ARR[1], 600.0), ('M_VeerWare', V_WARE[0], V_WARE[1], 800.0),
                              ('M_VeerYard', V_YARD[0], V_YARD[1], 800.0), ('M_VeerRoad', V_ROAD[0], V_ROAD[1], 400.0),
                              ('M_VeerChaseSpawn', V_CHASE_SPAWN[0], V_CHASE_SPAWN[1], 300.0), ('M_VeerSafe', V_SAFE[0], V_SAFE[1], 700.0),
                              ('M_KanArrival', KN_ARR[0], KN_ARR[1], 600.0), ('M_KanSchool', KN_SCH[0], KN_SCH[1], 800.0),
                              ('M_KanHarbour', KN_HAR[0], KN_HAR[1], 800.0), ('M_KanSunrise', KN_SUNR[0], KN_SUNR[1], 800.0),
                              ('M_KanSunset', KN_SUNS[0], KN_SUNS[1], 800.0)):
    marker = eas.spawn_actor_from_class(unreal.TMDestinationMarker, unreal.Vector(x, y, 1))
    marker.set_actor_label('Destination_' + dest_id)
    marker.set_editor_property('destination_id', dest_id)
    marker.set_editor_property('radius', radius)

# ---------------------------------------------------------------- landmarks and background people of every city (tools/build_city_life.py)
# Real named places from OpenStreetMap, shown as simple stand-in structures with a name board; people are CC0 low-poly stand-ins.
life_path = unreal.Paths.project_dir() + 'Content/World/city_life.json'
if os.path.exists(life_path):
    life = json.load(open(life_path, encoding='utf-8'))
    n_marks = n_people = 0
    for cname, cl in life['cities'].items():
        for m in cl['landmarks']:
            x, y, yw, kind, nm = m['x'], m['y'], m['yaw'], m['kind'], m['name']
            tag = 'LM_%s_%s' % (cname, nm.replace(' ', '_')[:24])
            if kind == 'tower':
                rbox(tag + '_Base', x, y, yw, -400, 400, -400, 400, 0, 500, 'temple')
                for t in range(3):
                    h = 340 - t * 90
                    rbox(tag + '_T%d' % t, x, y, yw, -h, h, -h, h, 500 + t * 330, 500 + t * 330 + 300, 'temple' if t % 2 == 0 else 'templelight')
                rbox(tag + '_Crown', x, y, yw, -90, 90, -90, 90, 1490, 1700, 'gold')
            elif kind == 'shelter':
                for px_ in (-600, 600):
                    for py_ in (-200, 200):
                        rbox(tag + '_Post', x, y, yw, px_ - 15, px_ + 15, py_ - 15, py_ + 15, 0, 300, 'pole')
                rbox(tag + '_Roof', x, y, yw, -750, 750, -300, 300, 300, 330, 'bus2')
                rbox(tag + '_Bus', x, y, yw, -500, 500, 450, 700, 0, 320, 'bus')
            elif kind == 'monument':
                rbox(tag + '_Plinth', x, y, yw, -300, 300, -300, 300, 0, 100, 'pavement')
                rbox(tag + '_Pillar', x, y, yw, -100, 100, -100, 100, 100, 1400, 'stone')
                rbox(tag + '_Top', x, y, yw, -130, 130, -130, 130, 1400, 1480, 'gold')
            elif kind == 'campus':
                rbox(tag + '_Main', x, y, yw, -2500, 2500, -700, 700, 0, 1300, 'stone')
                rbox(tag + '_WingL', x, y, yw, -2500, -1700, 700, 2400, 0, 1000, 'stone')
                rbox(tag + '_WingR', x, y, yw, 1700, 2500, 700, 2400, 0, 1000, 'stone')
                rbox(tag + '_Tower', x, y, yw, -300, 300, -300, 300, 1300, 2300, 'templelight')
                rbox(tag + '_TowerTop', x, y, yw, -380, 380, -380, 380, 2300, 2380, 'gold')
            elif kind == 'statue':
                rbox(tag + '_Plinth', x, y, yw, -500, 500, -500, 500, 0, 700, 'stone')
                rbox(tag + '_Legs', x, y, yw, -150, 150, -120, 120, 700, 1700, 'rock')
                rbox(tag + '_Body', x, y, yw, -250, 250, -150, 150, 1700, 3100, 'rock')
                rbox(tag + '_Head', x, y, yw, -110, 110, -110, 110, 3100, 3500, 'rock')
            else:
                rbox(tag + '_Block', x, y, yw, -1000, 1000, -500, 500, 0, 1000, 'stone')
            # name board facing the road
            try:
                face = math.degrees(math.atan2(m['roadY'] - y, m['roadX'] - x))
                tb = eas.spawn_actor_from_class(unreal.TextRenderActor, unreal.Vector(x, y, {'tower': 1800, 'statue': 3900, 'campus': 2600, 'monument': 1700, 'shelter': 1000, 'block': 1300}.get(kind, 1500)), unreal.Rotator(0, 0, face))
                tb.set_actor_label(tag + '_Name')
                tc = tb.get_editor_property('text_render')
                tc.set_editor_property('text', unreal.Text(nm))
                tc.set_editor_property('world_size', 160.0)
                tc.set_editor_property('horizontal_alignment', unreal.HorizTextAligment.EHTA_CENTER)
                tc.set_editor_property('text_render_color', unreal.Color(255, 240, 200, 255))
            except Exception as e:
                unreal.log_warning('LANDMARK_NAME_SKIPPED %s: %s' % (nm, e))
            n_marks += 1
        for p in cl['people']:
            a = eas.spawn_actor_from_class(unreal.TMAmbientNpc, unreal.Vector(p['x'], p['y'], 0), unreal.Rotator(0, 0, p['yaw']))
            a.set_actor_label('Person_%s_%d' % (cname, n_people))
            a.set_editor_property('body', p['body'])
            a.set_editor_property('pose_kind', {'stand': 0, 'sit': 1, 'walk': 2}[p['pose']])
            if p['pose'] == 'sit':
                rbox('Bench_%s_%d' % (cname, n_people), p['x'], p['y'], p['yaw'], -45, 45, -90, 90, 0, 45, 'wood')
            if p['pose'] == 'walk':
                a.set_editor_property('walk_to', unreal.Vector(p['toX'], p['toY'], 0))
            n_people += 1
    unreal.log('CITY_LIFE_PLACED %d landmarks, %d people' % (n_marks, n_people))

unreal.log('REAL_WORLD_PLACED tea=%s temple_gate=%s falls=%s field=%s' % (A['teaCentre'], em, A['falls'], A['stake']))
world_results = [True]
