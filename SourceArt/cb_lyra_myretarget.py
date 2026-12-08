# Run in the editor:  py ".../cb_lyra_myretarget.py" [op_x ...]
# Our own rotation retarget of Lyra Manny clips onto the Rocketbox operators. The IK Retargeter gets the arms
# wrong on these glTF rigs (0.01-scaled hips), so this maps bone by bone in world space:
#   target_world(b) = src_world(s) * inv(src_ref_world(s)) * align(b) * tgt_ref_world(b)
# where align(b) turns the target's T-pose bone onto the source's A-pose bone (direction + twist reference).
import sys, math, unreal
P = unreal.AnimPoseExtensions
WS = unreal.AnimPoseSpaces.WORLD
LS = unreal.AnimPoseSpaces.LOCAL
eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
def log(m): unreal.log('COOMBIE MYRTG: ' + str(m))

# ---------- quaternion helpers (x, y, z, w), UE convention: (a*b) applies b first
def qm(a, b):
    ax, ay, az, aw = a; bx, by, bz, bw = b
    return (aw*bx + ax*bw + ay*bz - az*by,
            aw*by - ax*bz + ay*bw + az*bx,
            aw*bz + ax*by - ay*bx + az*bw,
            aw*bw - ax*bx - ay*by - az*bz)
def qi(a): return (-a[0], -a[1], -a[2], a[3])
def qn(a):
    l = math.sqrt(sum(c*c for c in a)) or 1.0
    return tuple(c/l for c in a)
def qv(q, v):  # rotate vector
    p = qm(qm(q, (v[0], v[1], v[2], 0.0)), qi(q))
    return (p[0], p[1], p[2])
def vn(v):
    l = math.sqrt(sum(c*c for c in v)) or 1.0
    return tuple(c/l for c in v)
def cross(a, b): return (a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0])
def dot(a, b): return sum(x*y for x, y in zip(a, b))
def q_from_basis(x, y):
    # rotation whose X axis = x and XY plane contains y
    x = vn(x); z = vn(cross(x, y)); y = cross(z, x)
    m00, m01, m02 = x[0], y[0], z[0]
    m10, m11, m12 = x[1], y[1], z[1]
    m20, m21, m22 = x[2], y[2], z[2]
    tr = m00 + m11 + m22
    if tr > 0:
        s = math.sqrt(tr + 1.0) * 2; w = 0.25*s; qx = (m21-m12)/s; qy = (m02-m20)/s; qz = (m10-m01)/s
    elif m00 > m11 and m00 > m22:
        s = math.sqrt(1.0+m00-m11-m22)*2; w = (m21-m12)/s; qx = 0.25*s; qy = (m01+m10)/s; qz = (m02+m20)/s
    elif m11 > m22:
        s = math.sqrt(1.0+m11-m00-m22)*2; w = (m02-m20)/s; qx = (m01+m10)/s; qy = 0.25*s; qz = (m12+m21)/s
    else:
        s = math.sqrt(1.0+m22-m00-m11)*2; w = (m10-m01)/s; qx = (m02+m20)/s; qy = (m12+m21)/s; qz = 0.25*s
    return qn((qx, qy, qz, w))
def q_arc(a, b):
    a = vn(a); b = vn(b); c = cross(a, b); d = dot(a, b)
    if d < -0.9999:
        ax = vn(cross(a, (1, 0, 0) if abs(a[0]) < 0.9 else (0, 1, 0)))
        return (ax[0], ax[1], ax[2], 0.0)
    return qn((c[0], c[1], c[2], 1.0 + d))
def T(t): r = t.rotation; return (r.x, r.y, r.z, r.w)
def V(t): v = t.translation; return (v.x, v.y, v.z)

