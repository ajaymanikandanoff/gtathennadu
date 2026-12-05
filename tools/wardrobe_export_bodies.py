"""Exports the two body meshes (Manny for AJAY, Quinn for ASVI/AFI) to FBX so garments can be fitted in Blender.
Run: UnrealEditor-Cmd ThenMann.uproject -ExecutePythonScript=<this file> -unattended -nosplash -nullrhi"""
import unreal

OUT = unreal.Paths.project_dir() + 'SourceArt/Wardrobe/'
for name in ('SKM_Manny_Simple', 'SKM_Quinn_Simple'):
    asset = unreal.EditorAssetLibrary.load_asset('/Game/Characters/Mannequins/Meshes/' + name)
    task = unreal.AssetExportTask()
    task.object = asset
    task.filename = OUT + name + '.fbx'
    task.automated = True
    task.replace_identical = True
    task.prompt = False
    opt = unreal.FbxExportOption()
    opt.export_morph_targets = False
    opt.level_of_detail = False
    opt.vertex_color = False
    task.options = opt
    ok = unreal.Exporter.run_asset_export_task(task)
    unreal.log('WARDROBE_EXPORT %s ok=%s' % (name, ok))
