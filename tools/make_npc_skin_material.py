"""Makes /Game/Characters/Materials/M_NpcSkin: a plain lit skin material for the mannequin bodies of the non-hero people (parameter Color, Roughness).
It exists because the engine's BasicShapeMaterial is not flagged for skeletal meshes and shows as the default grey material on them.
  UnrealEditor-Cmd.exe ThenMann.uproject -ExecutePythonScript=D:/projects/ThenMann/Game/tools/make_npc_skin_material.py -unattended -nosplash -nullrhi"""
import unreal
PATH = '/Game/Characters/Materials'
NAME = 'M_NpcSkin'
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
unreal.EditorAssetLibrary.make_directory(PATH)
full = PATH + '/' + NAME
if unreal.EditorAssetLibrary.does_asset_exist(full):
    unreal.EditorAssetLibrary.delete_asset(full)
mat = tools.create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property('used_with_skeletal_mesh', True)
col = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -500, 0)
col.set_editor_property('parameter_name', 'Color'); col.set_editor_property('default_value', unreal.LinearColor(0.3, 0.16, 0.08, 1.0))
rough = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -500, 250)
rough.set_editor_property('parameter_name', 'Roughness'); rough.set_editor_property('default_value', 0.52)
spec = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -500, 400)
spec.set_editor_property('r', 0.45)
mel.connect_material_property(col, '', unreal.MaterialProperty.MP_BASE_COLOR)
mel.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS)
mel.connect_material_property(spec, '', unreal.MaterialProperty.MP_SPECULAR)
mel.recompile_material(mat)
unreal.EditorAssetLibrary.save_loaded_asset(mat)
unreal.log('NPC_SKIN_MATERIAL_DONE ' + full)
