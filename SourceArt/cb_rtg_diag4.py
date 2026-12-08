import unreal
P = unreal.AnimPoseExtensions
out=[]
opt = unreal.AnimPoseEvaluationOptions()
def dirs(seq, pairs, t):
    ap = P.get_anim_pose_at_time(seq, t, opt)
    res=[]
    for a,b in pairs:
        pa = P.get_bone_pose(ap, a, unreal.AnimPoseSpaces.WORLD).translation
        pb = P.get_bone_pose(ap, b, unreal.AnimPoseSpaces.WORLD).translation
        d = pb - pa; L = d.length()
        res.append('%s->%s (%.2f,%.2f,%.2f) len %.2f' % (a,b,d.x/L,d.y/L,d.z/L,L))
    return res
src = unreal.load_asset('/Game/Characters/Heroes/Mannequin/Animations/Locomotion/Rifle/MM_Rifle_Idle_Hipfire')
tgt = unreal.load_asset('/Game/CB/Operators/op_warden/Lyra/op_warden_lyra_rifle_idle')
out += ['SRC'] + dirs(src, [('upperarm_r','lowerarm_r'),('lowerarm_r','hand_r'),('pelvis','spine_01')], 0.5)
out += ['TGT'] + dirs(tgt, [('rightUpperArm','rightLowerArm'),('rightLowerArm','rightHand'),('hips','spine')], 0.5)
m = unreal.load_asset('/Game/CB/Operators/op_warden/op_warden/SkeletalMeshes/op_warden')
if m:
    ref = P.get_reference_pose(m.get_editor_property('skeleton'))
    for a,b in [('rightUpperArm','rightLowerArm'),('rightLowerArm','rightHand')]:
        pa = P.get_bone_pose(ref, a, unreal.AnimPoseSpaces.WORLD).translation; pb = P.get_bone_pose(ref, b, unreal.AnimPoseSpaces.WORLD).translation
        d=pb-pa; L=d.length(); out.append('REF %s->%s (%.2f,%.2f,%.2f) len %.2f' % (a,b,d.x/L,d.y/L,d.z/L,L))
out.append('tgt tracks: %d len %.2f frames' % (len(unreal.AnimationLibrary.get_animation_track_names(tgt)), tgt.get_play_length()))
out.append('tgt track names: %s' % [str(n) for n in unreal.AnimationLibrary.get_animation_track_names(tgt)][:60])
open('C:/Users/adorr/Downloads/coombiebodycam/Saved/rtgdiag.txt','w').write('\n'.join(map(str,out)))
