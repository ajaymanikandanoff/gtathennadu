"""Makes the building material /Game/Materials/Town/M_Building (run in the editor, no window needed):

  UnrealEditor-Cmd.exe ThenMann.uproject -ExecutePythonScript=D:/projects/ThenMann/Game/tools/make_building_material.py -unattended -nosplash -nullrhi

Inputs: the mesh's UV (u = metres along the wall, v = metres up the wall; roofs have v = -1, roof-top water tanks v = -2), the per-building tint in
the vertex colour, and ONE CC0 plaster texture from ambientCG (Plaster001, see docs/ASSET_LICENSES.md) for the real wall surface. One HLSL node draws:
  - plaster: the texture's own detail (cracks, trowel marks, patches) relative to its average colour, so the paint colour stays the class colour,
  - plinth (dark painted base), a floor-slab band at every storey with a shadow under it, a dirt line and rain streaks,
  - windows with recessed glass (inner shadow, sky reflection, glare, curtains), frames in white / brown / green, sills, lintel shadow,
    optional mullions, wooden shutters, balcony rails, split-AC boxes, drain pipes,
  - on some buildings a shop front on the ground floor: ribbed roll-up shutters in several colours (some half open) under a sign board,
  - every building picks its own window spacing, frame colour, shutters, balconies and shop front from a hash of its tint (so no two streets look the same),
  - flat roofs in concrete grey with blotches from the world position, water tanks in glossy black plastic.
A second output (alpha) carries the roughness: glass is shiny, paint/metal medium, plaster matte. Built-in engine tools + the one CC0 texture; nothing else is downloaded.
"""
import unreal

PATH = '/Game/Materials/Town'
NAME = 'M_Building'
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

eal = unreal.EditorAssetLibrary
SRC = 'D:/projects/ThenMann/data/pbr_downloads/Plaster001/'


def import_tex(path, name, kind):
    t = unreal.AssetImportTask()
    t.set_editor_property('filename', path)
    t.set_editor_property('destination_path', PATH + '/Textures')
    t.set_editor_property('destination_name', name)
    t.set_editor_property('automated', True)
    t.set_editor_property('replace_existing', True)
    t.set_editor_property('save', True)
    tools.import_asset_tasks([t])
    tex = eal.load_asset(PATH + '/Textures/' + name)
    if tex is None:
        unreal.log_warning('BUILDING_TEXTURE_FAILED ' + path)
        return None
    tex.set_editor_property('never_stream', True)    # procedural meshes have no texture-density data: keep the full resolution
    if kind == 'R':
        tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_GRAYSCALE)
        tex.set_editor_property('srgb', False)
    eal.save_loaded_asset(tex)
    return tex


eal.make_directory(PATH + '/Textures')
tex_c = import_tex(SRC + 'Plaster001_1K-JPG_Color.jpg', 'T_Plaster_C', 'C')
tex_r = import_tex(SRC + 'Plaster001_1K-JPG_Roughness.jpg', 'T_Plaster_R', 'R')

full = PATH + '/' + NAME
if eal.does_asset_exist(full):
    eal.delete_asset(full)
mat = tools.create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())


def node(cls, x, y):
    return mel.create_material_expression(mat, cls, x, y)


