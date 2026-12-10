# Run in the editor:  py ".../cb_mixamo_myretarget.py" [op_x ...]  (also run by cb_startup_once.py with the 'mixamo' flag)
# Our own rotation retarget of Mixamo clips (SourceArt/Mixamo/Player) onto the Rocketbox operators. The IK Retargeter gets the arms
# wrong on these glTF rigs (0.01-scaled hips), so this maps bone by bone in world space:
#   target_world(b) = src_world(s) * inv(src_ref_world(s)) * align(b) * tgt_ref_world(b)
# where align(b) turns the target's T-pose bone onto the source's A-pose bone (direction + twist reference).
import sys, math, unreal
P = unreal.AnimPoseExtensions
WS = unreal.AnimPoseSpaces.WORLD
LS = unreal.AnimPoseSpaces.LOCAL
eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
def log(m): unreal.log('COOMBIE MXRTG: ' + str(m))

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

# ---------- source: SourceArt/Mixamo/Player/*.fbx (exported "without skin") imported onto a Mixamo skeleton
import os
PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
PLAYER = os.path.join(PROJECT, 'SourceArt', 'Mixamo', 'Player')
SRC_DIR = '/Game/CB/Mixamo/Player'

def mixamo_skeleton():
    """a Mixamo-rigged zombie skeleton; returns (mesh, skeleton, bone prefix) - prefix is 'mixamorig:', 'mixamorig_' or ''"""
    for root in ('/Game/CB/Zombies', '/Game/CB'):
        for p in eal.list_assets(root, recursive=True, include_folder=False):
            a = eal.load_asset(p)
            if isinstance(a, unreal.Skeleton):
                sk = a
            elif isinstance(a, unreal.SkeletalMesh):
                sk = a.get_editor_property('skeleton')
            else:
                continue
            names = [str(n) for n in P.get_bone_names(P.get_reference_pose(sk))]
            for n in names:
                if n.endswith('Hips') and (n[:-4] + 'LeftUpLeg') in names and (n[:-4] + 'Spine2') in names:
                    return a, sk, n[:-4]
    return None, None, None

SRC_MESH, SRC_SKEL, X = mixamo_skeleton()
if SRC_SKEL is None:
    raise RuntimeError('no Mixamo skeleton under /Game/CB/Zombies (run cb_build_world.py first)')
SRC_REF = P.get_reference_pose(SRC_SKEL)
log('mixamo source skeleton %s prefix %r' % (SRC_SKEL.get_name(), X))
# ---------- bone map: Rocketbox target <- Mixamo source (mixamorig:*)
M = {}
def add(t, s, ct=None, cs=None, rt=None, rs=None, parent=None): M[t] = (s, ct, cs, rt, rs, parent)
add('hips', X+'Hips', 'spine', X+'Spine', 'rightUpperLeg', X+'RightUpLeg', None)
add('spine', X+'Spine', 'chest', X+'Spine1', 'rightShoulder', X+'RightShoulder', 'hips')
add('chest', X+'Spine1', 'upperChest', X+'Spine2', 'rightShoulder', X+'RightShoulder', 'spine')
add('upperChest', X+'Spine2', 'neck', X+'Neck', 'rightShoulder', X+'RightShoulder', 'chest')
add('neck', X+'Neck', 'head', X+'Head', None, None, 'upperChest')
add('head', X+'Head', None, None, None, None, 'neck')
for S, s in (('left', 'Left'), ('right', 'Right')):
    add(S+'Shoulder', X+s+'Shoulder', S+'UpperArm', X+s+'Arm', None, None, 'upperChest')
    add(S+'UpperArm', X+s+'Arm', S+'LowerArm', X+s+'ForeArm', S+'Hand', X+s+'Hand', S+'Shoulder')
    add(S+'LowerArm', X+s+'ForeArm', S+'Hand', X+s+'Hand', S+'ThumbProximal', X+s+'HandThumb2', S+'UpperArm')
    add(S+'Hand', X+s+'Hand', S+'MiddleProximal', X+s+'HandMiddle1', S+'ThumbProximal', X+s+'HandThumb2', S+'LowerArm')
    for T_, s_ in (('Index', 'Index'), ('Middle', 'Middle'), ('Ring', 'Ring'), ('Little', 'Pinky')):
        add(S+T_+'Proximal', X+s+'Hand'+s_+'1', S+T_+'Intermediate', X+s+'Hand'+s_+'2', None, None, S+'Hand')
        add(S+T_+'Intermediate', X+s+'Hand'+s_+'2', S+T_+'Distal', X+s+'Hand'+s_+'3', None, None, S+T_+'Proximal')
        add(S+T_+'Distal', X+s+'Hand'+s_+'3', None, None, None, None, S+T_+'Intermediate')
    add(S+'ThumbMetacarpal', X+s+'HandThumb1', S+'ThumbProximal', X+s+'HandThumb2', None, None, S+'Hand')
    add(S+'ThumbProximal', X+s+'HandThumb2', S+'ThumbDistal', X+s+'HandThumb3', None, None, S+'ThumbMetacarpal')
    add(S+'ThumbDistal', X+s+'HandThumb3', None, None, None, None, S+'ThumbProximal')
    add(S+'UpperLeg', X+s+'UpLeg', S+'LowerLeg', X+s+'Leg', S+'Foot', X+s+'Foot', 'hips')
    add(S+'LowerLeg', X+s+'Leg', S+'Foot', X+s+'Foot', None, None, S+'UpperLeg')
    add(S+'Foot', X+s+'Foot', S+'Toes', X+s+'ToeBase', None, None, S+'LowerLeg')
    add(S+'Toes', X+s+'ToeBase', None, None, None, None, S+'Foot')



def import_player_clips():
    ui = unreal.FbxImportUI()
    ui.set_editor_property('import_mesh', False)
    ui.set_editor_property('import_animations', True)
    ui.set_editor_property('import_as_skeletal', True)
    ui.set_editor_property('skeleton', SRC_SKEL)
    ui.set_editor_property('mesh_type_to_import', unreal.FBXImportType.FBXIT_ANIMATION)
    tasks = []
    for f in sorted(os.listdir(PLAYER)):
        if not f.lower().endswith('.fbx'):
            continue
        key = os.path.splitext(f)[0]
        if eal.does_directory_exist(SRC_DIR + '/' + key) and eal.list_assets(SRC_DIR + '/' + key):
            continue
        t = unreal.AssetImportTask()
        t.set_editor_property('filename', os.path.join(PLAYER, f))
        t.set_editor_property('destination_path', SRC_DIR + '/' + key)
        t.set_editor_property('automated', True)
        t.set_editor_property('replace_existing', True)
        t.set_editor_property('save', True)
        t.set_editor_property('options', ui)
        tasks.append(t)
    if tasks:
        unreal.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX False')
        try:
            tools.import_asset_tasks(tasks)
        finally:
            unreal.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX True')
    clips = {}
    for f in sorted(os.listdir(PLAYER)):
        key = os.path.splitext(f)[0]
        for p in eal.list_assets(SRC_DIR + '/' + key, recursive=True, include_folder=False):
            a = eal.load_asset(p)
            if isinstance(a, unreal.AnimSequence):
                clips['mx_' + key] = p
                break
    return clips

CLIPS = import_player_clips()
log('mixamo source clips: %s' % ', '.join(sorted(CLIPS)))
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
    out = '/Game/CB/Operators/%s/Mixamo' % op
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
        ctl.open_bracket(unreal.Text('coombie mixamo retarget'))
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