# ---------- bone map: target -> (source, dir child target, dir child source, twist ref target, twist ref source, parent target)
M = {}
def add(t, s, ct=None, cs=None, rt=None, rs=None, parent=None): M[t] = (s, ct, cs, rt, rs, parent)
add('hips', 'pelvis', 'spine', 'spine_01', 'rightUpperLeg', 'thigh_r', None)
add('spine', 'spine_01', 'chest', 'spine_03', 'rightShoulder', 'clavicle_r', 'hips')
add('chest', 'spine_03', 'upperChest', 'spine_05', 'rightShoulder', 'clavicle_r', 'spine')
add('upperChest', 'spine_05', 'neck', 'neck_01', 'rightShoulder', 'clavicle_r', 'chest')
add('neck', 'neck_01', 'head', 'head', None, None, 'upperChest')
add('head', 'head', None, None, None, None, 'neck')
for S, s in (('left', 'l'), ('right', 'r')):
    add(S+'Shoulder', 'clavicle_'+s, S+'UpperArm', 'upperarm_'+s, None, None, 'upperChest')
    add(S+'UpperArm', 'upperarm_'+s, S+'LowerArm', 'lowerarm_'+s, S+'Hand', 'hand_'+s, S+'Shoulder')
    add(S+'LowerArm', 'lowerarm_'+s, S+'Hand', 'hand_'+s, S+'ThumbProximal', 'thumb_02_'+s, S+'UpperArm')
    add(S+'Hand', 'hand_'+s, S+'MiddleProximal', 'middle_01_'+s, S+'ThumbProximal', 'thumb_02_'+s, S+'LowerArm')
    for T_, s_ in (('Index', 'index'), ('Middle', 'middle'), ('Ring', 'ring'), ('Little', 'pinky')):
        add(S+T_+'Proximal', s_+'_01_'+s, S+T_+'Intermediate', s_+'_02_'+s, None, None, S+'Hand')
        add(S+T_+'Intermediate', s_+'_02_'+s, S+T_+'Distal', s_+'_03_'+s, None, None, S+T_+'Proximal')
        add(S+T_+'Distal', s_+'_03_'+s, None, None, None, None, S+T_+'Intermediate')
    add(S+'ThumbMetacarpal', 'thumb_01_'+s, S+'ThumbProximal', 'thumb_02_'+s, None, None, S+'Hand')
    add(S+'ThumbProximal', 'thumb_02_'+s, S+'ThumbDistal', 'thumb_03_'+s, None, None, S+'ThumbMetacarpal')
    add(S+'ThumbDistal', 'thumb_03_'+s, None, None, None, None, S+'ThumbProximal')
    add(S+'UpperLeg', 'thigh_'+s, S+'LowerLeg', 'calf_'+s, S+'Foot', 'foot_'+s, 'hips')
    add(S+'LowerLeg', 'calf_'+s, S+'Foot', 'foot_'+s, None, None, S+'UpperLeg')
    add(S+'Foot', 'foot_'+s, S+'Toes', 'ball_'+s, None, None, S+'LowerLeg')
    add(S+'Toes', 'ball_'+s, None, None, None, None, S+'Foot')

MANNY = '/Game/Characters/Heroes/Mannequin'
L = MANNY + '/Animations/Locomotion'; A = MANNY + '/Animations/Actions'
CLIPS = {
    'lyra_rifle_idle': L + '/Rifle/MM_Rifle_Idle_Hipfire', 'lyra_rifle_scan': L + '/Rifle/MM_Rifle_IdleBreak_Scan',
    'lyra_rifle_fidget': L + '/Rifle/MM_Rifle_IdleBreak_Fidget', 'lyra_rifle_ads': L + '/Rifle/MM_Rifle_Idle_ADS',
    'lyra_rifle_reload': A + '/MM_Rifle_Reload', 'lyra_rifle_equip': A + '/MM_Rifle_Equip',
    'lyra_pistol_idle': L + '/Pistol/MM_Pistol_Idle_Hipfire', 'lyra_pistol_scan': L + '/Pistol/MM_Pistol_IdleBreak_Scan',
    'lyra_pistol_reload': A + '/MM_Pistol_Reload', 'lyra_pistol_equip': A + '/MM_Pistol_Equip' }
SRC_MESH = unreal.load_asset(MANNY + '/Meshes/SKM_Manny')
SRC_REF = P.get_reference_pose(SRC_MESH.get_editor_property('skeleton'))
FPS = 30

