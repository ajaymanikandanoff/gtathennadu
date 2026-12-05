"""Imports the Blender garment FBXs as skeletal meshes on the mannequin skeleton and builds the garment master material.
Run (needs rendering, not -nullrhi): UnrealEditor-Cmd ThenMann.uproject -ExecutePythonScript=<this file> -unattended -nosplash
Result: /Game/Wardrobe/Meshes/{Male,Female}/GM_*  and  /Game/Wardrobe/Materials/M_Garment (+ MI_Garment_Default)."""
import unreal, os

ART = unreal.Paths.project_dir() + 'SourceArt/Wardrobe/Garments/'
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
for d in ('/Game/Wardrobe', '/Game/Wardrobe/Meshes/Male', '/Game/Wardrobe/Meshes/Female', '/Game/Wardrobe/Materials'):
    eal.make_directory(d)

# ---------------------------------------------------------------- master material: two colours + solid / stripes / checks (surface-attached, UV based)
MP = '/Game/Wardrobe/Materials/M_Garment'
if eal.does_asset_exist(MP):
    eal.delete_asset(MP)
tools = unreal.AssetToolsHelpers.get_asset_tools()
m = tools.create_asset('M_Garment', '/Game/Wardrobe/Materials', unreal.Material, unreal.MaterialFactoryNew())

def node(cls, x, y):
    return mel.create_material_expression(m, cls, x, y)

def param(cls, name, x, y, default):
    n = node(cls, x, y); n.set_editor_property('parameter_name', name)
    if cls == unreal.MaterialExpressionVectorParameter:
        n.set_editor_property('default_value', unreal.LinearColor(*default))
    else:
        n.set_editor_property('default_value', default)
    return n

ca = param(unreal.MaterialExpressionVectorParameter, 'ColorA', -1400, -300, (0.8, 0.8, 0.8, 1))
cb = param(unreal.MaterialExpressionVectorParameter, 'ColorB', -1400, -100, (0.2, 0.2, 0.2, 1))
pat = param(unreal.MaterialExpressionScalarParameter, 'Pattern', -1400, 100, 0.0)
scl = param(unreal.MaterialExpressionScalarParameter, 'Scale', -1400, 250, 12.0)
rough = param(unreal.MaterialExpressionScalarParameter, 'Roughness', -1400, 400, 0.85)
uv = node(unreal.MaterialExpressionTextureCoordinate, -1400, 600)
mu = node(unreal.MaterialExpressionComponentMask, -1200, 560); mu.set_editor_property('r', True); mu.set_editor_property('g', False)
mv = node(unreal.MaterialExpressionComponentMask, -1200, 660); mv.set_editor_property('r', False); mv.set_editor_property('g', True)
mel.connect_material_expressions(uv, '', mu, ''); mel.connect_material_expressions(uv, '', mv, '')

def mul(a, b, x, y):
    n = node(unreal.MaterialExpressionMultiply, x, y); mel.connect_material_expressions(a, '', n, 'A'); mel.connect_material_expressions(b, '', n, 'B'); return n

def un(cls, a, x, y):
    n = node(cls, x, y); mel.connect_material_expressions(a, '', n, ''); return n

