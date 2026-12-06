# COOMBIE BODYCAM (UE 5.8)

COOMBIE'nin gerçekçi, bodycam tarzı FPS sürümü. Kod: `Source/coombiebodycam/`.

## Sınıflar
| Dosya | Görev |
|---|---|
| `CBTypes` | Web sürümünden taşınan veriler: 12 operatör, 6 zombi tipi, silahlar, dalga kuralları |
| `CBCharacter` | Göğüse takılı bodycam: kamera gecikmesi, sallanma, eğilme (Q/E), geri tepme, nişan alma, fener, görüntü efektleri |
| `CBZombie` | Kovalama (NavMesh varsa onu, yoksa direkt), saldırı, özel yetenekler, kafadan vuruş, ragdoll |
| `CBGameMode` | Dalga yöneticisi (her 5 dalgada Behemoth, her 10 dalgada sürü) + PlayerStart yoksa test arenası |
| `CBHUD` | Bodycam ekran yazısı (REC, tarih/saat, operatör), sade cephane/dalga bilgisi |

## Kontroller
WASD hareket · Fare bakış · Sol tık ateş · Sağ tık nişan · Shift koş · Space zıpla · C/Ctrl çömel ·
R şarjör · Q/E eğil · F fener · **1 / 2 / 3** yetenekler (webdeki Q/E/R) · **H** kahraman bağırışı · Enter (ölünce) yeniden başla. Gamepad de bağlı.
Konsol: `CBOperator 0-11` operatör değiştirir (8 = REİS, 10 = KASAP, 4 = GHOST ...).

## Gerçekçi içerik ekleme (placeholder'lar otomatik gizlenir)
1. **Zombi:** `CBZombie`'den Blueprint türet → Mesh'e iskeletli zombi modeli + AnimBP ver (hız değişkeni = Velocity) →
   AttackMontage / sesler → `CBGameMode`'dan türetilmiş BP'de `ZombieClass` olarak seç.
   Kafadan vuruş için Physics Asset'te kafa kemiğinin adında `head` geçmeli.
2. **Silah:** `CBCharacter`'dan Blueprint türet → `WeaponMesh`'e statik silah modeli, FireSound, ImpactFX, BloodFX, BulletHoleDecal.
3. **Harita:** kendi haritana PlayerStart + NavMeshBoundsVolume koy; arena otomatik kurulmaz, zombiler NavMesh ile yürür.

## Haritalar
`SourceArt/Maps/*.json` web oyunundaki 20 haritanın birebir dökümü (aynı seed, aynı yerleşim).
`SourceArt/cb_build_world.py` hepsini `/Game/CB/Maps/L_<Ad>` olarak kurar. Oyun içi konsol: `CBMap harbor`, `CBMap lunapark` …
Tek haritayı yeniden kurmak için script başındaki `ONLY_MAPS = ["city"]` ve `REBUILD_MAPS = True`.
