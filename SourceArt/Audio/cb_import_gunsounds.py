# Run in the editor:  py "C:/Users/adorr/Downloads/coombiebodycam/SourceArt/Audio/cb_import_gunsounds.py"
import os, unreal
SRC = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'Weapons')
tasks = []
for f in sorted(os.listdir(SRC)):
    if not f.endswith('.wav'): continue
    t = unreal.AssetImportTask()
    t.filename = os.path.join(SRC, f)
    t.destination_path = '/Game/CB/Audio/weapons'
    t.destination_name = f[:-4]
    t.replace_existing = True
    t.automated = True
    t.save = True
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
unreal.log('COOMBIE: imported %d gun sounds' % len(tasks))