# the one-line-per-feature facade shader. Inputs: UV (metres), VC (building tint), WallCol, RoofCol, Pl (plaster colour), PlAvg (its average),
# PlR (plaster roughness), WP (world position, cm; used on roofs which have no wall coordinates)
CODE = r'''
float u = UV.x;
float v = UV.y;
float3 vc = VC.rgb;
float3 lw = float3(0.3, 0.59, 0.11);
float rat = clamp(dot(Pl.rgb, lw) / max(dot(PlAvg.rgb, lw), 0.02), 0.65, 1.45);
float3 vq = floor(vc * 255.0 + 0.5);                                              // the tint is interpolated: round it, or the hash below flickers per pixel
float seed = frac(sin(dot(vq, float3(0.1271, 0.3117, 0.0747))) * 43758.5453);
float seed2 = frac(seed * 17.31 + 0.37);
float seed3 = frac(seed * 91.7 + 0.11);
if (v < -1.5)
{
    return float4(float3(0.025, 0.03, 0.03) * (0.8 + 0.4 * vc), 0.35);          // black plastic water tank
}
if (v < -0.5)
{
    float b = frac(sin(floor(WP.x / 150.0) * 12.9898 + floor(WP.y / 150.0) * 78.233) * 43758.5453);
    float3 rc = RoofCol.rgb * vc * lerp(1.0, rat, 0.9) * (0.86 + 0.22 * b);          // weathered concrete with damp blotches
    return float4(rc, 0.92);
}
// ---- the grid: one bay per window, one storey = 3.2 m
float spacing = lerp(2.6, 3.4, floor(seed * 3.0) * 0.5);
float fu = frac(u / spacing);
float fv = frac(v / 3.2);
float fi = floor(u / spacing);
float fl = floor(v / 3.2);
float hw = frac(sin(fi * 12.9898 + fl * 78.233 + seed * 50.0) * 43758.5453);         // a hash per window
float hb = frac(sin(fi * 39.346 + fl * 11.135 + seed * 20.0) * 43758.5453);
float upper = step(0.5, fl);                                                      // storeys above the ground floor
float shop = step(0.5, seed3) * (1.0 - upper);                                    // this building has a shop front
// ---- wall: class colour x building tint, with the real plaster detail
float3 wall = WallCol.rgb * vc * lerp(1.0, rat, 0.85);
float h = frac(sin(floor(u * 2.0) * 12.9898 + floor(v * 1.0) * 78.233) * 43758.5453);
float streak = frac(sin(floor(u * 6.0) * 91.17) * 43758.5453);
wall *= (0.70 + 0.30 * saturate(v / 2.2));                                        // dirt / splash line near the ground
wall *= (0.95 + 0.05 * h);
wall *= (1.0 - 0.12 * streak * saturate(1.0 - v / 12.0) * step(0.35, fv));        // rain streaks
float rough = 0.88 * lerp(0.9, 1.1, PlR);
float3 col = wall;
// plinth: a dark painted base with a lighter cap line
float plinth = step(v, 0.85);
col = lerp(col, wall * 0.50, plinth);
col = lerp(col, wall * 1.10, step(0.85, v) * step(v, 0.93));
// storey slab: a lighter band with a shadow under it
float slab = (step(fv, 0.04) + step(0.96, fv)) * step(0.5, v);
col = lerp(col, wall * 1.12, slab);
col = lerp(col, wall * 0.80, step(0.04, fv) * step(fv, 0.10) * step(0.5, v));
// ---- window geometry
float inX = step(0.24, fu) * step(fu, 0.76);
float win = inX * step(0.30, fv) * step(fv, 0.82);
float frame = step(0.20, fu) * step(fu, 0.80) * step(0.27, fv) * step(fv, 0.86) * (1.0 - win);
float sill = step(0.18, fu) * step(fu, 0.82) * step(0.25, fv) * step(fv, 0.30);
float lintel = step(0.20, fu) * step(fu, 0.80) * step(0.86, fv) * step(fv, 0.92);
// frame colour per building: white, dark brown, green, or the wall tone
float fsel = floor(seed2 * 4.0);
float3 fcol = (fsel < 0.5) ? float3(0.72, 0.72, 0.68) : ((fsel < 1.5) ? float3(0.10, 0.065, 0.04) : ((fsel < 2.5) ? float3(0.07, 0.22, 0.14) : wall * 0.7));
// the ground floor has a door/window only in bays that are not a shop shutter
float hasWin = 1.0 - shop;
// wooden shutters beside the windows (about a third of the buildings, upper floors)
float shutters = step(seed3, 0.33) * upper * step(0.27, fv) * step(fv, 0.86) * (step(0.08, fu) * step(fu, 0.22) + step(0.78, fu) * step(fu, 0.92));
float3 shcol = (seed2 < 0.5) ? float3(0.07, 0.24, 0.17) : float3(0.28, 0.14, 0.07);
shcol *= (0.75 + 0.25 * step(0.4, frac(fv * 36.0)));
col = lerp(col, wall * 0.55, sill * hasWin);
col = lerp(col, wall * 1.08, step(0.26, fv) * step(fv, 0.30) * step(0.18, fu) * step(fu, 0.82) * hasWin);
col = lerp(col, wall * 0.78, lintel * hasWin);
col = lerp(col, shcol, shutters * hasWin);
col = lerp(col, fcol, frame * hasWin);
rough = lerp(rough, 0.55, frame * hasWin);
// glass: sky reflection that brightens upwards, recessed (inner shadow top and left), a glare streak, curtains in some
float gy = saturate((fv - 0.30) / 0.52);
float3 glass = float3(0.04, 0.06, 0.09) + float3(0.20, 0.26, 0.32) * gy * gy;
float g = frac((fu * 0.8 + fv * 1.1) * 2.0);
glass += step(0.46, g) * step(g, 0.54) * 0.05;
float recess = step(fu, 0.30) + step(0.74, fv) * 0.7;
glass *= (1.0 - 0.55 * saturate(recess));
float curt = step(0.55, hw) * step(fv, 0.30 + 0.52 * (0.35 + 0.5 * hb));
float3 ccol = (hb < 0.33) ? float3(0.55, 0.30, 0.18) : ((hb < 0.66) ? float3(0.45, 0.45, 0.40) : float3(0.30, 0.38, 0.50));
glass = lerp(glass, ccol * (0.35 + 0.5 * gy), curt * 0.9);
// mullion bars on some buildings
float mull = step(seed3, 0.6) * win * (step(abs(fu - 0.5), 0.012) + step(abs(fv - 0.56), 0.012));
col = lerp(col, glass, win * hasWin);
col = lerp(col, fcol, mull * hasWin);
rough = lerp(rough, 0.07, win * hasWin * (1.0 - mull));
// ---- balcony rail running along the upper storeys of some buildings
float bal = step(0.6, seed2) * upper;
float slabb = bal * step(0.26, fv) * step(fv, 0.30);
float topbar = bal * step(0.425, fv) * step(fv, 0.44);
float balus = bal * step(0.30, fv) * step(fv, 0.425) * step(frac(u * 9.0), 0.2);
col = lerp(col, wall * 0.9, slabb);
col = lerp(col, float3(0.05, 0.05, 0.05), max(topbar, balus));
// ---- split-AC unit under some windows, with its drip stain
float ac = step(0.82, hw) * upper * (1.0 - bal) * step(0.30, fu) * step(fu, 0.62) * step(0.06, fv) * step(fv, 0.20);
float vent = ac * step(0.45, fu) * step(0.4, frac(fv * 46.0));
col = lerp(col, float3(0.78, 0.80, 0.80), ac);
col = lerp(col, float3(0.25, 0.27, 0.28), vent);
col = lerp(col, wall * 0.82, step(0.82, hw) * upper * step(0.46, fu) * step(fu, 0.52) * step(fv, 0.06));
rough = lerp(rough, 0.5, ac);
// ---- drain pipe on every second bay boundary
float pipe = step(0.3, seed3) * step(fu, 0.012) * step(frac(fi * 0.5), 0.1) * step(0.25, v);
col = lerp(col, float3(0.09, 0.09, 0.10), pipe);
rough = lerp(rough, 0.5, pipe);
// ---- shop front: ribbed roll-up shutter under a signb board, only the ground floor of shop buildings
float inShop = shop * step(0.07, fu) * step(fu, 0.93);
float open = step(0.86, hw);                                                      // some shutters stand half open
float shTop = lerp(2.55, 1.3, open);
float shutter = inShop * step(0.12, v) * step(v, 2.55);
float rib = 0.78 + 0.22 * step(0.5, frac(v * 9.0));
float hs = floor(hw * 5.0);
float3 scol = (hs < 0.5) ? float3(0.34, 0.36, 0.40) : ((hs < 1.5) ? float3(0.07, 0.24, 0.16) : ((hs < 2.5) ? float3(0.10, 0.18, 0.38) : ((hs < 3.5) ? float3(0.46, 0.09, 0.07) : float3(0.55, 0.50, 0.30))));
float closed = step(v, shTop);
col = lerp(col, float3(0.02, 0.02, 0.025), shutter * (1.0 - closed));              // dark shop interior above a half-open shutter
col = lerp(col, scol * rib, shutter * closed);
rough = lerp(rough, 0.42, shutter * closed);
float signb = shop * step(0.04, fu) * step(fu, 0.96) * step(2.62, v) * step(v, 3.12);
float3 sgcol = (hw < 0.25) ? float3(0.90, 0.80, 0.15) : ((hw < 0.5) ? float3(0.85, 0.85, 0.82) : ((hw < 0.75) ? float3(0.80, 0.15, 0.12) : float3(0.12, 0.35, 0.70)));
float lettering = step(0.5, frac(u * 5.0 + hw * 7.0)) * step(0.35, frac(v * 14.0)) * step(0.6, fu) * step(fu, 0.9);
col = lerp(col, sgcol * (0.8 + 0.2 * Pl.r), signb);
col = lerp(col, sgcol * 0.2, signb * lettering * 0.75);
rough = lerp(rough, 0.5, signb);
return float4(col, rough);
'''

