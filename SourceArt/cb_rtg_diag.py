import unreal
out=[]
rig = unreal.load_asset('/Game/CB/Operators/op_warden/Lyra/IK_op_warden')
src = unreal.load_asset('/Game/Characters/Heroes/Mannequin/Rig/IK_Mannequin')
rtg = unreal.load_asset('/Game/CB/Operators/op_warden/Lyra/RTG_op_warden')
for name, r in (('target', rig), ('source', src)):
    rc = unreal.IKRigController.get_controller(r)
    try:
        chains = rc.get_retarget_chains()
        out.append('%s chains: %s' % (name, [(str(c.chain_name), str(c.start_bone.bone_name), str(c.end_bone.bone_name)) for c in chains]))
    except Exception as e: out.append('%s chains err %s' % (name, e))
    try: out.append('%s root: %s' % (name, rc.get_retarget_root()))
    except Exception as e: out.append('%s root err %s' % (name, e))
c = unreal.IKRetargeterController.get_controller(rtg)
for m in dir(c):
    if not m.startswith('_'): out.append('ctl.' + m)
try:
    for ch in unreal.IKRigController.get_controller(rig).get_retarget_chains():
        out.append('map %s <- %s' % (ch.chain_name, c.get_source_chain(ch.chain_name)))
except Exception as e: out.append('map err %s' % e)
open('C:/Users/adorr/Downloads/coombiebodycam/Saved/rtgdiag.txt','w').write('\n'.join(map(str,out)))
