import unreal
out=[]
rtg = unreal.load_asset('/Game/CB/Operators/op_warden/Lyra/RTG_op_warden')
c = unreal.IKRetargeterController.get_controller(rtg)
for ch in ['RightArm','Spine','LeftLeg']:
    try: out.append('%s: %s' % (ch, c.get_retarget_chain_settings(ch).to_dict()))
    except Exception as e: out.append('%s err %s' % (ch, e))
for i in range(c.get_num_retarget_ops()):
    oc = c.get_op_controller(i)
    out.append('op %d %s ctl=%s' % (i, c.get_op_name(i), type(oc).__name__ if oc else None))
    if oc:
        for m in dir(oc):
            if m.startswith('get_'):
                try: out.append('   %s = %s' % (m, getattr(oc, m)()))
                except Exception as e: pass
for side in (unreal.RetargetSourceOrTarget.SOURCE, unreal.RetargetSourceOrTarget.TARGET):
    out.append('pose %s: %s' % (side, c.get_current_retarget_pose_name(side)))
    try:
        for b in ['rightUpperArm','rightLowerArm','upperarm_r','lowerarm_r']:
            out.append('  off %s %s' % (b, c.get_rotation_offset_for_retarget_pose_bone(b, side)))
    except Exception as e: out.append(' off err %s' % e)
open('C:/Users/adorr/Downloads/coombiebodycam/Saved/rtgdiag.txt','w').write('\n'.join(map(str,out)))
