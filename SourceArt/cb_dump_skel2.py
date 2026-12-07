import unreal
out=[]
m=unreal.load_asset('/Game/CB/Operators/op_ironclad/op_ironclad/SkeletalMeshes/op_ironclad')
P = unreal.AnimPoseExtensions
ref = P.get_reference_pose(m.skeleton if hasattr(m,'skeleton') and m.skeleton else m.get_editor_property('skeleton'))
names = P.get_bone_names(ref)
out.append('bones: %s' % [str(n) for n in names[:6]])
for b in ['root','hips','spine','chest','rightUpperArm','rightHand']:
    try:
        rt = P.get_relative_transform(ref, b, unreal.AnimPoseSpaces.LOCAL)
        wt = P.get_bone_pose(ref, b, unreal.AnimPoseSpaces.WORLD)
        out.append('%s local t=%s s=%s | world t=%s' % (b, rt.translation, rt.scale3d, wt.translation))
    except Exception as e: out.append('%s: %s' % (b, e))
seq = unreal.load_asset('/Game/CB/Operators/op_ironclad/Lyra/op_ironclad_lyra_rifle_idle')
opt = unreal.AnimPoseEvaluationOptions()
ap = P.get_anim_pose_at_time(seq, 0.0, opt)
for b in ['root','hips','spine','rightHand']:
    try: out.append('ANIM %s world t=%s' % (b, P.get_bone_pose(ap, b, unreal.AnimPoseSpaces.WORLD).translation))
    except Exception as e: out.append('%s: %s' % (b, e))
open('C:/Users/adorr/Downloads/coombiebodycam/Saved/skel.txt','w').write('\n'.join(map(str,out)))
