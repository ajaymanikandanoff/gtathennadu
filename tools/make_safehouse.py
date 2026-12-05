"""Greybox of the shared Tenkasi safehouse (blockout, not final art).
Creates /Game/Maps/Tenkasi_Safehouse and verifies walkability with capsule sweeps.
Units: cm. Ground top at z=0. Floors: ground 0, upper 320, terrace 640.
Run: UnrealEditor-Cmd ThenMann.uproject -ExecutePythonScript=make_safehouse.py
"""
import unreal

MAP = '/Game/Maps/Tenkasi_Safehouse'
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)

unreal.EditorAssetLibrary.make_directory('/Game/Maps')
les.new_level(MAP)
cube = unreal.EditorAssetLibrary.load_asset('/Engine/BasicShapes/Cube')

WT = 20.0        # wall thickness
DOOR_H = 250.0   # door height (lintel above)
WALL_H = 300.0
count = [0]


def box(name, x0, x1, y0, y1, z0, z1):
    cx, cy, cz = (x0 + x1) / 2.0, (y0 + y1) / 2.0, (z0 + z1) / 2.0
    a = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(cx, cy, cz))
    a.set_actor_label(name)
    a.static_mesh_component.set_static_mesh(cube)
    a.set_actor_scale3d(unreal.Vector((x1 - x0) / 100.0, (y1 - y0) / 100.0, (z1 - z0) / 100.0))
    count[0] += 1
    return a


def inter(cls, name, x0, x1, y0, y1, z0, z1):
    """Same as box() but spawns an interactable class (its own cube mesh, scaled to the same bounds)."""
    a = eas.spawn_actor_from_class(cls, unreal.Vector((x0 + x1) / 2.0, (y0 + y1) / 2.0, (z0 + z1) / 2.0))
    a.set_actor_label(name)
    a.set_actor_scale3d(unreal.Vector((x1 - x0) / 100.0, (y1 - y0) / 100.0, (z1 - z0) / 100.0))
    count[0] += 1
    return a


def char_id(label):
    enum = unreal.TMCharacterId
    return getattr(enum, label.upper(), None) or getattr(enum, label.capitalize())


doors = []


def door(name, x, y, z, width, yaw, open_yaw):
    # unreal.Rotator takes (roll, pitch, yaw). Putting the heading second tips the door onto its side.
    d = eas.spawn_actor_from_class(unreal.TMDoor, unreal.Vector(x, y, z), unreal.Rotator(0, 0, yaw))
    d.set_actor_label(name)
    d.configure_door(width, open_yaw)
    d.set_editor_property('auto_open', True)    # GTA-style: no button, the door opens as you approach
    d.set_editor_property('tags', [unreal.Name(name)])
    doors.append(d)
    count[0] += 1
    return d


def wall_x(name, y, x0, x1, z0, h=WALL_H, gaps=()):
    """Wall running along X at fixed y; gaps = [(a, b)] door openings along X."""
    cur = x0
    for i, (a, b) in enumerate(sorted(gaps)):
        if a > cur:
            box('%s_seg%d' % (name, i), cur, a, y - WT / 2, y + WT / 2, z0, z0 + h)
        box('%s_lintel%d' % (name, i), a, b, y - WT / 2, y + WT / 2, z0 + DOOR_H, z0 + h)
        cur = b
    if cur < x1:
        box('%s_segEnd' % name, cur, x1, y - WT / 2, y + WT / 2, z0, z0 + h)


def wall_y(name, x, y0, y1, z0, h=WALL_H, gaps=()):
    """Wall running along Y at fixed x."""
    cur = y0
    for i, (a, b) in enumerate(sorted(gaps)):
        if a > cur:
            box('%s_seg%d' % (name, i), x - WT / 2, x + WT / 2, cur, a, z0, z0 + h)
        box('%s_lintel%d' % (name, i), x - WT / 2, x + WT / 2, a, b, z0 + DOOR_H, z0 + h)
        cur = b
    if cur < y1:
        box('%s_segEnd' % name, x - WT / 2, x + WT / 2, cur, y1, z0, z0 + h)


labels = []


def label(text, x, y, z):
    labels.append((text, x, y, z))


# ---------------------------------------------------------------- ground / compound
box('GroundPlane', -100000, 100000, -100000, 100000, -100, 0)   # huge so the horizon is not a black void

