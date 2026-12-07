import unreal
out=[]
m = unreal.load_asset('/Game/CB/Zombies/Copzombie_L_Actisdato/Copzombie_L_Actisdato')
out.append(str(type(m)))
try:
    sk = m.get_editor_property('skeleton')
    ref = unreal.AnimPoseExtensions.get_reference_pose(sk)
    names = [str(n) for n in unreal.AnimPoseExtensions.get_bone_names(ref)]
    out.append(str(names))
except Exception as e: out.append('err %s' % e)
open('C:/Users/adorr/Downloads/coombiebodycam/Saved/zbones.txt','w').write('\n'.join(out))
