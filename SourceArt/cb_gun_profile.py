import unreal
files = ['pistol_compact_east','pistol_compact_west','pistol_full_east','pistol_full_west','rifle_assault_east','rifle_assault_west','rifle_battle_east','rifle_battle_west','shotgun_auto_east','shotgun_auto_west','shotgun_pump_east','shotgun_pump_west','smg_compact_east','smg_compact_west','smg_full_east','smg_full_west','sniper_material_east','sniper_material_west','sniper_rifle_east','sniper_rifle_west']
AR = unreal.AssetRegistryHelpers.get_asset_registry()
out = []
for f in files:
    assets = AR.get_assets_by_path('/Game/CB/Weapons/'+f, True)
    mesh = None
    for a in assets:
        if str(a.asset_class_path.asset_name) == 'StaticMesh':
            mesh = unreal.load_asset(str(a.package_name)); break
    if not mesh: out.append(f+' NOMESH'); continue
    pts = []
    n = mesh.get_num_sections(0)
    for s in range(n):
        r = unreal.ProceduralMeshLibrary.get_section_from_static_mesh(mesh, 0, s)
        pts += [(v.x, v.y, v.z) for v in r[0]]
    xs=[p[0] for p in pts]; ys=[p[1] for p in pts]; zs=[p[2] for p in pts]
    bb=(min(xs),max(xs),min(ys),max(ys),min(zs),max(zs))
    ax = 0 if (bb[1]-bb[0]) >= (bb[3]-bb[2]) else 1
    lo, hi = bb[ax*2], bb[ax*2+1]
    N=48; mn=[1e9]*N; mx=[-1e9]*N
    for p in pts:
        i=min(N-1,int((p[ax]-lo)/(hi-lo)*N)); mn[i]=min(mn[i],p[2]); mx[i]=max(mx[i],p[2])
    out.append('%s ax=%d bb=%s nverts=%d' % (f, ax, ','.join('%.1f'%v for v in bb), len(pts)))
    out.append('  min: ' + ' '.join('%.0f'%v if v<1e8 else '.' for v in mn))
    out.append('  max: ' + ' '.join('%.0f'%v if v>-1e8 else '.' for v in mx))
open('C:/Users/adorr/Downloads/coombiebodycam/Saved/gunprofile.txt','w').write('\n'.join(out))