# compound wall (200 high), gate opening on the south side (X 300..900)
wall_x('Compound_South', -800, -700, 1700, 0, 200, gaps=[(300, 900)])
wall_x('Compound_North', 1200, -700, 1700, 0, 200)
wall_y('Compound_West', -700, -800, 1200, 0, 200)
wall_y('Compound_East', 1700, -800, 1200, 0, 200)
box('Gate_PostL', 280, 300, -810, -790, 0, 250)
box('Gate_PostR', 900, 920, -810, -790, 0, 250)
label('MAIN GATE', 600, -820, 280)

# ---------------------------------------------------------------- house shell (X 0..1200, Y 0..900)
# Ground floor outer walls; front door X 450..650; garage door on west wall Y 150..270
wall_x('G_South', 0, 0, 1200, 0, gaps=[(450, 650)])
wall_x('G_North', 900, 0, 1200, 0)
wall_y('G_West', 0, 0, 900, 0, gaps=[(150, 270)])
wall_y('G_East', 1200, 0, 900, 0)
# Ground interior (north row): kitchen | stair | bathroom
wall_x('G_Mid', 450, 0, 1200, 0, gaps=[(200, 320), (900, 1020)])   # living->kitchen, dining->bathroom
wall_y('G_StairW', 500, 450, 900, 0, gaps=[(790, 900)])             # kitchen -> stair bottom
wall_y('G_StairE', 700, 450, 900, 0)

# Interior stairs: 16 steps, rise 20, run 25, ascend toward -Y from y=850 (z=0) to y=450 (z=320)
for i in range(16):
    top = 20.0 * (i + 1)
    box('Stair_%02d' % i, 510, 690, 850 - 25 * (i + 1), 850 - 25 * i, 0, top)

# Upper floor slab (z 300..320) with stairwell hole X 500..700, Y 450..850
box('Slab1_South', 0, 1200, 0, 450, 300, 320)
box('Slab1_NW', 0, 500, 450, 900, 300, 320)
box('Slab1_NE', 700, 1200, 450, 900, 300, 320)
box('Slab1_StairN', 500, 700, 850, 900, 300, 320)

# Upper walls (base 320)
U = 320.0
wall_x('U_South', 0, 0, 1200, U, gaps=[(300, 900)])                 # balcony doors
wall_x('U_North', 900, 0, 1200, U)
wall_y('U_West', 0, 0, 900, U)
wall_y('U_East', 1200, 0, 900, U)
wall_x('U_Mid', 450, 0, 1200, U, gaps=[(190, 310), (510, 690), (890, 1010)])    # AJAY room | stair top | ASVI room
wall_y('U_StairW', 500, 450, 900, U)
wall_y('U_StairE', 700, 450, 900, U)

# Balcony (front of upper floor)
box('Balcony_Slab', 100, 1100, -200, 0, 300, 320)
box('Balcony_RailFront', 100, 1100, -200, -190, 320, 420)
box('Balcony_RailW', 100, 110, -200, 0, 320, 420)
box('Balcony_RailE', 1090, 1100, -200, 0, 320, 420)

# Roof / terrace (top at z=640) + extension + stair landing
box('Roof_House', 0, 1200, 0, 900, 620, 640)
box('Terrace_Ext', 0, 1200, 900, 1100, 620, 640)
box('Terrace_Landing', 1200, 1420, 875, 1100, 620, 640)
box('Parapet_South', 0, 1200, 0, 20, 640, 740)
box('Parapet_West', 0, 20, 0, 1100, 640, 740)
box('Parapet_North', 0, 1200, 1080, 1100, 640, 740)
box('Parapet_East_Low', 1180, 1200, 0, 860, 640, 740)

# External terrace stairs (east side): 32 steps, rise 20, run 25 along +Y from y=100 to y=900
for j in range(32):
    box('ExtStair_%02d' % j, 1220, 1420, 100 + 25 * j, 125 + 25 * j, 0, 20.0 * (j + 1))

# Garage / carport (west side): slab roof on posts, open to the front
box('Garage_Roof', -500, 0, 0, 500, 300, 320)
for n, (px, py) in enumerate([(-490, 10), (-490, 490), (-10, 490)]):
    box('Garage_Post%d' % n, px - 10, px + 10, py - 10, py + 10, 0, 300)
box('Garage_BackWall', -500, -480, 0, 500, 0, 300)

