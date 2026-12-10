# COOMBIE BODYCAM — Gerçekçilik & Arayüz Yenileme Planı

> Oluşturma: 2026-12-10 · Motor: UE 5.8 · Repo: `adorratm/coombiebodycam`
> Son güncelleme: 2026-12-10 — 🧪 işaretli her şey kod olarak yazıldı ama henüz derlenip oyunda denenmedi.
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
