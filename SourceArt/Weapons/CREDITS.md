# Weapon models & textures

- Models: **CC0 Flat Guns West / East** — https://opengameart.org/content/cc0-flat-guns-west , https://opengameart.org/content/cc0-flat-guns-east
  (mirrored in github.com/petroulacl/fps-asset-kit). License: CC0.
  Converted by `scripts/weapons/convert-guns.mjs` (creased normals, box UVs, grip-origin, +Z barrel).
- Melee models (`melee_*.glb`): **CC0 Flat Shaded Melee Weapons** by Pichuliru — https://opengameart.org/content/cc0-flat-shaded-melee-weapons . License: CC0.
  Converted by `scripts/weapons/convert-melee.py` (palette baked to vertex colours, grip-origin, +Z tip).
- `melee_kabar.glb`: single knife extracted from Sketchfab **Fighting Ka-Bar knifes** by vitvitskyi — CC BY 4.0 (see `SourceArt/Sketchfab/CREDITS.md`).
- Textures (`tex/`): **ambientCG Metal055A, Wood092** — https://ambientcg.com — License: CC0.

## Sketchfab (CC BY 4.0) — real textured firearms (2026-12-13)
- `sfw_pistol_m9.glb` — "Beretta M9" by emran.bayati — https://sketchfab.com/3d-models/d1200d9aa28f466484f7d3fdd7724e76
- `sfw_rifle_ak.glb` — "AK-47S" by Frostoise — https://sketchfab.com/3d-models/07065c43bdb2459ca8faf7a99b075b9b
- `sfw_lmg_m249.glb` — "M249 Machine Gun" by Buce — https://sketchfab.com/3d-models/bf0105376a2d4c37926f3ce95316460d
- `sfw_shotgun_870.glb` — "Remington 870 Shotgun" by milinam2002 — https://sketchfab.com/3d-models/6db0ad4764d14eee8f063eea3600071b
- `sfw_shotgun_m4super.glb` — "M4 Super 90 (JW2) Brand-Friendly version" by haoliu95 — https://sketchfab.com/3d-models/7e472e24152246708cac8b6f1613c7a8
- `sfw_sniper_hunting.glb` — "Hunting Rifle" by Tnkii — https://sketchfab.com/3d-models/5df7cc598b134b1cb19d41669df05c4b
Re-oriented (muzzle +Z, Y up), scaled to real length, origin moved to the pistol grip, loose display parts (spare M9 magazine, deployed M249 bipod) removed, all primitives in one mesh.
- `sfw_smg_mp5.glb` — "HK MP5 SMG" by dani-zzz (CC BY 4.0) — https://sketchfab.com/3d-models/fad0226e1dcf4af180f707a5509d3a4e (muzzle +Z, 70 cm, origin at the grip top)
- `sfw_smg_mp7.glb` — "H&K MP7 A1" by Trinitite_Studio (CC BY 4.0) — https://sketchfab.com/3d-models/27cd4b48fb14451c86adad4c559082d6 (muzzle +Z, origin at the grip top, stray part removed)
- `sfw_rpk.glb` — "Rpk74M" by petresco (CC BY 4.0) — https://sketchfab.com/3d-models/e2a9707c19954e9882ed6448e28553d9
- `sfw_pkm.glb` — "PKM Machine Gun" by futureoverhope (CC BY 4.0) — https://sketchfab.com/3d-models/79bc67a78b434e65950f0257fe5f09a5
- `sfw_minigun.glb` — "M134 handheld (Minigun)" by boriseviav (CC BY 4.0) — https://sketchfab.com/3d-models/8f008c3e18934707a834cde8c72364f5
- `sfw_deagle.glb` — "golden desert eagle" by javadbayat (CC BY 4.0) — https://sketchfab.com/3d-models/557806c2e7ba476085281a94b91cfc89 (spare magazines, rounds, suppressor and loose parts removed)
- `sfw_p90.glb` — "P90" by Rotuma (CC BY 4.0) — https://sketchfab.com/3d-models/82d8b9f1e02b48f9b012698dcfa3352b
- `sfw_magnum.glb` — "revolver magnum 44 smith wesson" by Hafed.72 (CC BY 4.0) — https://sketchfab.com/3d-models/8e16eb621da3430a8d7d2bebe5cd1ca2
- `sfw_usp.glb` — "Heckler & Koch USP Pistol" by Urpo (CC BY 4.0) — https://sketchfab.com/3d-models/972e3643000246e8959a6df509557bcc
- `sfw_m1911.glb` — "Colt 1911" by hungdo (CC BY 4.0) — https://sketchfab.com/3d-models/e9c4fa703b6f4b388d84068c417da642
- `sfw_flare.glb` — "Flare Gun" by soidev (CC BY 4.0) — https://sketchfab.com/3d-models/ca3695b7ecaf4e35a8b3f2e1ffb84c2c (loose flares removed, barrel levelled)
- `sfw_nailgun.glb` — "Silent Nail Gun" by kutejnikov (CC BY 4.0) — https://sketchfab.com/3d-models/92469b95a180407e87d2eb7dbc12c6f1
- `sfw_hk416.glb` — "HK 416 A7 (free download)" by r4m (CC BY 4.0) — https://sketchfab.com/3d-models/a16768f0ffa24737a4fe324a411cfbd9 (loose magazine and rounds removed)
- `sfw_krinkov.glb` — "Krinkov - AKS-74u" by fdfxd2 (CC BY 4.0) — https://sketchfab.com/3d-models/9f88c016b5524e36850e1961a249dbf1
- `sfw_scar.glb` — "FN Scar-L Assault Rifle" by Hitansh_3DArtist (CC BY 4.0) — https://sketchfab.com/3d-models/ea1823de59684fd596d9f6726382f948
- `sfw_g36c.glb` — "H&K G36C SMG" by itsmeskylar (CC BY 4.0) — https://sketchfab.com/3d-models/c47b2d33ed4d4627bc681f5c3f58e272 (straightened, was modelled at an angle)
- `sfw_aug.glb` — "Steyr AUG A3" by mobzver3d (CC BY 4.0) — https://sketchfab.com/3d-models/62ca412c88a64c0287774496b7f351fc
- `sfw_m14.glb` — "M14 eBR" by gergilin (CC BY 4.0) — https://sketchfab.com/3d-models/c2f9be5c343242bba8791067768906b9
- `sfw_g3.glb` — "Hk G3 Rifle / Game ready" by best3deu (CC BY 4.0) — https://sketchfab.com/3d-models/2cd63366353b4e8fbc9eff81b1fe922f (duplicate copy, suppressor/bipod, smoke plane and loose magazine removed)
- `sfw_ump.glb` — "SMG_H&K UMP" by NanouJune (CC BY 4.0) — https://sketchfab.com/3d-models/3a23df833a0945c2bd1fc13c3c6c7887 (grey copy kept - the other copy is a red skin)
- `sfw_thompson.glb` — "M1A1 Thompson" by MaX3Dd (CC BY 4.0) — https://sketchfab.com/3d-models/bbeb0c969a084525940c27bbaccb666c (loose cartridge removed)
- `sfw_skorpion.glb` — "Vz.61 Skorpion" by Maxim_Van_Daele (CC BY 4.0) — https://sketchfab.com/3d-models/403a48e300b944bfbee04b1dda17ff62
- `sfw_uzi.glb` — "Uzi submachine gun" by emelyarules (CC BY 4.0) — https://sketchfab.com/3d-models/a171fe5e3cf74608a19d1566114ac1ec
- `sfw_double_barrel.glb` — "Double Barrel Shotgun" by Pepego (CC BY 4.0) — https://sketchfab.com/3d-models/04741a40f2224cffafc343b0236d5bbe (barrels and stock cut down to a sawn-off for "Kesik Namlu")
- `sfw_spas12.glb` — "The Franchi SPAS-12" by ecler (CC BY 4.0) — https://sketchfab.com/3d-models/dfb4e1671b5b49e7b8a54cd120fc4d9f (loose shell removed)
- `sfw_saiga12.glb` — "Saiga-12" by 42manako (CC BY 4.0) — https://sketchfab.com/3d-models/2f2cce6204f14a9e8f7812141e8d63a4
- `sfw_aa12.glb` — "AA-12 Redesign" by Naudaff3D (CC BY 4.0) — https://sketchfab.com/3d-models/c68a127798084ca7b302d6066bc23a25
- `sfw_m79.glb` — "M79 Grenade Launcher" by denis1.eremin (CC BY 4.0) — https://sketchfab.com/3d-models/f1309916894a45e3ae6eb24f17f728d4
- `sfw_awm.glb` — "AWM" by erhanmatur (CC BY 4.0) — https://sketchfab.com/3d-models/bacc05ad5c074c9daa3aa7ca02766a6c
- `sfw_railgun.glb` — "Rail Gun Rifle" by iedalton (CC BY 4.0) — https://sketchfab.com/3d-models/9e4dc746a5fe4adfb945caf37cf1dd78 (outline shell and sling removed)
- `sfw_m60.glb` — "M60 Light Machine Gun" by Badboy17Aiden (CC BY 4.0) — https://sketchfab.com/3d-models/cbf408387dc94a30abe11afb3698ac13 (bipod legs and side ammo box removed)
- `sfw_m32.glb` — "M32 GREANDE LAUNCHER Low Poly" by aBraM_ (CC BY 4.0) — https://sketchfab.com/3d-models/f583d2be3ca6474cb2c32cb485656d7b
- `sfw_vector.glb` — "KRISS VECTOR" by antoniocastro (CC BY 4.0) — https://sketchfab.com/3d-models/79c37c9eedc444d8a146043045e7cf3e
- `sfw_mac10.glb` — "MAC-10 SMG" by steingames (CC BY 4.0) — https://sketchfab.com/3d-models/6088d10972c247db96297b13f3cccbb1
- `sfw_barrett.glb` — "low-poly Barrett M82 A1" by DU1701 (CC BY 4.0) — https://sketchfab.com/3d-models/bb0831f237494699b6651da9177d36e4 (loose magazine and cartridges removed)
- `melee_balyoz.glb` — "Sledgehammer" by dorbekdaw (CC BY 4.0) — https://sketchfab.com/3d-models/ea277f552249463a990466279dcffeaa
- `melee_katana.glb` — "Katana" by SuperiorOne (CC BY 4.0) — https://sketchfab.com/3d-models/aec45be9d79d4c0885c2ec7fb106fd4b (scabbard removed)