def run(op):
    mesh = unreal.load_asset('/Game/CB/Operators/%s/%s/SkeletalMeshes/%s' % (op, op, op))
    if not mesh: log('%s no mesh' % op); return
    skel = mesh.get_editor_property('skeleton')
    tref = P.get_reference_pose(skel)
    tnames = set(str(n) for n in P.get_bone_names(tref))
    bones = [b for b in M if b in tnames]
    # world reference rotations / positions
    TR = {b: P.get_bone_pose(tref, b, WS) for b in tnames}
    SR = {}
    def sref(n):
        if n not in SR: SR[n] = P.get_bone_pose(SRC_REF, n, WS)
        return SR[n]
    # alignment: target ref basis -> source ref basis
    ALIGN = {}
    for b in bones:
        s, ct, cs, rt, rs, _ = M[b]
        if ct and cs and ct in tnames:
            dt = vn([y - x for x, y in zip(V(TR[b]), V(TR[ct]))]); ds = vn([y - x for x, y in zip(V(sref(s)), V(sref(cs)))])
            if rt and rs and rt in tnames:
                st = [y - x for x, y in zip(V(TR[b]), V(TR[rt]))]; ss = [y - x for x, y in zip(V(sref(s)), V(sref(rs)))]
                ALIGN[b] = qm(q_from_basis(ds, ss), qi(q_from_basis(dt, st)))
            else:
                ALIGN[b] = q_arc(dt, ds)
        else:
            ALIGN[b] = ALIGN.get(M[b][5], (0, 0, 0, 1))
    TLOC = {b: P.get_bone_pose(tref, b, LS) for b in bones}
    out = '/Game/CB/Operators/%s/Lyra' % op
    for key, path in CLIPS.items():
        src = unreal.load_asset(path)
        if not src: continue
        n = max(2, int(round(src.get_play_length() * FPS)) + 1)
        tracks = {b: ([], [], []) for b in bones}
        opt = unreal.AnimPoseEvaluationOptions()
        for f in range(n):
            t = min(src.get_play_length(), f / FPS)
            ap = P.get_anim_pose_at_time(src, t, opt)
            G = {}
            for b in bones:
                s = M[b][0]
                sw = T(P.get_bone_pose(ap, s, WS)); swr = T(sref(s))
                G[b] = qn(qm(qm(sw, qi(swr)), qm(ALIGN[b], T(TR[b]))))
            for b in bones:
                par = M[b][5]
                pg = G[par] if par in G else ((0, 0, 0, 1) if par is None else T(TR[par]))
                lq = qn(qm(qi(pg), G[b]))
                tl = TLOC[b]
                tracks[b][0].append(tl.translation)
                tracks[b][1].append(unreal.Quat(lq[0], lq[1], lq[2], lq[3]))
                tracks[b][2].append(tl.scale3d)
        name = '%s_%s' % (op, key)
        dst = out + '/' + name
        if eal.does_asset_exist(dst): eal.delete_asset(dst)
        fac = unreal.AnimSequenceFactory(); fac.set_editor_property('target_skeleton', skel)
        seq = tools.create_asset(name, out, unreal.AnimSequence, fac)
        ctl = seq.get_editor_property('controller')
        ctl.open_bracket(unreal.Text('coombie retarget'))
        try: ctl.initialize_model()
        except Exception: pass
        ctl.set_frame_rate(unreal.FrameRate(FPS, 1))
        ctl.set_number_of_frames(unreal.FrameNumber(n - 1))
        for b in bones:
            try: ctl.add_bone_curve(b)
            except Exception:
                ctl.add_bone_track(b)
            ctl.set_bone_track_keys(b, tracks[b][0], tracks[b][1], tracks[b][2])
        ctl.close_bracket()
        eal.save_loaded_asset(seq)
    log('%s done (%d bones)' % (op, len(bones)))

ops = [a for a in sys.argv[1:]] or ['op_breaker', 'op_cadi', 'op_ghost', 'op_havoc', 'op_ironclad', 'op_kasap', 'op_reis', 'op_sahin', 'op_spark', 'op_tox', 'op_valkyrie', 'op_warden']
for op in ops:
    try: run(op)
    except Exception as e:
        import traceback; log('%s FAILED %s %s' % (op, e, traceback.format_exc()[-600:]))
