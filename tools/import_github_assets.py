"""Imports the downloaded CC0 glTF packs (Scitizia People / Rally Fleet by kayquer, from GitHub) into /Game/Imported.

  UnrealEditor-Cmd ThenMann.uproject -ExecutePythonScript=import_github_assets.py [-- limit]

Reads GITHUB_PEOPLE / GITHUB_CARS folders (outside the repo) and logs what each import created.
Set TM_IMPORT_LIMIT (env) to import only the first N files of each pack (used for the first test).
"""
import os
import unreal

PEOPLE = 'D:/projects/ThenMann/data/github_assets/scitizia_people'
CARS = 'D:/projects/ThenMann/data/github_assets/scitizia_cars'
LIMIT = int(os.environ.get('TM_IMPORT_LIMIT', '0'))


def import_files(folder, dest, only=None):
    names = sorted(f for f in os.listdir(folder) if f.lower().endswith('.glb'))
    if only:
        names = [n for n in names if n in only]
    elif LIMIT:
        names = names[:LIMIT]
    tasks = []
    for n in names:
        t = unreal.AssetImportTask()
        t.set_editor_property('filename', os.path.join(folder, n).replace('\\', '/'))
        t.set_editor_property('destination_path', '%s/%s' % (dest, os.path.splitext(n)[0]))
        t.set_editor_property('automated', True)
        t.set_editor_property('save', True)
        t.set_editor_property('replace_existing', True)
        tasks.append(t)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    for t in tasks:
        objs = list(t.get_editor_property('imported_object_paths'))
        unreal.log('IMPORT %s -> %d assets: %s' % (os.path.basename(t.get_editor_property('filename')), len(objs), ', '.join(o.split('/')[-1] for o in objs[:8])))
    return len(tasks)


# The curated set used by the game (the other 45 characters and 7 cars stay on disk, outside the project, to keep the repo small).
#   dito = Sheru Bhai (mechanic), bento = Thaluk Mama (farmer, straw hat), multidao_12 = Rahmath Begum (older woman, head scarf),
#   the rest are townspeople. Cars: street hatchbacks/coupe/wagon/minivan plus a pickup, a van and a sedan.
GAME_PEOPLE = ['dito', 'bento', 'multidao_12', 'multidao_03', 'multidao_11', 'multidao_02', 'multidao_07', 'multidao_19', 'multidao_23', 'multidao_10']
GAME_CARS = ['bombom', 'dengo', 'rapadura', 'cocada', 'pudim', 'cuscuz', 'cafune', 'quindim']
n1 = import_files(PEOPLE, '/Game/Imported/People', only=os.environ.get('TM_PEOPLE_ONLY', '').split(',') if os.environ.get('TM_PEOPLE_ONLY') else [p + '.glb' for p in GAME_PEOPLE])
n2 = import_files(CARS, '/Game/Imported/Cars', only=os.environ.get('TM_CARS_ONLY', '').split(',') if os.environ.get('TM_CARS_ONLY') else [c + '.glb' for c in GAME_CARS])
unreal.log('IMPORT_DONE people=%d cars=%d' % (n1, n2))
unreal.SystemLibrary.execute_console_command(None, 'QUIT_EDITOR')
