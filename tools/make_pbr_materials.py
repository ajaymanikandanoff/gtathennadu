"""Imports the CC0 PBR textures from ambientCG (downloaded to D:/projects/ThenMann/data/pbr_downloads, see docs/ASSET_LICENSES.md) and makes the
world materials:  /Game/Materials/PBR/M_PBR_World (planar world-space mapping, so it fits any horizontal mesh without UVs) and one instance per surface:
MI_PBR_Road, MI_PBR_Footpath, MI_PBR_Grass, MI_PBR_Field, MI_PBR_Dirt.   Run:
  UnrealEditor-Cmd.exe ThenMann.uproject -ExecutePythonScript=D:/projects/ThenMann/Game/tools/make_pbr_materials.py -unattended -nosplash -nullrhi"""
import unreal, os
SRC = 'D:/projects/ThenMann/data/pbr_downloads/'
DEST = '/Game/Materials/PBR'
# instance name -> (ambientCG id, resolution folder name, tile size in cm, tint, roughness multiplier)
SURFACES = {
    'Road':     ('Asphalt025A', '2K-JPG', 320.0, (2.0, 2.0, 2.0), 1.0),
    'Footpath': ('Concrete034', '2K-JPG', 220.0, (0.78, 0.76, 0.72), 1.0),
    'Grass':    ('Grass001',    '2K-JPG', 350.0, (2.4, 2.2, 1.5), 1.0),
    'Field':    ('Ground037',   '2K-JPG', 450.0, (1.0, 1.0, 0.85), 1.0),
    'Dirt':     ('Ground054',   '1K-JPG', 300.0, (1.0, 0.90, 0.78), 1.0),
}
tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
eal.make_directory(DEST)

def import_tex(path, name, kind):
    t = unreal.AssetImportTask()
    t.set_editor_property('filename', path)
    t.set_editor_property('destination_path', DEST + '/Textures')
    t.set_editor_property('destination_name', name)
    t.set_editor_property('automated', True); t.set_editor_property('replace_existing', True); t.set_editor_property('save', True)
    tools.import_asset_tasks([t])
    tex = eal.load_asset(DEST + '/Textures/' + name)
    if tex is None:
        unreal.log_warning('PBR_TEXTURE_FAILED ' + path); return None
    tex.set_editor_property('never_stream', True)   # the ground is one huge mesh with world-space mapping: distance based streaming would keep the lowest mip
    if kind == 'N':
        tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_NORMALMAP); tex.set_editor_property('srgb', False)
    elif kind == 'R':
        tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_GRAYSCALE); tex.set_editor_property('srgb', False)
    eal.save_loaded_asset(tex)
    return tex

# ---- master material
mpath = DEST + '/M_PBR_World'
if eal.does_asset_exist(mpath): eal.delete_asset(mpath)
m = tools.create_asset('M_PBR_World', DEST, unreal.Material, unreal.MaterialFactoryNew())
def node(cls, x, y): return mel.create_material_expression(m, cls, x, y)
wp = node(unreal.MaterialExpressionWorldPosition, -1400, 0)
mask = node(unreal.MaterialExpressionComponentMask, -1200, 0)
mask.set_editor_property('r', True); mask.set_editor_property('g', True); mask.set_editor_property('b', False); mask.set_editor_property('a', False)
mel.connect_material_expressions(wp, '', mask, '')
tile = node(unreal.MaterialExpressionScalarParameter, -1400, 200)
tile.set_editor_property('parameter_name', 'TileCm'); tile.set_editor_property('default_value', 300.0)
div = node(unreal.MaterialExpressionDivide, -1000, 0)
mel.connect_material_expressions(mask, '', div, 'A'); mel.connect_material_expressions(tile, '', div, 'B')
# the same coordinates at 0.137x scale, for a large soft brightness variation that hides the tiling
big = node(unreal.MaterialExpressionMultiply, -1000, 300)
mel.connect_material_expressions(div, '', big, 'A'); big.set_editor_property('const_b', 0.137)

