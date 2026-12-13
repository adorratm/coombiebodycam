"""Editor job: py:cb_dump_bones.py - write every bone name of the operator mesh to Saved/bones.txt"""
import unreal
out = []
for a in unreal.EditorAssetLibrary.list_assets('/Game/CB/Operators/op_warden', recursive=True):
    o = unreal.load_asset(a)
    if isinstance(o, unreal.SkeletalMesh):
        pose = unreal.AnimPoseExtensions.get_reference_pose(o.skeleton)
        names = [str(n) for n in unreal.AnimPoseExtensions.get_bone_names(pose)]
        out.append('%s %d bones' % (a, len(names)))
        out += names
open(unreal.Paths.project_saved_dir() + 'bones.txt', 'w').write('\n'.join(out))
print('bones dumped', len(out))
