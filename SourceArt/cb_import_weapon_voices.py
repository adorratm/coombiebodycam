"""Import SourceArt/Audio/Weapons/g/*.wav (one voice per weapon, cb_make_weapon_voices.py) -> /Game/CB/Audio/weapons/g. Editor job: py:cb_import_weapon_voices.py"""
import os, unreal
PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SRC = os.path.join(PROJECT, 'SourceArt', 'Audio', 'Weapons', 'g')
tasks = []
for f in sorted(os.listdir(SRC)):
    if not f.endswith('.wav'): continue
    t = unreal.AssetImportTask()
    t.filename = os.path.join(SRC, f)
    t.destination_path = '/Game/CB/Audio/weapons/g'
    t.destination_name = f[:-4]
    t.replace_existing = True
    t.automated = True
    t.save = True
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
unreal.log('COOMBIE: imported %d weapon voices' % len(tasks))
print('imported %d weapon voices' % len(tasks))
