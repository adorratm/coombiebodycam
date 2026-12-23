"""A27: where Lyra's weapon_r sits in hand_r space in the rifle idle (used to put the rifle into the soldier's hand).
-> Saved/cb_quantum_grip.txt"""
import os
import unreal
P = unreal.AnimPoseExtensions
W = unreal.AnimPoseSpaces.WORLD
out = []
for clip in ("Rifle/MM_Rifle_Idle_Hipfire", "Rifle/MM_Rifle_Crouch_Idle", "Rifle/MM_Rifle_Idle_ADS"):
    a = unreal.load_asset("/Game/Characters/Heroes/Mannequin/Animations/Locomotion/" + clip)
    p = P.get_anim_pose_at_time(a, 0.0, unreal.AnimPoseEvaluationOptions())
    names = [str(n) for n in P.get_bone_names(p)]
    h, w = P.get_bone_pose(p, "hand_r", W), P.get_bone_pose(p, "weapon_r", W)
    r = unreal.MathLibrary.make_relative_transform(w, h)
    out.append("%s %.2fs loc %s rot %s | hand_l %s | weapon %s" % (clip, a.get_play_length(), r.translation, r.rotation.rotator(), P.get_bone_pose(p, "hand_l", W).translation, w.translation))
sk = unreal.load_asset("/Game/CB/Quantum/SKM_Character_Skeleton")
n = [str(x) for x in P.get_bone_names(P.get_reference_pose(sk))]
out.append("quantum bones %d: %s" % (len(n), [x for x in n if "ik" in x or "weapon" in x or "thigh" in x or "ball" in x]))
open(os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Saved", "cb_quantum_grip.txt"), "w").write("\n".join(out))
