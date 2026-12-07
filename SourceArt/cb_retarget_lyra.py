# Run in the editor:  py "C:/Users/adorr/Downloads/coombiebodycam/SourceArt/cb_retarget_lyra.py"
# Lyra (Epic, free) Manny weapon animations -> every COOMBIE operator skeleton (Rocketbox), via auto IK rigs.
import unreal
eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
MANNY = '/Game/Characters/Heroes/Mannequin'
SRC_MESH = eal.load_asset(MANNY + '/Meshes/SKM_Manny')
SRC_RIG = eal.load_asset(MANNY + '/Rig/IK_Mannequin')
L = MANNY + '/Animations/Locomotion'
A = MANNY + '/Animations/Actions'
CLIPS = {
    'lyra_rifle_idle': L + '/Rifle/MM_Rifle_Idle_Hipfire',
    'lyra_rifle_scan': L + '/Rifle/MM_Rifle_IdleBreak_Scan',
    'lyra_rifle_fidget': L + '/Rifle/MM_Rifle_IdleBreak_Fidget',
    'lyra_rifle_ads': L + '/Rifle/MM_Rifle_Idle_ADS',
    'lyra_rifle_reload': A + '/MM_Rifle_Reload',
    'lyra_rifle_equip': A + '/MM_Rifle_Equip',
    'lyra_pistol_idle': L + '/Pistol/MM_Pistol_Idle_Hipfire',
    'lyra_pistol_scan': L + '/Pistol/MM_Pistol_IdleBreak_Scan',
    'lyra_pistol_reload': A + '/MM_Pistol_Reload',
    'lyra_pistol_equip': A + '/MM_Pistol_Equip',
}
import sys
ONLY = [a for a in sys.argv[1:]]

def log(m): unreal.log('COOMBIE RTG: ' + str(m))

def get_or_create(name, path, cls, factory):
    p = path + '/' + name
    if eal.does_asset_exist(p): return eal.load_asset(p)
    return tools.create_asset(name, path, cls, factory)

ops = sorted(set(a.split('/')[4] for a in eal.list_assets('/Game/CB/Operators', recursive=False, include_folder=True) if a.count('/') >= 4))
ops = [o for o in ops if o.startswith('op_')]
if ONLY: ops = [o for o in ops if o in ONLY]
log('operators: %s' % ops)
for op in ops:
    try:
        mesh = None
        for a in eal.list_assets('/Game/CB/Operators/' + op, recursive=True):
            o = eal.load_asset(a)
            if isinstance(o, unreal.SkeletalMesh) and o.get_name().lower() == op.lower(): mesh = o
        if not mesh: log('%s: no mesh' % op); continue
        out = '/Game/CB/Operators/%s/Lyra' % op
        rig = get_or_create('IK_' + op, out, unreal.IKRigDefinition, unreal.IKRigDefinitionFactory())
        rc = unreal.IKRigController.get_controller(rig)
        rc.set_skeletal_mesh(mesh)
        rc.apply_auto_generated_retarget_definition()
        try: rc.apply_auto_fbik()
        except Exception as e: log('fbik: %s' % e)
        eal.save_loaded_asset(rig)
        rtg = get_or_create('RTG_' + op, out, unreal.IKRetargeter, unreal.IKRetargetFactory())
        c = unreal.IKRetargeterController.get_controller(rtg)
        c.set_ik_rig(unreal.RetargetSourceOrTarget.SOURCE, SRC_RIG)
        c.set_ik_rig(unreal.RetargetSourceOrTarget.TARGET, rig)
        try: c.set_preview_mesh(unreal.RetargetSourceOrTarget.SOURCE, SRC_MESH)
        except Exception as e: log('preview src: %s' % e)
        try: c.set_preview_mesh(unreal.RetargetSourceOrTarget.TARGET, mesh)
        except Exception as e: log('preview tgt: %s' % e)
        try: c.auto_map_chains(unreal.AutoMapChainType.FUZZY, True)
        except Exception as e: log('automap: %s' % e)
        for side in (unreal.RetargetSourceOrTarget.SOURCE, unreal.RetargetSourceOrTarget.TARGET):
            try: c.auto_align_all_bones(side)
            except Exception as e: log('autoalign: %s' % e)
        eal.save_loaded_asset(rtg)
        srcs = [eal.find_asset_data(p) for p in CLIPS.values()]
        srcs = [d for d in srcs if d.is_valid()]
        new = unreal.IKRetargetBatchOperation.duplicate_and_retarget(srcs, SRC_MESH, mesh, rtg, search='', replace='', prefix=op + '_', suffix='', target_path=out, use_source_path=False, include_referenced_assets=False, overwrite_existing_files=True)
        names = list(CLIPS.keys())
        for d in new:
            p = str(d.package_name) if hasattr(d, 'package_name') else d.get_path_name()
            nm = p.split('/')[-1]
            key = None
            for k, v in CLIPS.items():
                if nm.endswith(v.split('/')[-1]): key = k
            if key:
                dst = out + '/' + op + '_' + key
                if eal.does_asset_exist(dst): eal.delete_asset(dst)
                eal.rename_asset(p, dst)
        log('%s: retargeted %d clips' % (op, len(new)))
    except Exception as e:
        log('%s FAILED: %s' % (op, e))