# ---------------------------------------------------------------- furniture placeholders
inter(unreal.TMSofa, 'Sofa', 80, 420, 50, 140, 0, 70)
inter(unreal.TMTelevision, 'TV_Unit', 10, 40, 300, 420, 0, 120)   # on the west wall, clear of both doors
box('Dining_Table', 740, 900, 120, 260, 0, 75)
box('Fridge', 30, 110, 470, 550, 0, 180)
box('Kitchen_Counter', 20, 80, 570, 890, 0, 90)      # along west wall, clear of stair door
box('Shoe_Rack', 670, 800, 10, 50, 0, 60)            # beside the front door, not in it
inter(unreal.TMBed, 'Ajay_Bed', 30, 180, 550, 750, U, U + 50)
w_ajay = inter(unreal.TMWardrobe, 'Wardrobe_AJAY', 300, 480, 860, 890, U, U + 200)
w_ajay.set_editor_property('wardrobe_owner', char_id('Ajay'))
w_ajay.set_editor_property('tags', [unreal.Name('Wardrobe_AJAY')])   # Chapter 1 waypoint target
inter(unreal.TMBed, 'Asvi_Bed', 1020, 1170, 550, 750, U, U + 50)
w_asvi = inter(unreal.TMWardrobe, 'Wardrobe_ASVI', 720, 900, 860, 890, U, U + 200)
w_asvi.set_editor_property('wardrobe_owner', char_id('Asvi'))
box('Phone_Charging_Shelf', 920, 1000, 10, 40, U + 90, U + 100)   # beside the balcony doors
# (the car is a real drivable TMVehicle, spawned at the end after the route checks; bike comes later)
box('Outdoor_Seating', 850, 1100, -300, -200, 0, 50)

# labels
label('LIVING ROOM', 300, 250, 250); label('DINING', 900, 250, 250)
label('KITCHEN', 250, 650, 250); label('STAIRS', 600, 880, 250); label('COMMON BATH', 950, 650, 250)
label('GARAGE', -250, 250, 250); label('UPPER LOUNGE', 600, 250, U + 250)
label('AJAY ROOM', 250, 650, U + 250); label('ASVI ROOM', 950, 650, U + 250)
label('BALCONY', 600, -100, U + 120); label('TERRACE', 600, 600, 780)

ROOM_LABELS = False   # debug aid; the text renders mirrored from inside rooms, so it is off by default
try:
    for text, x, y, z in (labels if ROOM_LABELS else []):
        t = eas.spawn_actor_from_class(unreal.TextRenderActor, unreal.Vector(x, y, z), unreal.Rotator(0, 0, -90))
        t.set_actor_label('Label_' + text.replace(' ', '_'))
        t.text_render.set_editor_property('text', unreal.Text(text))
        t.text_render.set_editor_property('world_size', 28.0)
        t.text_render.set_editor_property('horizontal_alignment', unreal.HorizTextAligment.EHTA_CENTER)
except Exception as e:  # labels are cosmetic; never fail the build for them
    unreal.log_warning('LABELS_SKIPPED: %s' % e)

# ---------------------------------------------------------------- player start + lighting
eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(600, -700, 100), unreal.Rotator(0, 0, 90)).set_actor_label('PlayerStart_Gate')


def light(cls, name, loc, rot=None, movable=True):
    a = eas.spawn_actor_from_class(cls, loc, rot) if rot is not None else eas.spawn_actor_from_class(cls, loc)
    a.set_actor_label(name)
    if movable:
        a.root_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    return a


# Rotator args are (roll, pitch, yaw). Light travels towards +X/+Y so the house front (facing -Y) is sunlit.
light(unreal.DirectionalLight, 'Sun', unreal.Vector(0, 0, 2000), unreal.Rotator(0, -45, 60))
light(unreal.SkyLight, 'SkyLight', unreal.Vector(0, 0, 900))
eas.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0)).set_actor_label('SkyAtmosphere')
for name, (x, y, z) in {'L_Living': (300, 250, 270), 'L_Dining': (900, 250, 270), 'L_Kitchen': (250, 650, 270),
                        'L_AjayRoom': (250, 650, 590), 'L_AsviRoom': (950, 650, 590), 'L_Lounge': (600, 250, 590),
                        'L_Garage': (-250, 250, 270)}.items():
    p = light(unreal.PointLight, name, unreal.Vector(x, y, z))
    try:
        # Intensity is in candela. 2000 blew every room out to white; indoor lamps need only a few dozen.
        p.light_component.set_editor_property('intensity', 25.0)
        p.light_component.set_editor_property('attenuation_radius', 800.0)
    except Exception as e:
        unreal.log_warning('LIGHT_PROP_SKIPPED: %s' % e)