uvc = node(unreal.MaterialExpressionTextureCoordinate, -1500, -200)
vcn = node(unreal.MaterialExpressionVertexColor, -1500, 0)
wpn = node(unreal.MaterialExpressionWorldPosition, -1500, 200)
wall = node(unreal.MaterialExpressionVectorParameter, -900, 500)
wall.set_editor_property('parameter_name', 'WallCol')
wall.set_editor_property('default_value', unreal.LinearColor(0.8, 0.75, 0.6, 1.0))
roof = node(unreal.MaterialExpressionVectorParameter, -900, 700)
roof.set_editor_property('parameter_name', 'RoofCol')
roof.set_editor_property('default_value', unreal.LinearColor(0.42, 0.40, 0.37, 1.0))
rough_p = node(unreal.MaterialExpressionScalarParameter, -400, 500)
rough_p.set_editor_property('parameter_name', 'Roughness')
rough_p.set_editor_property('default_value', 0.9)


def custom(name, code, out_type, inputs, x, y):
    c = node(unreal.MaterialExpressionCustom, x, y)
    c.set_editor_property('code', code)
    c.set_editor_property('description', name)
    c.set_editor_property('output_type', out_type)
    ins = []
    for n in inputs:
        ci = unreal.CustomInput()
        ci.set_editor_property('input_name', n)
        ins.append(ci)
    c.set_editor_property('inputs', ins)
    return c


