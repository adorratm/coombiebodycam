"""Editor job: py:cb_dump_bones.py - write every bone name of the operator meshes to Saved/bones.txt"""
import unreal
out = []
for a in unreal.EditorAssetLibrary.list_assets('/Game/CB/Operators/op_warden', recursive=True):
    o = unreal.load_asset(a)
    if isinstance(o, unreal.SkeletalMesh):
        sub = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem) if hasattr(unreal, 'SkeletalMeshEditorSubsystem') else None
        names = []
        try:
            names = [str(n) for n in o.skeleton.get_editor_property('bone_tree')]  # may fail
        except Exception:
            pass
        if not names:
            try:
                ref = o.get_editor_property('ref_skeleton')
            except Exception:
                ref = None
        try:
            n = unreal.SkeletalMeshLibrary if hasattr(unreal, 'SkeletalMeshLibrary') else None
        except Exception:
            n = None
        # robust path: anim library over the skeleton
        try:
            names = [str(x) for x in unreal.AnimationLibrary.get_bone_names(o.skeleton)] if hasattr(unreal.AnimationLibrary, 'get_bone_names') else names
        except Exception as e:
            out.append('err %s' % e)
        out.append('%s %d bones' % (a, len(names)))
        out += names
open(unreal.Paths.project_saved_dir() + 'bones.txt', 'w').write('\n'.join(out))
print('bones dumped', len(out))
