"""Imports voice recordings into the game (run inside the Unreal editor, no window needed).

Folder layout:  <folder>/<chapter file>/<line ID>.wav      for example  recordings/chapter7/VO_chapter7_Varman_Meet_00.wav
The line IDs are the ones in docs/voice/Voice_Script.csv. Each file becomes the sound asset /Game/Audio/Voice/<chapter file>/<line ID>;
a file with the same name replaces the earlier recording (that is how a temporary AI voice is swapped for the final actor's take).

Usage:
  UnrealEditor-Cmd.exe ThenMann.uproject -ExecutePythonScript="D:/projects/ThenMann/Game/tools/import_voice.py D:/recordings" -unattended -nosplash -nullrhi
With no folder given it imports tools/voice_test (one 1.2 second test tone used by the self-test).
Accepted: .wav .ogg .flac. Reports each file it imported and any it skipped (name not in the script).
"""
import os, sys
import unreal

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
folder = sys.argv[1] if len(sys.argv) > 1 else os.path.join(root, 'tools', 'voice_test')
ids = set()
csv_path = os.path.join(root, 'docs', 'voice', 'Voice_Script.csv')
if os.path.exists(csv_path):
    import csv
    with open(csv_path, encoding='utf-8-sig') as fh:
        ids = {r['Line ID'] for r in csv.DictReader(fh)}
tasks, skipped = [], []
for chapter in sorted(os.listdir(folder)):
    cdir = os.path.join(folder, chapter)
    if not os.path.isdir(cdir):
        continue
    for f in sorted(os.listdir(cdir)):
        name, ext = os.path.splitext(f)
        if ext.lower() not in ('.wav', '.ogg', '.flac'):
            continue
        if not chapter.startswith('_') and ids and name not in ids:
            skipped.append(chapter + '/' + f)
            continue
        t = unreal.AssetImportTask()
        t.set_editor_property('filename', os.path.join(cdir, f))
        t.set_editor_property('destination_path', '/Game/Audio/Voice/' + chapter)
        t.set_editor_property('destination_name', name)
        t.set_editor_property('replace_existing', True)
        t.set_editor_property('automated', True)
        t.set_editor_property('save', True)
        tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for t in tasks:
    unreal.log('VOICE_IMPORTED ' + str(t.get_editor_property('filename')) + ' -> ' + str(list(t.get_editor_property('imported_object_paths'))))
for s in skipped:
    unreal.log_warning('VOICE_SKIPPED (not a line ID in docs/voice/Voice_Script.csv): ' + s)
unreal.log('VOICE_IMPORT_DONE imported=%d skipped=%d' % (len(tasks), len(skipped)))
