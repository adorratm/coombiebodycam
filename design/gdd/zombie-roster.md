# Zombie Roster & Attack Behaviours

> **Status**: In Design
> **Author**: adorratm + Claude (design-system flow, full tier)
> **Last Updated**: 2026-12-09
> **Last Verified**: 2026-12-09
> **Implements Pillar**: Bodycam realism — infected humans, readable threats

## Summary

14 zombie kinds exist in data but share 3 meshes and 7 animations, so they look and
attack alike. This design gives each kind its own silhouette, locomotion and attack
set, with telegraphs the player can read through a bodycam.

> **Quick reference** — Layer: `Core` · Priority: `Vertical Slice` · Key deps: `Animation (Mixamo)`, `AI`, `Operator Abilities`

## Overview

Each kind = mesh variant + scale + gait + attack set + special. Attacks are chosen by
distance and cooldown. Every attack has a wind-up the player can see and hear.

## Player Fantasy

Hearing a Screamer before seeing it, spotting a Crawler under a car, backing off from a
Tank's overhead slam — reading the horde and answering with the right tool.

## Detailed Design

### Core Rules

- Standing height of every mesh is normalised (170 cm × kind scale), feet on the ground.
- Gait per kind: shamble, jog, sprint, crawl, lumber.
- Attack set per kind (2–3 attacks), picked by range: grab/bite (0–1.2 m), swipe/punch
  (0–1.8 m), lunge/jump (2–5 m), ranged (spit/throw, 5–15 m).
- Telegraph: 0.3–0.9 s wind-up animation + vocal cue; heavy attacks add a ground mark.

### Roster

| Kind | Look | Gait | Attacks | Special |
|---|---|---|---|---|
| Grunt | Civilian | Shamble | Swipe, Bite (grab 0.8 s) | — |
| Runner | Lean civilian | Sprint | Lunge bite, Swipe | Vaults low cover |
| Crawler | Legless / prone | Crawl | Ankle bite (slow) | Hides under cars, small hitbox |
| Stalker | Dark, hunched | Sneak, then sprint | Pounce from 5 m (knockdown) | Quiet until 8 m |
| Screamer | Thin, open jaw | Jog | Scratch | Scream: calls horde, staggers player |
| Acid (Spitter) | Bloated throat | Shamble | Spit 12 m (acid puddle) | Keeps distance |
| Bloater | Huge belly | Lumber | Belly slam | Bursts into gas on death |
| Burner | Charred | Jog | Burning grab (ignites) | Leaves fire trail |
| Volt | Electrician gear | Jog | Shock grab (stun 0.4 s) | Arcs to wet ground |
| Hooker | Long arm | Shamble | Hook pull from 8 m | Drags the player in |
| Riot | Riot armour, shield | Walk | Shield bash (knockback) | Front armour 80% |
| Hive | Swollen back | Lumber | Swipe | Releases 3 small crawlers on death |
| Tank | 1.5× scale | Lumber | Overhead slam (AoE), Charge | Front armour, head weak point |
| Boss (Behemoth) | 1.9× scale | Lumber/run phases | Slam, Throw debris, Roar | 3 headshots rule |

### States and Transitions

Idle → Alerted (sound/sight) → Chase → Wind-up → Attack → Recover → Chase.
Stagger (hit react) interrupts Wind-up; Stun (flash/taser) interrupts all but Tank/Boss.

### Interactions with Other Systems

Abilities (stun/LOS rules), Gore (limb loss changes gait: no leg → crawl), Maps
(vault/climb low cover, doors).

## Formulas

- Attack choice: highest-priority attack whose range contains distance and whose cooldown is ready.
- Lunge speed: `v = dist / 0.45 s`, max 900 cm/s.
- Wave composition weights unchanged (`CBData`).

## Edge Cases

- Leg severed while running → switches to crawl gait immediately.
- Hook pull through a wall → pull cancelled if no line of sight.
- Grab while player downed → no grab, bite damage only.

## Dependencies

Mixamo animation import (walk variants, crawl, bite, neck bite, punch, kick, headbutt,
scream, mutant set), AI, Gore, Abilities.

## Tuning Knobs

Per kind: scale, speed, wind-up, recover, attack ranges/cooldowns, armour (`CBTypes.cpp`).

## Visual/Audio

Mesh tint/material variants per kind, per-kind vocal set, wind-up cue audible at 15 m,
heavy attacks shake the camera.

## UI Requirements

None new; hit direction indicator already exists.

## Acceptance Criteria

- Each kind identifiable by silhouette + gait from 20 m.
- No zombie clips into the ground; none taller than the player except Tank/Boss.
- Every attack has a visible wind-up ≥ 0.3 s.
