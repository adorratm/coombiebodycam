import unreal
m = unreal.load_asset('/Game/CB/Materials/M_CB_BloodDecal')
out = []
try:
    st = unreal.MaterialEditingLibrary.get_statistics(m)
    out.append(str(st))
except Exception as e: out.append('stat err %s' % e)
for n in dir(m):
    if 'error' in n.lower() or 'compile' in n.lower(): out.append(n)
open('C:/Users/adorr/Downloads/coombiebodycam/Saved/materr.txt','w').write('\n'.join(out))
out2 = [n for n in dir(unreal.MaterialEditingLibrary) if not n.startswith('_')]
open('C:/Users/adorr/Downloads/coombiebodycam/Saved/materr2.txt','w').write('\n'.join(out2))
