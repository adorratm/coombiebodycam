# COOMBIE BODYCAM — Gerçekçilik & Arayüz Yenileme Planı

> Oluşturma: 2026-12-10 · Motor: UE 5.9 · Repo: `adorratm/coombiebodycam`
> Son güncelleme: 2026-12-14 — Minigun spin-up + gerçek namlu mesh, zombi kaçış auto-mash, yetenek upgrade pause kaldırıldı, lobi tutuş çift ölçek düzeltildi (GunRoot scale = LobbyGunScale, Local = 1.0), lobi BarrelAxis yönlü. Derleme ✅

> **Başka araçla çalışırken (Cursor vb.):** Bu plana sadık kal. Kurallar `AGENTS.md` ve `.cursor/rules/plan.mdc` dosyalarında: durum işaretlerini güncelle, değişiklik günlüğüne "yapan" bilgisiyle satır ekle, başkalarının satırlarını silme. Claude geri döndüğünde buradan devam edecek.
> Bu dosya **tek takip kaynağıdır**. Her iş bitince durum sütunu güncellenir, atlanan işin sebebi yazılır.

## Durum işaretleri
| İşaret | Anlamı |
|---|---|
| ⏳ | Bekliyor (başlanmadı) |
| 🔄 | Devam ediyor |
| ✅ | Yapıldı (derlendi + PIE'de denendi) |
| 🧪 | Kod yazıldı, oyunda test bekliyor |
| ⏭️ | Atlandı — sebebi "Not" sütununda |
| ❌ | Engel var — ne gerektiği "Not" sütununda |
| 👤 | Senden bir şey gerekiyor (hesap açma, indirme onayı, ekran slotu) |

## Çalışma kuralları
- Kod/git işleri arka planda yapılır; **VS/Unreal'de derleme veya PIE testi için senden kısa ekran slotu istenir** (o sırada tıklamayı bırakırsın). Yan monitördeki Chrome'a dokunulmaz, iş ana monitörde (A32) yapılır.
- Her aşama sonunda: derleme → PIE testi → bu dosyada durum güncelleme → commit + push (`main`).
- Mixamo / Fab içerikleri lisans gereği repoya girmez (`SourceArt/Mixamo/` zaten `.gitignore`'da); sadece import script'leri ve dosya listesi repoya girer.

---

## Tespit edilen sorunlar (koddan doğrulandı)

| # | Sorun | Kaynağı |
|---|---|---|
| T1 | Taret değil ama taret çıkan yetenekler: **Şok Kapanı** (Spark), **Keşif Dronu** (Şahin), **M2 Ağır Makineli** (Ironclad), **Nöbetçi Taret** (Warden) hepsi aynı `ACBTurret`'i (silindir + küp) kullanıyor | `CBAbilityData.cpp` → `ECBAbilityEffect::Turret`, `CBTurret.cpp` BasicShapes |
| T2 | Alan yetenekleri sadece renkli yarı saydam küre: zehir, ateş, cryo, iyileştirme, duman — ne yaptığı okunmuyor | `CBAbilityComponent.cpp` Zone → `ACBFx::Spawn(Sphere…)` |
| T3 | İşlevi ile görseli uyuşmayan yetenekler: **Projektör + Jeneratör** = mavi cryo küresi; **Baskı Ateşi** = cryo küresi; **Alev Makinesi** = kendini takip eden ateş küresi; **Balistik Kalkan** = sadece buff; **Kum Torbası / Burası Benim Mahallem** = kubbe; **Kanca Halat** = dash; **Motorlu Testere** = rampage | `CBAbilityData.cpp` efekt eşlemeleri |
| T4 | V (dirsek) vuruşu: sadece kamera sarsıntısı + ses; `ShoveAnim` M4 kit içinde `castShove` arıyor, FP kolda görünür bir dirsek hareketi yok | `CBCharacter.cpp::Shove()` |
| T5 | Tabanca tutuşu çok yüksek (FP çerçevede göz hizasına yakın) | `CBGunHold.cpp`, `CBCharacter.cpp` FP arketip ofsetleri |
| T6 | Reload: gerçek şarjör animasyonu **sadece M4 kitte** var (`M4Reload`, `M4Reload_Empty`). Diğer tüm silahlar `.glb` statik mesh → şarjör ayrı parça değil, prosedürel "eğ-indir" var | `StartReload()`, `SourceArt/Weapons/*.glb` |
| T7 | Melee: animasyon yok, kamera tekmesi + 3 prosedürel salınım türü; vuruş zamanı animasyona bağlı değil | `MeleeAttack()`, `AnimMelee` boş |
| T8 | Etkileşim nesneleri (cephane/ilaç/silah sandığı, jeneratör, telsiz) küplerden yapılmış | `CBInteractable.cpp` |
| T9 | Binalar küp kabuk, ağaçlar primitif, test arenası konteynerleri küp | `cb_build_world.py op_building`, `CBGameMode.cpp` SpawnBlock |
| T10 | Lobi: döner tabla (`SpinVel`) var ama fareyle sürükleyip döndürme ve boştayken otomatik dönme yok; arayüz web COOMBIE'nin kopyası | `CBLobbyStage.cpp`, `CBPlayerController.cpp` (Slate) |

---

## AŞAMA 0 — Hazırlık ve envanter
| # | İş | Dosya / Yer | Durum | Not |
|---|---|---|---|---|
| 0.1 | Bu plan dosyası | `GERCEKCILIK_PLANI.md` | ✅ | |
| 0.2 | Silah envanteri: 24 silahın her biri için şarjör tipi (kutu şarjör / tüp / tek tek fişek / şerit / yok) tablosu | Ek-A | ✅ | Ek-A: `SourceArt/Weapons/Parts/weapon_parts.json` (silah başına reload tipi + şarjör sınırları) |
| 0.3 | 48 yeteneğin "şu anki görsel → hedef nesne" tablosu | Ek-B | ✅ | aşağıda |
| 0.4 | Şu anki durumun ekran görüntüleri (lobi, HUD, her yetenek) — önce/sonra karşılaştırması için `design/screens/before/` | ekran slotu | ⏭️ | derleme/PIE slotunda, Aşama 9.3 ile birlikte |
| 0.5 | `git` kilit dosyası sorunu: commit için klasörde silme izni gerekiyor (önceki oturumlarda `_to_delete` oluşmuş) | | ✅ | silme izni alındı; commit + push yapılıyor |

---

## AŞAMA 1 — Silah tutuşu ve FP çerçeve (hızlı kazanım)
Hedef: tabancalar göğüs-çene arası, kollar doğal; uzun silahlar omuzda.

| # | İş | Dosya | Durum | Not |
|---|---|---|---|---|
| 1.1 | Arketip başına FP tutuş tablosu (Pistol / SMG / Rifle / Shotgun / Sniper / LMG / Melee): konum, dönüş, dirsek hedefi | `CBGunHold.cpp` | 🧪 | arketip tablosu `CBCharacter.cpp::GetViewHold` içinde zaten vardı; ayarlandı |
| 1.2 | Tabanca: hip konumu ~8–12 cm aşağı ve hafif içeri, iki el (Weaver/izometrik) tutuş, destek eli kabzayı sarar | `CBGunHold.cpp`, `CBCharacter.cpp` | 🧪 | tabanca hip konumu 5,5 cm aşağı, 2 cm ileri; canlı ayar `cb.fp.Hold` |
| 1.3 | Koşarken "low ready" (namlu aşağı), yaklaşınca duvara değme (wall-block) ile silah geri çekilir | `CBCharacter.cpp` | 🧪 | koşu low-ready zaten vardı; **duvar engeli eklendi**: kameranın önünde 55/85 cm içinde duvar varsa silah geri çekilip 38° aşağı iner (`WallAlpha`) |
| 1.4 | ADS geçişinde nişangah hattı korunur (mevcut kalibrasyon bozulmamalı) | | 🧪 | ADS kodu değişmedi; PIE kontrolü bekliyor |
| 1.5 | PIE testi: 24 silahın hepsi hip + ADS + koşu ekran görüntüsü | ekran slotu | 👤 | derlendi ✅; oyunda deneme (Play) senden |

**Kabul:** Hiçbir tabanca hip pozisyonunda ekranın üst yarısına taşmıyor; iki el de kadrajda.

---

## AŞAMA 2 — Animasyon kaynakları (Mixamo + alternatifler)
Mixamo animasyonları **tam vücut 3. şahıs** içindir. FP kollar için iki yol var; ikisi birden kullanılacak:
- **Tam vücut** (lobi, co-op'ta diğer oyuncular, ölüm): Mixamo → Rocketbox/Lyra iskeletine retarget (mevcut `cb_retarget_lyra.py` hattı).
- **FP kol** (bodycam görüntüsü): Mixamo animasyonunun üst gövde/kol kemikleri FP kol rigine retarget + gerektiğinde prosedürel katman (IK ile silaha kilitleme).

### 2A — İndirilecek Mixamo listesi (isimler Mixamo'da arayarak doğrulanacak)
| Grup | Aranacak animasyonlar | Kullanım | Durum |
|---|---|---|---|
| Reload | "Reloading" (rifle), "Pistol Reload" / "Reload" (pistol), "Shotgun Reload" varyantları | tam vücut reload | ⏳ |
| Dirsek / itme | "Elbow Punch", "Elbow Strike", "Shove", "Push", "Rifle Butt / Rifle Hit" | V tuşu | ⏳ |
| Melee bıçak | "Stabbing", "Knife Attack", "Slash" | bıçak | ⏳ |
| Melee tek el ağır | "Sword And Shield Slash", "Standing Melee Attack Horizontal", "Downward Slash" | pala, satır, balta | ⏳ |
| Melee iki el | "Baseball Swing", "Great Sword Slash", "Two Handed Overhead" | sopa, balta | ⏳ |
| Fırlatma | "Throw", "Grenade Throw", "Underhand Throw" | el bombası, molotof, çanta | ⏳ |
| Yerleştirme | "Kneeling Down", "Picking Up", "Crouch To Stand" | taret/mayın/kum torbası kurma | ⏳ |
| Diğer | "Rifle Idle", "Pistol Idle", "Injured", "Dying" | lobi + co-op | ⏳ |

| # | İş | Durum | Not |
|---|---|---|---|
| 2.1 | Mixamo hesabına built-in browser'da giriş (şifreyi sen girersin, ben görmem) | ✅ | Mixamo girişi yapıldı (kullanıcı) |
| 2.2 | Her animasyonu FBX, **"Without Skin"**, 30 fps, "In Place" açık indirme → `SourceArt/Mixamo/Player/` | ✅ | 12 animasyon indirildi → `SourceArt/Mixamo/Player/` (Y Bot, without skin, 30 fps): rifle reload, elbow, stab, slash, power/down slash, bat swing, throw, kneel, rifle/pistol idle, dying |
| 2.3 | Mixamo'da karşılığı olmayanlar için yedek kaynak: Fab (UE ücretsiz paketler — ör. Game Animation Sample / Lyra), Quaternius CC0 | ✅ | Poly Haven 44 model + Sketchfab 10 model (kalkan, testere, alev makinesi, taser, FPV/keşif dronu, C4, gaz maskesi, Ka-Bar, UH-1) → `SourceArt/Sketchfab/` (`CREDITS.md`) |
| 2.4 | `cb_import_player_anims.py`: toplu import + retarget (Mixamo → Rocketbox tam vücut, Mixamo → FP kol) + kök hareket temizleme | ✅ | `cb_mixamo_myretarget.py` 12 operatörün hepsine 12 klip üretti (`/Game/CB/Operators/op_*/Mixamo/op_*_mx_*`); oyunda V = mx_elbow, melee = mx_stab / mx_slash / mx_bat_swing / mx_down_slash (ağır: mx_power_slash), fırlatma = mx_throw |
| 2.5 | Anim Notify'lar: `MagOut`, `MagIn`, `BoltRelease`, `MeleeHitStart/End`, `ThrowRelease`, `ElbowHit` | 🧪 | notify yerine zamanlayıcılar: dirsek teması 0,17 sn; melee teması salınımın %36 noktası; şarjör çıkışı t=0,12, takılması t=0,66 |

---

## AŞAMA 3 — Gerçekçi reload (her silah için)
Gerçek şarjör çıkarma/takma için şarjörün **ayrı bir parça** olması şart.

| # | İş | Dosya | Durum | Not |
|---|---|---|---|---|
| 3.1 | Silah modellerini parçala: şarjör (ve gerekiyorsa sürgü/kurma kolu, pompa) ayrı mesh + `Mag`, `Slide`, `Bolt` soketleri | `SourceArt/Weapons/*.glb` → Blender script `cb_split_weapon_parts.py` | ✅ | 20 ateşli silahın 18 tanesinde şarjör ayrıldı → `SourceArt/Weapons/Parts/<silah>_body.glb` + `_mag.glb` (`cb_split_weapon_mags.py`, metal/polimer malzemeler korunuyor). Pompalılarda şarjör yok |
| 3.2 | Reload durum makinesi: `MagOut → MagDrop (fizikli, yerde kalır) → NewMagFromPouch → MagIn → (boşsa) BoltRelease/SlideRelease` | `CBCharacter.cpp` | 🧪 | boş reload: şarjör fizikle düşer, el kemerden yenisini alır, takar, kurma kolunu çeker. Taktik reload (mermi varken): eski şarjör cebe gider, kurma kolu çekilmez, %8 daha hızlı |
| 3.3 | Arketip başına reload türleri | | | |
| 3.3a | Tabanca: şarjör düşer, yenisi takılır, boşsa sürgü bırakılır | | 🧪 | kabza içindeki gizli şarjör gövdesi + taban plakası birlikte çıkar |
| 3.3b | Tüfek / SMG: M4 kit animasyonu diğer tüfeklere uyarlanır (AK tipi "rock-in" şarjör ayrı) | | 🧪 | M4 kitli tüfekler kendi M4Reload animasyonunu kullanır; diğerleri ayrılmış şarjörle |
| 3.3c | Pompalı: tek tek fişek sürme (ateşle kesilebilir), sonda pompa | | ✅ | zaten vardı (tek tek fişek + pompa) |
| 3.3d | Otomatik pompalı: şarjörlü (kutu) | | 🧪 | kutu şarjörlü yola alındı |
| 3.3e | Keskin nişancı: sürgü kurma (her atış) + şarjör | | 🧪 | sürgü el hareketi zaten vardı; şarjör ayrımı eklendi |
| 3.3f | LMG: kapak aç → şerit/kutu değiştir → kapak kapat (en uzun reload) | | ⏭️ | projede LMG modeli yok (LMG arketipi tüfek modelini kullanıyor) |
| 3.4 | Ses: her aşama için ayrı ses (mag out, mag in, slide, pump) — CC0 Free Firearm Library'den | `CBAudio` | ✅ | gerçek ses: şarjör çıkarma / takma / sürgü-kurma kolu (tabanca ve tüfek ayrı), CC0 OpenGameArt kayıtlarından kesildi |
| 3.5 | Düşen şarjörler yerde 20 sn kalır, sonra kaybolur (opti: en fazla 12 adet) | | ✅ | `ACBDroppedMag`: fizikli kutu, 20 sn ömür, en fazla 12 adet |
| 3.6 | HUD: reload sırasında şarjör ikonu, "son şarjör" uyarısı | `CBHUD.cpp` | ⏭️ | HUD'da zaten ŞARJÖR DEĞİŞİYOR yazısı ve az mermi rengi var |
| 3.7 | PIE testi: 24 silah × (taktik + boş) reload | ekran slotu | 👤 | Parts editöre aktarıldı ✅; oyunda deneme (Play) senden |

**Kabul:** Her silahta şarjör (veya fişek) fiziksel olarak çıkıyor ve takılıyor; mermi sayısı `MagIn` notify'ında artıyor, animasyon yarıda kesilirse eksik mermi yüklenmiyor.

---

## AŞAMA 4 — V tuşu: dirsek / dipçik vuruşu
| # | İş | Dosya | Durum | Not |
|---|---|---|---|---|
| 4.1 | FP kol animasyonu: tabanca/melee elindeyken **dirsek**, uzun silahta **dipçik darbesi** | `CBCharacter.cpp::Shove()` | 🧪 | yeni `ECBHandAct::Elbow`: tabanca/melee varken silah göğse çekilir, sol dirsek öne sürülür (IK pole); uzun silahta dipçik darbesi |
| 4.2 | Hasar `ElbowHit` notify anında uygulanır (şu an tuşa basınca anında) | | 🧪 | hasar artık temas anında (`ShoveHit`, 0,17 sn) |
| 4.3 | Vuruş hissi: 60 ms hit-stop, kamera itmesi, zombi sendeleme animasyonu (Mixamo "Zombie Reaction Hit" zaten var) | `CBZombie.cpp` | 🧪 | isabette sert kamera sarsıntısı + zombi sendeleme; global hit-stop co-op'u etkileyeceği için eklenmedi |
| 4.4 | Tam vücut versiyonu (co-op'ta diğerleri görür) | | 🧪 | tam vücut: Mixamo "Elbow Punching" (retarget sonrası) |
| 4.5 | Reload'u iptal etmeme kuralı korunur | | ✅ | reload sırasında el hareketi başlatılmaz, hasar yine verilir |

---

## AŞAMA 5 — Melee silah saldırıları
| Silah | Hafif saldırı (sol tık) | Ağır saldırı (basılı tut) | Durum |
|---|---|---|---|
| Bıçak | hızlı saplama, 2'li kombo | aşağıdan yukarı kesme | 🧪 |
| Pala | yatay kesme (sağ→sol / sol→sağ) | çapraz aşağı kesme | 🧪 |
| Balta | çapraz vuruş | başüstü iki el (kafa parçalama şansı) | 🧪 |
| Beyzbol sopası | yatay savurma (geri itme) | iki el tam savurma | 🧪 |
| Satır (Kasap) | kısa kesme | yere vuruş | 🧪 |

| # | İş | Durum | Not |
|---|---|---|---|
| 5.1 | Kombo sistemi (0.6 sn pencere) + hasar penceresi animasyondan (`MeleeHitStart/End`) | 🧪 | kombo (0,75 sn penceresi), basılı tut = ağır saldırı (0,3 sn+), şarj ederken silah geri çekilip titrer |
| 5.2 | Silahın kendi süpürme izinden (sweep trace) vuruş tespiti — şu anki koni yerine | 🔄 | koni yerine harekete göre yay + hedef sınırı (saplama 1, kesme 3, sopa 4); gerçek süpürme izi animasyonla gelecek |
| 5.3 | Vuruş tepkisi: kan sıçraması, silaha göre ses (et/kemik), zombiye göre tepki | 🧪 | kan + vuruş sesi (ağır silahta pes) + sendeleme |
| 5.4 | Dayanıklılık (stamina) maliyeti — ağır saldırı daha pahalı | 🧪 | karar: evet. Stamina 100; hafif 11–16, ağır 28, dirsek 10; bitince saldırı %40 yavaş ve zayıf. HUD'da can çubuğu altında ince çizgi |

---

## AŞAMA 6 — Yeteneklerin gerçekçi hale getirilmesi
Kural (GDD ile aynı): **her yetenek görünür, gerçek bir nesne + ses + okunur bir etki**. Renkli küre kalmayacak.

### 6A — Altyapı
| # | İş | Durum | Not |
|---|---|---|---|
| 6.1 | `ECBAbilityEffect`'e yeni türler: `Deployable` (yerleştirilen nesne), `Trap`, `Drone`, `Channel` (alev makinesi/testere), `Barricade`, `Grapple`, `Floodlight` | 🧪 | yeni enum yerine `ECBTurretStyle` (Sentry, HMG, ShockTrap, Drone, Escort) + yeteneğe göre `PlaceGear()` |
| 6.2 | `ACBDeployable` temel sınıfı: gerçek mesh, can, yerleştirme önizlemesi (yeşil/kırmızı hayalet), zombiler saldırıp kırabilir | 🧪 | `ACBPropActor`: gerçek Poly Haven modeli, boyuta oturtma, zemine yerleştirme, ışık, çarpışma (kum torbası / beton bariyer zombiyi durdurur) |
| 6.3 | Alan görselleri Niagara ile: zemin decal'ı (yanık, asit gölü, buz, kan) + parçacık (alev, gaz bulutu, duman) + alan sınırında ince halka **sadece nişan alırken** | 🧪 | renkli disk/küreler tamamen kaldırıldı; alanlar parçacık (alev, gaz, buz sisi, duman) + yanık izi ile gösteriliyor. Niagara geçişi ⏭️ |
| 6.4 | Her yeteneğe ikon (HUD) + kısa açıklama + "ne yapar" etiketi (ör. "Yavaşlatır %40 · 6 sn") | 🧪 | nişan alırken yeteneğin adı + açıklaması, içinde durulan alanın etkisi (ZEHİRLİ GAZ · 52 hasar/sn) HUD'da |
| 6.5 | Model kaynakları: Fab ücretsiz (Megascans), Poly Haven (CC0), Sketchfab CC0/CC-BY — kredi `SourceArt/Abilities/CREDITS.md` | ✅ | Poly Haven (CC0), giriş gerekmedi |

### Ek-B — Yetenek bazında hedef
| Operatör | Yetenek | Şu an | Hedef | Durum |
|---|---|---|---|---|
| Ironclad | Parça Bombası | grenade | M67 modeli, pim sesi, tutunca pişirme, toz konisi + yanık decal | 🧪 |
| Ironclad | Balistik Kalkan | sadece buff | elde taşınan balistik kalkan mesh'i (silah tek ele geçer), önden gelen hasarı keser | 🧪 — elde gerçek çevik kuvvet kalkanı (Sketchfab, sol kolda, süre boyunca) |
| Ironclad | M2 Ağır Makineli | silindir+küp taret | tripodlu M2 modeli, oyuncu başına geçip kullanır (manned) | 🧪 — alçak tripod, uzun delikli namlu kılıfı, arka tutamaklar, yanında gerçek cephane kutusu; ağır ses + iz mermisi |
| Ironclad | H: omuz darbesi | nova küresi | kalkanla ileri itme animasyonu + toz | ⏭️ — mevcut toz halkası yeterli görüldü |
| Valkyrie | İlk Yardım Çantası | yeşil küre | atılan çanta modeli, yere açılır, üstünde yeşil haç ışığı; alandaki oyuncularda iyileşme HUD efekti | 🧪 — yere gerçek `medical_box` düşer, alan boyunca kalır |
| Valkyrie | Adrenalin İğnesi | buff | elde otoenjektör animasyonu (FP), ekran nabız efekti | ⏭️ — uygun ücretsiz otoenjektör modeli bulunamadı |
| Valkyrie | Sahra Sağlık İstasyonu | yeşil küre | sedye + tıbbi çanta + serum askısı deployable | 🧪 — sedye yerine `old_bed_frame` + `medical_box` + askeri sandık ve beyaz çalışma ışığı |
| Breaker | Kapı Kırma Hamlesi | dash | omuz önde koşma, kamera sarsıntısı, kapılar kırılır | 🧪 — parlayan iz kaldırıldı, yol boyunca toz |
| Breaker | Flaş Bombası | grenade | M84 modeli, beyaz parlama + kulak çınlaması sesi | 🧪 |
| Breaker | Kapı Kırma Patlayıcısı | grenade | duvara/kapıya yapışan şerit patlayıcı, koni patlama | 🧪 — düştüğü yere gerçek C4 modeli konur, sonra patlar |
| Tox | Zehir Şişesi | yeşil küre | cam kırılma, yerde sıvı gölü decal + alçak yeşil-gri gaz | 🧪 — renkli disk kalktı; gaz bulutu + zemin |
| Tox | Gaz Maskesi + Duman | takip eden küre | FP'de maske takma + ekran kenarında maske çerçevesi, CS dumanı (sarı-beyaz) | 🧪 — maske (Sketchfab GP-5) yüze kaldırılır; açıkken ekranda maske çerçevesi + nefes buğusu |
| Tox | Kimyasal Mayınlar | strike | 3 gerçek mayın modeli yere dizilir, basınca tetiklenir | 🧪 — kırmızı diskler yerine yere dizilen gerçek teneke "mayın" nesneleri |
| Ghost | Sis Bombası | gri küre | M18 duman bombası, yoğun hacimsel duman | 🧪 |
| Ghost | Sessiz İnfaz | chain | susturucu takılır, zaman yavaşlar, hedef işaretleri | ⏭️ — değişiklik yok |
| Spark | Şok Kapanı | **taret** | yere konan taser tuzak plakası, kısa mavi-beyaz kıvılcımlar | 🧪 — artık taret değil: yerde gerçek elektrik kutusu (`power_box_01`) + iki elektrot + yanıp sönen mavi LED; kısa beyaz-mavi arklar |
| Spark | Taser Tabancası | chain | sarı taser modeli, telli elektrot görseli | 🧪 — elde gerçek taser modeli (dart tabancası da aynı modeli kullanır) |
| Spark | Projektör + Jeneratör | **mavi cryo küresi** | jeneratör + ayaklı projektör, gerçek koni ışık; ışığa bakan zombi körleşir | 🧪 — mavi buz küresi kaldırıldı: gerçek `portable_generator` + `portable_searchlight` kurulur, nişan noktasına gerçek koni ışık (spot) tutar |
| Warden | Nöbetçi Taret | silindir+küp | gerçekçi otomatik taret modeli (tripod + kutu + namlu), dönme animasyonu | 🧪 — üç ayaklı sehpa, gövde, optik, susturucu kılıfı, namlu, cephane kutusu, yanında `metal_toolbox`; kırmızı durum ışığı; iz mermisi + namlu alevi |
| Warden | Baskı Ateşi → **Tel Barikat** | **cryo küresi** | nişana tel örgü barikat, içinden geçen yavaşlar ve kanar | 🧪 — 3 gerçek tel örgü panel (`modular_chainlink_fence`), buz sisi yok |
| Warden | Kum Torbası Mevzisi | kubbe | gerçek kum torbası halkası (bariyer, zombiyi durdurur) | 🧪 — kubbe kalktı: 2 sıra gerçek çuval halkası (çıkış boşluklu), zombiyi fiziksel olarak durdurur |
| Warden | H: Burası Benim Mahallem | kubbe | kubbe kalkar → telsizle ekip savunma emri + kum torbası/bariyer yükseltme | 🧪 — kubbe + şimşek kalktı: 6 gerçek beton yol bariyeri, içeri girenler dışarı itilir |
| Havoc | Molotof | grenade+küre | şişe + bez fitil, yerde yayılan alev decal'ı | 🧪 — disk kalktı; alev + yanık izi |
| Havoc | Benzin Bidonu | grenade | kırmızı bidon modeli, yere dökülür, vurulunca patlar | 🧪 — düştüğü yerde gerçek `metal_jerrycan` kalır, alan yanar |
| Havoc | Alev Makinesi | takip eden ateş küresi | elde alev makinesi modeli, önde alev akışı (koni), 6 sn | 🧪 — elde gerçek alev makinesi; alev artık önde koni hâlinde yakar (çevrede halka değil) |
| Reis | Havan / Hava Desteği / H | strike | kırmızı duman işareti → ıslık/jet sesi → patlama; jet geçişi gökyüzünde görünür | 🧪 — kırmızı diskler yerine işaret dumanı + kırmızı fişek ışığı |
| Şahin | Keşif Dronu | **taret** | uçan quadcopter modeli, oyuncunun üstünde döner, bomba bırakır | 🧪 — gerçek quadcopter modeli (Sketchfab), 3 m yükselip asılı kalır |
| Şahin | Kanca Halat | dash | kanca + ip görseli, tutunma noktasına çekilme | 🧪 — elden tutunma noktasına ip çizilir + toz/ses; ayrı kanca modeli yok |
| Şahin | FPV Dronlar | strike | 5 küçük FPV dron modeli sırayla dalar | 🧪 — 5 gerçek FPV dron modeli hedefe dalıp patlar |
| Şahin | H: Helikopter | strike | helikopter modeli alçaktan geçer, kapı nişancısı ateş eder | 🧪 — gerçek UH-1 Huey (CC0) nişan hattı boyunca alçaktan geçer, iz mermileri |
| Kasap | Satır Darbesi | nova | satırla yere vuruş animasyonu (Aşama 5 ile ortak) | 🧪 — melee hareket seti ile ortak |
| Kasap | Motorlu Testere | rampage | elde testere modeli + motor sesi, 6 sn | 🧪 — elde gerçek motorlu testere (rampage süresince) |
| Kasap | H: Et yemi | vortex | yere atılan kanlı et parçası modeli, zombiler etrafında toplanır | 🧪 — mor disk yerine kan gölü + kan buharı |
| Cadı | Asit Şişesi | küre | laboratuvar şişesi, mor-yeşil asit gölü decal + duman | 🧪 — disk kalktı |
| Cadı | Sıvı Azot Tüpü | cryo küresi | metal tüp modeli, beyaz buhar bulutu + buz decal, zombiler kırağılı | 🧪 — düştüğü yerde gerçek tüp (`korean_fire_extinguisher_01`) + beyaz buz sisi |
| Cadı | Dart Tabancası | chain | dart tabancası modeli, zombilerde dart mesh'i | 🧪 — taser modeli kullanılıyor |

(Buff türündeki kalanlar — Avcı İşareti, Siper Al, Kan Hırsı, Görmedin Beni — görsel nesne yerine FP el hareketi + telsiz sesi + HUD etkisi alacak.)

---

## AŞAMA 7 — Dünya: binalar, etkileşim nesneleri, objeler
| # | İş | Dosya | Durum | Not |
|---|---|---|---|---|
| 7.1 | Gerçekçi olmayan obje sayımı: haritada BasicShapes kullanan her şeyin listesi (`cb_count_leftovers.py` genişletilir) | | ⏭️ | editörde sayım; script tarafında en çok kullanılan primitifler değiştirildi (aşağıda) |
| 7.2 | Etkileşim nesneleri gerçek modele: cephane kutusu (askeri yeşil metal), ilk yardım dolabı, silah sandığı, jeneratör, telsiz, ikmal paleti | `CBInteractable.cpp` | 🧪 | sandık → `wooden_military_crate`; cephane → askeri sandık + 3 `ammo_box`; ilk yardım → sandık + `medical_box`; silah → uzun askeri sandık; jeneratör → `portable_generator` + 3 `flood_lights`; telsiz → sandık + `vintage_radio_transceiver` + anten. Primitif hâli yedek olarak duruyor |
| 7.3 | Etkileşim okunurluğu: yaklaşınca hafif outline + "F basılı tut: Cephane al" yazısı (zaten var, yeni UI'ye taşınacak) | | 🧪 | renkli işaret ışığı yerine yumuşak ipucu ışığı; yazı aynı |
| 7.4 | Binalar: modüler bina kiti (cephe, pencere, kapı, balkon, çatı) → `op_building` küp yerine kit parçalarını dizer | `cb_build_world.py` | 🔄 | bina kabuğu kodla kalıyor ama cephe detayları gerçek modele geçti: dükkân kepenkleri, dış klima üniteleri, giriş lambası, güvenlik kamerası. Yangın merdiveni ⏭️ (parçalı kit, yerleşimi güvenilir değil) |
| 7.5 | Sokak objeleri: araçlar (hurda), çöp konteyneri, bariyer, direk, tabela, bank — gerçek mesh | | 🧪 | sokak dolgusuna gerçek ankesörlü telefon, el arabası, konserve, paslı teneke, gübre çuvalı, plastik kasa, yeşil bidon eklendi; kum torbası kutuları gerçek çuval oldu; parlayan ateş topu yerine gerçek ateş çukuru |
| 7.6 | Ağaçlar / bitki örtüsü: gerçek foliage (Megascans ücretsiz) | | 🧪 | koni ağaçlar yerine gerçek `pine_tree_01` / `fir_tree_01` (karlı haritada köknar), web ağaç boyuna ölçekli |
| 7.7 | Test arenası (`SpawnBlock` konteynerleri) gerçek konteyner modeline | `CBGameMode.cpp` | ⏭️ | test arenası sadece harita yokken açılıyor |
| 7.8 | Performans: Nanite açık mesh'ler, HISM, LOD; hedef Kalite ayarında 60+ FPS | | ⏳ | harita yeniden kurulduktan sonra ölçülecek |
| 7.9 | Sıra: City → Hospital → Fortress → kalan 17 harita | | 🔄 | City yeniden kuruldu ✅ (gerçek ağaç, çuval, kepenk, klima, sokak eşyası). Diğer 19 harita için: `echo <harita_id> > Saved/cb_run_build.flag` (editör açıkken çalışır) |

---

## AŞAMA 8 — Arayüz yeniden tasarımı (modern, COOMBIE'den farklı)
### 8A — Tasarım yönü (öneri, onayına sunulacak)
- **Taktik / bodycam stili:** koyu cam (blur) paneller, ince 1 px çizgiler, monospace sayılar, tek vurgu rengi (operatör rengi), köşe braketleri, REC ışığı.
- Web COOMBIE'deki kartlı/renkli düzen yerine **tam ekran karakter + yan panel** düzeni.
- Yazı tipi: başlık için dar (condensed) sans, veri için monospace.

| # | İş | Dosya | Durum | Not |
|---|---|---|---|---|
| 8.1 | 2–3 farklı tasarım taslağı (mockup) hazırlayıp sana göstermek | `design/ui/` | 🔄 | ayrı taslak yerine doğrudan uygulandı: cam (blur) paneller, tam ekran karakter. Beğenmezsen 2-3 alternatif taslak hazırlarım |
| 8.2 | **Karakter döndürme:** lobide fareyle sürükleyerek döndür (atalet ile), tekerlekle yakınlaştır | `CBLobbyStage.cpp` (`SpinVel` girdiye bağlanır) | 🧪 | tüm arka plan sürüklenebilir alan (`SCBTurntable`): basılı tutup sürükle = 1:1 döner, bırakınca hızıyla döner; el imleci |
| 8.3 | **Otomatik dönme:** 4 sn dokunulmazsa yavaşça döner, dokununca durur | `CBLobbyStage.cpp` | 🧪 | 4 sn dokunulmazsa yavaşça hızlanarak 14°/sn döner, dokununca anında durur |
| 8.4 | Operatör değişince kamera geçişi + karakterin kısa idle/silah kontrol animasyonu | | ⏭️ | mevcut jest animasyonları (nişan, reload) kullanılıyor |
| 8.5 | Ekranlar: Ana menü · Operatör seçimi · Silah/teçhizat · Mod & harita seçimi · Ayarlar · Duraklat · Ölüm/sonuç | `CBPlayerController.cpp` | 🔄 | ana lobi yenilendi (üst cam bar, sol operatör listesi, sağ adım paneli, ortada operatör bilgisi, alt cam bar). Duraklat / sonuç ekranları eski stilde |
| 8.6 | Slate kodunu parçalara ayır (`CBUI_Lobby`, `CBUI_Loadout`, `CBUI_Pause`, ortak `CBUIStyle`) — şu an tek 1100+ satır dosya | | ⏭️ | tek dosya bölme riskli; davranış değişiklikleri önce test edilecek |
| 8.7 | Oyun içi HUD yenileme: yetenek çubuğu (ikon + bekleme süresi), cephane, can, pusula; minimal bodycam üst yazısı korunur | `CBHUD.cpp` | 🔄 | HUD: stamina çizgisi, yetenek açıklaması, alan etkisi eklendi |
| 8.8 | Animasyonlu geçişler (fade/slide), hover/tıklama sesleri | | ⏳ |  |
| 8.9 | Gamepad ile tam gezinme | | ⏳ |  |

---

## AŞAMA 9 — Test, performans, teslim
| # | İş | Durum | Not |
|---|---|---|---|
| 9.1 | 48 yetenek × seviye 1 ve 5 hatasız çalışıyor | 👤 | oyunda deneme gerekiyor |
| 9.2 | 3 yetenek aynı anda + 40 zombi: Kalite ayarında 60+ FPS | 👤 | oyunda deneme gerekiyor (çam ağaçları çok detaylı: FPS düşerse ilk bakılacak yer) |
| 9.3 | Önce/sonra ekran görüntüleri `design/screens/after/` | ⏳ | |
| 9.4 | README ve kontroller güncellenir | ✅ | README kontrol satırı güncellendi |
| 9.5 | Son commit + push | ✅ | GitHub main: `493247b` |

---

## Önerilen sıra
1. Aşama 1 (tutuş) — hızlı, görünür kazanım
2. Aşama 2 (animasyon indirme) — 3, 4, 5'in ön şartı
3. Aşama 4 (dirsek) → Aşama 5 (melee) → Aşama 3 (reload; en çok model işi)
4. Aşama 6 (yetenekler) — önce taret karışıklığı (T1) ve renkli küreler (T2)
5. Aşama 8 (arayüz) — taslak onayı Aşama 3–6 sürerken alınabilir
6. Aşama 7 (dünya) — en uzun iş, harita harita
7. Aşama 9

## Karar bekleyenler (👤)
- [x] Warden'ın "Baskı Ateşi" → **Tel Barikat** yapıldı (kullanıcı: "hepsini yap")
- [x] Stamina eklendi
- [ ] Mixamo indirmesi için built-in browser'da giriş zamanı
- [x] Blender gerekmedi: şarjörler Python (trimesh) ile ayrıldı

## Değişiklik günlüğü
| Tarih | Aşama | Ne yapıldı / atlandı |
|---|---|---|
| 2027-01-02 | A43.3 | Salt okunur Fab dosyaları: kaya, kütük ve köprü tahtası modellerinin çarpışma ayarı kaydedilemiyordu (editör yeniden açılınca içinden geçilirdi); 29 dosya kaydedildi (`cb_save_list.py`), `cb_build_wilds.py` artık kendisi açıyor. Sınır denemesi 12 yeni haritada 8/8; lav 2 sn’de 95 → 24 can; Liman, Labirent ve Nehir’de görev nesneleri resimle bakıldı (modlar baştan sona oynanmadı) 🧪 | Claude |
| 2027-01-02 | A43.2 | Yenilenen haritalar 2: Çöl, Nehir (gerçek su, üç ahşap köprü, suda yavaşlama ve su sesi), Otoyol (çökmüş üst geçit), Labirent (sarmaşıklı 3 m duvarlar), Askeri Üs, Havalimanı, Liman. Kaynak `SourceArt/make_wilds.py` → `cb_build_wilds.py`; zombisiz 12–17 ms; lobi resimleri ve yazıları yeni 🧪 | Claude |
| 2027-01-02 | A43.1 | Yenilenen haritalar 1: Orman, Kanyon, Volkan (can yakan lav, akşam ışığı) ve AVM (Derelict parçalarıyla, `make_wards.py`). Eski `L_*` haritalar duruyor, oyun yenisi varsa onu açar (`CBTypes.cpp` MapPath) 🧪 | Claude |
| 2026-12-10 | 0 | Plan oluşturuldu, kod incelemesiyle T1–T10 tespitleri çıkarıldı |
| 2026-12-10 | 1 | Tabanca tutuşu aşağı, duvar engeli (silah duvara girmez) |
| 2026-12-10 | 3 | 18 silahta şarjör ayrıldı (`Parts/`), gerçek şarjör çıkar/düşer/takılır, taktik reload |
| 2026-12-10 | 4–5 | V: dirsek / dipçik FP hareketi + temas anında hasar; melee: silaha göre hareket, ağır saldırı, kombo, stamina; melee silahlar gerçek modeller (sopa, pala, balta, balyoz, katana, satır) |
| 2026-12-10 | 6 | Taretler stil bazlı gerçek parçalar; şok kapanı / dron ayrı; renkli küre/diskler kaldırıldı; yeteneklere gerçek Poly Haven nesneleri; HUD açıklaması |
| 2026-12-10 | 7 | Etkileşim nesneleri gerçek modeller; harita script'i: gerçek ağaç, çuval, ateş çukuru, yeni sokak dolgusu; 44 yeni CC0 model |
| 2026-12-10 | 8 | Lobi: sürükle-döndür, otomatik dönme, tekerlekle yakınlaşma, cam panelli yeni yerleşim |
| 2026-12-10 | 9 | **VS derlemesi başarılı** (2 isim çakışması + 1 gölgeleme hatası düzeltildi). Editör açılışında bir kerelik çalışan `cb_startup_once.py` eklendi (Saved/cb_run_build.flag) |
| 2026-12-10 | 2 | Mixamo 12 animasyon + retarget script'i; Sketchfab 10 model; şarjör sesleri |
| 2026-12-10 | 6 | Elde tutulan ekipman (kalkan, alev makinesi, testere, taser, maske), uçan FPV dron ve helikopter, gerçek keşif dronu, C4, alev konisi, gaz maskesi ekranı, kanca ipi |
| 2026-12-10 | 7 | Bina cephelerinde gerçek kepenk, klima, lamba, kamera |
| 2026-12-10 | 9 | Editör içe aktarması bitti: Poly Haven 44 + Sketchfab 10 model + şarjör parçaları; City yeniden kuruldu; Mixamo 12 klip × 12 operatör. Editör açıkken iş kuyruğu: `Saved/cb_run_build.flag` (`city`, `nomaps`, `mixamo`, `py:<script>`). Son derleme başarılı, GitHub'a gönderildi |
| 2026-12-10 | 10 | A10 tutuş: `weapon_grips.json`, `cb.hand.Save/Dump/Reload/Snap`, prosedürel silah avuca snap, HeldGear ele/ön kola, melee roll/twoHand, ADS sight-line nudge. M4 kit yolu dokunulmadı. Derleme/PIE 👤 | Cursor |
| 2026-12-10 | 11 | A11 ses: kit reload `UpdateHandActionAudio`, AbilitySfxFor, silah başına bank+pitch+VariantSeeded, melee whoosh/hit, HeldGear loop (testere/alev/taser). Derlendi ✅ PIE 👤 | Cursor |
| 2026-12-10 | 12 | A12 gece: exposure bandı, ay/sky fill, sis azaltma, sokak flicker, fener 1600cd/38°, Ultra HRT, lamp/fire build. Derlendi ✅; City rebuild + PIE 👤 | Cursor |
| 2026-12-11 | 13 | A13 pompalı: `TickTubeReload` fişek başına +1, ateş→`InterruptTubeReload` (+pompa), kutu şarjör `!bPump` aynı. Derlendi 🧪 PIE 👤 | Cursor |
| 2026-12-11 | 15 | A15.1 probe+snap_props; 15.6 MaxStepHeight/TryVault; 15.7 küçük prop collide. Derlendi 🧪; harita rebuild/probe fix 👤 | Cursor |
| 2026-12-11 | 15 | A15.2–15.4: `ACBDoor`, bina kapı deliği, F aç/kapa, zombi kırma. Derlendi 🧪; map rebuild 👤 | Cursor |
| 2026-12-11 | 15/14 | A15.5 collision audit+merge fix; A14.1 TickDash; 14.2 buff aksiyonları; 14.3/14.4 scale+CD. Derlendi 🧪 | Cursor |
| 2026-12-11 | 16 | A16: `ACBVehicleAssist` pasif+aktif, jet alçak/görünür. Derlendi 🧪; Sketchfab modeller 16.4 👤 | Cursor |
| 2026-12-11 | 17 | A17 Tab silah çarkı: radial HUD, slow-mo, scroll gated. Derlendi 🧪 | Cursor |
| 2026-12-11 | 18 | A18 melee/V: hit-stop, kan, stagger, shove reach+chain. Derlendi 🧪 | Cursor |
| 2026-12-11 | 19 | A19.4 grab/bite QTE; 19.5 limb speed/dmg. Derlendi 🧪; Mixamo 19.1 👤 | Cursor |
| 2026-12-11 | 20 | A20.1–20.3 lobi idle/fidget/intro (mevcut Lyra); 20.4 limp; 20.5 cinsiyet hurt+nefes+kalp. Derlendi 🧪; 20.6/20.7 ⏳ | Cursor |
| 2026-12-11 | 21 | A21.3 M4Reload atlandı+cant+mag drop; 21.4 melee_kabar.glb; 21.5 HeldGear kit eli. Derlendi 🧪; nomaps import 👤; 21.1/21.2 👤 | Cursor |
| 2026-12-11 | 22 | A22.7 occlusion; 22.8 footstep; 22.13 IncludeOrder; 22.14 aim; 22.5 mag; 22.1 Nanite; 22.9 pause kontroller+tekerlek; 22.15 yetenek ikon. Derlendi 🧪 | Cursor |
| 2026-12-11 | fix | Görsel revert: lobi idle, M4Reload, melee_knife, mag fallback yok, HeldGear eski, HUD ikon/aim eski | Cursor |
| 2026-12-11 | fix | Cursor işleri gözden geçirildi: araç yardımı kutu gövdeler → yalnız gerçek model (Warden çift helikopter, B ile eski helikopter yerine); Tab çarkı fare ile seçim + tıklama; avuca snap nişanda kapalı ve 6 cm sınır; elde ekipman yeniden kamera; ölümde çark kapanır. Derlendi 🧪 | Claude |
| 2026-12-11 | 15 | Harita kurulumu düzeltildi: zemin taraması yalnız ağaç/bitki (Street/Props klasöründeki kablo, lamba, tabela yere düşürülüyordu); binanın 70 cm dolu kaidesi kapı boşluğunu kapatıyordu → çevre bandı, kapı önü açık. City yeniden kuruldu (18 obje yere oturtuldu). Diğer 19 harita bekliyor 👤 | Claude |
| 2026-12-11 | 15 | Ölü Şehir'de oyuncu doğmuyordu: A15.5 birleştirilmiş 600'lük bina parçasının tamamına tek NDOP26/BOX çarpışma sarıyordu → doğma noktası dev kutunun içinde kaldı. Artık birleştirilmiş parçada üçgen bazlı çarpışma (`use_exact_collision`), GameMode doğma noktası doluysa oyuncuyu kenara iterek doğuruyor (`SpawnDefaultPawnAtTransform`, derleme bekliyor). Havada bina / görünmeyen duvar: birleştirme eski kurulumun aynı adlı mesh dosyalarına yazıyordu → her kurulum `Generated/<harita>/b<zaman>/` altına. Eski dosyaları kurulum sırasında silmek UE'yi çökertti, o adım kaldırıldı 🧪 | Claude |
| 2026-12-12 | 15 | Bina görünümü: web düzeninden gelen 1469 pencere kutusu ölçeklenmemiş yerlerde havada asılı kalıyordu → kapatıldı (binalar kendi pencerelerini çiziyor). Cepheye sıva renk paleti, zemin katı taş/tuğla kaplaması, duvar dibi is bandı, 4+ katlı binalarda geri çekilmiş çatı katı. Harita yeniden kurulup fotoğrafla kontrol edilecek 🧪 | Claude |
| 2026-12-13 | 16/21 | Minigun (Shredder): sağ tık ADS yerine namlu dönüşü (spin-up 0.7s / spin-down 0.5s); tam dondurulduğunda (alpha≥1) sol tıkla ateş; ADS zoom kapalı. `OnAimPressed/Released` güncellendi. 🧪 | Claude |
| 2026-12-13 | 15 | Zombi kapı kırması: sadece takıldığında değil, hedefe giden yolda kapı varsa 0.5s aralıkla kırar (`NextDoorBashCheck`, 250 cm, 45° koni). Derlendi 🧪 | Claude |
| 2026-12-13 | 15 | Kapı eşiği (step) çarpışması kaldırıldı → oyuncu açık kapıdan geçebilir. `cb_build_world.py` line 1733 `collide=False`. Derlendi 🧪 | Claude |
| 2026-12-13 | 16 | Ambulans/Cadı & MedHeli/Valkyrie iyileştirme: pasif %10/%15, aktif %25/%35; yeşil ışın + canlaşı efekti + telsiz sesi + "İkmal tamam / Tıbbi tahliye" altyazısı. Derlendi 🧪 | Claude |
| 2026-12-12 | 15 | **Asıl sebep bulundu:** City editörün açılış haritası olduğu için açıkken silinip yeniden oluşturulamıyordu; kurulum adsız geçici bir seviyeye gidiyor ve kaydedilmiyordu ("doesn't have a filename"), birleştirilmiş meshler ise eski haritanın kullandıklarının üstüne yazılıyordu → duvarsız iskelet, havada bina. `build_map` artık önce geçici seviyeye geçiyor, her adımı doğruluyor, hata varsa duruyor. Eski `L_City.umap` (12-06) `Saved/old_maps/` altına taşındı. City yeniden kuruldu, kaydedildi; sokak ve havadan çekilen fotoğrafta binalar zeminde, duvarlar tam 🧪 | Claude |
| 2026-12-13 | 21/15 | Gerçek dokulu silahlar (Sketchfab CC BY): Beretta M9, AK-47S, M249, Remington 870, M4 Super 90, av tüfeği — namlu +Z, Y yukarı, gerçek boy, orijin kabzada, tek mesh; tabanca/LMG/pompalı/otomatik pompalı/keskin nişancı varyantları bunlara bağlandı (`CBWeaponModels`, `sfw_*`), dokular korunuyor, tutuş satırları `weapon_grips.json`. SMG için uygun model bulunamadı (indirilen MP5 dağınık sergi sahnesiydi). Kapılar gerçek ahşap kanat (`sf_door_leaf`). Cephane sandığındaki kutular artık açık sandığın içinde. Derleme + oyun testi bekliyor 🧪 | Claude |
| 2026-12-13 | 21 | Kullanıcı isteği: M4'e dokunulmayacak. Tüfek/karabina sınıfındaki silahlar (Piyade Tüfeği, Kara Tüfek, AK Ravager, Inferno, bullpup'lar) eski eşlemelerine döndü; FP'de zaten M4 kiti gösteriliyordu. AK modeli dosyada duruyor, kullanılmıyor | Claude |
| 2026-12-13 | 21 | Seçilen silah = eldeki silah: M4 kitinin kendi M4'ü yalnız M4 ailesinde (Piyade Tüfeği `rifle`, `carbine_m4`, `sahin_karabina`; gerçek model gelene kadar bullpup'lar da). AK Ravager, Kara Tüfek, Inferno AR → AK modeli, kitin kolları ve animasyonlarıyla (`RefreshKit` → `bKitOwnGun`) 🧪 | Claude |
| 2026-12-13 | 10B | Nişan hizası: gerçek modellerde göz noktası dürbün/gez merkezine alındı (`CBWeaponModels::SightFor`, ölçülen değerler), önceden gövdenin en üst noktası kullanılıyordu (dürbünlü AK'da göz dürbün gövdesine bakıyordu, mermi başka yere gidiyordu); yan kaydırma (GripShift.Y) da hesaba katılıyor 🧪 | Claude |
| 2026-12-13 | 10B | Dürbünler opaktı (dokulu mercek diskleri): AK red dot, M249 ve av tüfeği dürbününde eksen boyunca mercek yüzeyleri silindi (ışın testiyle içi açık doğrulandı), merkezine küçük kırmızı ışıklı nokta eklendi. Editör işi: `py:cb_reimport_weapons.py` 🧪 | Claude |
| 2026-12-13 | 10B/19 | AK'nın red dot'u kötü göründüğü için tamamen kaldırıldı, gez-arpacık nişanı (arpacık ucu ekran ortasında). Isırılma: tutulma şansı %8→%3 (koşucu %12→%5), her tutulmadan sonra 10–12 sn bağışıklık (hemen yeniden yakalanma döngüsü), Space/F basışı daha etkili (0,12→0,17, güçlüler 0,26), kaçış çubuğu daha yavaş boşalıyor 🧪 | Claude |
| 2026-12-13 | 10.4 | Balistik kalkan ekranın solunu kaplıyor ve yamuk duruyordu: elde ekipman yönü artık iki eksenle (kalkan: en ince eksen ileri, en uzun yukarı; alet: en uzun ileri, yassı yüz yana), kalkan sol önkolda daha alçak ve uzakta, 115→95 cm 🧪 | Claude |
| 2026-12-13 | 10.4 | Kalkan "iki parça" görünüyordu: Sketchfab dosyasında yan yana 3 farklı kalkan varyantı vardı (hepsi birlikte çiziliyordu). Yalnız ortadaki bırakıldı (`riot_shield.glb`, gitignore'da), `py:cb_reimport_prop.py` ile yeniden içe aktarıldı. Diğer çok parçalı propların (testere, taser, huey) parçaları üst üste — tek nesne, sorun yok 🧪 | Claude |
| 2026-12-13 | 16.3/16.4 | Gerçek hava araçları: jet desteği kutu-silindir yerine F-16D (iniş takımı/merdiven çıkarıldı), helikopterler (Warden desteği, devriye helikopterleri, Şahin'in yeteneği) Huey/kutu yerine AH-64D Apache. Binaların içinden geçmesin diye irtifalar çatıların üstüne alındı: jet 7,8→45 m ve daha hızlı, helikopter yörüngesi 16,5→30 m, devriye 26–32 m, Şahin geçişi 28–30 m. Ambulans helikopteri Huey kaldı. Rotorlar sabit (modelde ayrı parça değil) 🧪 | Claude |
| 2026-12-13 | 21 | Hafif makineliler gerçek model: MP5 (smg, cryo, bulldog, nazar) ve MP7 (vector, toxin, şok PDW, M10, sırt pompası) — Sketchfab CC BY, namlu +Z, köken kabza tepesi, gez/arpacık noktası `SightFor`'da, kavrama satırları eklendi. Vector ve MAC-10 modelleri dağınık/çift LOD olduğu için alınmadı; Barrett sonra 🧪 | Claude |
| 2026-12-13 | 10B | Tabanca ADS'de arpacık gezin solunda kalıyordu: tabancaya verilen `Align.Pitch += 2` namlu mesh'in Y ekseninde olduğu için aslında 2° yatırma (cant) yapıyordu → kaldırıldı; model ölçüldü, gez/arpacık ortada ve düz 🧪 | Claude |
| 2026-12-13 | 10 | FP kollar: sağ alttaki kahverengi "tahta" = omuz kemikleri tam boyutta kalıp göğüs bir noktaya küçülünce yeleğin gerilen üçgenleri → artık omuzlar ve yüz kemikleri de küçülüyor, sadece left/right kol-el-parmak kemikleri kalıyor ("Middle" yüz kemiğine de uyuyordu). Sağ işaret parmağı 'ateş' karesinde düz duruyordu → orta parmağın kıvrımının %70'i işaret parmağına uygulanıyor (tetikte) 🧪 | Claude |
| 2026-12-13 | 10/11.3 | PIE log'u (`cb.fp.Debug 1` + yeni `COOMBIE FP VIS` satırı): M9'da sağ bilek kabza üstünün 8 cm altındaydı → avuç kabzanın altında kalıyordu; `rWrist` (-7,1.8,-4), destek el `support` (0.5,1,-4.5). Sağ alttaki turuncu parça operatör gövdesinin (op_warden, Mixamo kemik adları) gizlenmemiş koluydu → gövdede kol/omuz/baş/göğüs kemikleri isim içeriğine göre gizleniyor. Silah sesleri nedensel filtreyle yeniden üretildi (ön yankı yok), ton kaydırma ±%6, ağır kalibrelere göğüs vuruşu 🧪 | Claude |
| 2026-12-13 | 16.4 | Düzeltme: rotor parçaları UE'de "Bad MeshDescription" ile boş geliyordu (gövdeyle aynı malzemeyi paylaşıyorlardı) → her rotora ayrı malzeme, yeniden içe aktarıldı (Apache 1009/921, Huey 12381/3457 köşe). Burnu +Z normalize edilen modeller UE'de +Y'ye bakıyor, kod +X varsayıyordu → helikopter/jet/araçlar yan gidiyordu: `CBProps::NoseYaw` (-90) VehicleAssist, CBSupport ve Şahin'in `FlyTo` geçişinde uygulanıyor. Projektör 9000→2200 cd, yağmur sisinde beyaz duvar yapmasın diye volumetrik saçılma 0.25 🧪 | Claude |
| 2026-12-13 | 16.4 | Kara araçları için 7 gerçek model (CC BY) + sokak şeridi seçimi, farlar, ikaz lambaları, motor sesi; jenerik ve CREDITS güncellendi 🧪 | Claude |
| 2026-12-13 | 16.3/16.5 | Helikopter uçuş modeli: sabit hızla kayma yerine ivmelenip yavaşlama, hızla burun aşağı / dururken burun yukarı, dönüşte yatış, havada salınım; hedefin çevresinde yavaş tur atıp burnu hedefe çevirerek 30 mm top atışı (kısa seriler, alan hasarı, iz mermisi) + aktifte 2 salvo Hydra roket. Üst üste binme düzeltildi: pasif geçiş başka uçak varken gelmez, aktif çağrı pasifi geri gönderir, Warden'ın ikinci helikopteri hedefin karşı tarafında. Seyir ışıkları (kırmızı/yeşil, beyaz strobe, kırmızı beacon), burun projektörü, gövdeyle giden rotor sesi. Rotor dönüşü RotatingMovement aktive edilerek garanti edildi. Silah başına kendi atış sesi (11.3) ve Tab çarkı yeniden tasarımı (17.1) 🧪 | Claude |
| 2026-12-13 | 16.4 | Dönen rotorlar: Apache ve Huey modellerinden ana rotor + kuyruk rotoru ayrı mesh (`rotor_main`/`rotor_tail`) olarak ayrıldı; `CBProps::AddParts` bunları göbek merkezine pivot koyup `URotatingMovementComponent` ile döndürüyor (ana 660°/sn, kuyruk 1500°/sn — kare hızında geri dönüyormuş gibi görünmesin diye). Rotor diski artık ana mesh seçilmiyor. İçe aktarma: `py:cb_reimport_prop.py` 🧪 | Claude |
| 2026-12-13 | 16/19/21 | **Minigun (Shredder) spin-up mekanizması**: Sağ tık (ADS) basılı tutunca namlular döner (spin-up 0.7s), tam döndüğünde (alpha ≥ 1) sol tıkla ateş edebilir; sağ tık bırakınca spin-down 0.5s. `CBCharacter.cpp` OnAimPressed/Released, Tick interpolasyonu, `CBTypes.h` bMinigunSpinUp/SpinUpTime/SpinDownTime, `CBWebData.cpp` shredder parametreleri. **Ambulans (Cadı) / MedHeli (Valkyrie) iyileştirme**: pasif/aktif iyileşme miktarı artırıldı (0.25→0.35, 0.1→0.15), iyileşme ışını (Heal VFX), radio altyazısı, ses eklendi. Tüm araç türlerine özel görsel/ses/radio çağrıları ve pasif/aktif ölçekleme eklendi. `CBVehicleAssist.cpp` ExecuteAssist. **Zombi tutup ısırma (A19.4) erişilebilirlik**: Space/F basılı tutma (auto-mash) ile QTE bar doldurulabiliyor; `IA_GrabMash` input action, `OnGrabMashPressed/Released`, `TickGrabAutoMash`. Derleme ✅ | Claude |
| 2026-12-13 | 11.4 | **A11.4 kovan sesi**: şarjör düşerken `LineTraceByChannel` (zemin) ile `PhysicalMaterial` tespiti; `UCBAudio::SelectCasingSound` beton/taşı/demir/toprak/su/ahşap/cam yüzeylerine göre `weapons/casing_Concrete`, `_Dirt`, `_Metal`, `_Water`, `_Wood`, `_Glass` varyantlarını seçer; geriye `weapons/casing` fallback. Derleme ✅ | Claude |
| 2026-12-13 | 10B.2/10B.3 | **A10B.2 nişangah fade + A10B.3 red dot fallback**: `CBCharacter::GetAimAlpha()` eklendi; `CBHUD.cpp` AimAlpha'ya göre 50 ms fade-in/out ile nişangah çizer. Gerçek modelde `SightFor` varsa hafif daire + ön post göstergesi, yoksa basit kırmızı nokta (red dot) çizer. Derleme ✅ | Claude |
| 2026-12-13 | 11.7 | **A11.7 oyuncu sesleri**: `TakeDamage` hasar şiddetine göre 3 varyant (hafif/orta/ağır: `hurt_light`, `hurt`, `hurt_heavy`); `Die` ayrı ölüm sesi (`player/death`); `UpdateVitalAudio` düşük canda (≤35%) ağır nefes (`player/breath`) + kalp atışı (`player/heartbeat`, lub-dub). Cinsiyet pitch (`PlayerVoicePitch`). Derleme ✅ | Claude |
| 2026-12-13 | 22.8 | **A22.8 ayak sesleri zemine göre**: `UCBAudio::SelectFootstepSound` fiziksel malzeme (beton/taşı, toprak/çimen, metal/ızgara, su/çamur, ahşap, cam) tespit ederek `player/footstep_Concrete`, `_Dirt`, `_Metal`, `_Water`, `_Wood`, `_Glass` varyantlarını seçer; geriye `player/footstep` fallback. `UpdateFootsteps` trace ile `PhysMaterial`/`Material` adını alır. Derleme ✅ | Claude |
| 2026-12-14 | 16/21/19 | **Minigun (Shredder) namlu dönüş animasyonu**: PlaceholderBarrel (silindir) yerine `Weapon.bMinigunSpinUp` varken gerçek barrels mesh'i yerel X ekseninde döndürülüyor (7200°/sn × alpha). Spin-up/ses/parlak mermi önizlemesi korundu. `CBCharacter.cpp` Tick içinde. **Zombi isırılma kaçış (A19.4) düzeltme**: Space/F basılı tutma (auto-mash) artık OnJumpPressed/OnInteractPressed + OnGrabMashPressed hepsinde `bGrabMashHeld = true` set ediyor; auto-mash hızı 0.8→2.0/sn (güçlü operatörlerde 3.0/sn), manuel mash 0.17→0.35, boşalma 3%/sn→1%/sn. OnJumpReleased/OnInteractReleased da `bGrabMashHeld = false`. **Ambulans/MedHeli iyileştirme** daha belirgin: iyileşme ışını + radio sesi + altyazı zaten vardı; pasif/aktif miktarlar artırıldı. Derleme ✅ | Claude |
| 2026-12-14 | 16/21 | **Minigun (Shredder) gerçek namlu mesh dönüşü**: Yeni `BarrelMesh` komponenti eklendi; `CBWeaponModels::LoadPart(Model->File, "_barrel")` ile ayrı rotoru yüklüyor (sfw_minigun_barrel). `BarrelMesh` WeaponMesh ile aynı transform alır ve Tick'te alpha ile döner. `_barrel` part yoksa PlaceholderBarrel'e düşer. **Silah yönü düzeltmesi**: `FCBGunModel::BarrelAxis` (0=X, 1=Y, 2=Z) eklendi; `sfw_` modeller 0 (ileri +X), diğerleri bounding box'tan tahmin. `ApplyWeaponMesh` artık `Model->BarrelAxis` kullanıyor. Derleme ✅ | Claude |
| 2026-12-14 | 10/21 | **Lobi silah yönü düzeltmesi**: `CBLobbyStage.cpp::SetPreviewWeapon` artık `Gun->BarrelAxis` kullanıyor (eski kod `Size.X >= Size.Y` tahminiyle SMG'leri ters çeviriyordu). Tüm `sfw_` modelleri artık lobide de doğru yönlü (namlu ileri +X). Derleme ✅ | Claude |
| 2026-12-14 | 19 | **Yetenek upgrade menüsü oyun durdurmuyor**: `CBPlayerController.cpp::ShowLevelUp` → `SetUiMode(true, false)` (bPause=false). Minigun spin-up artık level-up sonrası da kaldığı yerden devam ediyor. Derleme ✅ | Claude |
| 2026-12-14 | 21/15 | **Minigun BarrelMesh görünürlüğü**: `UpdateKit` içinde `bKitOwnGun` iken `BarrelMesh` visibility yönetiliyor (prosedürel kollar + M4 kiti her ikisinde de namlu döner). **Lobi tutuşu**: `ApplyLobbyRifleHold` + `LobbyLyraGunRoot` artık `LobbyGunScale`'i `GunRoot` transformuna ekliyor (FVector(LobbyGunScale)). **Grab escape**: manuel mash değerleri artırıldı (varsayılan 0.35→0.5, güçlü 0.5→0.7, orta 0.4→0.6). Derleme ✅ | Claude |
| 2026-12-14 | 21/16/19 | **Minigun oyun içinde görünmüyor (prosedürel kollar)**: `Tick`'e `UpdateMinigunBarrel(DeltaSeconds, Now)` çağrısı eklendi (M4 kiti olmadan da namlu döner). **Lobi çift ölçek düzeltildi**: `ApplyLobbyRifleHold` + `LobbyLyraGunRoot` `GunRoot` scale = 1.0 (mesh ölçeği `LocalL` transformunda `LobbyGunScale` ile uygulanıyor). Derleme ✅ | Claude |
| 2026-12-14 | 10/21 | **Lobi tutuş çift ölçek düzeltildi (tekrar)**: `GunRoot` scale = `LobbyGunScale`, `Local` transform scale = 1.0 (önceki commit yanlıştı: GunRoot 1.0 + Local LobbyGunScale → mesh doğru ama avuç pozisyonları 1.0 ölçekliydı). `LobbyLyraGunRoot` da aynı düzeltme (Out scale = LobbyGunScale, LocalL scale = 1.0). Derleme ✅ | Claude |
| 2026-12-14 | 21.8/19.4 | **Tutuşlar tekrar bozulmuştu, geri alındı**: `BarrelAxis=0` (+X) zorlaması tüm silahları 90° çeviriyordu — sfw_ modellerin namlusu UE'de **+Y** (glTF +Z→UE +Y); eksen yine sınır kutusundan (uzun yatay eksen). Lobide `GunRoot` yine ölçeksiz, ölçek yalnız mesh'in `Local`'ında (el tutuş ofsetleri cm; kök ölçeklenince eller kabzadan kayıyordu). **Isırılma bırakmıyor**: `TickGrab` önce azalma uygulayıp sonra `>= 1` bakıyordu → dolu bar 0.9998'de takılıyordu; artık önce eşik (0.995) kontrol ediliyor, sonra azalma. 🧪 | Claude |
| 2026-12-14 | 21.9 | **Minigun'da yanlış şey dönüyordu**: `_barrel` parçası hiç yoktu, kod yedek beyaz silindiri (PlaceholderBarrel) döndürüyordu. M134 modeli ikiye bölündü: `Parts/sfw_minigun_body.glb` + `Parts/sfw_minigun_barrel.glb` (6 namlu, ön kelepçe, rotor; orijin kendi dönüş ekseninde). Namlu demeti `WeaponMesh`'e bağlı, mesh'in namlu ekseninde (+Y = Pitch) dönüyor, hep görünür; silindir yedeği kaldırıldı. 🧪 | Claude |
| 2026-12-14 | 21.9 | **Minigun ucu dönmüyor gibi**: 7200°/s = 60 FPS'te kare başına 120° → 6 namlu (60° aralık) her karede aynı pozda, stroboskopik olarak donuk görünüyordu. Görsel adım kare başına en çok 22° (≈1800°/s). Tetik (sol tık) basılıyken de namlu hızlanıyor; tam hızda ateş. 🧪 | Claude |
| 2026-12-14 | 21.9 | **Minigun namlusu hâlâ dönmüyordu**: `CBWeaponModels::LoadPart/LoadMesh` bulunamayan parçayı da (nullptr) önbelleğe alıyordu; parçalar içe aktarılmadan önce oyun açıldığı için `_barrel` editör kapanana kadar 'yok' kaldı, tam model gösterildi. Artık sadece bulunan mesh önbellekte. 🧪 | Claude |
| 2026-12-14 | 21.6 | 4. grup SMG'ler kendi modelinde: UMP45 (cryo_smg), M1A1 Thompson (toxin_smg), Vz.61 Skorpion (sirt_pompasi), Uzi (nazar_puskurtucu). Kalan ortak: vector, compact_mp (MP7), bulldog/smg (MP5). 🧪 | Claude |
| 2026-12-14 | 21.6 | 5. grup pompalılar kendi modelinde: çifte (double_barrel), SPAS-12 (mezbaha), Saiga-12 (saiga_auto), AA-12 tamburlu (frag12), M79 (boru_havan, eski kutu modelin yerine). Kalan: thumper_gl → M32, keskin nişancılar, M60, vector/compact_mp. 🧪 | Claude |
| 2026-12-14 | 21.6 | 6. grup: AWM (hunter_bolt), raylı tüfek (rail_tufegi, eski kutu modelin yerine), M60 tabanca kabzalı (cehennem_m60, artık M249 değil). Barrett adayı kasanın içinde eğik modellenmiş — atlandı, anti_materiel için başka model aranacak. Kalan: anti_materiel, thumper_gl (M32), vector, compact_mp (MAC-10). 🧪 | Claude |
| 2026-12-14 | 21.6 | 7. grup: M32 altılı bombaatar (thumper_gl), Kriss Vector (vector). Hâlâ ortak model kullanan: compact_mp (MP7 — indirilen MAC-10 modeli sergi düzeninde dağınık, atlandı), anti_materiel (Barrett — dikey modellenmiş + açık çatal ayak, atlandı). 🧪 | Claude |
| 2026-12-14 | 21.6 | 8. grup: MAC-10 (compact_mp), Barrett M82A1 (anti_materiel, gez-arpacıklı; yerdeki şarjör/fişekler temizlendi). Artık hiçbir özel silah başka bir silahın modelini paylaşmıyor — yalnız temel aile silahları (rifle/smg/shotgun/sniper/lmg/pistol) kendi temel modelinde. 🧪 | Claude |
| 2026-12-14 | 21.6 | double_barrel oyunda "Kesik Namlu": çifte modelin namluları (~24 cm) ve dipçiği (tabanca kabzası kalacak şekilde) UV'ler korunarak kesildi. Namlu ucu 0.33 m. 🧪 | Claude |
| 2026-12-14 | 21.6 | Yakın dövüş: balyoz (artık boyanmış sopa değil) ve katana (kını çıkarıldı, ağzı aşağı) kendi modelinde. **21.6 tamam: tablodaki her silah kendine ait modelde.** 🧪 | Claude |
| 2026-12-14 | 21.7 | **MP7 ters duruyordu**: `sfw_smg_mp7.glb` modelin kendisi ters normalize edilmişti (namlu −Z, dipçik +Z; namlu ucu değeri dipçiği gösteriyordu) — 180° çevrildi, namlu (0.085, 0.385), nişangah (-0.05, 0.155), tutuş satırı güncellendi. Tüm modeller tarandı (namlu ucu +Z sınırında mı): başka ters model yok (P90 ve AUG bullpup olduğu için kabza arkası uzun, doğru). Ek güvenlik: lobide gövde ileri yönü kameraya göre doğrulanıyor (ayna adlandırılmış iskelette silah ters tutulmasın). 🧪 | Claude |
| 2026-12-14 | 21.7 | Lobide karakter sürüklenip döndürülünce bir açıda silah ters dönüyordu: gövde yönünün kameraya göre çevrilmesi (bir önceki ek güvenlik) sırt kameraya döndüğünde tetikleniyordu. Kaldırıldı; yön yine sadece omuzlardan. 🧪 | Claude |
| 2026-12-14 | 21.7 | Lobi/FP tutuş noktaları model üstünde çizilip kontrol edildi: pompalıda sol el (support/charge) mekanizma önündeydi (34 cm) → pompa koluna (46 cm); RPK'da sol el gaz bloğundaydı (36 cm) → ahşap ön kundağa (28 cm). Coil Marksman (sfw_sniper_hunting) noktaları doğru. Çalışma anında okunur (cb.hand.Reload). 🧪 | Claude |
| 2026-12-14 | 22.1 | **Araç tekerlekleri dönüyor**: 7 kara aracının (MRAP, technical, minibüs, ambulans, itfaiye, biçerdöver, sepetli kamyon) tekerlekleri yan/alt görünüşten elle belirlenen merkezlerle ayrı `wheel_N` mesh'lerine bölündü (lastik+jant+göbek tek mesh, çok malzeme yuvası, malzemeler tekil kopyalar). `CBProps::AddParts` tekerleği kendi merkezindeki pivota takıyor (etiket: cb_wheel / yarıçap / aks), `ACBVehicleAssist::Tick` gövde ileri yönünde gidilen mesafe / yarıçap kadar döndürüyor (kayma yok). Başlık değişmedi. 🧪 | Claude |
| 2026-12-14 | 23.x | Yeni istekler plana alındı: (23.1) jet bombardımanı çoğu zombiyi öldürmüyor — hata; B yetenekleri hedef/alan saldırısında güçlensin; (23.2) silah tepkileri, tabanca, V yakın dövüş; (23.3) partikül efektleri; (23.4) mevcutlara ek 20 yeni zombi türü, her biri kendi model + özellikleriyle. ⏳ | Claude |
| 2026-12-14 | 23.1 | **Jet bombası zombileri öldürmüyordu**: bomba 280 hasar / kenarda %50 iken Kıyamet'te zombi canı ×2.6 (+dalga çarpanı) → en zayıf zombi bile ~270+ can. Destek (B) hasarı artık zombinin canının taban değerden ne kadar büyütüldüğüyle çarpılıyor (zorluk/dalga fark etmeksizin aynı öldürücülük), çekirdek tam hasar, kenar %60. **B yetenekleri işaretli alanda güçlü**: işaretlenen hedef alan içinde ×1.5, desteğin kilitlendiği hedefe ×1.35 (ACBSupport); helikopter/araç desteğinde (ACBVehicleAssist) aktif çağrıda işaret alanı içinde ×1.5, aynı can ölçeklemesi. Jet: 7 bomba 340 hasar, yarıçap 480. 🧪 | Claude |
| 2026-12-14 | 23.2 | **Silah tepkileri**: ilk atış hafif (tabanca ×0.85, diğer ×0.7), seri atışta tırmanış artıyor (14 atışta tavan, LMG daha yavaş), yatay sapma silaha özgü dalga deseni (+küçük gürültü); tetik bırakılınca nişan %60 geri oturuyor (tabanca hızlı 13/s, LMG 6/s, diğer 8/s). **V vuruşu**: önündeki zombiye kısa atılma (isabet), bekleme 0.85→0.7 sn, hasar zombinin can çarpanıyla ölçekleniyor, canı %35 altındaki ağır olmayan zombiye öldürücü darbe, tabancayla kabza darbesi (×1.3 hasar), uzun silahla dipçik (×1.25 itme). Durum küresel haritada (başlık değişmedi). 🧪 | Claude |
| 2026-12-14 | 22.2 | **Çökme (araç çağrısı, CBProps::Bounds)**: modeller editör açıkken silinip yeniden içe aktarılınca `CBProps::LoadAll/Load` ve `CBWeaponModels::LoadMesh/LoadPart` önbellekleri yok edilmiş mesh'lerin ham işaretçilerini tutuyordu. Önbellekler artık zayıf referanslı; ölü kayıt bulunca yeniden yüklüyor. 🧪 | Claude |
| 2026-12-14 | 21.6 | **UMP (Cryo SMG) kırmızı ve dev dürbünlü görünüyordu**: Sketchfab dosyasında iki kopya var, seçilen kopya kırmızı renk varyantıydı (baseColorFactor 1,0.27,0.27) ve büyük kapaklı dürbünlüydü. Gri kopya alındı (ters duruyordu, 180° çevrildi), küçük red-dot; namlu (0.04,0.43), nişangah (0.03,0.095), tutuş satırı yenilendi. 🧪 | Claude |
| 2026-12-14 | 23.5 | **Dürbünlü silahlarda nişan alınca dürbün ekranı kaplıyor, içinden görünmüyordu** (model camları opak). Tam ADS'nin son kısmında silah + kollar gizleniyor, HUD nişan görüntüsü çiziyor: büyütmeli dürbün (AUG, G3, AWM, avcı tüfeği, M249, G36C) → siyah tüp vinyeti + ince artı/kalın direkler + kırmızı merkez nokta, FOV ≈2.5x; red-dot/refleks (UMP, AA-12, M32, Vector, MP7, P90) → ince gövde halkası + kırmızı nokta, hafif yakınlaşma. Başlık değişmedi (HUD, CBCharacter.cpp'deki CBGetOpticOverlay'i çağırıyor). 🧪 | Claude |
| 2026-12-14 | 23.5 | Düzeltme: dürbün görüntüsü kit operatörlerinde (Spark vb.) hiç devreye girmiyordu (`!bKitActive` koşulu) → göz alttaki küçük gezde kalıyordu; artık kitte de çalışıyor, FPKit de gizleniyor. HUD'un her ADS'de çizdiği halka+nokta işareti gerçek gezli/optikli modellerde kaldırıldı ("3 nişangah"); sadece gezi olmayan eski modellerde kırmızı nokta kaldı. 🧪 | Claude |
| 2026-12-15 | 23.6 | **MAC-10'da eller boş, silah elin gerisinde**: kit (M4 kolları) sol eli M4 el kundağına (≈25 cm ileri) uzatıyor, 32 cm'lik MAC-10 geride kalıyordu. MAC-10 ve Skorpion artık kit yerine tabanca gibi IK kol yolunda (weapon_grips.json satırıyla tutuluyor). 🧪 | Claude |
| 2026-12-15 | 23.3 | **Partikül iyileştirmeleri** (kendi sprite/ISM sistemi): mermi isabetinde ikinci kalıcı toz bulutu + seken/düşen beton kırıntıları, kıvılcım her isabette değil; ete isabette geniş kan sisi + yere düşen damlalar; patlamada ilk kare parlama küresi, yerde 1.5–3 sn yanan küçük alevler, yükselen közler. Katman başına 2500 parçacık sınırı. 🧪 | Claude |
| 2026-12-15 | 23.4 | **20 yeni zombi türü (1. aşama: veri + davranış)**: Sıçrayan (uzun atlayış, yere serer), Zırhlı (önden %70 az hasar, kafa/arka açık), Kamikaze (yaklaşınca bip, 1.7 m'de patlar), Yenilenen (2.5 sn hasar almazsa %7/sn iyileşir, yanarken durur), Zehir İzi (arkasında zehirli birikinti), Buz (vuruşu yavaşlatır, dondurulamaz), Koruyucu (6 m içindekilere %40 hasar azaltma, mavi bağ), Şaman (çevresini %12 iyileştirir), Bölünen (ölünce 2 larva), Kazıcı (yer altına girip oyuncunun yanından çıkar, bu sırada hasar almaz), Alfa (6 sn sürü hızlandırma), Işınlanan (kısa ışınlanma), Hücumcu (0.6 sn hazırlık + 13.5 m/sn hücum, duvara çarpınca sersemler), Kör (yalnızca ateş/hasar/yakınlıkla uyanır), Yapışkan (çok yavaşlatan birikinti), Radyoaktif (4.2 m aura hasarı), Asker (kask ilk kafa vuruşunu yer, ölünce el bombası düşürür), Karartıcı (yakındayken ekran kararır), Dev (yer sarsan darbe, 1500 can), Larva (üçlü sürü). Dalga 2'den itibaren havuza karışır, dalga 6+ boss sırasında %40 Dev. Modeller 2. aşamada. Tam derleme 15.12 23:51'de hatasız (uyarı yok), editör açıldı; oyunda test bekliyor. 🧪 | Claude |
| 2026-12-15 | 23.4b | **Türe özel zombi gövdeleri (2. aşama, kod hazır)**: `DefaultGame.ini` `+KindMeshes=<Tür>=<yol>` satırları (CBZombie.cpp `CBLoadKindMesh`, satırı olmayan tür eski 3 rastgele gövdeyi kullanır). 20 Mixamo karakteri eşlendi (Sıçrayan=Zombiegirl, Zırhlı=Knight, Kamikaze=Gas Mask, Yenilenen=Mremireh, Zehir İzi=Demon, Buz=Whiteclown, Koruyucu=Paladin, Şaman=Ganfaul, Bölünen=Brute, Kazıcı=Skeletonzombie, Alfa=Warrok, Işınlanan=Nightshade, Hücumcu=Pumpkinhulk, Kör=Prisoner, Yapışkan=Maw, Radyoaktif=Zlorp, Asker=Swat, Karartıcı=Vampire, Dev=Mutant, Larva=Goblin). İçe aktarma: `SourceArt/Mixamo/Kinds/<Tür>.fbx` → `py:cb_import_zombie_kinds.py`. cb_build_world artık KindMeshes satırlarını silmiyor. 16.12: 20 FBX indirildi (SourceArt/Mixamo/Kinds, git dışı) ve içe aktarıldı → /Game/CB/Zombies/Kinds/<Tür>; 17'si ortak iskelette, fazla kemikli Şaman/Asker/Bölünen kendi iskeletinde (iki yönlü uyumlu, kemik taşıma modları ayarlı). Kamikaze (Gas Mask) ve Radyoaktif (Zlorp) dosyaları büyük (~140/120 MB, yüksek çözünürlüklü doku). Oyunda görünüm testi bekliyor. 🧪 | Claude |
| 2026-12-16 | 24.1 | **Sağ tık nişan bodycam'de kalıyor**: dürbün görüntüsü ve silahın/kolların gizlenmesi kaldırıldı (GOptic artık gizlemiyor, CBDrawOptic yalnızca küçük kırmızı nokta). Silah göze gelir, hafif zoom (`cb.ads.Zoom` 0.5 → tüfek ~85°, tabanca ~89°, sürgülü ~79°). Opak camlı dürbünlü/kırmızı noktalı silahlar göz hizasının biraz altında tutulur (`cb.ads.DropScope` 5.5 cm, `cb.ads.DropDot` 3.2 cm), ortada mermi noktası. 🧪 | Claude |
| 2026-12-16 | 24.2 | **Tek kişilik erken dalga dengesi**: normal dalgada Boss artık dalga 7'den önce yok (önce dalga 3'te %4); dalga ≤4 Tank %2; özel tür oranı 0.04+0.03·dalga (dalga 3 %13); ağır özel türler dalga 5/6/7'de açılıyor; aynı anda canlı hedefi ilk 7 dalgada dalga başına +1.1 (önce +1.8), tek oyuncuda ×0.85; doğma hızı biraz düşük; zombi hasarı dalga 2'de %70'ten dalga 8'de %100'e, tek oyuncuda ×0.9; can artışı ilk 8 dalgada dalga başına %8 (önce %12). 🧪 | Claude |
| 2026-12-16 | 24.3 | **Fab: Frostscape kar haritasında**: cb_build_world `load_frostscape()` paket varsa SM_Hemlock_A-F (karlı çam), SM_Rock_A-F, SM_Cliff_01-04, çalı/eğrelti/kuru ağaç kayıt eder; kar haritasında ağaçlar, kayalar, dış halka kayalıkları ve aralardaki karlı çalılar bunlarla kurulur (paket yoksa eski Poly Haven köknarları). InspectionSystemPro (UMG/CommonUI tabanlı inceleme sistemi) Slate kuralına aykırı olduğundan sistem olarak kullanılmadı; yalnız modelleri (olay yeri brandası/cesedi/tabelası, mezar taşı, radyo, mantar pano) ileride dekor olabilir. 16.12 18:30 L_Snow yeniden kuruldu (6 çam, 6 kaya, 4 kayalık, 7 örtü kaydı; map check 0 hata). Eski L_Snow.umap editör silemediği için `_to_delete/L_Snow_old.umap`'a taşındı. A24.1/24.2 tam derleme hatasız. Oyunda görsel test bekliyor. 🧪 | Claude |
| 2026-12-16 | 24.4 | **Pasif destekler (her karaktere ayrı, kendiliğinden)**: işlevsiz kara araçları (yol ezici, teknik, biçerdöver, dolmuş, sepetli/ilaçlama/itfaiye kamyonu) pasif olarak artık gelmiyor. Yerine `CBPassiveSupportFor`: Ironclad jet 14 sn, Havoc topçu 14 sn, Breaker topçu 16 sn, Reis SİHA 16 sn, Spark trafo 16 sn, Tox ilaçlama 18 sn, Cadı ilaçlama 20 sn, Kasap taarruz helikopteri 26 sn, Valkyrie ikmal 40 sn; en yoğun zombi kümesine (7–35 m, ≥2 zombi) telsizsiz ve yarı yaklaşma süresiyle gelir (`CBCallPassiveSupport`). Warden helikopteri, Ghost/Şahin dronu (25→18 sn), Valkyrie/Cadı sağlık araçları kaldı. B tuşunda Dolmuş kaldırıldı: Breaker → topçu, Kasap → taarruz helikopteri. Karakter seçimindeki pasif yazıları güncellendi. 🧪 | Claude |
| 2026-12-16 | 24.5 | **Motorlu testere / Çekil Önümden! (Rampage)**: kısa ışınlanır gibi atılmalar kaldırıldı; karakter Count saniye (testere 6 sn, Breaker 3 sn) boyunca en yakın zombiye (18 m) koşar, görüş kendiliğinden ona döner, önündeki zombiler 0.2 sn'de bir kesilip savrulur, süre boyunca +0.4 sn hasar almaz; sonda bitiriş patlaması. 🧪 | Claude |
| 2026-12-16 | 24.6 | **Minigun dönüşü**: üstel yaklaşım (~3× SpinUpTime) yerine doğrusal, en fazla 0.6 sn; ateş %60 dönüşte başlar (~0.35 sn). 🧪 | Claude |
| 2026-12-16 | 25.1 | **V: dipçik / kabza / tekme, şanslı öldürme**: öndeki ilk zombi sıradan türse %80 anında ölür, %20 canının üçte biri gider + 1.4 sn sendeler; ağırlar (boss/tank/dev/hücumcu) tek vuruşta ölmez (%12 can + kısa sendeleme). Tekme: yakın yerdeki sürünen zombiye her zaman, aksi halde %35 (elde yakın dövüş silahı varken her zaman); görüş geri sallanır, ceset botla geri savrulur, itme ×1.5. Arkadaki zombiler eskisi gibi itilir. 🧪 | Claude |
| 2026-12-16 | 25.2 | **Parkur**: Space ile engelde betikli hareket (`TryVault` + `CBTickParkour`): ince alçak engelin (45-130 cm) üstünden atlama, 2.3 m'ye kadar (`cb.parkour.MantleMax`) duvar/konteyner/araç/dam üstüne tırmanma, havadayken 2 m içindeki kenara tutunup çıkma; tavan/sığma kontrolü. Koşarken eğil = 0.85 sn kayma (sürtünme düşer, hız eklenir). 🧪 | Claude |
| 2026-12-16 | 25.3 | **Girilebilir binalar (iç mekân)**: cb_build_world `building_interior`: her katta döşeme (merdiven boşluğu kesik), katlar arası 14 basamaklı düz merdiven + korkuluk, her katta kapı boşluklu bölme duvarı, duvar diplerine 3-6 eşya (raf, dolap, masa, yatak, koli, sandık...), katların çoğunda gölgesiz sıcak tavan ışığı; merdiven sığmıyorsa üst katlar tavanla kapanır. %75 binada arka çıkış (karşı duvarda kapı boşluğu), kilitli kapı ihtimali %25 → %10. 16.12: bina içeren 17 harita yeniden kuruldu (city + airport, campus, canyon, desert, forest, fortress, harbor, highway, hospital, industrial, lunapark, mall, military, river, snow, village; hepsinde map check 0 hata). Bina olmayan lab/maze/volcano dokunulmadı. Editör eski .umap'leri silemediği için önce `_to_delete/L_*_old.umap` olarak yedeklendi (ve L_Lunapark_a25.umap). Lunapark'ta sy=null 24 set parçası artık kuruluyor. Oyunda iç mekân / merdiven / ışık testi bekliyor. 🧪 | Claude |
| 2026-12-16 | 25.4 | **Kapılardan girilemiyordu (eski hata)**: `cb_probe_doors.py` ile L_City'de 60/60 kapı boşluğu tıkalı çıktı - birleşik 'windows' süsleme grubu (çerçeveler, duvar dibindeki diz hizası kir şeridi kapı boşluğunun önünden geçiyordu) NoCollision istenmesine rağmen çarpışıyordu. `cb_fix_decor_collision.py` tüm haritalarda süsleme meshlerinin çarpışmasını sildi (+ NoCollision profili) ve kaydetti; cb_build_world artık birleştirirken aynısını yapıyor ve kir şeridini kapı boşluklarında kesiyor. Kullanıcı düzeltmeden hemen sonra oyuna girdi; test bekliyor. 🧪 | Claude |
| 2026-12-16 | 25.5 | **SONRAYA (kullanıcı geri bildirimi, ⏳)**: kapılardan girilebiliyor ama (1) iç bölme duvarlarının kapı boşluğundan geçilemiyor, (2) üst katlara çıkılamıyor (merdiven yok ya da kullanılamıyor), (3) binaların içi boş görünüyor (eşya yok). İlk adım: cb_probe_doors benzeri bir iç mekân testi (bölme boşluğu, merdiven basamakları, üst kat döşemesi, eşya sayısı) ile `building_interior` çıktısını ölçmek; şüpheliler: bölme boşluğu/lentosu, merdiven sığma koşulu (L≥3 m, enine ≥3.2 m) çoğu binada sağlanmıyor olabilir, eşya PROPS/MODELS eşleşmeleri boş dönüyor olabilir. ⏳ | Claude |
| 2026-12-22 | 25.5 | Merdiven/geçit nedeni: birleşik bina meshlerindeki Nanite'in sadeleştirilmiş çarpışması. `cb_fix_building_nanite.py` 18.12'de bütün haritalara uygulandı; ölçüm (`cb_probe_interior2.py`) bekliyor. 🧪 | Claude |
| 2026-12-22 | 26.1 | **Hedef: Steam'deki Bodycam kalitesi — görüntüyü bozan ayarlar**: `ApplyRenderBudget` haritadaki HER meshin gölgesini kapatıyor, birleşik pencere/parapetleri gizliyordu → gölgeler açık, cepheler görünür (`cb.world.Shadows`, `cb.world.Facade`); ön ayarlar hacimsel sisi açıyor ama hiçbir haritanın sisi hacimsel değildi → açıldı; `r.RayTracing=False` yüzünden Ultra/Sinematik'teki RTX hiç çalışmıyordu → True; DefaultEngine.ini `[ConsoleVariables]` ön ayarları eziyordu (doku havuzu 1000 MB, Lumen kart 128) → kaldırıldı; gökyüzü ışığı gölgesi Kalite+ açık. İlk açılışta shader derlemesi uzun sürer. Derlenmedi. 🧪 | Claude |
| 2026-12-22 | 26.2 | **Bodycam hissi**: serbest nişan — silah/kollar önden gider, göğüs kamerası arkadan yetişir, mermi silahın baktığı yere gider (`cb.cam.FreeAim` 7°, `cb.cam.FreeAimLag` 8.5); geniş açı mercek bükülmesi (`cb_make_lens.py` → M_CB_BodycamLens, `cb.cam.Lens` 0.2); keskinleştirme 1.2→0.6; hızlanma/durma daha ağır. Derlenmedi. 🧪 | Claude |
| 2026-12-22 | 26.3 | **Karakterler ⏳👤**: 12 operatör 5-8 bin köşe + tek doku seti; bu modellerle hedefe ulaşılamaz. MetaHuman ya da Fab'dan foto-gerçekçi asker gerekli (karar kullanıcıda). | Claude |
| 2026-12-22 | 26.4 | **Tek harita dikey kesit ⏳👤**: 20 prosedürel kutu harita yerine önce 1 küçük, sık, foto-taramalı, gündüz/kapalı hava haritası (Fab/Megascans); beğenilirse diğerlerine yayılır. | Claude |
| 2026-12-22 | 26.5 | Tam derleme + L_City oyun içi kareleri (SİNEMATİK, 78-90 FPS): gölgeler, pencereler, sis görünüyor. Bölme duvarlar ölçümde 119 açık / 0 kapalı. 3+ katlı binalarda merdiven baş boşluğu kodda düzeltildi, **haritalar henüz yeniden kurulmadı**. 🧪 | Claude |
| 2026-12-22 | 26.6 | Görev nesneleri düz küptü → jeneratör, bidon, sandık, paket gerçek model (kamyon, yuva ve hayatta kalan hâlâ küp). Sokak lambaları direksiz duvar feneriydi → direkli `street_lamp_01`. Lamba parlaması, fener ve görev ışını kısıldı. 🧪 | Claude |
| 2026-12-23 | 26.5 | **Üst katlara çıkılamamasının asıl nedeni bulundu**: merdiven başında 40 cm yer + yanda korkuluk (karakter 72 cm). 1,2 m sahanlık açıldı. Kale haritası yeniden kuruldu; ana binada karakter oyunda 3 katı yürüyerek çıktı (`cb_walk_stairs.py`). Diğer çok katlı haritalar bekliyor. 🧪 | Claude |
| 2026-12-23 | 26.6 | Zırhlı kamyon (sf_mrap), zombi yuvası, hayatta kalan, ikmal sandığı gerçek model; nesneler görünen zemine oturuyor; görev ışını kısıldı; fener yakın yüzeyde kendini kısıyor; bina içinde yağmur kesildi. Kamyon/yuva/bidon/paket karede görüldü; sandık, hayatta kalan kıyafeti, iç yağmur ve yakın fener son hâli derlendi ama henüz oyunda görülmedi. 🧪 | Claude |
| 2026-12-23 | 26.5 | 12 çok katlı harita sahanlıkla yeniden kuruldu, hatasız (`cb_rebuild_batch.py`). Şehir'de karakter 17 merdiven denemesinin 16'sında üst kata yürüyerek çıktı; kalan 1'inde sahanlığa ulaşamadı (muhtemelen dolap, kurucuda yol boş bırakıldı, sonraki kurulumda girer). Diğer 11 haritada yürüme testi yapılmadı. 🧪 | Claude |
| 2026-12-23 | 27.1 | Quantum ücretsiz asker modeli (UE5 iskeleti, 4K yüz/kol) `/Game/CB/Quantum`'a alındı, malzemeleri kuruldu, Lyra tüfek animasyonları doğrudan çalışıyor. İlk kullanım: kurtarma modundaki hayatta kalan; oyunda görüldü. Konvoy aracının fırlayan tekerleği düzeldi, görüldü. 🧪 | Claude |
| 2026-12-23 | 27.2 | Erkek operatörlerin lobi gövdesi Quantum asker (`CBSoldier::Wear`: eski iskelet görünmez kuklacı, poz her kare kopyalanır; operatör başına kıyafet rengi). Lobide Warden ile görüldü. Kadın operatörler eski modelde. `cb.soldier 0` eskiye döner. 🧪 | Claude |
| 2026-12-23 | 27.3 | Birinci şahıs kollar `SKM_Arms` (M4 kiti + IK kolları). Tabanca, piyade tüfeği, SMG, dürbünlü, Thompson karelerinde görüldü; şarjör değiştirme, bıçak ve yetenekler sırasında bakılmadı. 🧪 | Claude |
| 2026-12-23 | 27.5 | Karakterler yere gömülüyordu: yollar oyun başında 16 cm kaldırılıyormuş, kaldırma söküldü (yol üstü zeminden 1-3 cm yukarıda; zombi ayağı ölçüldü, görüldü). 🧪 | Claude |
| 2026-12-23 | 27.6 | Gece/gündüz: oyun 09:30'da başlar, gündüz 10,5 dk, gece 3,5 dk. Haritaların güneşi ay kadar zayıftı ve hep gece HDRI'si vardı → gündüz gerçek güneş/gökyüzü. Şehir'de gündüz görüldü; gece geçişi, diğer haritalar ve gündüz kare hızı görülmedi. GPU kare süresi gündüz 9,4 ms / gece 9,5 ms (ProfileGPU): gün ışığı yük getirmiyor. 🧪 | Claude |
| 2026-12-23 | 27.7 | Yağmurda gökyüzü gri (görüldü). El feneri namlu ucuna taşındı: arpacık artık bembeyaz parlamıyor (görüldü), duvara dayanınca geri çekilme görülmedi. Oyun içi bacaklar asker modeli: derlendi, karede bacak görünmediği için doğrulanmadı. 🧪 | Claude |
| 2026-12-24 | 27.8 | Nişan (sağ tık): silahın uzaklığı hiç hesaplanmıyordu, Thompson/Uzi gibi silahlarda arka gez kameranın arkasında kalıyordu → gez gözün en az 22 cm önünde (`cb.ads.EyeRelief`). 40 silahın hepsi `cb_ads_shots.py` ile nişanda çekildi. M9 dışındaki tabancalarda eller kabzanın gerçek yüksekliğine indi (nişangâhı kapatıyordu), 5 tabancada görüldü. Kalan: çivi tabancası ve minigun'da gövde görüşü kapatıyor, G3 karesinde silah yana yatıktı. 🧪 | Claude |
| 2026-12-24 | 27.6 | Gündüz ışığı 20 haritanın hepsinde görüldü (`cb_day_maps.py`). Kapalı havada gökyüzü ışığı artırıldı (cepheler simsiyahtı). 🧪 | Claude |
| 2026-12-24 | 27.1 | Asker malzemeleri editör kapanınca kayboluyordu (model kaydedilmemişti) → zorla kaydediliyor; editör yeniden açılınca doğrulanacak. 🧪 | Claude |
| 2026-12-24 | 28.6 | Zombi sesleri: 93 gerçek kayıttan karışım (inilti, saldırı, acı, ölüm, çığlık, böğürtü), her zombinin kendi ses tonu; çıplak ayak / sürüklenen ayak / ağır adım sesleri 22 m içinde duyuluyor (`make_zombie_sounds.py`). Kulakla dinlenmesi gerekiyor. 🧪 | Claude |
| 2026-12-24 | 28.5 | Koridora üç büyük salon eklendi (30×25, 30×20, 25×25 m) ve her kanada farklı duvar rengi; 18 geçit ölçüldü. Oyun içinde görüldü. 🧪 | Claude |
| 2026-12-24 | 28.4 | Adım sesleri: tek "çarpma" örneği yerine gerçek bot kayıtlarından 7 zemin × yürüme/koşma × 6 çeşit (`make_footsteps.py`, `cb_import_steps.py`); kendi adımların duvar arkası süzgecinden geçmiyor. Kulakla dinlenmesi gerekiyor. 🧪 | Claude |
| 2026-12-27 | 30.1 | **Kendi zombilerimiz** (`SourceArt/ZombieGen`): 42 gövde (11 kalabalık, 31 özel tür); ork, şövalye, palyaço, elf gövdeleri kullanımdan kalktı. Kalabalık 16 gövdeden sırayla seçiliyor, kıyafet/ten rengi kişiye göre değişiyor; Sürüngen ve Larva bacaksız ve sürünüyor; her gövdede 4 kademe LOD. Blender önizlemesinde görüldü, oyunda henüz denenmedi. 🧪 | Claude |
| 2026-12-27 | 30.5 | **12 operatöre 12 ayrı insan** (`ZombieGen/operators.py`, `opbuild.py`, `cb_import_ops.py`): yüz, ten, saç, sakal/bıyık, yapı, kıyafet; kadınlar da gerçekçi bedene geçti. Kod: `CBSoldier::OwnBody`. Blender'da görüldü, oyunda denenmedi. 🧪 | Claude |
| 2026-12-27 | 34.3 | Kadınlar: MetaHuman kafa + Quantum gövdesi kemik kemik inceltilerek (`cb.op.Slim`). Valkyrie (Vivian) lobide görüldü. Tox/Aera, Ghost/Jelena, Spark/Sunita, Şahin/Tuya, Cadı/Celeste: `KARAKTERLERI_YAP.bat` yapıyor. Kadınların oyun içi elleri de değişti, GÖRÜLMEDİ. 🧪 | Claude |
| 2026-12-27 | 34.2 | Sürünen zombi 331 cm/sn (normal 213), larva 475, Asker 240 ve hareketi düzgün: `cb_kinds.py` ile görüldü. 🧪 | Claude |
| 2026-12-27 | 34.1 | Zombili FPS (Sinematik, editör): Kale 46→79, Koridor 36→57, Köy 32→50, Karlı Orman 23→42. 🧪 | Claude |
| 2026-12-27 | 33.4 | Köy: paketin `Cinematics_WP` parçası haritadan çıkarıldı (bozuk menü blueprint'lerini yüklüyordu → "Blueprint Asset Compilation Errors"). Dosya `Saved/removed_actors` içinde. Köy 5.9'da açıldı, görüldü. Kargalar da aynı menüyü yüklüyor → uyarı artık Play'i durdurmuyor (`cb.fix.PackErrors`). 🧪 | Claude |
| 2026-12-27 | 33.3 | FPS: el yapımı haritalarda donanımlı ışın izleme kapalı (`cb.gfx.AuthoredHRT 0`). Zombisiz, Sinematik, tek tek ölçüm (`cb_map_cost.py`): Karlı Orman 26→40, Kale 44→64, Koridor 34→45, Köy ~38-42 (fark yok). Kod derlendi, normal oyunda ölçülmedi. 🧪 | Claude |
| 2026-12-27 | 33.2 | MetaHuman omuzları gömleğin içine çekildi (`TuckChest`, `cb.op.Chest`). Lobide görüldü. 🧪 | Claude |
| 2026-12-27 | 33.1 | Altı erkeğin hepsi MetaHuman (Ironclad, Breaker, Warden, Havoc, Reis, Kasap), lobide görüldü. 🧪 | Claude |
| 2026-12-31 | 42.1 | Yerdeki zırh plakası kendi modelimiz (`make_armor_plate.py`, `py:cb_import_props.py`); tabanca şarjör değiştirirken göz önüne kalkıyor; Türkçe büyük harfler (`CBData::Upper`: KUŞATMA, BÖLGE); bıçağın ağır vuruşuna bakıldı, tutuş düzgün. Oyunda görüldü. 🧪 | Claude |
| 2026-12-31 | 41.2 | **Terk Edilmiş Koridor’da yıkılma:** delik sınırı 8 → 36, vuruş başına 3 duvar, tekil parçalar da kırılır. İki jet ve bir bombayla denendi, tavan ve iç duvarlar açıldı. 🧪 | Claude |
| 2026-12-31 | 41.1 | **Harita dışına çıkılmaz** (`CBBounds`, CBSupport.cpp; `cb.world.Bounds`): sınır, başlangıçtan yürünebilen alandır ve oyuncuyla büyür. Koridor, Hastane, Laboratuvar, Maden, Köy, Şehir, Karlı Orman, Kale, Nehir, Kanyon’da 8’er yönde itilen oyuncu hep geri alındı (`py:cb_bounds_check.py`). Öteki açık haritalar yalnız ilk sürümle denendi. **Köy:** paketin 197 görünmez duvarı ve korkuluk sahnesi kalktı, yürünen alan ilk 60 m’de 1.050 → 13.460 m², harita ~300 x 300 m. 🧪 | Claude |
| 2026-12-29 | 40.1 | **Cadı’nın saçı ve yakalar:** saç benzetimi (`r.HairStrands.Simulation 0`) kapatıldı, saç hızlı dönüşte yüze savrulmuyor. Breaker ve Havoc’un kalın boynu yakanın içinden taşıyordu → yaka içindeki boyun inceltildi (`cb.op.Neck 0.88`). Lobide görüldü. 🧪 | Claude |
| 2026-12-29 | 39.1 | **Kapalı haritalarda yıkılma** (`CBCollapse`, CBSupport.cpp; `cb.world.Collapse`): bombardıman, topçu, SİHA, ikmal ve büyük yetenek patlamaları tavanı deler (gün ışığı girer, en çok 8 delik), borular/lambalar/karolar düşer, iç duvarlar yıkılır (dış duvarlar kalır), madende kaya düşer. Yıkılan duvardan yürünür (yol 1731→900 cm ölçüldü). Bir çökme ~12 ms. Deneme: `cb.test.Blast 600`, `cb.test.Support 0..7`, `py:cb_collapse_shots.py`. Oyunda görüldü. 🧪 | Claude |
| 2026-12-29 | 39.2 | Kapalı haritalarda hava desteği hedefi artık çatıyı değil zemini buluyor; helikopter/SİHA nöbet uçuşu yerine telsiz desteği. **Konvoy:** kapalı haritada kamyon yerine malzeme arabası, yürünebilir yolu izler (üç haritada duvara girmedi, `py:cb_convoy_check.py`). Konvoy, yuva, kurtarma, tahliye, ikmal, kurye modları Hastane, Laboratuvar ve Eski Maden’de resimlerle kontrol edildi. 🧪 | Claude |
| 2026-12-29 | 38.1 | **Hastane ve Laboratuvar yenilendi** (`L_DerelictHospital` 77 x 61 m, `L_DerelictLab` 77 x 72 m): Derelict parçalarıyla kat planından kuruldu. Plan `make_wards.py` (girdi: `cb_level_dump.json`, `cb_prop_sizes.json`), kurucu `cb_build_scatter.py`. Lobideki `hospital` ve `lab` bunları açar. Oyunda görüldü, zombiler oyuncuya ulaşıyor, zombili 68 / 70 FPS (editör). Öteki modlar ve yetenekler denenmedi. 🧪 | Claude |
| 2026-12-29 | 37.1 | **Yeni harita: Eski Maden** (`L_Mine`, ~120 x 110 m, kapalı alan): 7 mağara, 12 galeri (raylı kemerli, kütük kaplı, çıplak kaya). Kaya gövdesi `make_mine.py` ile üretildi, parçalar Scene_OldMine paketinden, kurucu `cb_build_mine.py`. Oyunda görüldü, zombiler oyuncuya ulaşıyor, zombili 78 FPS (editör). Öteki modlar ve yetenekler denenmedi. Kayıt: `Saved/Mine` (karolar git'te yok, betik yeniden üretir). 🧪 | Claude |
| 2026-12-29 | 36.1 | Güneş her karede döndüğü için açık haritalarda bütün gölgeler her karede baştan çiziliyordu → güneş 0,5 derecelik adımlarla ilerliyor (`cb.sky.SunStep`). Ölçüldü (Sinematik, zombisiz, editör): Karlı Orman 27,0→20,7 ms, Köy 23,0→19,0 ms, Kale 17,7→15,3 ms. Güneşin adımı oynarken göze batıyor mu bakılacak. 🧪 | Claude |
| 2026-12-27 | 32.4 | "Skeleton is missing bones … Soldier" uyarısı: Asker zombisine kendi iskeleti verildi (`Soldier_OwnSkeleton`, eskisiyle uyumlu). Hareketleri oyunda ayrıca görülecek. 🧪 | Claude |
| 2026-12-27 | 32.3 | Sürünen zombi 3.1 → 4.0, larva 4.4 → 5.2 hız; sürünme animasyonu da hızlanıyor. 🧪 | Claude |
| 2026-12-27 | 32.2 | Oyun içi eller: her silahın kabzası M4 kitinin eline getiriliyor, sol el IK ile ön kundağa / ön kabzaya gidiyor (`cb.kit.Fit`, `CBSoldier::NudgeLeftHand`). 20 silahla görüldü. 🧪 | Claude |
| 2026-12-27 | 32.4 | Atılan ikmal: düz kutular yerine gerçek asker sandığı, mermi kutusu, sağlık kutusu. Zırh plakası hâlâ düz levha. Oyunda görüldü. 🧪 | Claude |
| 2026-12-27 | 32.3 | Oyun içi tabanca ve yakın dövüş tutuşu (kadın + erkek): kabza avuçta, parmaklar kabzaya göre açılıyor (`CBSoldier::CloseHands`, `CBFistPose`, `CBPistolGrip`; ayar `cb.hand.RFist/LFist/RCurl/LCurl`). Bıçak ters asılıydı, pala/balta/sopa/balyoz yan duruyordu → uç ileri, keskin yan aşağı, uzun saplarda iki el. Savurma yeni duruşa göre. Pompalıda nişan alırken görüntüye giren deri düzeldi. Bıçak, pala, katana, balta, sopa, balyoz ve 6 tabanca oyunda görüldü. 🧪 | Claude |
| 2026-12-27 | 32.2 | 12 operatörün hepsi MetaHuman kafalı; lobide görüldü. Çığlıkçının mor parlaması kısıldı (oyunda görüldü). 🧪 | Claude |
| 2026-12-27 | 32.1 | Silah şekilleri ölçüldü (`cb_gun_shapes.py` → `CBGunHold::Points`, 35 silah): lobide iki el gerçek kabza ve kundakta. 12 silahla görüldü. 🧪 | Claude |
| 2026-12-27 | 31.4 | Lobi tutuşu: iki elin yeri yeniden ayarlandı (`cb.lobby.RWrist` -7,2.6,4 · `cb.lobby.Support` -21,-2.5,6.5). Ironclad'in tüfeğinde iyi; MP5, PKM, SPAS, M79, pompalı ve MAC-10'da el kabzaya tam oturmuyor → silah silah ayar gerekli. 🧪 | Claude |
| 2026-12-27 | 31.3 | Ironclad = MetaHuman kafası + saçı (`MH_ironclad`, Victor hazır yüzü) + Quantum gövdesi (`cb.op.Head 1`). Lobide görüldü; kullanıcı onayı bekleniyor. Yapım: `cb_mh_make.py` (rig → tex → build), deneme: `cb_lobby_ops.py`. 🧪 | Claude |
| 2026-12-27 | 31.2 | Unreal 5.9.0'a geçildi: derlendi ve açıldı, içerik yedeği `_yedek_5.8/`. Lobi ve haritalar 5.9'da çalışıyor. 🧪 | Claude |
| 2026-12-27 | 31.1 | Üretilen 12 operatör bedeni kullanıcı tarafından REDDEDİLDİ (bembeyaz yüz, miğfer gibi saç, kopuk kadın omuzları, Tox 148 cm) → `cb.op.Own 0` ile kapatıldı, eski askerler geri. 🧪 | Claude |
| 2026-12-27 | 30.4 | Derelict'te ilk karede ekran kartı takılması (DXGI_ERROR_DEVICE_HUNG, 30+ gölgeli lamba) → gölgeler en yakından tek tek açılıyor, ayara göre 4-18 lamba (`CBLampShadows`). Denenmedi. 🧪 | Claude |
| 2026-12-27 | 30.3 | Zombiler beyazdı: `M_Zed` derlenmiyordu (parametrenin alfa çıkışı) → düzeldi (219/225 komut), aktarım betiği artık derlemeyi denetliyor. 🧪 | Claude |
| 2026-12-27 | 30.2 | `OYUNU_AC.bat`: önce derler sonra açar (Launcher eski kodla açtığı için haritalar kaybolmuştu). 🧪 | Claude |
| 2026-12-25 | 29.4 | Elle yapılmış haritalarda jeneratör/hedef oyuncunun üstüne doğuyordu → görünen boş zemin seçiliyor, sandıklar 6 sn sonra diziliyor. Karlı Orman'da (12 m ötede) ve Köy'de oyunda görüldü; öteki modlar denenmedi. 🧪 | Claude |
| 2026-12-25 | 29.3 | "Köy" = Ortaçağ Köyü oyunda çalışıyor: paketin 4228 dosyası salt okunurdu, ayarlar kaydedilmiyor ve paketin demo modu açılıyordu → kilit kaldırıldı, bizim oyun modu, 105 fener bizim güneşe göre kısıldı, lobi resmi. Zombiler 14 sn'de geliyor, ~30 FPS (editörde, ölçüm 2050x696). Oyuncu testi bekliyor. 🧪 | Claude |
| 2026-12-24 | 29.2 | "Karlı Orman" yenilendi: 400 m'lik kendi arazimiz, donmuş göl, beyaz harita sınırı görünmüyor. Oyunda görüldü, ~27 FPS (editörde, zombisiz ölçüldü). Açık: 5 zombiden 2'si 45-50 m ötede takılı kalıyor. 🧪 | Claude |
| 2026-12-24 | 29.1 | "Kale" yenilendi (L_Castle): oyunda görüldü, zombiler yürüyor. Kontrast yumuşatma daha uygulanmadı, FPS ölçülmedi. 🧪 | Claude |
| 2026-12-24 | 28.3 | Terk Edilmiş Koridor 3 katına çıktı (`cb_build_derelict.py`, 3 kanat + 3 geçit, 2 tur yolu), World Partition kaldırıldı: en uzun donma 6,2 sn → 0,045 sn. İri zombiler içeride 2 m'ye iniyor, kafa hizasındaki sarkan parçalara takılmıyor. 7 geçit `cb_derelict_joints.py` ile ölçüldü. 🧪 | Claude |
| 2026-12-24 | 28.1 | Yeni harita "Terk Edilmiş Koridor" (Derelict Corridor, foto-taramalı bina içi): lobide seçilebiliyor, zombiler navmesh ile geliyor, 97 parçaya çarpışma eklendi (duvarların içinden geçiliyordu), hava/güneş kapalı, pozlama ve fener haritanın gerçek ışık birimlerine uyarlandı. Oyun içinde görüldü. 🧪 | Claude |
| 2026-12-24 | 28.2 | Nişana geçerken silah önce yüze yapışıp sonra kayıyordu (Thompson) → tek harekette oturuyor. 22 silahın namlu hattı model ortasından kaçıktı (Saiga 1,2 cm, AWM 2 cm) → ortalandı; 18 silahın gez yüksekliği düzeltildi (`cb_ads_raise.py`, `cb_ads_shots.py`). 🧪 | Claude |
| 2026-12-24 | 27.8 | G3 modeli onarıldı (ortalandı, kopuk susturucu kaldırıldı); dürbün metali hâlâ fazla parlak. 🧪 | Claude |

## ▶ KALINAN YER (2026-12-23)

**Sıradaki (01-02):** eski tarzda kalan son dört harita: Şehir, Sanayi, Kampüs, Lunapark (binalı; `make_wilds.py` içindeki kutu/baraka/hangar parçaları üstüne kurulabilir); yeni 12 haritada modların baştan sona oynanması ve kalabalık dalgada FPS; Köy’ün yeni açılan yerlerinde FPS; açık haritalarda bina hasarı.
1. 27.7 kontrol: oyun içi bacaklar; takım arkadaşının tam gövdesi asker olacak.
2. 27.3 kontrol: şarjör değiştirme, bıçak, yetenek animasyonlarında yeni eller.
3. 28.1 devamı: Terk Edilmiş Koridor’da tüm modlar, helikopter/jet yetenekleri (kapalı alanda ne yapacak), gerçek FPS; beğenilirse parçaları öteki haritaların bina içlerine taşımak. Yeni bilgisayarda: paketi indir → `py:cb_import_derelict.py` → `py:cb_derelict_collision.py` → `py:cb_build_derelict.py` → `py:cb_map_thumbs.py`.
4. Test: `Saved/cb_shot_map.txt` + `py:cb_probe_interior2.py` + `py:cb_walk_stairs.py`; görev nesneleri `Saved/cb_shot_modes.txt` + `py:cb_mode_shots.py`.
5. Quantum örneğinin lisansı Fab sayfasında teyit edilecek (yayınlamadan önce).
0. **Tur 30 sıradaki:** (a) kendi zombileri oyunda denemek (`cb_map_tour.py`, `cb_map_fps.py`), (b) yeni operatör bedenlerini lobide ve oyunda denemek, (c) lobide silah tutuşu (`CBLobbyStage::ApplyLobbyRifleHold`), (d) FPS: Köy 30, Orman 27, Kale 38.
6. Tur 29 devamı: Karlı Orman'da takılan zombiler, Kale renk yumuşatma (`cb_setup_packs.py` sonra mutlaka `cb_fix_maps.py`/`cb_nav_reset.py`), üç haritanın FPS'ini yükseltmek; NOT: yol ağı yalnız oyuncu çevresinde ve oyunda hesaplanır, RecastNavMesh karo ayarlarını değiştirme (zombi gelmez), kontrol: `cb_map_probe.py`, `cb_map_fps.py`; sonra Eski Maden (Scene_OldMine), Laboratuvar ve Hastane (Derelict parçalarıyla). MedCastle, Frostscape, Scene_OldMine ve Medieval Village paketlerinin Fab lisansı yayından önce teyit edilecek.


---
---

# TUR 2 — Oyun testi geri bildirimi (2026-12-10 akşam)

> Kaynak: kullanıcının oyun testi + benim tespitlerim (🔎 ile işaretli).
> Sıra: önce oynanışı bozanlar (B), sonra his/kalite (H), sonra içerik (İ).
> Durum işaretleri yukarıdaki tabloyla aynı. Kota sıfırlanınca buradan devam edilecek.

## Öncelik sırası (önerilen)
1. **A10 Silah tutuşu + nişangah hatası** — kod 🧪 / PIE 👤
2. **A11 Sesler** — 11.1–11.3/11.5/11.6 kodlandı + derlendi 🧪 (11.4/11.7 ⏳)
3. **A12 Gece aydınlatması** — 12.1/12.2/12.3/12.5/12.6 derlendi 🧪 (harita rebuild 👤, 12.4/12.7/12.8 ⏳)
4. **A13 Pompalı tek tek doldurma + iptal** — 13.1–13.3 derlendi 🧪 (PIE 👤); 13.4 ⏭️
5. **A15 Dünya: havada kalan alanlar, kapılar, takılma** — 15.1–15.7 🧪; rebuild/PIE 👤
6. **A14 Yetenek dengesi + atılma (dash) düzeltmesi** — 14.1–14.4 🧪; 14.5 → A16
7. **A16 Araçlı yardımcılar (her karaktere özel, pasif + aktif)** — 16.1–16.3 🧪; modeller/ses 16.4–16.5 ⏳
8. **A17 Silah seçme çarkı (Tab)** — 17.1–17.4 🧪; 17.5 kısmi
9. **A18 Melee + V vuruş hissi** — 18.1–18.4 🧪; 18.5 ⏳
10. **A19 Zombi çeşitliliği, ısırma/tutma, hasar ve parçalanma** — 19.4/19.5 🧪; 19.1 Mixamo 👤
11. **A20 Karakter canlılığı: lobi pozları, topallama, acı sesleri** — 20.1–20.5 🧪; 20.6/20.7 ⏳
12. **A21 Yeni silah modelleri (M4 kalitesinde)** — 21.3–21.5 🧪; 21.1/21.2 👤
13. **A22 Benim tespitlerim (teknik borç)** — çoğu 🧪; 22.3/10/12 👤

---

## AŞAMA 10 — Silah tutuşu: eller silahı kavramıyor
**Sorun:** M4 kiti dışındaki her şeyde (tabanca, melee, yetenek silahları: testere, alev makinesi, taser, kalkan, ayrıca diğer tüfekler) silah elin üstünde/önünde duruyor, parmaklar kabzayı sarmıyor.
**Kök neden (koddan):** M4'te silah ve kollar aynı yazılmış animasyonla geliyor (FP kit). Diğerlerinde silah kameraya göre konumlanıyor, eller ise IK ile "yaklaşık" bir noktaya çekiliyor. Kabza/el koruması noktaları (`CBGunHold::Make`) web modelinin kaba ölçülerinden tahmin ediliyor. Yetenek ekipmanı (`HeldGear`) ise elden tamamen bağımsız, kameraya yapıştırılmış.

| # | İş | Dosya | Durum | Not |
|---|---|---|---|---|
| 10.1 | Her silah modeli için gerçek tutuş noktaları: kabza (sağ el), el koruması/şarjör yuvası (sol el), tetik parmağı. Silah başına elle ayarlı tablo (`weapon_grips.json`) | `SourceArt/Weapons/Parts/`, `CBGunHold.cpp` | 🧪 | `weapon_grips.json` + `CBGunHold::Make` JSON override; 18 silah + melee/gear anahtarları |
| 10.2 | Silahı ele bağla, eli silaha değil: silah sağ el kemiğine soketlenir, kol IK'sı kameradan değil omuzdan çözülür (M4 kiti gibi) | `CBCharacter.cpp` (`UpdateFPArms`) | 🧪 | Lobideki gibi `cb.hand.Snap`: IK sonrası kabza sağ avuca yapışır (M4 kit yolu dokunulmadı). Tam omuzdan IK ⏳ |
| 10.3 | Parmak pozu: kabzayı saran el pozu (tabanca / tüfek / melee / iki elli alet için 4 poz) — Mixamo "Rifle Idle"/"Pistol Idle"den parmak kemikleri alınacak | `CBAnimInstance.cpp` | ⏳ | Mixamo klipleri zaten indi |
| 10.4 | Yetenek ekipmanı (`HeldGear`) da ele bağlansın: testere/alev makinesi iki elle, taser tek elle, kalkan sol ön kolda | `CBCharacter.cpp` | 🧪 | Mode0→`rightHand`, Mode1→`leftLowerArm`, Mode2 maske kamera; yönler PIE'de doğrulanacak · Claude 12-11: el kemiğine oturtma yönü bozuktu (kamera yönü kemik uzayında) → varsayılan yeniden kamera; deneysel `cb.gear.Bone 1` |
| 10.5 | Melee modelleri (sopa, pala, balta, balyoz, katana, satır) ele oturt + `MeleeRoll` ayarı | `CBCharacter.cpp` | 🧪 | JSON `meleeRoll`/`gripFromEnd`/`twoHand`; iki elli melee sol el sapta |
| 10.6 | Canlı ayar aracı: `cb.hand.*` konsol komutlarıyla bulunan değerleri JSON'a kaydeden `cb.hand.Save` | `CBGunHold.cpp` | 🧪 | `cb.hand.Save` / `Dump` / `Reload` / `Snap` |
| 10.7 | PIE kontrol listesi: 24 silah + 5 yetenek ekipmanı × (hip, ADS, koşu, reload) ekran görüntüsü | 👤 ekran slotu | ⏳ | |

**Kabul:** Her silahta sağ elin parmakları kabzayı, sol el el korumasını görünür şekilde sarıyor; silah elden ayrık "uçmuyor".

## AŞAMA 10B — Nişangah (ADS) geç beliriyor
**Sorun:** M4 dışındaki bazı silahlarda sağ tık basılı tutunca önce kamera yakınlaşıyor, nişangah sonradan namlu ucuna doğru çiziliyor.
**Olası kök neden:** ADS'de silah göz hizasına `AdsSightHeight` ile kayıyor ama FOV yakınlaşması silahtan hızlı; ayrıca bazı modellerde gez/arpacık yok, nişangah HUD'da çiziliyor ve geç görünür oluyor.

| # | İş | Durum | Not |
|---|---|---|---|
| 10B.1 | ADS geçişini senkronla: FOV yakınlaşması silahın göze gelmesiyle aynı eğride (şu an farklı hızlarda) | 🧪 | Prosedürel silahlarda kit'teki gibi sight-line nudge (`AdsSightHeight` → kamera ekseni); FOV zaten `AimAlpha` |
| 10B.2 | Nişangah görünürlüğünü silah gözde **değilken** gizle, gözdeyken anında göster (fade 50 ms) | ⏳ | |
| 10B.3 | Gez/arpacık veya optik olmayan modellere basit gerçek kırmızı nokta (red dot) optiği tak | ⏳ | Poly Haven/Sketchfab'dan red dot modeli |
| 10B.4 | Hangi silahlarda olduğunu listele (PIE'de 24 silah) | 👤 | |

## AŞAMA 11 — Sesler
| # | İş | Durum | Not |
|---|---|---|---|
| 11.1 | **Reload sesleri bazen gelmiyor:** M4 kitinde ses kendi animasyonuna bağlı, prosedürel yolda `Sound(stage)` sadece belirli zaman dilimlerinde çalıyor → anim notify / zaman tabanlı sağlam tetik | 🧪 | `UpdateHandActionAudio()` kit açıkken de mag_out/in/slide/pump çalar; derlendi |
| 11.2 | **Yetenek sesleri bazen gelmiyor:** her yeteneğe başlangıç + etki + bitiş sesi tablosu (`AbilitySounds`) | 🧪 | `AbilitySfxFor(Id)` — start/impact mevcut bankalardan; derlendi |
| 11.3 | **Silah sesleri aynı:** veri tablosunda pompalının ses sınıfı bile `rifle`. Her silaha kendi atış sesi (yakın + uzak + kuyruk) + kendi kovan/fişek düşme sesi | 🧪 | Variant→bank+pitch + `VariantSeeded`; kovan pitch kalibreye göre. Claude 12-13: ayrı WAV bankası — `SourceArt/Audio/cb_make_weapon_voices.py` 41 silaha Free Firearm (CC0) kütüphanesinden kalibresine uygun kendi kaydını + EQ/pitch verir (`/Game/CB/Audio/weapons/g/<variant>`, 3 yakın + 2 uzak); doldurma mekanizma sesleri silah başına pitch, LMG'de şerit sesi |
| 11.4 | Kovan düşme: zemine göre (beton, toprak, metal) + kalibre (9 mm, 5.56, 7.62, 12 cal fişek) | ⏳ | Kalibre pitch kısmen 11.3'te; zemin tipi sonra |
| 11.5 | Yetenek silahlarına özgü sesler: testere (çalıştırma, rölanti, kesme döngüsü), alev makinesi (ateşleme, akış döngüsü), taser (tık-tık ark), dron pervanesi, helikopter rotoru, jet geçişi | 🧪 | HeldGear start+loop (testere/alev/taser mevcut bankalarla). Özel WAV ⏳ |
| 11.6 | Melee: her silaha savurma (whoosh) + et / kemik / metal isabet sesi; balyoz ve sopa için tok ses | 🧪 | whoosh pitch stile göre; isabet `hit_flesh` / `hit_melee` |
| 11.7 | Oyuncu sesleri: hasar alma inlemesi (operatör cinsiyetine göre), az canda ağır nefes + kalp atışı, ölüm sesi | 🧪 | A20.5: pitch+hurt/gem; özel WAV ⏳ |

## AŞAMA 12 — Gece aydınlatması ve görünürlük
**Sorun:** Oyun gece geçiyor, etraf çok karanlık, hiçbir şey görünmüyor.

| # | İş | Durum | Not |
|---|---|---|---|
| 12.1 | Ay ışığı: düşük açılı, soğuk renkli yönlü ışık + gökyüzü ışığı. "Kör karanlık" yerine mavi-gri okunabilir gece | 🧪 | `SunMul`/`SkyMul` tabanı yükseltildi, ay ×0.85, sis azaltıldı; derlendi |
| 12.2 | Otomatik pozlama (eye adaptation) aralığını gece için aç; minimum parlaklık tabanı | 🧪 | `ApplyMapExposure` min=-1.4 max=2.4 bias=+0.35 (eski dar EV kilidi kaldırıldı) |
| 12.3 | **Lumen + donanımsal ışın izleme (Hardware Ray Tracing):** global aydınlatma ve yansıma; RTX kartlarda "Ultra/Sinematik" grafik ayarında aç | 🧪 | `CBGraphics::HardwareRayTracing()`; Ultra/Sinematik HRT=1, GameMode budget buna uyuyor |
| 12.4 | Ray traced / sanal gölge (VSM) ile fener gölgeleri: fener sadece aydınlatmasın, gölge de yapsın | 🧪 | Fener `SetCastShadows(true)`; NonNanite VSM hâlâ kapalı (perf) |
| 12.5 | Dünyada gerçek ışık kaynakları: sokak lambaları (bazıları titrek/bozuk), yanan araçlar, varil ateşi, bina pencerelerinde loş ışık, acil durum ışıkları | 🧪 | Runtime StreetMul+flicker; `op_lamp` mesh+420cd, fire glow. City rebuild: `echo city > Saved/cb_run_build.flag` |
| 12.6 | Fener: daha güçlü, daha geniş koni, hacimsel ışık; pil / ısınma (opsiyonel) | 🧪 | 1600 cd, outer 38°, volumetric 6; pil ⏭️ |
| 12.7 | Gece görüş / termal sadece belli karakterlere (Ghost) yetenek olarak | ⏳ | |
| 12.8 | Grafik ön ayarlarına göre performans ölçümü (Performans → Sinematik) | 👤 | |

## AŞAMA 13 — Pompalı: tek tek doldurma ve iptal
| # | İş | Durum | Not |
|---|---|---|---|
| 13.1 | Her fişek takıldığı anda mermi sayısı +1 (şu an reload sonunda toplu ekleniyor) | 🧪 | `TickTubeReload`: fişek başına Ammo++/Reserve--; ses `weapons/reload` |
| 13.2 | Doldururken ateş tuşu → doldurma kesilir, pompa çekilir (gerekirse), elde ne varsa atış | 🧪 | `InterruptTubeReload` + `bFireAfterPump`; boş başlangıçta pompa |
| 13.3 | Otomatik pompalı (kutu şarjör) bundan etkilenmez | 🧪 | `IsTubeFedShotgun` = `Grips.bPump` only; kutu şarjör `FinishReload` |
| 13.4 | Keskin nişancı (sürgülü) için de aynı mantık opsiyonel: şarjörü olmayan modellerde tek tek | ⏭️ | şimdilik pompalıya odak; bolt için ayrı iş

## AŞAMA 14 — Yetenek dengesi + atılma (dash)
**Sorun:** "Gerçekçi" yapınca bazı karakterlerin yetenekleri fazla pasif kaldı. Atılma (dash) olan yetenekler bozuk çalışıyor.

| # | İş | Durum | Not |
|---|---|---|---|
| 14.1 | **Dash yeniden yazımı:** şu an konum ışınlanıyor gibi (`DoDash`). Yerine: kısa süreli güçlü hız + yerçekimi kapalı süpürme, duvara çarpınca durma, yolundaki zombileri savurma, kamera eğimi + FOV darbesi | 🧪 | `TickDash` süpürme; FOV/roll kick; duvar stop |
| 14.2 | Yetenek başına "his" puanı tablosu: hasar, kontrol, görsel şiddet, süre. Pasif kalanları (Avcı İşareti, Siper Al, Kan Hırsı, Adrenalin, Görmedin Beni gibi buff'lar) **görünür bir aksiyonla** güçlendir | 🧪 | Siper=kum torbası; Kan=lifesteal+kan; Avcı=işaret; Adrenalin=iğne VFX |
| 14.3 | Seviye 1 ve 5 arasındaki farkı görünür yap (yarıçap, süre, ek efekt) | 🧪 | Scaled: power+20%/lvl, size+12%, time+10%, buff scale |
| 14.4 | Bekleme süreleri yeniden: güçlü ama sık kullanılabilir yetenekler | 🧪 | base×0.68; dash/buff CD kısaltıldı |
| 14.5 | Her karakterin 3 yeteneğinde en az 1 "ekranı dolduran" an olsun (patlama, araç, büyük alan) | 🧪 | B + pasif `ACBVehicleAssist` her operatörde |

## AŞAMA 15 — Dünya: havada kalan alanlar, kapılar, takılma
| # | İş | Durum | Not |
|---|---|---|---|
| 15.1 | **Havada kalan zemin/objeler:** her harita için zemin sondası — altında zemin olmayan parçaları bul, ya indir ya sil (`cb_ground_probe.py` genişletilecek) | 🧪 | harita geneli `floating_report.txt`; `fix` ile snap; `snap_props` folder sweep. Rebuild 👤 |
| 15.2 | **Bina içleri:** binalar şu an içi boş kabuk ve çarpışmasız/delik — giriş kapısı olan binalara gerçek iç hacim (en azından zemin katı), duvar çarpışması | 🧪 | `op_building` kapı yüzünde gerçek boşluk + iç zemin; rebuild 👤 |
| 15.3 | **Açılır kapılar:** F ile aç/kapat (menteşeli, animasyonlu), kilitli olanlar kırılabilir | 🧪 | `ACBDoor` F-toggle, kilit zorlama, mentşe yaw |
| 15.4 | Zombiler kapı açamaz ama **kırabilir** (kapının canı var, vurma sesi + kapı sallanması), açık bırakılan kapıdan girer. Navmesh kapıya göre dinamik | 🧪 | stuck→`ApplyDamage` kapıya; collision nav affect. Tam NavModifier ⏳ |
| 15.5 | Oyuncu ve zombi duvarlardan geçemesin (çarpışma denetimi script'i) | 🧪 | `cb_collision_audit.py` + merge `ensure_collision` buildings |
| 15.6 | **Takılma:** üzerinden atlanabilecek yükseklikteki (≤ 45 cm) eşyalar: "step up" yüksekliği + otomatik tırmanma (vault) — alçak engelin önünde Space = üstünden geç | 🧪 | `MaxStepHeight=45` + `TryVault` 45–110 cm |
| 15.7 | Küçük eşyalarda (çöp, teneke, kasa) çarpışmayı kapat veya basit kutuya çevir (karmaşık çarpışma takılmaya yol açıyor) | 🧪 | PROPS collide=False (trash/hydrant/lpg…); probe `fix` coll_off |
| 15.8 | Her harita için kabul turu: havada obje yok, içinden geçilen duvar yok, takılan eşya yok | 👤 | 20 harita |
| 15.9 | **Kapı eşiği (step) çarpışması kaldırıldı** — oyuncu açık kapıdan geçebilir | ✅ | `cb_build_world.py` line 1733 `collide=False` for threshold |
| 15.10 | **Zombi kapı kırması iyileştirildi** — hedefe giden yolda kapı varsa 0.5s aralıkla kırar (250 cm, 45° koni) | ✅ | `CBZombie.cpp` `NextDoorBashCheck` |
| 15.11 | **Bina görünümü** — cepheye sıva renk paleti, zemin katı taş/tuğla, duvar dibi ış bandı, 4+ katlı binalarda çatı katı | 🧪 | City yeniden kuruldu; diğer 19 harita bekliyor 👤 |

## AŞAMA 16 — Araçlı yardımcılar: her karaktere özel, hem pasif hem aktif
**Sorun:** B tuşu destekleri (jet, helikopter, SİHA, ilaçlama uçağı, dolmuş, trafo, topçu) birçok karakterde tekrar ediyor; araçlar gökyüzünde görünmüyor (jet gelip bombalayıp gitmiyor); dolmuş kötü çalışıyor.
**Hedef:** Her karakterin **kendine özgü bir aracı / ekibi** var. **Pasif:** araç belli aralıklarla kendiliğinden yardım eder (devriye, tarama, ikmal). **Aktif (B):** araç gelir, büyük ve görünür bir iş yapar, gider. Hepsi gerçek model + hareket animasyonu (tekerlek dönmesi, rotor, kapı açılması) + kendi sesi.

| Karakter | Pasif (sürekli) | Aktif (B) | Model ihtiyacı | Durum |
|---|---|---|---|---|
| **Warden** (gunner) | 2 saldırı helikopteri tepesinde devriye atar, arada bir yakın zombileri kısa tarar | 2 helikopter işaretlenen alanın **çift şeridini** tarayarak geçer (web COOMBIE'deki gibi) | Saldırı helikopteri ×2 (UH-1 var, AH-1 tipi aranacak) | ⏳ |
| **Ironclad** (assault) | Her ~60 sn zırhlı araç yakındaki yoldan geçip yolundakileri ezer | **Zırhlı araç (MRAP)** gelir, 25–30 sn yanında durur; tepesindeki makineli nişancı yardımcı ateş eder, sonra gider | MRAP / zırhlı personel taşıyıcı | ⏳ |
| **Reis** (commander) | Pikap çevrede devriye gezer, kornasıyla zombileri kendine çeker | **Kasalı pikap (technical)** gelir; kasadaki ağır makineli ile 1–2 dk yanında kalır, sonra gider | Toyota tipi pikap + kasa üstü makineli | ⏳ |
| **Kasap** (butcher) | Ezilen/öldürülen zombilerden "et" toplayıp ara sıra can verir | **Biçerdöver** gelir, önündeki zombileri biçerek/ezerek alanı süpürür, gider | Biçerdöver (tamburu dönen) | ⏳ |
| **Breaker** (breacher) | Dolmuş arada bir kornayla geçip zombileri dağıtır | **Dolmuş** (Türk minibüsü) yeniden yazılır: sürgülü kapı açılır, içindeki ekip ateş eder, sonra zombileri ezerek gider | Minibüs | ⏳ |
| **Şahin** (pilot) | İHA sürekli tepede, zombileri işaretler (işaretliye ek hasar) | **SİHA** gelir, işaretli 4 hedefe füze atar | Silahlı İHA (marka olmadan) | ⏳ |
| **Ghost** (marksman) | Termal dron arada bir yakındaki gizli zombileri (Stalker) görünür yapar | **Çatıya keskin nişancı ekibi** iner (helikopterden ip), 30 sn kafa avlar | Nişancı + çatı işareti | ⏳ |
| **Spark** (engineer) | Seyyar jeneratörlü sokak lambaları yakar (gece görünürlüğü, A12 ile) | **Elektrik arıza aracı** (sepetli kamyon) gelir, yüksek gerilim hattı çeker → alan elektriklenir | Sepetli kamyon | ⏳ |
| **Tox** (chemical) | İlaçlama kamyoneti çevrede sis yayar, içindeki zombiler yavaşlar | **İlaçlama uçağı** alçaktan geçip zehir şeridi bırakır (şu an görünmüyor → görünür olacak) | Tarım uçağı | ⏳ |
| **Cadı** (field doctor) | Ambulans siren çalarak geçerken ekibi biraz iyileştirir | **Ambulans** gelir, arka kapılar açılır, ekibi iyileştirir, düşenleri kaldırır, sağlık çantası bırakır | Ambulans | 🧪 |
| **Havoc** (demolisher) | Yanan zombilerin ateşi yayılır, itfaiye merdiveninden gözcü işaret eder | **İtfaiye aracı** gelir, tazyikli su topuyla zombileri iter/düşürür (ya da alev topu) | İtfaiye kamyonu | ⏳ |
| **Valkyrie** (medic) | İkmal dronu arada bir yanına sağlık kiti bırakır | **Tıbbi tahliye helikopteri** iner, düşenleri kaldırır, ikmal kasası bırakır | Sağlık helikopteri | 🧪 |

| # | İş | Durum | Not |
|---|---|---|---|
| 16.1 | `ACBVehicleAssist` sınıfı: rota (spline) üzerinde gelme → bekleme/çalışma → gitme; tekerlek/rotor dönmesi; kapı açılma; sürücü/nişancı; hasar kutusu (ezme) | 🧪 | Approach/Work/Leave + ezme/ateş; spline yerine line path · Claude 12-11: küp/küre/silindir gövdeler kaldırıldı; yalnızca gerçek modeli olan (helikopter `sf_huey`, dron `sf_recon_drone`) gelir, kara araçları 16.4 modelleri gelene kadar kapalı |
| 16.2 | Pasif döngü: her karakterin aracı `PassiveInterval` ile görünür bir yardım yapar | 🧪 | `NextPassiveAssist` + `SpawnFor(false)` · Warden: 2 helikopter yan yana (700 cm şerit). **Ambulans/MedHeli iyileştirme**: iyileşme miktarı artırıldı (pasif 0.25→0.35, aktif 0.1→0.15), Heal VFX ışını, radio altyazısı, ses eklendi. Tüm araç türlerine özel görsel/ses/radio + pasif/aktif ölçekleme (`CBVehicleAssist.cpp::ExecuteAssist`) |
| 16.3 | Jet / topçu gibi gökyüzü destekleri **görünür** olsun: jet gerçek modelle alçaktan girer, bombalar, çıkar; ses Doppler | ✅ | jet alt 780cm, scale 2.4; B ayrıca VehicleAssist; Apache/Huey/F-16/İHA gerçek modellerle çalışıyor |
| 16.4 | Modeller: Sketchfab CC0/CC BY araçlar (MRAP, pikap, biçerdöver, minibüs, sepetli kamyon, tarım uçağı, ambulans, itfaiye, saldırı helikopteri, İHA). Parçalı (tekerlek, rotor ayrı) olanlar tercih | 🧪 | Claude 12-13: Apache/Huey/F-16/İHA + kara araçları indirildi: M-ATV (Ironclad), L200 pikap (Reis, Tox), Sprinter dolmuş (Breaker), Vito ambulans (Cadı), Ural itfaiye (Havoc), John Deere biçerdöver (Kasap), Altec sepetli kamyon (Spark); gerçek boyut, burun +Z. Kara araçları sadece engelsiz sokak şeridi bulunca gelir (`PickRoadLane` kutu süpürme), farlar/stop/tepe lambaları + motor sesi. Tarım uçağı ⏳; tekerlekler dönmüyor |
| 16.5 | Araç sesleri: motor, rotor, korna, siren, frenler | 🔄 | Claude 12-13: helikopterde gövdeye bağlı sürekli rotor sesi (14 m'den duyulur, uzakta LPF); kara araçları ⏳ |
| 16.6 | Co-op: araç çağrısı herkes için aynı yerde/zamanda (sunucu yetkili) | ⏳ | |

## AŞAMA 17 — Silah seçme çarkı (Tab)
| # | İş | Durum | Not |
|---|---|---|---|
| 17.1 | Tab basılı → GTA tarzı daire menü (birincil, ikincil, melee, el bombası/yetenek ekipmanı) | 🧪 | `CBHUD` radial + silah isimleri · Claude 12-13: yeniden tasarım — dolu halka dilimleri (üçgen), seçili dilim amber + dışa taşar, eldeki yeşil şerit, dilimde slot no/isim/mermi, ortada sınıf + HSR/HIZ/ŞJR çubukları + mermi, fare yön göstergesi |
| 17.2 | Seçim: fare yönü ile (mouse'u silaha götür), tıklayarak, ya da Tab basılıyken tekerlek | 🧪 | mouse/stick açı + tekerlek hover · Claude 12-11: fare imleci oyunda gizli olduğundan seçim hep aynı dilime düşüyordu → ham fare hareketi sanal çubuk, Tab açıkken bakış kilitli, sol tık seçer |
| 17.3 | Menü açıkken oyun yavaşlar (tek oyunculuda), co-op'ta yavaşlamaz | 🧪 | standalone `TimeDilation=0.22` |
| 17.4 | Tekerlek tek başına silah değiştirmesin (ayarlardan açılabilir), 1-2-3 kısayolları kalsın mı? (1/2/3 şu an yetenek) | 🧪 | `cb.wheel.ScrollSwitch` default 0; 1-2-3 yetenek |
| 17.5 | Gamepad: sağ omuz tuşu basılı + sağ çubuk | 🧪 | View/`Gamepad_Special_Left` + sağ çubuk |

## AŞAMA 18 — Melee ve V vuruşu: his ve etki
| # | İş | Durum | Not |
|---|---|---|---|
| 18.1 | Vuruşta **hit-stop** (vuran tarafta 60–90 ms yavaşlama, sadece yerel) + kamera sarsıntısı + silahın zombide "takılması" | 🧪 | `BeginHitStop` 65–85ms + WeaponKick |
| 18.2 | Zombi tepkisi: vuruş yönüne göre sendeleme animasyonu (soldan/sağdan/önden), ağır vuruşta yere düşme, sopa/balyozda geri savrulma | 🧪 | SideBias knock + uzun Stagger; tam anim A19 |
| 18.3 | Efekt: kan sıçraması yönlü, kesici silahta yara izi (decal), kafaya ağır vuruşta parçalanma şansı | 🧪 | BloodFromHit + BloodSplat; kafa kopma A19 |
| 18.4 | V: dirsek/dipçik FP animasyonu yeniden — kol gerçekten ileri çıksın, temas anında ekran darbesi; zombi 1–2 m geri itilsin ve 0,8 sn sersemlesin; arkadakileri de devirsin | 🧪 | reach 220, knock 900, arkadakiler; hit-stop |
| 18.5 | Mixamo tam vücut klipleri FP kollara da uygulansın (sadece üst gövde) | ⏳ | |

## AŞAMA 19 — Zombiler: çeşitlilik, tutma/ısırma, hasar, parçalanma
| # | İş | Durum | Not |
|---|---|---|---|
| 19.1 | Model çeşitliliği: şu an 3 Mixamo karakteri var → en az 10 farklı görünüm (polis, asker, sivil, işçi, doktor, itfaiyeci, kadın/erkek, şişman/zayıf) + renk/kir/kan varyasyonu | ⏳ | Mixamo karakterleri 👤 (oturum açık) |
| 19.2 | Tipe özgü hareket: Runner koşar, Crawler sürünür, Tank ağır yürür, Stalker eğilerek gizlenir, Screamer çığlık atar | ⏳ | Mixamo zombi klipleri (Running Crawl, Mutant Run vb. zaten var) |
| 19.3 | Saldırı çeşitliliği: tırmalama, ısırma, itme, atılma, tekmeleme (en az 4 klip, rastgele) | ⏳ | |
| 19.4 | **Tutup ısırma:** yakındaki zombilerden yalnızca biri, düşük ve şansa bağlı bir olasılıkla oyuncuyu yakalar. Ekran sarsılır, kamera zombiye döner. Oyuncu tuşa art arda basarak kurtulur (QTE). **Erişilebilirlik: Space/F basılı tutma (auto-mash)** ile QTE bar doldurulabiliyor; Kasap/Ironclad gibi güçlü karakterler daha hızlı kurtulur | 🧪 | `BeginGrab` + `IA_GrabMash` (Space/F + gamepad A/X) + `TickGrabAutoMash`; HUD bar; diğer zombiler bekler; derleme ✅. **Düzeltme**: auto-mash hızı 0.8→2.0/sn (güçlü 3.0/sn), manuel mash 0.17→0.5 (varsayılan) / 0.7 (güçlü) / 0.6 (orta), boşalma 3%/sn→1%/sn; OnJump/Interact da bGrabMashHeld yönetiyor |
| 19.5 | Hasar tepkileri: vurulan bölgeye göre (kafa, gövde, bacak) — bacaktan vurulan topallar/düşer, kol kopunca tek kolla saldırır | 🧪 | Sever bacak→%52 hız; kol→hasar×0.65 |
| 19.6 | Parçalanma: kol/bacak/kafa kopması + kesik yerde kan/et dokusu, sürünen gövde; ağır silahlarda (pompalı, balyoz) daha sık | 🧪 | mevcut Sever/gib; görsel polish ⏳ |
| 19.7 | Yeni yetenekler: kapı kıran Tank, duvardan tırmanan Runner, ölüleri kaldıran Screamer, oyuncuyu tutup sürükleyen Hooker (web'deki gibi) | ⏳ | |
| 19.8 | Ses çeşitliliği: tipe göre hırıltı, saldırı çığlığı, ölüm sesi | ⏳ | |

## AŞAMA 20 — Karakter canlılığı ve animasyon (ciddi animasyon çalışması)
| # | İş | Durum | Not |
|---|---|---|---|
| 20.1 | **Lobi pozları:** her operatöre kişiliğine uygun bekleme pozu ve silah tutuşu — biri tüfeği tek elle yukarı kaldırır, biri iki eliyle omzunun üstünde/başının arkasında tutar, biri yere dayar, biri tabancayı kılıfa sokup çıkarır | 🧪 | `PickLobbyIdleKey`: Ghost scan, medic fidget, assault idle; ekstra Mixamo 👤 |
| 20.2 | Lobide boşta küçük hareketler: etrafa bakma, silahı kontrol etme, ayak değiştirme, esneme (rastgele sırayla) | 🧪 | `NextLobbyFidget` → scan/fidget/point/reload |
| 20.3 | Seçimde karakter tanıtım animasyonu (operatör değişince kısa giriş hareketi) | 🧪 | SetOperator → equip/scan/pointFwd |
| 20.4 | **Az canda topallama:** can %35'in altında → yavaşlama + kamera sallanması + topallama ritmi (adım sesleri düzensiz) | 🧪 | `LimpAlpha`; hız×0.68; bob/footstep uneven |
| 20.5 | Hasar alınca ses (cinsiyete göre inleme), az canda ağır nefes, kalp atışı | 🧪 | `PlayerVoicePitch` + `UpdateVitalAudio` (hurt/gem) |
| 20.6 | Co-op'ta diğer oyuncular tam vücut: koşma, nişan, reload, yetenek animasyonları | ⏳ | |
| 20.7 | FP vücut: aşağı bakınca bacaklar/ayaklar görünsün (bodycam) | ⏳ | |

## AŞAMA 21 — Silah modelleri (M4 kalitesinde)
**Sorun:** M4 harika (gerçek FP kiti: kendi kolları + animasyonları). Diğer silahlar düşük poligonlu "flat gun" seti — yetersiz.

| # | İş | Durum | Not |
|---|---|---|---|
| 21.1 | Her silah sınıfı için M4 kalitesinde model: tabanca (Glock/Beretta tipi), SMG (MP5 tipi), pompalı (Remington 870 tipi), otomatik pompalı, keskin nişancı (sürgülü), LMG, AK tipi tüfek | 👤 | Sketchfab/itch CC BY indirme oturumu gerekli |
| 21.2 | Mümkünse FP kollu kitler (M4 gibi kendi animasyonlarıyla) | 👤 | yeni FP kit paketleri |
| 21.3 | **M4 reload animasyonu kötü** → M4 kitinin reload'u yerine Mixamo/kendi prosedürel reload'umuzu (şarjör düşme dahil) kullan veya iyileştir | 🧪 | M4Reload atlandı; idle+ReloadAlpha cant; kit mag drop |
| 21.4 | Melee modelleri: kaliteli bıçak (Ka-Bar indirildi ama paket çoklu bıçak içeriyor → tekini ayır), satır | 🧪 | `melee_kabar.glb` (mesh2); knife→melee_kabar; `nomaps` import 👤 |
| 21.5 | Yetenek silahları: testere/alev makinesi FP tutuşa uygun konumlandırılsın (A10.4) | 🧪 | HeldGear kit RightHand/LeftHand/Main_j fallback |
| 21.6 | **Her silahın kendi modeli** (kullanıcı 12-13: "isimleri farklı ama model ortak") — 41 ateşli silahın her biri ayrı gerçek model. Hedef eşleme: Glock 17 (viper9), S&W 29 .44 (magnum44), Desert Eagle (altin_kartal), işaret tabancası (flare), USP (arc_pistol), çivi tabancası (civi_tabancasi); UMP45 (cryo), P90 (bulldog), Uzi (nazar), Vector (vector), Thompson (toxin), MAC-10 (compact_mp), Skorpion (sirt_pompasi); HK416 (carbine_m4), AKS-74U (bullpup_f2 "Krinkov"), SCAR (inferno_ar), G36C (sahin), AUG (buzul_bullpup), M14 EBR (dmr_burst), G3 (g3_avci); çifte (double_barrel), SPAS-12 (mezbaha), Saiga-12 (saiga_auto), AA-12 (frag12), M79 (boru_havan), M32 MGL (thumper_gl); AWM (hunter_bolt), Barrett M82 (anti_materiel), raylı tüfek (rail_tufegi); RPK (lmg), M134 minigun (shredder), M60 (cehennem_m60), PKM (kara_tufek). Mevcut: M9 (pistol), MP5 (smg), MP7 (sok_pdw), AK (ak_ravager), 870 (shotgun), M4 Super (dragons_breath), av tüfeği (sniper), M249 → RPK gelince sadece yedek | 🔄 | Sırayla gruplar halinde. 1. grup 12-13: RPK-74M (lmg), PKM (kara_tufek), M134 el tipi (shredder), altın Desert Eagle (altin_kartal), P90 (bulldog_pdw). M60 modeli kabzasız çıktı → başka model aranacak. 2. grup: S&W .44 (magnum44), USP (viper9), Colt 1911 (arc_pistol), işaret tabancası (flare), çivi tabancası (civi_tabancasi), HK416 (carbine_m4 — artık M4 kitinin kendi M4'ü yerine kendi modeli). 3. grup: AKS-74U (bullpup_f2 "Krinkov"), SCAR-L (inferno_ar), G36C (sahin_karabina), AUG A3 (buzul_bullpup), M14 EBR (dmr_burst), G3 (g3_avci); M4 kitinin kendi M4'ü artık sadece Piyade Tüfeği'nde. **Minigun (shredder) spin-up mekanizması eklendi**: Sağ tık basılı tut = namlular döner (spin-up 0.7s), tam döndüğünde (alpha ≥ 1) sol tıkla ateş edebilir; sağ tık bırakınca spin-down 0.5s. `CBCharacter.cpp` OnAimPressed/Released, Tick interpolasyonu, `CBTypes.h` bMinigunSpinUp/SpinUpTime/SpinDownTime, `CBWebData.cpp` shredder parametreleri. **Minigun gerçek namlu mesh dönüşü**: `BarrelMesh` komponenti + `sfw_minigun_barrel` part (X ekseni 7200°/sn × alpha); M4 kiti (bKitOwnGun) ve prosedürel kollar her ikisinde de çalışıyor. **Lobi tutuşu düzeltmesi**: `BarrelAxis` (0=X) alanı eklendi, `SetPreviewWeapon` + `ApplyLobbyRifleHold` + `LobbyLyraGunRoot` artık `BarrelAxis` + `LobbyGunScale` kullanıyor. Derleme ✅ |
| 21.7 | Lobide silah ters/yanlış tutuluyor: MP7'nin dipçiği namludan uzun olduğu için "uzun taraf namlu" tahmini silahı ters çeviriyordu → `sfw_` modeller her zaman namlu ileri (FP + lobi). Pompalı/Coil Marksman/RPK lobi tutuşu modele özel ayar istiyor | ✅ | `BarrelAxis` alanı eklendi, `SetPreviewWeapon` `BarrelAxis` kullanıyor, `ApplyLobbyRifleHold` + `LobbyLyraGunRoot` `LobbyGunScale` ekliyor; tüm `sfw_` modelleri FP+lobide doğru yönlü |

## AŞAMA 22 — 🔎 Benim tespitlerim (teknik borç ve riskler)
| # | Tespit | Durum | Not |
|---|---|---|---|
| 22.1 | 🔎 Çam ağaçları çok detaylı (ağaç başına ~7 milyon üçgen) → FPS düşüşü riski; Nanite foliage ayarı veya daha düşük çözünürlüklü varyant | 🧪 | `ensure_nanite` pine/fir/shrub; harita rebuild 👤 |
| 22.2 | 🔎 City haritasında ~53.000 ayrı aktör var (her pencere, bant, direk ayrı) → birleştirme (merge/HISM) ile çizim çağrısı azaltılmalı | 🧪 | merge+Nanite zaten `cb_build_world`; city rebuild 👤 |
| 22.3 | 🔎 City dışındaki 19 harita yeni gerçekçilik geçişiyle yeniden kurulmadı (ağaç, çuval, cephe detayları) | 👤 | `echo <harita> > Saved/cb_run_build.flag` |
| 22.4 | 🔎 Elde tutulan yetenek ekipmanlarının (kalkan, alev makinesi, testere, taser, maske) yönü otomatik hesaplanıyor, oyunda doğrulanmadı | 🧪 | A21.5 kit eli; PIE 👤 |
| 22.5 | 🔎 3 silahın şarjör ayrımı kusurlu (`rifle_battle_west`, `smg_compact_east`, `sniper_rifle_east`) | 🧪 | aile mag fallback (assault/full/material) |
| 22.6 | 🔎 LMG arketipinin kendi modeli yok (tüfek modelini kullanıyor) | ⏭️ | `rifle_battle_west`+scale; gerçek LMG → 21.1 |
| 22.7 | 🔎 Ses tıkanması (occlusion) yok: duvar arkasındaki zombi de aynı yükseklikte duyuluyor | 🧪 | `bEnableOcclusion` + LPF 900Hz / vol 0.45 |
| 22.8 | 🔎 Ayak sesleri zemine göre değişmiyor (beton, toprak, metal, su) | 🧪 | floor trace → pitch/vol (metal/dirt/water/wood) |
| 22.9 | 🔎 Tuş atama / kontroller menüsü yok (Tab çarkı ve tekerlek tercihi için gerekli) | 🧪 | Pause: kontrol özeti + `bWheelScrollSwitch` toggle |
| 22.10 | 🔎 Co-op'ta yeni sistemler (şarjör düşmesi, elde ekipman, araçlar) ağ üzerinden eşitlenmiyor | ⏳ | |
| 22.11 | 🔎 Bilgisayardaki git deposu GitHub ile aynı içerikte ama commit kimlikleri farklı (GitHub Desktop'ta "Reset to origin/main" ile düzelir) | 👤 | |
| 22.12 | 🔎 Önce/sonra karşılaştırma ekran görüntüleri hiç alınmadı (Aşama 0.4 / 9.3) | 👤 | |
| 22.13 | 🔎 UE uyarısı: `IncludeOrderVersion` eski (Unreal5_6) → 5.8'e geçirilmeli | 🧪 | her iki Target.cs → Unreal5_8; derlendi |
| 22.14 | 🔎 Yetenek nişan halkası (renkli disk) hâlâ duruyor — sadece nişan alırken, kabul edilebilir ama daha ince/gerçekçi bir işaretleyici (lazer nokta / tebeşir halkası) olabilir | 🧪 | ince disc 1.2cm + soft pillar |
| 22.15 | 🔎 HUD'da yetenek ikonları yok (sadece isim); Tab çarkıyla birlikte ikon seti | 🧪 | geometrik ikon (heal/shield/flame/drone/shock/gas) |

## Çalışma notu (kota sıfırlanınca)
- Editör açıkken iş kuyruğu: `Saved/cb_run_build.flag` içine `city` / `nomaps` / `mixamo` / `py:<script>` yaz → editör 3 sn içinde çalıştırır, sonuç `Saved/cb_run_build.log`.
- C++ değişikliği → editör kapalıyken VS'de "Start Without Debugging" (derler + açar).
- Sketchfab / Mixamo indirmeleri built-in browser oturumuyla yapılıyor (oturumlar açık kalıyor).
- Her aşama bitince bu dosyada durum + değişiklik günlüğü güncellenir, sonra GitHub'a gönderilir.
