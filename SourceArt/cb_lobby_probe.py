import unreal, math
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
out = []
def v(x): return (x.x, x.y, x.z)
def sub(a,b): return (a[0]-b[0],a[1]-b[1],a[2]-b[2])
def ln(a): return math.sqrt(sum(c*c for c in a))
def ang(a,b): return math.degrees(math.acos(max(-1,min(1,sum(x*y for x,y in zip(a,b))/(ln(a)*ln(b)+1e-6)))))
for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor):
    if 'LobbyStage' not in a.get_class().get_name(): continue
    m = a.get_editor_property('Model'); g = a.get_editor_property('PreviewGun')
    for side in ['left','right']:
        S=v(m.get_socket_location(side+'UpperArm')); E=v(m.get_socket_location(side+'LowerArm')); H=v(m.get_socket_location(side+'Hand'))
        out.append('%s: reach %.1f / %.1f  elbow bend %.0f deg  hand-shoulder %s' % (side, ln(sub(H,S)), ln(sub(E,S))+ln(sub(H,E)), ang(sub(E,S),sub(H,E)), tuple(round(c,1) for c in sub(H,S))))
    out.append('rhand-gun %.1f' % ln(sub(v(m.get_socket_location('rightHand')), v(g.get_world_location()))))
open('C:/Users/adorr/Downloads/coombiebodycam/Saved/lobbyprobe.txt','w').write('\n'.join(out))