def tex(param, kind, x, y, uv):
    t = node(unreal.MaterialExpressionTextureSampleParameter2D, x, y)
    t.set_editor_property('parameter_name', param)
    if kind == 'N': t.set_editor_property('sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    elif kind == 'R': t.set_editor_property('sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE)
    else: t.set_editor_property('sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    mel.connect_material_expressions(uv, '', t, 'UVs')
    return t
col_a = tex('BaseColorTex', 'C', -700, -200, div)
col_b = tex('BaseColorTex', 'C', -700, 100, big)
nor = tex('NormalTex', 'N', -700, 400, div)
rou = tex('RoughTex', 'R', -700, 700, div)
# variation = how much brighter/darker the big-scale sample is than the texture's own average (a very high mip level = the average colour),
# so the surface keeps its true albedo (a dark asphalt stays dark asphalt) and only gets +-30 % soft patches that hide the tiling
col_m = tex('BaseColorTex', 'C', -700, -450, div)
col_m.set_editor_property('mip_value_mode', unreal.TextureMipValueMode.TMVM_MIP_LEVEL); col_m.set_editor_property('const_mip_value', 8)
w = node(unreal.MaterialExpressionConstant3Vector, -650, 250); w.set_editor_property('constant', unreal.LinearColor(0.3, 0.59, 0.11, 0))
lum = node(unreal.MaterialExpressionDotProduct, -450, 100)
mel.connect_material_expressions(col_b, 'RGB', lum, 'A'); mel.connect_material_expressions(w, '', lum, 'B')
lum_m = node(unreal.MaterialExpressionDotProduct, -450, -300)
mel.connect_material_expressions(col_m, 'RGB', lum_m, 'A'); mel.connect_material_expressions(w, '', lum_m, 'B')
lm_safe = node(unreal.MaterialExpressionMax, -300, -300); mel.connect_material_expressions(lum_m, '', lm_safe, 'A'); lm_safe.set_editor_property('const_b', 0.01)
ratio = node(unreal.MaterialExpressionDivide, -150, 0); mel.connect_material_expressions(lum, '', ratio, 'A'); mel.connect_material_expressions(lm_safe, '', ratio, 'B')
vmul = node(unreal.MaterialExpressionMultiply, -50, 0); mel.connect_material_expressions(ratio, '', vmul, 'A'); vmul.set_editor_property('const_b', 0.30)
vadd = node(unreal.MaterialExpressionClamp, 50, 0)
add2 = node(unreal.MaterialExpressionAdd, 0, 0); mel.connect_material_expressions(vmul, '', add2, 'A'); add2.set_editor_property('const_b', 0.70)
mel.connect_material_expressions(add2, '', vadd, ''); vadd.set_editor_property('min_default', 0.7); vadd.set_editor_property('max_default', 1.3)
mix = node(unreal.MaterialExpressionMultiply, 0, -100); mel.connect_material_expressions(col_a, 'RGB', mix, 'A'); mel.connect_material_expressions(vadd, '', mix, 'B')
tint = node(unreal.MaterialExpressionVectorParameter, 0, 100); tint.set_editor_property('parameter_name', 'Color'); tint.set_editor_property('default_value', unreal.LinearColor(1, 1, 1, 1))
fin = node(unreal.MaterialExpressionMultiply, 200, -100); mel.connect_material_expressions(mix, '', fin, 'A'); mel.connect_material_expressions(tint, '', fin, 'B')
rm = node(unreal.MaterialExpressionScalarParameter, 0, 700); rm.set_editor_property('parameter_name', 'RoughMul'); rm.set_editor_property('default_value', 1.0)
rfin = node(unreal.MaterialExpressionMultiply, 200, 600); mel.connect_material_expressions(rou, 'R', rfin, 'A'); mel.connect_material_expressions(rm, '', rfin, 'B')
rclamp = node(unreal.MaterialExpressionSaturate, 350, 600); mel.connect_material_expressions(rfin, '', rclamp, '')
mel.connect_material_property(fin, '', unreal.MaterialProperty.MP_BASE_COLOR)
# no normal map on purpose: the flat ground meshes have no tangents, so a tangent-space normal map would be wrong on them
mel.connect_material_property(rclamp, '', unreal.MaterialProperty.MP_ROUGHNESS)
mel.recompile_material(m); eal.save_loaded_asset(m)

# ---- textures and instances
for name, (cid, res, tile_cm, tint_c, rmul) in SURFACES.items():
    folder = SRC + cid + '/'
    base = '%s%s_%s_' % (folder, cid, res)
    tc = import_tex(base + 'Color.jpg', 'T_%s_C' % cid, 'C')
    tn = import_tex(base + 'NormalDX.jpg', 'T_%s_N' % cid, 'N')
    tr = import_tex(base + 'Roughness.jpg', 'T_%s_R' % cid, 'R')
    ipath = DEST + '/MI_PBR_' + name
    if eal.does_asset_exist(ipath): eal.delete_asset(ipath)
    mi = tools.create_asset('MI_PBR_' + name, DEST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mi.set_editor_property('parent', m)
    mel.set_material_instance_texture_parameter_value(mi, 'BaseColorTex', tc)
    mel.set_material_instance_texture_parameter_value(mi, 'NormalTex', tn)
    mel.set_material_instance_texture_parameter_value(mi, 'RoughTex', tr)
    mel.set_material_instance_scalar_parameter_value(mi, 'TileCm', tile_cm)
    mel.set_material_instance_scalar_parameter_value(mi, 'RoughMul', rmul)
    mel.set_material_instance_vector_parameter_value(mi, 'Color', unreal.LinearColor(*tint_c, 1.0))
    mel.update_material_instance(mi); eal.save_loaded_asset(mi)
    if name == 'Road':
        # the master needs default textures of the right sampler type or it fails to compile in game (and the default material is shown)
        for node, t in ((col_a, tc), (col_b, tc), (col_m, tc), (nor, tn), (rou, tr)):
            node.set_editor_property('texture', t)
        mel.recompile_material(m); eal.save_loaded_asset(m)
    unreal.log('PBR_INSTANCE %s from %s tex=%s/%s/%s' % (name, cid, tc is not None, tn is not None, tr is not None))

# ---- the old flat-colour town materials that lie on the ground take the PBR look too (same parent, copy the textures)
REPARENT = {'grass': 'Grass', 'pavement': 'Footpath', 'asphalt': 'Road', 'dirt': 'Dirt', 'field': 'Field'}
for old, new in REPARENT.items():
    p = '/Game/Materials/Town/MI_' + old
    if not eal.does_asset_exist(p): continue
    mi = eal.load_asset(p); src = eal.load_asset(DEST + '/MI_PBR_' + new)
    mi.set_editor_property('parent', m)
    for tp in ('BaseColorTex', 'NormalTex', 'RoughTex'):
        mel.set_material_instance_texture_parameter_value(mi, tp, mel.get_material_instance_texture_parameter_value(src, tp))
    for sp in ('TileCm', 'RoughMul'):
        mel.set_material_instance_scalar_parameter_value(mi, sp, mel.get_material_instance_scalar_parameter_value(src, sp))
    mel.set_material_instance_vector_parameter_value(mi, 'Color', mel.get_material_instance_vector_parameter_value(src, 'Color'))
    mel.update_material_instance(mi); eal.save_loaded_asset(mi)
    unreal.log('PBR_REPARENTED MI_' + old)
unreal.log('PBR_DONE')
