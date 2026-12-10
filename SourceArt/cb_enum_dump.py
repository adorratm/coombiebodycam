import unreal
out = [n for n in dir(unreal.BlendMode) if n.isupper()]
m = unreal.load_asset('/Game/CB/Materials/M_CB_Scorch')
out.append('scorch blend: %s' % m.get_editor_property('blend_mode'))
open('C:/Users/adorr/Downloads/coombiebodycam/Saved/enum.txt','w').write('\n'.join(out))
