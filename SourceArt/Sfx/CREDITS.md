# SFX Credits — CC0 / Public Domain

All bundled samples are Creative Commons CC0 (public domain dedication).
No attribution is legally required; credits kept here for provenance.

## Weapons (field recordings)

- **Source:** [The Free Firearm Sound Library](https://opengameart.org/content/the-free-firearm-sound-library) (CC0), via github.com/petroulacl/fps-asset-kit
- **License:** CC0
- Trimmed to the first shot, mono, limited/normalized into `weapons/*.ogg`:
  rifle = AR-15 (D_32P), smg = Carl Gustav M45 (G_31P), shotgun = Benelli Nova (O_21P),
  sniper = Savage 10 .300 Blackout (T_27P), lmg = AK-47 (C_28P), pistol = Walther PPQ (X_39P)
- Previous set: [Gunshot Sounds](https://opengameart.org/content/gunshot-sounds) by Tabasco (CC0)

## Melee whooshes

- **Source:** [Swishes Sound Pack](https://opengameart.org/content/swishes-sound-pack) (OpenGameArt)  
- **License:** CC0  
- `weapons/melee.ogg`, `weapons/melee2.ogg`

## Zombies / monsters

- **Source:** [Zombies Sound Pack](https://opengameart.org/content/zombies-sound-pack) by artisticdude  
- **Source:** [Monster Sound Pack, Volume 1](https://opengameart.org/content/monster-sound-pack-volume-1) by Ogrebane  
- **License:** CC0  
- `zombie/*.ogg`

## Hits / impacts / UI / footsteps

- **Source:** [75 CC0 breaking / falling / hit sfx](https://opengameart.org/content/75-cc0-breaking-falling-hit-sfx) by rubberduck  
- **License:** CC0  
- Used for flesh hits, crit, kill, reload/empty metal, footstep, gem, level-up, ability

## Processing

Samples were converted to mono Ogg Vorbis (44.1 kHz) and loudness-normalized with ffmpeg for in-game use. Original packs remain CC0; derivatives inherit CC0.

## Radio voice lines (duster / dolmus / trafo calls, gunship sortie lines)

- `voice/duster_*.ogg`, `voice/dolmus_*.ogg`, `voice/trafo_*.ogg`, `voice/hover_*.ogg`
- Synthesized with Piper TTS, voice `tr_TR-dfki-medium` (https://huggingface.co/rhasspy/piper-voices)
- Voice dataset: DFKI MaryTTS Turkish (https://github.com/marytts/dfki-ot-data/), licensed **CC BY-NC-SA 4.0**
- Radio processing (band-pass, compression, static) with ffmpeg
- Note: non-commercial licence — re-record or replace these lines before any paid release.

- `weapons/mag_out|mag_in|slide.wav`: cut from "Handgun Reload Sound Effect" by zer0_sol (opengameart.org/content/handgun-reload-sound-effect), CC0.
- `weapons/rifle_mag_out|rifle_mag_in|rifle_bolt.wav`: cut from "Gun reload sounds" by SpringySpringo (opengameart.org/content/gun-reload-sounds), CC0.