# Doors (hinge at the left edge of each opening; open_yaw swings the panel into the room)
door('Door_Front', 450, 0, 0, 200, 0, 90)
door('Door_Kitchen', 200, 450, 0, 120, 0, 90)
door('Door_Bathroom', 900, 450, 0, 120, 0, 90)
door('Door_Garage', 0, 150, 0, 120, 90, -90)
door('Door_AjayRoom', 190, 450, U, 120, 0, 90)
door('Door_AsviRoom', 890, 450, U, 120, 0, 90)
unreal.log('SAFEHOUSE_BUILT actors=%d' % count[0])

# ---------------------------------------------------------------- walkability verification
for d in doors:
    d.set_open(True)   # routes are checked with every door open
world = ues.get_editor_world()
CH = unreal.TraceTypeQuery.ECC_VISIBILITY


def sweep(a, b):
    res = unreal.SystemLibrary.capsule_trace_single(
        world, unreal.Vector(*a), unreal.Vector(*b), 35.0, 90.0, CH, False, [], unreal.DrawDebugTrace.NONE, True)
    return bool(res[0]) if isinstance(res, tuple) else bool(res)


def walk(name, pts):
    ok = True
    for a, b in zip(pts, pts[1:]):
        if sweep(a, b):
            unreal.log('SAFEHOUSE_CHECK FAIL %s blocked between %s and %s' % (name, a, b))
            ok = False
    unreal.log('SAFEHOUSE_CHECK %s %s' % ('ok  ' if ok else 'FAIL', name))
    return ok


F0, F1, F2 = 95.0, 415.0, 735.0   # capsule centre z on flat ground / upper / terrace
results = []

# negative control: this sweep crosses a solid wall and MUST be blocked, else the test is meaningless
control_blocked = sweep((100, 300, F0), (100, 800, F0))
unreal.log('SAFEHOUSE_CHECK %s control: wall blocks capsule' % ('ok  ' if control_blocked else 'FAIL'))
results.append(control_blocked)

# Front door opens inward (hinge x=450): walk straight in past the open panel, then turn towards the sofa.
results.append(walk('gate -> front door -> living room', [(600, -700, F0), (600, -100, F0), (570, 100, F0), (570, 300, F0), (260, 300, F0)]))
results.append(walk('living -> kitchen', [(260, 300, F0), (260, 380, F0), (260, 600, F0)]))
results.append(walk('kitchen -> stairs -> upper lounge', [
    (260, 600, F0), (260, 845, 150), (600, 845, 150), (600, 455, 466), (600, 300, F1)]))
results.append(walk('upper lounge -> AJAY room', [(600, 300, F1), (250, 300, F1), (250, 460, F1), (250, 600, F1)]))
results.append(walk('upper lounge -> ASVI room', [(600, 300, F1), (950, 300, F1), (950, 460, F1), (950, 600, F1)]))
results.append(walk('upper lounge -> balcony', [(600, 300, F1), (600, -50, F1), (600, -150, F1)]))
results.append(walk('dining -> common bathroom', [(960, 300, F0), (960, 460, F0), (960, 600, F0)]))
results.append(walk('living -> garage', [(260, 210, F0), (100, 210, F0), (-100, 210, F0), (-300, 210, F0)]))
results.append(walk('yard -> terrace by external stairs', [
    (1320, 20, F0), (1320, 60, F0), (1320, 890, 780), (1320, 1000, 780), (1100, 1000, 780)]))

verdict = all(results)
unreal.log('SAFEHOUSE_RESULT %s (%d checks, doors open)' % ('PASS' if verdict else 'FAIL', len(results)))

# Doors ship closed. Prove a closed door blocks (route through the front door must now be blocked), then save.
for d in doors:
    d.set_open(False)
closed_blocks = sweep((600, -100, F0), (550, 100, F0))
unreal.log('SAFEHOUSE_CHECK %s closed front door blocks the entrance' % ('ok  ' if closed_blocks else 'FAIL'))
verdict = verdict and closed_blocks
unreal.log('SAFEHOUSE_FINAL %s' % ('PASS' if verdict else 'FAIL'))

