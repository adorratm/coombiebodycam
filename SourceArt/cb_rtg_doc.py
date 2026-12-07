import unreal
C = unreal.IKRetargeterController
out=[]
for m in ['add_default_ops','assign_ik_rig_to_all_ops','auto_map_chains','get_source_chain','set_source_chain','run_op_initial_setup','auto_align_all_bones','get_num_retarget_ops','get_op_name','set_ik_rig','add_retarget_op']:
    out.append('=== %s\n%s' % (m, getattr(C, m).__doc__))
rtg = unreal.load_asset('/Game/CB/Operators/op_warden/Lyra/RTG_op_warden')
c = C.get_controller(rtg)
n = c.get_num_retarget_ops()
out.append('ops: %d %s' % (n, [str(c.get_op_name(i)) for i in range(n)]))
open('C:/Users/adorr/Downloads/coombiebodycam/Saved/rtgdoc.txt','w').write('\n'.join(map(str,out)))
