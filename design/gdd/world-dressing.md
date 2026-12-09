# World Dressing, Enterable Buildings & Parkour

> **Status**: In Design
> **Author**: adorratm + Claude (design-system flow, full tier)
> **Last Updated**: 2026-12-09
> **Last Verified**: 2026-12-09
> **Implements Pillar**: Bodycam realism — lived-in places you can move through

## Summary

Maps are built by the procedural generator from basic shapes and feel empty. This adds
dense props, enterable buildings with interiors, and parkour routes (low walls, ledges,
roof access) — City first, then Forest and Village, plus a light prop pass on every map.

> **Quick reference** — Layer: `Feature` · Priority: `Vertical Slice` · Key deps: `Map generator (cb_build_world.py)`, `Navigation`, `Grapple ability`

## Overview

Three layers per map: (1) clutter (cars, bins, barriers, debris, puddles, trees,
bushes, rocks), (2) enterable buildings (door openings, stairs, rooms, rooftop exits),
(3) parkour (vaultable < 110 cm, climbable ledges 110–220 cm tagged `CB_Climb`).

## Player Fantasy

Running through an apartment, up the stairwell and onto the roof while the horde
pours in below; vaulting a car bonnet to escape a Runner.

## Detailed Design

### Core Rules

- Every map gets a prop density target (props per 100 m²): City 6, Village 4, Forest 8 (vegetation).
- 30% of City buildings and 50% of Village houses are enterable: doorway, 1–4 floors,
  stair core, windows, roof hatch.
- Navigation mesh rebuilt so zombies follow players inside and up stairs.
- Vault: obstacle 50–110 cm high in front + Space → vault animation (0.5 s).
- Mantle/climb: ledge 110–220 cm + Space → climb up (0.9 s).

### States and Transitions

Walk/Run → (Space near low obstacle) Vault → Walk/Run; → (Space near ledge) Mantle → Stand on top.

### Interactions with Other Systems

Zombies (Runners vault, Crawlers fit under), Abilities (grapple anchors, open-sky test
for call-ins), Gore (blood decals on interior walls).

## Formulas

- Vault test: forward trace at 40 cm and 100 cm; top trace finds surface ≤ 110 cm, ≥ 60 cm depth free behind.
- Prop scatter: Poisson-disc with min spacing 2.5 m on sidewalks, 6 m on roads.

## Edge Cases

- Vault into a zombie: vault aborted, player stays.
- Doorway blocked by a placed barricade: zombies path around or attack it.

## Dependencies

Map generator script, free/CC0 prop meshes (Quaternius / Kenney CC0 or Fab free packs),
nav mesh, first-person vault animation.

## Tuning Knobs

Prop densities, enterable ratio, floors per building, vault/mantle heights.

## Visual/Audio

Wet asphalt with puddle decals (reflective), trash, wrecked cars, street lights,
interior lights flickering; footsteps change on interior floors.

## UI Requirements

Small vault/climb prompt when available (optional, off by default).

## Acceptance Criteria

- City: ≥ 10 enterable buildings reachable from spawn, ≥ 3 rooftop routes.
- No prop blocks a spawn or the nav path from spawn to the objective.
- FPS on Kalite ≥ 60 after dressing.
