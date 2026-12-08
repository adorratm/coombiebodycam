import unreal
out=[]
rig = unreal.load_asset('/Game/CB/Operators/op_warden/Lyra/IK_op_warden')
src = unreal.load_asset('/Game/Characters/Heroes/Mannequin/Rig/IK_Mannequin')
rtg = unreal.load_asset('/Game/CB/Operators/op_warden/Lyra/RTG_op_warden')
for name, r in (('target', rig), ('source', src)):
    rc = unreal.IKRigController.get_controller(r)
    chains = rc.get_retarget_chains()
    if chains: out.append('BoneChain attrs: %s' % [a for a in dir(chains[0]) if not a.startswith('_')][:40])
    for c in chains:
        try: out.append('%s %s: %s -> %s goal=%s' % (name, c.chain_name, c.get_editor_property('start_bone'), c.get_editor_property('end_bone'), c.get_editor_property('ik_goal_name')))
        except Exception as e: out.append('%s %s err %s' % (name, c.chain_name, e))
c = unreal.IKRetargeterController.get_controller(rtg)
for i in range(c.get_num_retarget_ops()):
    out.append('op %d %s enabled=%s' % (i, c.get_op_name(i), c.get_retarget_op_enabled(i)))
try:
    s = c.get_retarget_chain_settings('RightArm')
    out.append('chain settings RightArm: %s' % s)
except Exception as e: out.append('settings err %s' % e)
for a in ['get_all_chain_settings','get_op_controller','get_retarget_poses','get_current_retarget_pose_name']:
    out.append('== %s: %s' % (a, getattr(unreal.IKRetargeterController, a).__doc__))
try:
    oc = c.get_op_controller(1)
    out.append('opctl FK: %s %s' % (type(oc), [a for a in dir(oc) if not a.startswith('_')]))
except Exception as e: out.append('opctl err %s' % e)
open('C:/Users/adorr/Downloads/coombiebodycam/Saved/rtgdiag.txt','w').write('\n'.join(map(str,out)))
