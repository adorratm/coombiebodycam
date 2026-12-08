import unreal
P = unreal.AnimPoseExtensions
out=[]
def facing(skel, l, r, label):
    ref = P.get_reference_pose(skel)
    pl = P.get_bone_pose(ref, l, unreal.AnimPoseSpaces.WORLD).translation
    pr = P.get_bone_pose(ref, r, unreal.AnimPoseSpaces.WORLD).translation
    d = pr - pl; L = d.length()
    out.append('%s right=(%.2f,%.2f,%.2f) L=%.1f' % (label, d.x/L, d.y/L, d.z/L, L))
src = unreal.load_asset('/Game/Characters/Heroes/Mannequin/Meshes/SKM_Manny')
facing(src.get_editor_property('skeleton'), 'upperarm_l', 'upperarm_r', 'SRC')
for op in ['op_warden','op_cadi','op_ironclad']:
    m = unreal.load_asset('/Game/CB/Operators/%s/%s/SkeletalMeshes/%s' % (op, op, op))
    if m: facing(m.get_editor_property('skeleton'), 'leftUpperArm', 'rightUpperArm', op)
open('C:/Users/adorr/Downloads/coombiebodycam/Saved/rtgdiag.txt','w').write('\n'.join(out))
