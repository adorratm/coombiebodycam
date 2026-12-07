import unreal
m = unreal.load_asset('/Game/CB/Operators/op_ironclad/op_ironclad/SkeletalMeshes/op_ironclad') or None
out = []
if not m:
    for a in unreal.EditorAssetLibrary.list_assets('/Game/CB/Operators/op_ironclad', recursive=True):
        o = unreal.load_asset(a)
        if isinstance(o, unreal.SkeletalMesh) and o.get_name() == 'op_ironclad': m = o
s = m.skeleton
out.append(str(m.get_path_name()))
for i in range(8):
    n = s.get_editor_property('bone_tree') if False else None
names = [unreal.SkeletalMeshEditorSubsystem] if False else None
lib = unreal.AnimationLibrary
seq = unreal.load_asset('/Game/CB/Operators/op_ironclad/Lyra/op_ironclad_lyra_rifle_idle')
bn = lib.get_animation_track_names(seq) if seq else []
out.append('tracks: %s' % list(bn)[:12])
for b in ['root','Root','hips','Hips','spine','Bip01','Armature']:
    try:
        t = lib.get_bone_pose_for_time(seq, b, 0.0, False)
        out.append('%s anim t=%s r=%s s=%s' % (b, t.translation, t.rotation, t.scale3d))
    except Exception as e: out.append('%s: %s' % (b, e))
open('C:/Users/adorr/Downloads/coombiebodycam/Saved/skel.txt','w').write('\n'.join(map(str,out)))