# ASVI waits in the living/dining area, facing the front door side (AJAY walks in and meets her).
# Spawned after the route checks so she is not an obstacle in them.
asvi = eas.spawn_actor_from_class(unreal.TMCharacter, unreal.Vector(680, 350, 92), unreal.Rotator(0, 0, -90))
asvi.set_actor_label('ASVI_NPC')

# The family car's parking spot in the garage, nose-out (facing -Y, towards the open front of the garage).
# The car itself is spawned at game start by this actor (a car saved straight into the map starts asleep
# with its wheels in the air). Created after the route checks so it is not an obstacle in them.
spot = eas.spawn_actor_from_class(unreal.TMVehicleSpawnPoint, unreal.Vector(-250, 260, 50), unreal.Rotator(0, 0, -90))
spot.set_actor_label('Garage_CarSpawn')

# The town (stylised blockout) is built by town_blockout.py, which shares this script's helpers.
_town = unreal.Paths.project_dir() + 'tools/town_blockout.py'
exec(compile(open(_town, encoding='utf-8').read(), _town, 'exec'), globals())
verdict = verdict and all(town_results)
unreal.log('SAFEHOUSE_AND_TOWN_FINAL %s' % ('PASS' if verdict else 'FAIL'))

# Hangout destinations. Names/dialogue come from Content/Dialogue/hangout.json.
# Tea Shop: roadside pad in front of the town's Tea Shop. Courtallam: the west end of Main Road, by the waterfall pool.
# "SwapnPoint" is deliberately NOT placed: its real location is unverified, so it stays locked in the menu.
# "MamaField" is the Chapter 1 ride destination (listed only while mission M1_03 is active). Ids starting "M_" are
# mission-only pads (shown only while a mission step uses them): ASVI's spot in the living room, parking in the garage.
for dest_id, x, y, z, radius in (('TeaShop', 2600, -4600, 1, 350.0), ('Courtallam', -50000, -4600, 1, 350.0),
                                 ('MamaField', 33000, -6200, 1, 450.0), ('M_AsviMeet', 600, 330, 1, 450.0),
                                 ('M_GarageParking', -250, 300, 1, 320.0)):
    marker = eas.spawn_actor_from_class(unreal.TMDestinationMarker, unreal.Vector(x, y, z))
    marker.set_actor_label('Destination_' + dest_id)
    marker.set_editor_property('destination_id', dest_id)
    marker.set_editor_property('radius', radius)

# ---------------------------------------------------------------- Chapter 1 people and clue (spawned after all route checks)
def npc(label, npc_id, display, who, x, y, yaw):
    c = eas.spawn_actor_from_class(unreal.TMCharacter, unreal.Vector(x, y, 92), unreal.Rotator(0, 0, yaw))
    c.set_actor_label(label)
    c.set_editor_property('npc_id', npc_id)
    c.set_editor_property('npc_name', unreal.Text(display))
    c.set_editor_property('character_id', char_id(who))
    return c


npc('NPC_Rahmath', 'Rahmath', 'Rahmath Begum', 'afi', 2880, -3800, -90)       # behind the Tea Shop counter (Quinn body, placeholder)
npc('NPC_Sheru', 'Sheru', 'Sheru Bhai', 'ajay', 3350, -4120, 180)             # on the pavement beside the Tea Shop (Manny body, placeholder)
npc('NPC_Mama', 'Mama', 'Thaluk Pulak Thallaki Mama', 'ajay', 33500, -9800, 90)  # in his field, near the stake
stake = eas.spawn_actor_from_class(unreal.TMSurveyStake, unreal.Vector(33000, -10000, 75))
stake.set_actor_label('SurveyStake')
stake.set_actor_scale3d(unreal.Vector(0.12, 0.12, 1.5))
stake.set_editor_property('tags', [unreal.Name('SurveyStake')])
# Chapter 1 begins in AJAY's room, facing his wardrobe. Tests and tours keep using PlayerStart_Gate.
ps = eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(330, 650, 412), unreal.Rotator(0, 0, 90))
ps.set_actor_label('PlayerStart_AjayRoom')
ps.set_editor_property('tags', [unreal.Name('ChapterStart')])
asvi.set_editor_property('character_id', char_id('Asvi'))
les.save_current_level()
unreal.log('SAFEHOUSE_SAVED')
unreal.SystemLibrary.execute_console_command(None, 'QUIT_EDITOR')
