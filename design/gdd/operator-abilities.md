# Operator Abilities (realistic kit)

> **Status**: In Design
> **Author**: adorratm + Claude (design-system flow, full tier)
> **Last Updated**: 2026-12-09
> **Last Verified**: 2026-12-09
> **Implements Pillar**: Bodycam realism — everything the camera sees could exist in a real police/army/rescue unit

## Summary

Every operator carries three pieces of real equipment (Q / E / R) and one shouted
order (H). The sci-fi and fantasy kit (orbital laser, witch brews, lightning storms,
teleports, holographic domes) is replaced by gear a real unit would carry.

> **Quick reference** — Layer: `Feature` · Priority: `Vertical Slice` · Key deps: `Zombie Roster`, `VFX`, `First-person arms`

## Overview

The existing data-driven ability pipeline (`FCBAbilityDef` → `ECBAbilityEffect`) stays.
Each ability is re-specified as a real device with a physical object the player sees
(thrown, placed, fired or held), a sound, and a readable effect. New effect types are
added only where no existing one can carry the device (flamethrower, chainsaw,
grapple, placed barricades, mines, call-in strikes from off-map assets).

## Player Fantasy

"I'm a specialist in a real unit." The power comes from preparation and timing, not
magic: you lob a flashbang through a door, string razor wire across an alley, call a
mortar on a horde. The bodycam shows your hands doing it.

## Detailed Design

### Core Rules

1. Every Q/E/R is one physical item: thrown (arc + bounce), placed (ghost preview,
   valid on walkable ground only), fired (projectile/hitscan) or held (channel, the
   weapon is lowered while active).
2. Thrown items use real fuses: frag 3.5 s (cookable by holding), flashbang 1.5 s,
   smoke 1 s, molotov on impact.
3. Placed items have health; zombies can destroy them (razor wire, sandbags,
   turret, medical station).
4. Call-ins (mortar, air support, helicopter) have a visible warning: red smoke
   marker, then whistle/engine audio, then impact after a fixed delay.
5. Shouts (H) keep their Turkish one-liners and become radio/voice orders with a
   squad-wide effect.

### Kit per operator

| Operator | Q | E | R (ultimate) | H (shout) |
|---|---|---|---|---|
| Ironclad (heavy) | Parça bombası (frag, cookable) | Balistik kalkan duvarı (deployable shield wall) | M2 ağır makineli mevzi (manned tripod HMG) | Omuz darbesi (shove + knockback) |
| Valkyrie (medic) | İlk yardım çantası (thrown, heal over time area) | Adrenalin iğnesi | Sahra sağlık istasyonu (placed, heals + revives) | Kalk lan ayağa (revive) |
| Breaker (breacher) | Omuz hamlesi (charge) | Flaş bombası | Kapı kırma patlayıcısı (shaped breaching charge, cone blast) | Çekil önümden (long charge) |
| Tox (chemical) | Biber gazı bombası (CS, slows + blinds) | Gaz maskesi + duman perdesi | Kimyasal mayın tarlası (3 mines) | Kokunu sevsinler (gas cloud) |
| Ghost (marksman) | Sis bombası (zombies lose target) | Hedef işaretleme (crit + damage on marked) | Sessiz infaz (bullet-time headshots on nearest N) | Görmedin beni |
| Spark (electrician) | Şok kapanı (taser trap, arc stun) | Taser tabancası (chains 3) | Projektör + jeneratör (blinding floodlight, stuns) | Elektrik faturası (big arc) |
| Warden (engineer) | Otomatik taret | Dikenli tel (razor wire: slow + bleed) | Kum torbası mevzisi (cover, -65% damage inside) | Burası benim mahallem |
| Havoc (firefighter) | Molotof | Benzin bidonu (placed, shoot to explode) | Alev makinesi (6 s channel) | Yak lan hepsini (fire line) |
| Reis (commander) | Havan atışı (3 rounds, warning smoke) | Siper al (team armor + fire rate) | Hava desteği (jet strafing run along aim line) | Ananı da al git (artillery 3 shells) |
| Şahin (pilot) | Keşif dronu (quadcopter, drops grenades) | Kanca halat (grapple to ledges/roofs — parkour) | FPV kamikaze dronları (5) | Hadi lan oradan (helicopter door-gunner pass) |
| Kasap (butcher) | Satır darbesi | Kan hırsı | Motorlu testere (6 s channel) | Gel buraya gel (meat bait pulls zombies) |
| Cadı (field doctor) | Asit şişesi | Sıvı azot tüpü (freeze area) | Sakinleştirici dart tabancası (chains 8) | Saha ameliyatı (team heal) |

### States and Transitions

Ready → (press) Aiming [aimed items only] → (release) Committed → Active [channels /
placed items] → Cooldown → Ready. Cancel (right click) from Aiming returns to Ready with
no cooldown. Being downed interrupts Active channels and starts the cooldown.

### Interactions with Other Systems

- **Zombie Roster**: smoke breaks line of sight (Stalker/Screamer specials cancel),
  flashbang/floodlight stun all but Tank/Boss (half duration), razor wire stops
  Runners and Crawlers, sandbags block Spitter acid.
- **Maps**: grapple anchors are ledges/roof edges tagged `CB_Climb`; placed items need
  walkable ground; call-ins need open sky above the marker (no strike indoors).
- **First-person arms**: throw / place / hold animations on the arms kit.

## Formulas

- Fuse damage falloff: `D(r) = Dmax * (1 - (r/R)^1.5)`, r ≤ R.
- Cooked frag: remaining fuse = 3.5 s − hold time; held past 3.5 s explodes in hand (half damage to self).
- Channel cost: weapon lowered; move speed × 0.8 while channelling.
- Placed item HP: `HP = base * (1 + 0.15 * (level − 1))`.

## Edge Cases

- Thrown item landing in water: frag/smoke work, molotov fizzles.
- Grapple target lost mid-pull (anchor destroyed): player keeps momentum, no damage.
- Call-in marker placed under a roof: strike refused, cooldown not spent, HUD says "Açık alan gerekli".
- Two medical stations: only the newest heals.

## Dependencies

Zombie Roster (stun/LOS rules), VFX (explosion, smoke, fire, sparks), Arms kit
(throw/place/hold), Maps (climb anchors, open-sky test), Audio.

## Tuning Knobs

Cooldowns, radii, damage, fuse times, placed-item HP, call-in delay, channel length —
all in `CBAbilityData.cpp` per operator and level (1–5).

## Visual/Audio

No art bible exists yet; drafted from the bodycam realism pillar.
- Explosions: bright flash (1–2 frames), dust/debris cone along the surface normal,
  lingering grey smoke, scorch decal, camera shake by distance.
- Smoke/gas: volumetric-looking sprite stacks that drift with wind, coloured
  (CS = pale yellow-white, signal = red, chemical = green-grey).
- Fire: flipbook flames + heat glow light, burning decal, embers.
- Electricity: short, jittery white-blue arcs (not long lightning), spark bursts.
- Every placed item is a real mesh (turret, wire coil, sandbag ring, generator + lamp).

## UI Requirements

Ability bar keeps 4 slots with cooldown sweep; aimed items show the existing ring;
placed items show a green/red ghost; call-ins show the warning marker on the HUD compass.

## Acceptance Criteria

- No ability uses magic visuals (no glowing runes, beams from space, teleports).
- Each ability has a visible physical object and a sound.
- All 48 abilities castable at level 1 and 5 without errors; FPS on Kalite stays above 60 with 3 abilities active at once.
