import unreal
P = unreal.AnimPoseExtensions
m = unreal.load_asset('/Game/CB/FPKit/M4/M4')
ref = P.get_reference_pose(m.get_editor_property('skeleton'))
names = [str(n) for n in P.get_bone_names(ref)]
out = []
for n in names:
    t = P.get_bone_pose(ref, n, unreal.AnimPoseSpaces.WORLD)
    out.append('%s %s' % (n, t.translation))
out.append('slots: %s' % [str(s.get_editor_property('material_slot_name')) for s in m.get_editor_property('materials')])
open('C:/Users/adorr/Downloads/coombiebodycam/Saved/kitbones.txt','w').write('\n'.join(out))
