"""Blender (headless) garment builder for the modular wardrobe.

Takes the exported mannequin body (Manny = AJAY, Quinn = ASVI/AFI), cuts garment shells out of it by bone weights and
height (T-shirt, long-sleeve shirt, jeans, trousers, shorts, shoes), pushes them a little outward so they do not clip the
body, keeps the body's skin weights (so they animate with the same skeleton) and exports one FBX per garment.

These are PLACEHOLDER garments: smooth shells with no folds, collars, pockets or real fabric. Real tailored garments are a later phase.

Run:  blender -b --python tools/wardrobe_build_garments.py -- Manny|Quinn
"""
import bpy, bmesh, sys, os, math
from mathutils import Vector

WHO = sys.argv[sys.argv.index('--') + 1]
ART = r"D:\projects\ThenMann\Game\SourceArt\Wardrobe"
SRC = os.path.join(ART, "SKM_%s_Simple.fbx" % WHO)
OUT = os.path.join(ART, "Garments")
os.makedirs(OUT, exist_ok=True)

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=SRC)
arm = [o for o in bpy.data.objects if o.type == 'ARMATURE'][0]
body = [o for o in bpy.data.objects if o.type == 'MESH'][0]
for o in list(bpy.data.objects):
    if o.type == 'EMPTY':
        o.hide_set(True)

def bone_head(n): return arm.data.bones[n].head_local.copy()

def region_of(bone):
    b = bone
    if b.startswith('spine'): return 'spine'
    if b.startswith('pelvis'): return 'pelvis'
    if b.startswith('neck'): return 'neck'
    if b == 'head': return 'head'
    if b.startswith('clavicle'): return 'clavicle'
    if b.startswith('upperarm'): return 'upperarm'
    if b.startswith('lowerarm'): return 'lowerarm'
    if b.startswith('thigh'): return 'thigh'
    if b.startswith('calf'): return 'calf'
    if b.startswith('foot'): return 'foot'
    if b.startswith('ball'): return 'foot'
    if b.startswith(('hand', 'index', 'middle', 'ring', 'pinky', 'thumb')): return 'hand'
    return 'other'

gname = {g.index: g.name for g in body.vertex_groups}
me = body.data
dominant = []
for v in me.vertices:
    w = {}
    for g in v.groups:
        r = region_of(gname.get(g.group, ''))
        w[r] = w.get(r, 0.0) + g.weight
    dominant.append(max(w, key=w.get) if w else 'other')

# reference heights from this body's own skeleton (cm)
pelvis_z = bone_head('pelvis').z
knee_z = bone_head('calf_l').z
ankle_z = bone_head('foot_l').z
sh_l = bone_head('upperarm_l'); el_l = bone_head('lowerarm_l'); wr_l = bone_head('hand_l')
upper_len = (el_l - sh_l).length
fore_len = (wr_l - el_l).length
print("REF pelvis %.1f knee %.1f ankle %.1f upper %.1f fore %.1f" % (pelvis_z, knee_z, ankle_z, upper_len, fore_len))

def arm_dist(v):
    """Distance from the nearer shoulder, for sleeve cuts."""
    sl = sh_l; sr = Vector((-sh_l.x, sh_l.y, sh_l.z))
    return min((v - sl).length, (v - sr).length)

def is_arm(co): return abs(co.x) > sh_l.x + 2.0

GARMENTS = {
    # name: (allowed regions, test(co, region) -> bool, outward offset in cm)
    'TShirt': ({'spine', 'clavicle', 'upperarm', 'pelvis', 'lowerarm'},
               lambda co, r: co.z >= pelvis_z - 4 and (not is_arm(co) or (r in ('upperarm', 'clavicle') and arm_dist(co) <= upper_len * 0.55)), 1.7),
    'Shirt':  ({'spine', 'clavicle', 'upperarm', 'pelvis', 'lowerarm'},
               lambda co, r: co.z >= pelvis_z - 4 and (not is_arm(co) or arm_dist(co) <= upper_len + fore_len * 0.88), 1.7),
    'Jeans':  ({'pelvis', 'thigh', 'calf', 'spine'},
               lambda co, r: ankle_z + 3 <= co.z <= pelvis_z + 5 and (r != 'spine' or co.z <= pelvis_z + 5), 1.0),
    'Trousers': ({'pelvis', 'thigh', 'calf', 'spine'},
               lambda co, r: ankle_z + 2 <= co.z <= pelvis_z + 5 and (r != 'spine' or co.z <= pelvis_z + 5), 1.5),
    'Shorts': ({'pelvis', 'thigh', 'spine'},
               lambda co, r: knee_z + 14 <= co.z <= pelvis_z + 5, 1.0),
    'Shoes':  ({'foot', 'calf'},
               lambda co, r: co.z <= ankle_z + 7 and (r == 'foot' or co.z <= ankle_z + 7), 1.4),
}

def build(name):
    allowed, test, off = GARMENTS[name]
    keep = set()
    for v in me.vertices:
        r = dominant[v.index]
        if r in allowed and test(v.co, r):
            keep.add(v.index)
    bm = bmesh.new(); bm.from_mesh(me)
    bm.verts.ensure_lookup_table()
    bm.normal_update()
    dl = bm.verts.layers.deform.verify()
    # push kept vertices outward along the body normal (before cutting, so seams stay consistent)
    for v in bm.verts:
        if v.index in keep:
            v.co += v.normal * off
    drop = [f for f in bm.faces if not all(v.index in keep for v in f.verts)]
    bmesh.ops.delete(bm, geom=drop, context='FACES')
    loose = [v for v in bm.verts if not v.link_faces]
    bmesh.ops.delete(bm, geom=loose, context='VERTS')
    gm = bpy.data.meshes.new('GM_%s_%s' % (WHO, name))
    bm.to_mesh(gm); bm.free()
    obj = bpy.data.objects.new('GM_%s_%s' % (WHO, name), gm)
    bpy.context.collection.objects.link(obj)
    for g in body.vertex_groups:
        obj.vertex_groups.new(name=g.name)
    obj.parent = arm
    obj.matrix_parent_inverse = body.matrix_parent_inverse.copy()
    obj.matrix_world = body.matrix_world.copy()
    mod = obj.modifiers.new('Armature', 'ARMATURE'); mod.object = arm
    mat = bpy.data.materials.new('M_Garment'); gm.materials.append(mat)
    for p in gm.polygons:
        p.use_smooth = True
    print("GARMENT %s verts=%d faces=%d" % (obj.name, len(gm.vertices), len(gm.polygons)))
    return obj

body.hide_set(True)
for name in GARMENTS:
    obj = build(name)
    bpy.ops.object.select_all(action='DESELECT')
    for o in bpy.data.objects:
        o.select_set(False)
    arm.select_set(True); obj.select_set(True)
    bpy.context.view_layer.objects.active = arm
    path = os.path.join(OUT, '%s.fbx' % obj.name)
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={'ARMATURE', 'MESH'}, add_leaf_bones=False,
                             bake_anim=False, path_mode='STRIP', use_armature_deform_only=False)
    print("EXPORTED", path)
    bpy.data.objects.remove(obj)
