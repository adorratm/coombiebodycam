# COOMBIE BODYCAM — 18:00 Sprint Planı

Tarih: 2026-12-06 · Hedef: görsel boşluk, eksik yetenek efektleri, opti

---

## Öncelik sırası

### P0 — C++ / runtime ✅ (derlendi)
| # | İş | Dosya | Durum |
|---|-----|-------|--------|
| 1 | Ghost blink + tema-uygun buff aura (Holy yerine smoke/cryo/shock) | `CBAbilityComponent.cpp` | ✅ |
| 2 | Breaker/Kasap Rampage trail (dust/blood/flash) | `CBAbilityComponent.cpp` | ✅ |
| 3 | Turret spawn VFX + metal/emissive mat | `CBTurret.cpp` | ✅ |
| 4 | Weather Count ~1800 → ~550–700 | `CBWeather` / `CBAtmosphere` | ✅ |
| 5 | Uzak zombie TickInterval LOD | `CBZombie.cpp` | ✅ |
| 6 | Dash efektleri (shadow/brutal/kinetic) | `CBAbilityComponent.cpp` | ✅ |
| 7 | Beam (Ironclad R) spawn + tick polish | `CBAbilityComponent.cpp` | ✅ |
| 8 | FP tüfek/tabanca tutuş arketipi | `CBCharacter.cpp` | ✅ (önceki) |

### P1 — Harita doluluk (script hazır, rebuild gerekir)
| # | İş | Dosya | Durum |
|---|-----|-------|--------|
| 9 | Bina cephe dark inset + plinth | `cb_build_world.py` `op_building` | ✅ script |
| 10 | Window → dark recess (float glass yok) | `op_window` | ✅ script |
| 11 | Street prop densify (`densify_street_props`) | `cb_build_world.py` | ✅ script |
| 12 | City rebuild (`ONLY_MAPS=["city"]`, `REBUILD_MAPS=True`) | Editor Python | ⏳ çalıştır |

**Rebuild komutu (Editor’da):**  
`ONLY_MAPS = ["city"]` ve `REBUILD_MAPS = True` yap → `cb_build_world.py` çalıştır.

### P2 — Görsel bug / sonraki
| # | İş | Durum |
|---|-----|--------|
| 13 | Lobby yüz delikleri | kısmi (sanitize; asset reimport gerekir) |
| 14 | Silah krem-tuğla | kısmi (Interchange MID) |
| 15 | Ağaç → gerçek foliage mesh | ⏳ |
| 16 | Niagara ability kit | ⏳ |

### P3 — Opti backlog
| # | İş |
|---|-----|
| 17 | SkyLight realtime capture kapat |
| 18 | Ability PointLight tavanı |
| 19 | Lobby AlwaysTickPose yalnız görünürken |

---

## Tespit özeti

### Haritalar neden boş / kalitesiz?
- JSON `window` op’ları eskiden no-op’tu (~City %60+).
- `LAYOUT=1.55` geo’yu yayıp prop sayısını aynı bırakıyordu.
- Binalar düz küp kabuk; ağaçlar primitif.

### Yetenek görselleri
- Paylaşımlı `CBFx`/`CBVfx`; Ghost/Dash/Rampage/Turret zayıftı → güçlendirildi.
- Grenade/Zone/Heal/Lightning zaten doluydu.

### Opti
- Weather ISM düşürüldü; uzak zombie tick LOD eklendi.

---

## Bu sprintte teslim
1. Bu plan dosyası: `COOMBIE_18_PLAN.md`
2. Yetenek VFX + turret + beam polish (C++)
3. Weather + zombie opti (C++)
4. Map facade/densify script hazır
5. Editor yeniden açıldı — PIE ile yetenekleri dene

## Hemen sonra
1. City map rebuild (script bayrakları)
2. Hospital / Fortress densify
3. Lobby yüz asset fix