# first node: the texture coordinates for the plaster (walls: UV in metres / 1.5; roofs: world xy in cm / 150)
puv = custom('PlasterUV', 'return (UV.y < -0.5) ? (WP.xy / 150.0) : (UV / 1.5);', unreal.CustomMaterialOutputType.CMOT_FLOAT2, ['UV', 'WP'], -1100, -100)
mel.connect_material_expressions(uvc, '', puv, 'UV')
mel.connect_material_expressions(wpn, '', puv, 'WP')


def tsample(param, texture, sampler, x, y, mip=None):
    t = node(unreal.MaterialExpressionTextureSampleParameter2D, x, y)
    t.set_editor_property('parameter_name', param)
    t.set_editor_property('sampler_type', sampler)
    if texture is not None:
        t.set_editor_property('texture', texture)
    if mip is not None:
        t.set_editor_property('mip_value_mode', unreal.TextureMipValueMode.TMVM_MIP_LEVEL)
        t.set_editor_property('const_mip_value', mip)
    mel.connect_material_expressions(puv, '', t, 'UVs')
    return t


s_c = unreal.MaterialSamplerType.SAMPLERTYPE_COLOR
s_g = unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE
pl = tsample('PlasterTex', tex_c, s_c, -800, -250)
pa = tsample('PlasterTex', tex_c, s_c, -800, -50, 8)
pr = tsample('PlasterRough', tex_r, s_g, -800, 150)

facade = custom('BuildingFacade', CODE, unreal.CustomMaterialOutputType.CMOT_FLOAT4,
                ['UV', 'VC', 'WallCol', 'RoofCol', 'Pl', 'PlAvg', 'PlR', 'WP'], -400, 0)
mel.connect_material_expressions(uvc, '', facade, 'UV')
mel.connect_material_expressions(vcn, '', facade, 'VC')
mel.connect_material_expressions(wall, '', facade, 'WallCol')
mel.connect_material_expressions(roof, '', facade, 'RoofCol')
mel.connect_material_expressions(pl, 'RGB', facade, 'Pl')
mel.connect_material_expressions(pa, 'RGB', facade, 'PlAvg')
mel.connect_material_expressions(pr, 'R', facade, 'PlR')
mel.connect_material_expressions(wpn, '', facade, 'WP')

rgb = node(unreal.MaterialExpressionComponentMask, -100, -50)
rgb.set_editor_property('r', True)
rgb.set_editor_property('g', True)
rgb.set_editor_property('b', True)
rgb.set_editor_property('a', False)
mel.connect_material_expressions(facade, '', rgb, '')
alpha = node(unreal.MaterialExpressionComponentMask, -100, 150)
alpha.set_editor_property('r', False)
alpha.set_editor_property('g', False)
alpha.set_editor_property('b', False)
alpha.set_editor_property('a', True)
mel.connect_material_expressions(facade, '', alpha, '')
# the Roughness parameter (default 0.9) scales the shader's own roughness, so existing instances behave as before
rscale = node(unreal.MaterialExpressionDivide, -100, 400)
mel.connect_material_expressions(rough_p, '', rscale, 'A')
rscale.set_editor_property('const_b', 0.9)
scale = node(unreal.MaterialExpressionMultiply, 50, 150)
mel.connect_material_expressions(alpha, '', scale, 'A')
mel.connect_material_expressions(rscale, '', scale, 'B')
mel.connect_material_property(rgb, '', unreal.MaterialProperty.MP_BASE_COLOR)
mel.connect_material_property(scale, '', unreal.MaterialProperty.MP_ROUGHNESS)
mel.recompile_material(mat)
eal.save_loaded_asset(mat)
unreal.log('BUILDING_MATERIAL_DONE ' + full)