fu = un(unreal.MaterialExpressionFrac, mul(mu, scl, -1000, 560), -800, 560)
fv = un(unreal.MaterialExpressionFrac, mul(mv, scl, -1000, 660), -800, 660)
two = node(unreal.MaterialExpressionConstant, -800, 760); two.set_editor_property('r', 2.0)
half = node(unreal.MaterialExpressionConstant, -800, 820); half.set_editor_property('r', 0.5)
bu = un(unreal.MaterialExpressionFloor, mul(fu, two, -600, 560), -400, 560)     # 0/1 along U
bv = un(unreal.MaterialExpressionFloor, mul(fv, two, -600, 660), -400, 660)     # 0/1 along V  -> stripes
add = node(unreal.MaterialExpressionAdd, -200, 600); mel.connect_material_expressions(bu, '', add, 'A'); mel.connect_material_expressions(bv, '', add, 'B')
chk = mul(un(unreal.MaterialExpressionFrac, mul(add, half, 0, 600), 200, 600), two, 400, 600)   # 0/1 checks
one = node(unreal.MaterialExpressionConstant, -800, 900); one.set_editor_property('r', 1.0)
p1 = un(unreal.MaterialExpressionSaturate, pat, -1000, 100)
pm1 = node(unreal.MaterialExpressionSubtract, -1000, 200); mel.connect_material_expressions(pat, '', pm1, 'A'); mel.connect_material_expressions(one, '', pm1, 'B')
p2 = un(unreal.MaterialExpressionSaturate, pm1, -800, 200)
l1 = node(unreal.MaterialExpressionLinearInterpolate, 600, 300)    # solid -> stripes
zero = node(unreal.MaterialExpressionConstant, 400, 250); zero.set_editor_property('r', 0.0)
mel.connect_material_expressions(zero, '', l1, 'A'); mel.connect_material_expressions(bv, '', l1, 'B'); mel.connect_material_expressions(p1, '', l1, 'Alpha')
l2 = node(unreal.MaterialExpressionLinearInterpolate, 800, 300)    # stripes -> checks
mel.connect_material_expressions(l1, '', l2, 'A'); mel.connect_material_expressions(chk, '', l2, 'B'); mel.connect_material_expressions(p2, '', l2, 'Alpha')
col = node(unreal.MaterialExpressionLinearInterpolate, 1000, 0)
mel.connect_material_expressions(ca, '', col, 'A'); mel.connect_material_expressions(cb, '', col, 'B'); mel.connect_material_expressions(l2, '', col, 'Alpha')
mel.connect_material_property(col, '', unreal.MaterialProperty.MP_BASE_COLOR)
mel.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS)
m.set_editor_property('two_sided', False)
m.set_editor_property('used_with_skeletal_mesh', True)   # without this flag the garments render with the default checker material
mel.recompile_material(m)
eal.save_loaded_asset(m)

DP = '/Game/Wardrobe/Materials/MI_Garment_Default'
if eal.does_asset_exist(DP):
    eal.delete_asset(DP)
mi = tools.create_asset('MI_Garment_Default', '/Game/Wardrobe/Materials', unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
mi.set_editor_property('parent', m)
eal.save_loaded_asset(mi)

# ---------------------------------------------------------------- garment meshes
BODIES = {'Manny': ('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple', 'Male'),
          'Quinn': ('/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple', 'Female')}
for who, (body_path, folder) in BODIES.items():
    body = eal.load_asset(body_path)
    skel = body.get_editor_property('skeleton')
    bb = body.get_bounds()
    unreal.log('WARDROBE_BODY %s bounds extent=%s origin=%s skeleton=%s' % (who, bb.box_extent, bb.origin, skel.get_name()))
    for fn in sorted(os.listdir(ART)):
        if not fn.startswith('GM_%s_' % who) or not fn.endswith('.fbx'):
            continue
        ui = unreal.FbxImportUI()
        ui.set_editor_property('import_mesh', True)
        ui.set_editor_property('import_as_skeletal', True)
        ui.set_editor_property('import_materials', False)
        ui.set_editor_property('import_textures', False)
        ui.set_editor_property('import_animations', False)
        ui.set_editor_property('skeleton', skel)
        ui.set_editor_property('mesh_type_to_import', unreal.FBXImportType.FBXIT_SKELETAL_MESH)
        task = unreal.AssetImportTask()
        task.set_editor_property('filename', ART + fn)
        task.set_editor_property('destination_path', '/Game/Wardrobe/Meshes/' + folder)
        task.set_editor_property('destination_name', fn[:-4])
        task.set_editor_property('automated', True)
        task.set_editor_property('replace_existing', True)
        task.set_editor_property('save', True)
        task.set_editor_property('options', ui)
        tools.import_asset_tasks([task])
        a = eal.load_asset('/Game/Wardrobe/Meshes/%s/%s' % (folder, fn[:-4]))
        if a:
            a.set_material(0, mi) if hasattr(a, 'set_material') else None
            eal.save_loaded_asset(a)
            gb = a.get_bounds()
            unreal.log('WARDROBE_IMPORTED %s extent=%s origin=%s' % (fn[:-4], gb.box_extent, gb.origin))
        else:
            unreal.log_warning('WARDROBE_IMPORT_FAILED %s' % fn)
