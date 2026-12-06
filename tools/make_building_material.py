"""Makes the building material /Game/Materials/Town/M_Building (run in the editor, no window needed):

  UnrealEditor-Cmd.exe ThenMann.uproject -ExecutePythonScript=D:/projects/ThenMann/Game/tools/make_building_material.py -unattended -nosplash -nullrhi

The material needs no textures. One HLSL node draws, from the mesh's UV (u = metres along the wall, v = metres up the wall; roofs have v = -1,
roof-top water tanks v = -2) and the per-building vertex colour:
  - windows every 2.8 m along the wall and every 3.2 m up (dark blue-grey glass that brightens towards the top of each window, with a
    darker sill line under it),
  - wall colour = the class colour (parameter WallCol) x the building's own tint (vertex colour), darker near the ground (dirt/splash line)
    and with a fine vertical streaking (rain stains) driven by a cheap hash of the wall position,
  - flat roofs in concrete grey (parameter RoofCol) with a slightly lighter rim, water tanks black.
Roughness is high (0.9) because whitewashed concrete is matte. Built-in engine tools only; nothing is downloaded.
"""
import unreal

PATH = '/Game/Materials/Town'
NAME = 'M_Building'
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
unreal.EditorAssetLibrary.make_directory(PATH)
full = PATH + '/' + NAME
if unreal.EditorAssetLibrary.does_asset_exist(full):
    unreal.EditorAssetLibrary.delete_asset(full)
mat = tools.create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())

CODE = r'''
float u = UV.x;
float v = UV.y;
float3 vc = VC.rgb;
if (v < -1.5)
{
    return float3(0.025, 0.03, 0.03) * (0.8 + 0.4 * vc);           // black plastic water tank
}
if (v < -0.5)
{
    float2 g = float2(u, 0.0);
    return RoofCol.rgb * vc;                                        // flat concrete roof
}
float fu = frac(u / 2.8);
float fv = frac(v / 3.2);
float win = step(0.24, fu) * step(fu, 0.76) * step(0.30, fv) * step(fv, 0.82);
float sill = step(0.20, fu) * step(fu, 0.80) * step(0.25, fv) * step(fv, 0.30);
float frame = step(0.20, fu) * step(fu, 0.80) * step(0.27, fv) * step(fv, 0.86) * (1.0 - win);
// a hash of the wall position: stains and a little unevenness so the walls are not flat paint
float h = frac(sin(floor(u * 2.0) * 12.9898 + floor(v * 1.0) * 78.233) * 43758.5453);
float streak = frac(sin(floor(u * 6.0) * 91.17) * 43758.5453);
float3 wall = WallCol.rgb * vc;
wall *= (0.70 + 0.30 * saturate(v / 2.2));                          // dirt / splash line near the ground
wall *= (0.94 + 0.06 * h);
wall *= (1.0 - 0.10 * streak * saturate(1.0 - v / 12.0) * step(0.35, fv));
float3 glass = float3(0.04, 0.07, 0.10) + float3(0.13, 0.17, 0.21) * saturate((fv - 0.30) / 0.52);
float3 col = lerp(wall, wall * 0.78, frame);                       // window surround slightly darker
col = lerp(col, wall * 0.55, sill);
col = lerp(col, glass, win);
return col;
'''

tc = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -900, -200)
vcn = mel.create_material_expression(mat, unreal.MaterialExpressionVertexColor, -900, 0)
wall = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -900, 200)
wall.set_editor_property('parameter_name', 'WallCol')
wall.set_editor_property('default_value', unreal.LinearColor(0.8, 0.75, 0.6, 1.0))
roof = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -900, 400)
roof.set_editor_property('parameter_name', 'RoofCol')
roof.set_editor_property('default_value', unreal.LinearColor(0.42, 0.40, 0.37, 1.0))
rough = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -400, 300)
rough.set_editor_property('parameter_name', 'Roughness')
rough.set_editor_property('default_value', 0.9)

custom = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -400, 0)
custom.set_editor_property('code', CODE)
custom.set_editor_property('description', 'BuildingFacade')
custom.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT3)
ins = []
for n in ('UV', 'VC', 'WallCol', 'RoofCol'):
    ci = unreal.CustomInput()
    ci.set_editor_property('input_name', n)
    ins.append(ci)
custom.set_editor_property('inputs', ins)
mel.connect_material_expressions(tc, '', custom, 'UV')
mel.connect_material_expressions(vcn, '', custom, 'VC')
mel.connect_material_expressions(wall, '', custom, 'WallCol')
mel.connect_material_expressions(roof, '', custom, 'RoofCol')
mel.connect_material_property(custom, '', unreal.MaterialProperty.MP_BASE_COLOR)
mel.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS)
mel.recompile_material(mat)
unreal.EditorAssetLibrary.save_loaded_asset(mat)
unreal.log('BUILDING_MATERIAL_DONE ' + full)
