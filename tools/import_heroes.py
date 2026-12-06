"""Imports the photo-based hero characters (made outside this repo in Blender, see D:/projects/jxmusic/gta_thennadu_characters) into
/Game/Characters/Heroes/Hero_<Name>: skeletal mesh, skeleton, materials, textures and the three animations (<Name>_APose, _Idle, _Walk).
Run:  UnrealEditor-Cmd.exe ThenMann.uproject -ExecutePythonScript=D:/projects/ThenMann/Game/tools/import_heroes.py -unattended -nosplash -nullrhi
These assets are NOT committed to git (Avaturn licence, see docs/ASSET_LICENSES.md); the game falls back to the mannequins when they are missing."""
import unreal, os
import json
SRC = 'D:/projects/jxmusic/gta_thennadu_characters/Content/Characters/Hero_%s/Meshes/Hero_%s.fbx'
TEX = 'D:/projects/jxmusic/gta_thennadu_characters/Content/Characters/Hero_%s/Textures/'
tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
HDIR = '/Game/Characters/Heroes'

def make_master(name, masked):
    path = HDIR + '/' + name
    if eal.does_asset_exist(path): eal.delete_asset(path)
    m = tools.create_asset(name, HDIR, unreal.Material, unreal.MaterialFactoryNew())
    tex = mel.create_material_expression(m, unreal.MaterialExpressionTextureSampleParameter2D, -700, 0)
    tex.set_editor_property('parameter_name', 'BaseColorTexture')
    vec = mel.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -700, 250)
    vec.set_editor_property('parameter_name', 'Tint'); vec.set_editor_property('default_value', unreal.LinearColor(1, 1, 1, 1))
    mul = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -350, 0)
    mel.connect_material_expressions(tex, 'RGB', mul, 'A'); mel.connect_material_expressions(vec, '', mul, 'B')
    rough = mel.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -350, 300)
    rough.set_editor_property('parameter_name', 'Roughness'); rough.set_editor_property('default_value', 0.6)
    mel.connect_material_property(mul, '', unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS)
    if masked:
        m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED)
        m.set_editor_property('two_sided', True)
        mel.connect_material_property(tex, 'A', unreal.MaterialProperty.MP_OPACITY_MASK)
    m.set_editor_property('used_with_skeletal_mesh', True)
    mel.recompile_material(m); eal.save_loaded_asset(m)
    return m

masters = {False: make_master('M_Hero', False), True: make_master('M_Hero_Masked', True)}
mi_lib = unreal.MaterialEditingLibrary

for who in ('Ajay', 'Asvi'):
    dest = HDIR + '/Hero_' + who
    if eal.does_directory_exist(dest):
        eal.delete_directory(dest)
    # textures
    info = json.load(open((TEX % who) + 'materials.json'))
    ttasks = []
    for k, e in info.items():
        if 'texture' in e:
            t = unreal.AssetImportTask()
            t.set_editor_property('filename', (TEX % who) + e['texture'])
            t.set_editor_property('destination_path', dest + '/Textures')
            t.set_editor_property('destination_name', 'T_' + k.replace('.', '_'))
            t.set_editor_property('automated', True); t.set_editor_property('replace_existing', True); t.set_editor_property('save', True)
            ttasks.append(t)
    tools.import_asset_tasks(ttasks)
    # mesh + skeleton + animations
    ui = unreal.FbxImportUI()
    ui.set_editor_property('import_mesh', True)
    ui.set_editor_property('import_as_skeletal', True)
    ui.set_editor_property('import_materials', False)
    ui.set_editor_property('import_textures', False)
    ui.set_editor_property('import_animations', True)
    ui.set_editor_property('mesh_type_to_import', unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    ui.skeletal_mesh_import_data.set_editor_property('import_morph_targets', False)
    task = unreal.AssetImportTask()
    task.set_editor_property('filename', SRC % (who, who))
    task.set_editor_property('destination_path', dest)
    task.set_editor_property('destination_name', 'SKM_Hero_' + who)
    task.set_editor_property('automated', True); task.set_editor_property('replace_existing', True); task.set_editor_property('save', True)
    task.set_editor_property('options', ui)
    tools.import_asset_tasks([task])
    skm = eal.load_asset(dest + '/SKM_Hero_' + who)
    # material instances, one per Blender material, set on the slot of the same name
    mis = {}
    for k, e in info.items():
        mname = 'MI_' + k.replace('.', '_')
        mi = tools.create_asset(mname, dest + '/Materials', unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mi.set_editor_property('parent', masters[bool(e.get('alpha'))])
        mi_lib.set_material_instance_scalar_parameter_value(mi, 'Roughness', e.get('roughness', 0.6))
        if 'texture' in e:
            mi_lib.set_material_instance_texture_parameter_value(mi, 'BaseColorTexture', eal.load_asset(dest + '/Textures/T_' + k.replace('.', '_')))
        else:
            c = e['color']
            mi_lib.set_material_instance_vector_parameter_value(mi, 'Tint', unreal.LinearColor(c[0], c[1], c[2], 1))
            white = eal.load_asset('/Engine/EngineResources/WhiteSquareTexture')
            mi_lib.set_material_instance_texture_parameter_value(mi, 'BaseColorTexture', white)
        mi_lib.update_material_instance(mi); eal.save_loaded_asset(mi)
        mis[k.replace('.', '_')] = mi
    # The material instances are named MI_<slot name>; ATMCharacter assigns them by slot name at run time (the Python API cannot write the mesh's slots).
    eal.save_loaded_asset(skm)
    for p in eal.list_assets(dest, recursive=True, include_folder=False):    # give the imported takes stable names: A_Hero_<Who>_Idle / _Walk / _Run
        a = eal.load_asset(p)
        if isinstance(a, unreal.AnimSequence):
            clip = p.split('.')[0].split('_')[-1]
            eal.rename_asset(p, '%s/A_Hero_%s_%s' % (dest, who, clip))
    for p in eal.list_assets(dest, recursive=True, include_folder=False):
        a = eal.load_asset(p)
        extra = ''
        if isinstance(a, unreal.SkeletalMesh):
            b = a.get_bounds(); extra = ' extent=%s origin=%s' % (b.box_extent, b.origin)
        elif isinstance(a, unreal.AnimSequence):
            extra = ' length=%.2fs' % a.get_editor_property('sequence_length')
        unreal.log('HERO_ASSET %s %s%s' % (type(a).__name__, p, extra))
unreal.log('HERO_IMPORT_DONE')
