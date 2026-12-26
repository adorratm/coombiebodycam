"""the living: one recipe per operator. body "quantum" = head on the realistic soldier body (parts = what he wears of it), else a full body of ours"""
S = "%s/%s"
M = "middleage_caucasian_male/middleage_lightskinned_male_diffuse.png"
MO = "old_caucasian_male/old_lightskinned_male_diffuse.png"
MY = "young_caucasian_male/young_lightskinned_male_diffuse.png"
MA = "middleage_african_male/middleage_darkskinned_male_diffuse.png"
F = "middleage_caucasian_female/middleage_lightskinned_female_diffuse.png"
FY = "young_caucasian_female/young_lightskinned_female_diffuse.png"
FY2 = "young_caucasian_female2/young_lightskinned_female_diffuse2.png"
FA = "young_african_female/young_darkskinned_female_diffuse.png"
FS = "young_asian_female/young_lightskinned_female_diffuse3.png"
FO = "old_caucasian_female/old_lightskinned_female_diffuse.png"
SHOW = ["Shirt_RolledUp", "Jeans_Tactic", "Quantum_Arms"]


def lr(k, w):
    return {k % "l": w, k % "r": w}


OPS = {
    "op_ironclad": dict(alive=1, body="quantum", parts=SHOW + ["Bulletproof", "Drops_1", "Holster_Hard", "Pistol_Leg"], gender=1, old=.12, muscle=.7, weight=.45, skin=M, hair="short04", hair_col=[.075, .06, .05], stubble=.9,
                        targets={"chin/chin-width-incr": .8, "chin/chin-prominent-incr": .5, "head/head-square": .7, **lr("cheek/%s-cheek-bones-incr", .5), "nose/nose-hump-incr": .4}, scars=[((3.4, 2.6, 2), (4.6, -3.2, 1.5), .16)], bulk=.0),
    "op_breaker": dict(alive=1, body="quantum", parts=SHOW + ["Bulletproof", "Drops_1"], gender=1, old=.25, muscle=.8, weight=.8, skin=M, hair=[], shaved=.5, hair_col=[.30, .13, .055], beard=1.0, flush=1.0, tone=[1.03, .97, .95],
                       targets={"head/head-round": .6, "neck/neck-scale-horiz-incr": .7, "nose/nose-scale-horiz-incr": .7, "nose/nose-width1-incr": .6, "chin/chin-width-incr": .6, "forehead/forehead-temple-incr": .4}, bulk=1.5),
    "op_warden": dict(alive=1, body="quantum", parts=SHOW + ["Bulletproof", "Cap", "Holster_Hard", "Pistol_Leg"], gender=1, old=.2, muscle=.85, weight=.5, race="african", skin=MA, gamma=1.0, hair=[], shaved=1.0, hair_col=[.035, .03, .028], beard=.55, stubble=1.0, flush=.15,
                      targets={"head/head-rectangular": .5, **lr("cheek/%s-cheek-bones-incr", .7), "chin/chin-width-incr": .5, "neck/neck-scale-horiz-incr": .4}, bulk=.8, arms=[.30, .20, .15]),
    "op_havoc": dict(alive=1, body="quantum", parts=SHOW + ["Drops_1", "Holster_Hard", "Pistol_Leg"], gender=1, old=.0, muscle=.55, weight=.3, skin=MY, hair="short03", hair_col=[.33, .11, .04], stubble=.35, burn=.55, grime=.5, flush=.7, tired=.8,
                     targets={"head/head-triangular": .7, "nose/nose-point-up": .5, "nose/nose-scale-vert-decr": .3, "eyes/l-eye-bag-incr": .4, "eyes/r-eye-bag-incr": .4, **lr("cheek/%s-cheek-volume-decr", .6)}, scars=[((-2.5, 3.5, 1), (-4.5, 1.5, 0), .14)], bulk=-.4),
    "op_reis": dict(alive=1, body="quantum", parts=SHOW + ["Holster_Hard", "Pistol_Leg"], gender=1, old=.62, muscle=.5, weight=.6, skin=MO, tone=[.95, .87, .80], hair="short02", hair_col=[.21, .19, .175], extra="jujube_newsboy_cap", dye_extra=[.15, .14, .12],
                    stubble=.8, tash=1.0, tash_w=.7, beard=0, wrinkle=1.3, tired=.8, targets={"nose/nose-hump-incr": .9, "nose/nose-scale-vert-incr": .6, "nose/nose-point-down": .4, "head/head-rectangular": .4, "eyes/l-eye-bag-incr": .5, "eyes/r-eye-bag-incr": .5}, bulk=.5),
    "op_kasap": dict(alive=1, body="quantum", parts=SHOW + ["Drops_1"], gender=1, old=.45, muscle=.7, weight=1.0, skin=M, tone=[1.0, .90, .84], hair=[], shaved=.35, hair_col=[.06, .05, .045], tash=1.0, tash_w=1.2, stubble=1.0, beard=0, flush=1.2, sweat=1.0, wrinkle=1.0,
                     targets={"head/head-fat-incr": .8, "neck/neck-double-incr": .9, "head/head-round": .5, "nose/nose-scale-horiz-incr": .8, "nose/nose-volume-incr": .4, "neck/neck-scale-horiz-incr": 1.0}, scars=[((1.0, 5.5, 2), (4.5, 3.6, 1), .18)], bulk=2.6),
    # ---- women: whole bodies of ours
    "op_valkyrie": dict(alive=1, gender=0, old=.1, muscle=.6, weight=.42, height=.55, skin=FY, hair="ponytail01", hair_col=[.42, .30, .15], top="male_casualsuit06", dye_top=[.30, .35, .39], kit=["Bulletproof", "Holster_Hard", "Pistol_Leg"],
                        shoes="culturalibre_male_boots", targets={"head/head-oval": .5, **lr("cheek/%s-cheek-bones-incr", .4)}),
    "op_ghost": dict(alive=1, gender=0, old=.05, muscle=.55, weight=.3, height=.6, skin=FY2, tone=[.96, .95, .97], hair="bob01", hair_col=[.03, .028, .03], top="male_casualsuit01", dye_top=[.055, .058, .065], kit=["Bulletproof", "Drops_1", "Holster_Hard", "Pistol_Leg"],
                     shoes="culturalibre_male_boots", targets={"head/head-diamond": .7, **lr("cheek/%s-cheek-bones-incr", .8), **lr("cheek/%s-cheek-volume-decr", .4), "nose/nose-scale-horiz-decr": .5}, tired=.9),
    "op_tox": dict(alive=1, gender=0, old=.3, muscle=.45, weight=.5, height=.45, race="asian", skin=FS, hair="short01", hair_col=[.05, .045, .04], top="male_worksuit01", dye_top=[.24, .27, .10], shoes="culturalibre_male_boots", targets={"head/head-round": .5}, grime=.7),
    "op_spark": dict(alive=1, gender=0, old=.05, muscle=.6, weight=.4, height=.5, race="african", skin=FA, gamma=1.0, hair="afro01", hair_col=[.045, .035, .03], top="male_casualsuit06", dye_top=[.36, .19, .08], kit=["Bulletproof", "Drops_1"], shoes="culturalibre_male_boots",
                     targets={"head/head-oval": .6}, grime=.6, flush=.2),
    "op_sahin": dict(alive=1, gender=0, old=.25, muscle=.6, weight=.42, height=.58, skin=F, tone=[.97, .90, .84], hair="braid01", hair_col=[.085, .055, .04], kit=["Bulletproof", "Holster_Hard", "Pistol_Leg"], kit_w=1.06, top="male_casualsuit01", dye_top=[.30, .26, .18], shoes="culturalibre_male_boots", targets={"nose/nose-hump-incr": .5, "nose/nose-scale-vert-incr": .3, "head/head-rectangular": .3}),
    "op_cadi": dict(alive=1, gender=0, old=.55, muscle=.4, weight=.3, height=.6, skin=F, tone=[.93, .92, .97], hair="long01", hair_col=[.13, .12, .13], top="donitz_monk_robe", dye_top=[.10, .055, .12], extra="donitz_monk_robe_hood_off", dye_extra=[.10, .055, .12], shoes="culturalibre_male_boots",
                    targets={"head/head-triangular": .6, "nose/nose-point-down": .5, "chin/chin-prominent-incr": .5, **lr("cheek/%s-cheek-bones-incr", .9), **lr("cheek/%s-cheek-volume-decr", .7)}, tired=1.3, wrinkle=1.0),
}
