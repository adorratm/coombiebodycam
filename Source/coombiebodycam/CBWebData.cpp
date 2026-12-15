// GENERATED from the COOMBIE web client (weapons.ts, roster.ts, zombieKinds.ts, heroAbilities.ts, gameModes.ts).
// Regenerate instead of editing by hand.
#include "CBWebData.h"

namespace CBWeb
{
	const TArray<FCBWebWeapon>& Weapons()
	{
		static const TArray<FCBWebWeapon> List = {
			{ TEXT("rifle"), TEXT("rifle"), TEXT("Piyade T\u00FCfe\u011Fi"), TEXT("rifle"), TEXT("rifle"), 0.1100f, 18.000f, 28.00f, 0.0200f, 1, 0xffe08a, 0.120f, true, 30, 1.55f, false, 0.000f, 1, 0, TEXT("Dengeli otomatik t\u00FCfek."), TEXT(""), TEXT("flesh"), 0xffd27a, 0.00f, 0, 0.00f, 0 },
			{ TEXT("smg"), TEXT("smg"), TEXT("Makineli Tabanca"), TEXT("smg"), TEXT("smg"), 0.0600f, 10.500f, 18.00f, 0.0500f, 1, 0xffd0a0, 0.060f, true, 40, 1.25f, false, 0.000f, 1, 0, TEXT("H\u0131zl\u0131, k\u0131sa menzil."), TEXT(""), TEXT("flesh"), 0xffc98a, 0.00f, 0, 0.00f, 0 },
			{ TEXT("shotgun"), TEXT("shotgun"), TEXT("Taktik Pompal\u0131"), TEXT("shotgun"), TEXT("rifle"), 0.5500f, 16.500f, 12.00f, 0.1400f, 6, 0xffaa66, 0.350f, true, 8, 2.10f, false, 0.000f, 1, 0, TEXT("Yak\u0131n mesafe y\u0131k\u0131m."), TEXT(""), TEXT("heavy"), 0xffb45e, 0.00f, 0, 0.00f, 0 },
			{ TEXT("sniper"), TEXT("sniper"), TEXT("Coil Marksman"), TEXT("sniper"), TEXT("rifle"), 0.8500f, 90.000f, 48.00f, 0.0040f, 1, 0x88eeff, 0.400f, true, 5, 2.40f, false, 0.000f, 2, 450, TEXT("Manyetik h\u0131zland\u0131r\u0131c\u0131, uzun menzil."), TEXT(""), TEXT("heavy"), 0x9ef0ff, 0.00f, 0, 0.00f, 2 },
			{ TEXT("lmg"), TEXT("lmg"), TEXT("RPK Hafif Makineli"), TEXT("lmg"), TEXT("rifle"), 0.0900f, 22.500f, 32.00f, 0.0350f, 1, 0xffcc55, 0.160f, true, 60, 2.80f, false, 0.000f, 2, 600, TEXT("Uzun namlulu AK, a\u011F\u0131r bask\u0131 ate\u015Fi."), TEXT(""), TEXT("flesh"), 0xffd06a, 0.00f, 0, 0.00f, 0 },
			{ TEXT("pistol"), TEXT("pistol"), TEXT("Hizmet Tabancas\u0131"), TEXT("pistol"), TEXT("pistol"), 0.1800f, 15.750f, 16.00f, 0.0400f, 1, 0xffe4b0, 0.100f, true, 15, 1.10f, false, 0.000f, 1, 0, TEXT("G\u00FCvenilir yedek."), TEXT(""), TEXT("flesh"), 0xffe0a0, 0.00f, 0, 0.00f, 0 },
			{ TEXT("knife"), TEXT("knife"), TEXT("Sava\u015F B\u0131\u00E7a\u011F\u0131"), TEXT("melee"), TEXT("melee"), 0.3800f, 63.000f, 2.20f, 0.0000f, 1, 0xc0c8d0, 0.200f, true, 1, 0.01f, true, 0.950f, 1, 0, TEXT("Sessiz ve h\u0131zl\u0131."), TEXT(""), TEXT("flesh"), 0x000000, 0.00f, 0, 0.00f, 0 },
			{ TEXT("bat"), TEXT("bat"), TEXT("Beyzbol Sopas\u0131"), TEXT("melee"), TEXT("melee"), 0.5500f, 96.000f, 2.60f, 0.0000f, 1, 0xb45309, 0.350f, true, 1, 0.01f, true, 1.150f, 1, 150, TEXT("Geni\u015F savuru\u015F, geri itme."), TEXT(""), TEXT("heavy"), 0x000000, 0.00f, 0, 0.00f, 0 },
			{ TEXT("axe"), TEXT("axe"), TEXT("Yang\u0131n Baltas\u0131"), TEXT("melee"), TEXT("melee"), 0.7200f, 144.000f, 2.80f, 0.0000f, 1, 0xef4444, 0.450f, true, 1, 0.01f, true, 1.250f, 2, 350, TEXT("A\u011F\u0131r, y\u00FCksek hasar."), TEXT(""), TEXT("heavy"), 0x000000, 0.00f, 0, 0.00f, 0 },
			{ TEXT("viper9"), TEXT("pistol"), TEXT("Viper 9"), TEXT("pistol"), TEXT("pistol"), 0.1100f, 12.750f, 16.00f, 0.0500f, 1, 0xffe4b0, 0.080f, true, 20, 1.00f, false, 0.000f, 1, 200, TEXT("Yar\u0131 otomatik, y\u00FCksek at\u0131\u015F h\u0131z\u0131."), TEXT(""), TEXT("flesh"), 0xffe0a0, 0.00f, 0, 0.00f, 0 },
			{ TEXT("magnum44"), TEXT("pistol"), TEXT("Hand Cannon .45"), TEXT("sniper"), TEXT("pistol"), 0.4200f, 51.000f, 20.00f, 0.0200f, 1, 0xffd27a, 0.320f, true, 6, 1.70f, false, 0.000f, 2, 420, TEXT("A\u011F\u0131r kalibre tabanca, delip ge\u00E7er."), TEXT(""), TEXT("heavy"), 0xffc070, 0.00f, 0, 0.00f, 1 },
			{ TEXT("flare"), TEXT("pistol"), TEXT("Ember Pistol"), TEXT("shotgun"), TEXT("pistol"), 0.6000f, 24.000f, 18.00f, 0.0300f, 1, 0xff5a1f, 0.200f, true, 4, 1.40f, false, 0.000f, 2, 380, TEXT("Yan\u0131c\u0131 mermi: isabet edeni tutu\u015Fturur."), TEXT(""), TEXT("incendiary"), 0xff6a2a, 1.80f, 0, 1.00f, 0 },
			{ TEXT("arc_pistol"), TEXT("pistol"), TEXT("Arc Pistol"), TEXT("pistol"), TEXT("pistol"), 0.2400f, 19.500f, 15.00f, 0.0200f, 1, 0x7cd4ff, 0.100f, true, 12, 1.30f, false, 0.000f, 3, 750, TEXT("Elektrik zinciri 2 hedefe s\u0131\u00E7rar."), TEXT(""), TEXT("shock"), 0x8fdcff, 0.00f, 2, 0.00f, 0 },
			{ TEXT("vector"), TEXT("smg"), TEXT("Stinger PDW"), TEXT("smg"), TEXT("smg"), 0.0450f, 9.300f, 17.00f, 0.0600f, 1, 0xffd0a0, 0.050f, true, 33, 1.20f, false, 0.000f, 2, 400, TEXT("Kompakt PDW, a\u015F\u0131r\u0131 y\u00FCksek at\u0131\u015F h\u0131z\u0131."), TEXT(""), TEXT("flesh"), 0xffc98a, 0.00f, 0, 0.00f, 0 },
			{ TEXT("compact_mp"), TEXT("smg"), TEXT("M10 Machine Pistol"), TEXT("smg"), TEXT("smg"), 0.0700f, 12.000f, 16.00f, 0.0450f, 1, 0xffe0b0, 0.050f, true, 30, 1.10f, false, 0.000f, 1, 220, TEXT("Kabzadan \u015Farj\u00F6rl\u00FC, kompakt makineli tabanca."), TEXT(""), TEXT("flesh"), 0xffd9a0, 0.00f, 0, 0.00f, 0 },
			{ TEXT("cryo_smg"), TEXT("smg"), TEXT("Cryo SMG"), TEXT("smg"), TEXT("smg"), 0.0800f, 10.500f, 17.00f, 0.0500f, 1, 0x9be7ff, 0.050f, true, 36, 1.30f, false, 0.000f, 3, 700, TEXT("Dondurucu mermi: yava\u015Flat\u0131r."), TEXT(""), TEXT("cryo"), 0xb8f0ff, 0.00f, 0, 0.35f, 0 },
			{ TEXT("bulldog_pdw"), TEXT("smg"), TEXT("Bulldog PDW"), TEXT("smg"), TEXT("smg"), 0.0750f, 14.250f, 19.00f, 0.0400f, 1, 0xffcc80, 0.070f, true, 50, 1.60f, false, 0.000f, 2, 520, TEXT("Y\u00FCksek kapasiteli \u015Farj\u00F6r, delici mermi."), TEXT(""), TEXT("flesh"), 0xffc070, 0.00f, 0, 0.00f, 1 },
			{ TEXT("toxin_smg"), TEXT("smg"), TEXT("Veba P\u00FCsk\u00FCrt\u00FCc\u00FC"), TEXT("smg"), TEXT("smg"), 0.0700f, 9.000f, 15.00f, 0.0700f, 1, 0x9cff2e, 0.050f, true, 40, 1.40f, false, 0.000f, 3, 680, TEXT("Zehirli mermi, zamanla hasar."), TEXT(""), TEXT("toxic"), 0xb6ff5a, 0.00f, 0, 0.40f, 0 },
			{ TEXT("carbine_m4"), TEXT("rifle"), TEXT("H-17 Battle Rifle"), TEXT("rifle"), TEXT("rifle"), 0.1000f, 18.750f, 30.00f, 0.0180f, 1, 0xffe08a, 0.110f, true, 30, 1.45f, false, 0.000f, 1, 300, TEXT("A\u011F\u0131r kalibre muharebe t\u00FCfe\u011Fi, isabetli."), TEXT(""), TEXT("flesh"), 0xffd27a, 0.00f, 0, 0.00f, 0 },
			{ TEXT("ak_ravager"), TEXT("rifle"), TEXT("AK Ravager"), TEXT("rifle"), TEXT("rifle"), 0.1200f, 24.000f, 27.00f, 0.0350f, 1, 0xffc060, 0.160f, true, 30, 1.70f, false, 0.000f, 2, 480, TEXT("A\u011F\u0131r kalibre, sert tepme."), TEXT(""), TEXT("heavy"), 0xffb050, 0.00f, 0, 0.00f, 0 },
			{ TEXT("bullpup_f2"), TEXT("rifle"), TEXT("Krinkov Carbine"), TEXT("rifle"), TEXT("rifle"), 0.0850f, 17.250f, 29.00f, 0.0200f, 1, 0xfff0a0, 0.100f, true, 36, 1.60f, false, 0.000f, 2, 520, TEXT("Katlan\u0131r dip\u00E7ikli k\u0131sa AK, h\u0131zl\u0131 ate\u015F."), TEXT(""), TEXT("flesh"), 0xffe08a, 0.00f, 0, 0.00f, 0 },
			{ TEXT("dmr_burst"), TEXT("rifle"), TEXT("Ni\u015Fanc\u0131 T\u00FCfe\u011Fi"), TEXT("sniper"), TEXT("rifle"), 0.2600f, 42.000f, 38.00f, 0.0080f, 1, 0xffffff, 0.200f, true, 20, 1.80f, false, 0.000f, 3, 760, TEXT("Uzun namlu, delici at\u0131\u015F."), TEXT(""), TEXT("heavy"), 0xfff0c0, 0.00f, 0, 0.00f, 1 },
			{ TEXT("inferno_ar"), TEXT("rifle"), TEXT("Inferno AR"), TEXT("rifle"), TEXT("rifle"), 0.1100f, 18.000f, 26.00f, 0.0250f, 1, 0xff7a2a, 0.120f, true, 30, 1.60f, false, 0.000f, 3, 820, TEXT("Yan\u0131c\u0131 mermi: tutu\u015Fturur."), TEXT(""), TEXT("incendiary"), 0xff7a2a, 0.00f, 0, 0.30f, 0 },
			{ TEXT("double_barrel"), TEXT("shotgun"), TEXT("Kesik Namlu"), TEXT("shotgun"), TEXT("rifle"), 0.3200f, 21.000f, 10.00f, 0.1800f, 9, 0xffaa66, 0.450f, true, 4, 1.60f, false, 0.000f, 1, 260, TEXT("Kesik namlu pompal\u0131, devasa sa\u00E7ma."), TEXT(""), TEXT("heavy"), 0xffa04a, 0.00f, 0, 0.00f, 0 },
			{ TEXT("saiga_auto"), TEXT("shotgun"), TEXT("Saiga Auto"), TEXT("shotgun"), TEXT("rifle"), 0.2600f, 14.250f, 12.00f, 0.1300f, 6, 0xffb070, 0.300f, true, 12, 2.20f, false, 0.000f, 2, 620, TEXT("\u015Earj\u00F6rl\u00FC yar\u0131 otomatik av t\u00FCfe\u011Fi."), TEXT(""), TEXT("heavy"), 0xffb45e, 0.00f, 0, 0.00f, 0 },
			{ TEXT("dragons_breath"), TEXT("shotgun"), TEXT("Dragon's Breath"), TEXT("shotgun"), TEXT("rifle"), 0.6000f, 13.500f, 11.00f, 0.1600f, 7, 0xff5a1f, 0.350f, true, 6, 2.00f, false, 0.000f, 3, 880, TEXT("Ate\u015F sa\u00E7mas\u0131: koni \u015Feklinde alev."), TEXT(""), TEXT("incendiary"), 0xff5a1f, 0.00f, 0, 0.50f, 0 },
			{ TEXT("hunter_bolt"), TEXT("sniper"), TEXT("Bullpup .338"), TEXT("sniper"), TEXT("rifle"), 1.0000f, 112.500f, 50.00f, 0.0030f, 1, 0xffffff, 0.420f, true, 5, 2.20f, false, 0.000f, 2, 560, TEXT("Bullpup keskin ni\u015Fanc\u0131, tek at\u0131\u015F tek \u00F6l\u00FCm."), TEXT(""), TEXT("heavy"), 0xfff0c0, 0.00f, 0, 0.00f, 2 },
			{ TEXT("anti_materiel"), TEXT("sniper"), TEXT("A\u011F\u0131r Keskin .50"), TEXT("sniper"), TEXT("rifle"), 1.3000f, 210.000f, 60.00f, 0.0020f, 1, 0xffd27a, 0.700f, true, 4, 2.80f, false, 0.000f, 4, 1500, TEXT("Her \u015Feyi delip ge\u00E7er, \u015Fok dalgas\u0131."), TEXT(""), TEXT("explosive"), 0xffc070, 1.60f, 0, 0.00f, 8 },
			{ TEXT("shredder"), TEXT("lmg"), TEXT("Do\u011Fray\u0131c\u0131 Minigun"), TEXT("lmg"), TEXT("rifle"), 0.0350f, 13.500f, 26.00f, 0.0700f, 1, 0xffcc55, 0.080f, true, 200, 3.40f, false, 0.000f, 4, 1400, TEXT("D\u00F6ner namlu, mermi ya\u011Fmuru."), TEXT(""), TEXT("flesh"), 0xffd06a, 0.00f, 0, 0.00f, 0, true, 0.7f, 0.5f },
			{ TEXT("thumper_gl"), TEXT("lmg"), TEXT("G\u00FCmb\u00FCr Bombaatar"), TEXT("shotgun"), TEXT("rifle"), 0.7500f, 67.500f, 26.00f, 0.0200f, 1, 0xffaa33, 0.400f, true, 6, 2.60f, false, 0.000f, 3, 980, TEXT("Bombaatar: alan hasar\u0131."), TEXT(""), TEXT("explosive"), 0xffaa33, 3.20f, 0, 0.00f, 0 },
			{ TEXT("machete"), TEXT("knife"), TEXT("Pala"), TEXT("melee"), TEXT("melee"), 0.4200f, 84.000f, 2.60f, 0.0000f, 1, 0xd0d8e0, 0.250f, true, 1, 0.01f, true, 1.100f, 2, 300, TEXT("Uzun b\u0131\u00E7ak, geni\u015F kesik."), TEXT(""), TEXT("flesh"), 0x000000, 0.00f, 0, 0.00f, 0 },
			{ TEXT("sirt_pompasi"), TEXT("smg"), TEXT("S\u0131rt Pompas\u0131"), TEXT("smg"), TEXT("smg"), 0.0700f, 8.700f, 14.00f, 0.0850f, 1, 0x9cff2e, 0.040f, true, 45, 1.50f, false, 0.000f, 1, 0, TEXT("Zirai ila\u00E7 pompas\u0131: k\u0131sa menzil, zehir zamanla eritir."), TEXT("tox"), TEXT("toxic"), 0xb6ff5a, 0.00f, 0, 0.25f, 0 },
			{ TEXT("civi_tabancasi"), TEXT("rifle"), TEXT("\u00C7ivi Tabancas\u0131"), TEXT("pistol"), TEXT("rifle"), 0.1300f, 19.500f, 24.00f, 0.0220f, 1, 0xcfd8e3, 0.100f, true, 32, 1.50f, false, 0.000f, 1, 0, TEXT("Kompres\u00F6rl\u00FC \u00E7ivi tabancas\u0131: \u00E7ivi ilk hedefi delip ge\u00E7er."), TEXT("spark"), TEXT("heavy"), 0xd8ecff, 0.00f, 0, 0.00f, 1 },
			{ TEXT("boru_havan"), TEXT("shotgun"), TEXT("Boru Havan"), TEXT("shotgun"), TEXT("rifle"), 0.7000f, 51.000f, 18.00f, 0.0300f, 1, 0xffaa33, 0.420f, true, 5, 2.30f, false, 0.000f, 1, 0, TEXT("El yap\u0131m\u0131 boru havan: tek mermi, k\u00FC\u00E7\u00FCk alan patlamas\u0131."), TEXT("havoc"), TEXT("explosive"), 0xffaa33, 2.20f, 0, 0.00f, 0 },
			{ TEXT("kara_tufek"), TEXT("lmg"), TEXT("Kara T\u00FCfek"), TEXT("lmg"), TEXT("rifle"), 0.0850f, 20.250f, 30.00f, 0.0400f, 1, 0xffb347, 0.140f, true, 100, 2.90f, false, 0.000f, 1, 0, TEXT("Reis'in emektar makinelisi: uzun \u015Ferit, sert vuru\u015F, ilk hedefi deler."), TEXT("reis"), TEXT("heavy"), 0xffc070, 0.00f, 0, 0.00f, 1 },
			{ TEXT("sahin_karabina"), TEXT("rifle"), TEXT("\u015Eahin Karabina"), TEXT("rifle"), TEXT("rifle"), 0.1200f, 17.250f, 30.00f, 0.0160f, 1, 0x7cd4ff, 0.090f, true, 30, 1.40f, false, 0.000f, 1, 0, TEXT("Pilot karabinas\u0131: elektrikli mermi yandaki zombiye s\u0131\u00E7rar."), TEXT("sahin"), TEXT("shock"), 0xbfe8ff, 0.00f, 1, 0.00f, 0 },
			{ TEXT("mezbaha"), TEXT("shotgun"), TEXT("Mezbaha Pompal\u0131"), TEXT("shotgun"), TEXT("rifle"), 0.6200f, 15.750f, 13.00f, 0.1300f, 9, 0xff6b6b, 0.400f, true, 7, 2.10f, false, 0.000f, 1, 0, TEXT("Kasab\u0131n pompal\u0131s\u0131: dibine girene par\u00E7a pin\u00E7ik, sa\u00E7ma iki zombiyi deler."), TEXT("kasap"), TEXT("heavy"), 0xffb45e, 0.00f, 0, 0.00f, 1 },
			{ TEXT("nazar_puskurtucu"), TEXT("smg"), TEXT("Nazar P\u00FCsk\u00FCrt\u00FCc\u00FC"), TEXT("smg"), TEXT("smg"), 0.0750f, 9.900f, 17.00f, 0.0600f, 1, 0xc084fc, 0.050f, true, 42, 1.40f, false, 0.000f, 1, 0, TEXT("Lanetli mermiler: zombiyi dondurur, ruhunu \u00E7eker."), TEXT("cadi"), TEXT("cryo"), 0xd8b4fe, 0.00f, 0, 0.30f, 0 },
			{ TEXT("altin_kartal"), TEXT("pistol"), TEXT("Alt\u0131n Kartal .50"), TEXT("sniper"), TEXT("pistol"), 0.5000f, 63.000f, 24.00f, 0.0120f, 1, 0xffd36a, 0.380f, true, 7, 1.60f, false, 0.000f, 3, 950, TEXT("Alt\u0131n kaplama dev tabanca: her mermi iki zombiyi deler."), TEXT(""), TEXT("heavy"), 0xffd27a, 0.00f, 0, 0.00f, 2 },
			{ TEXT("sok_pdw"), TEXT("smg"), TEXT("\u015Eok PDW"), TEXT("smg"), TEXT("smg"), 0.0650f, 10.800f, 19.00f, 0.0500f, 1, 0x7cd4ff, 0.050f, true, 45, 1.30f, false, 0.000f, 3, 820, TEXT("Elektrikli mermi: her vuru\u015F bir zombiye daha s\u0131\u00E7rar."), TEXT(""), TEXT("shock"), 0xbfe8ff, 0.00f, 1, 0.00f, 0 },
			{ TEXT("buzul_bullpup"), TEXT("rifle"), TEXT("Buzul Bullpup"), TEXT("rifle"), TEXT("rifle"), 0.1000f, 18.750f, 28.00f, 0.0180f, 1, 0xa5f3fc, 0.100f, true, 36, 1.50f, false, 0.000f, 3, 880, TEXT("Kriyojenik mermi: yava\u015Flat\u0131r, donan zombi par\u00E7alan\u0131r."), TEXT(""), TEXT("cryo"), 0xdff8ff, 0.00f, 0, 0.22f, 0 },
			{ TEXT("g3_avci"), TEXT("rifle"), TEXT("G3 Avc\u0131"), TEXT("sniper"), TEXT("rifle"), 0.2000f, 39.000f, 40.00f, 0.0080f, 1, 0xfff0c0, 0.200f, true, 20, 1.80f, false, 0.000f, 2, 520, TEXT("Yar\u0131 otomatik muharebe t\u00FCfe\u011Fi: uzun menzil, sert vuru\u015F."), TEXT(""), TEXT("heavy"), 0xffe0a0, 0.00f, 0, 0.00f, 1 },
			{ TEXT("frag12"), TEXT("shotgun"), TEXT("Frag-12 Otomatik"), TEXT("shotgun"), TEXT("rifle"), 0.3400f, 33.000f, 18.00f, 0.0500f, 3, 0xffaa33, 0.320f, true, 10, 2.40f, false, 0.000f, 4, 1600, TEXT("Patlay\u0131c\u0131 sa\u00E7ma: her sa\u00E7ma k\u00FC\u00E7\u00FCk bir patlama yapar."), TEXT(""), TEXT("explosive"), 0xffaa33, 1.20f, 0, 0.00f, 0 },
			{ TEXT("rail_tufegi"), TEXT("sniper"), TEXT("Rail T\u00FCfe\u011Fi"), TEXT("sniper"), TEXT("rifle"), 1.1500f, 165.000f, 70.00f, 0.0000f, 1, 0x88eeff, 0.500f, true, 4, 2.60f, false, 0.000f, 4, 1800, TEXT("Manyetik ray: hattaki her \u015Feyi delip ge\u00E7er, elektrik s\u0131\u00E7rat\u0131r."), TEXT(""), TEXT("shock"), 0xbfe8ff, 0.00f, 2, 0.00f, 14 },
			{ TEXT("cehennem_m60"), TEXT("lmg"), TEXT("Cehennem M60"), TEXT("lmg"), TEXT("rifle"), 0.0800f, 18.750f, 26.00f, 0.0500f, 1, 0xff7a2a, 0.120f, true, 120, 3.00f, false, 0.000f, 3, 1100, TEXT("Yan\u0131c\u0131 mermili makineli: ge\u00E7ti\u011Fi yeri tutu\u015Fturur."), TEXT(""), TEXT("incendiary"), 0xffa040, 0.00f, 0, 0.30f, 0 },
			{ TEXT("katana"), TEXT("knife"), TEXT("Katana"), TEXT("melee"), TEXT("melee"), 0.3400f, 96.000f, 3.00f, 0.0000f, 1, 0xe0e8f0, 0.200f, true, 1, 0.01f, true, 1.350f, 3, 700, TEXT("H\u0131zl\u0131 ve geni\u015F kesik: kalabal\u0131\u011F\u0131 bi\u00E7er."), TEXT(""), TEXT("flesh"), 0x000000, 0.00f, 0, 0.00f, 0 },
			{ TEXT("balyoz"), TEXT("knife"), TEXT("Balyoz"), TEXT("melee"), TEXT("melee"), 0.8000f, 210.000f, 2.90f, 0.0000f, 1, 0xb0b0b0, 0.500f, true, 1, 0.01f, true, 1.500f, 3, 760, TEXT("Yava\u015F ama yere \u00E7ivi gibi \u00E7akar."), TEXT(""), TEXT("heavy"), 0x000000, 0.00f, 0, 0.00f, 0 },
		};
		return List;
	}

	const TArray<FCBWebOperator>& Operators()
	{
		static const TArray<FCBWebOperator> List = {
			{ TEXT("ironclad"), TEXT("IRONCLAD"), TEXT("assaulter"), TEXT("Assault"), TEXT("Kinetik Nova"), TEXT("IC"), 0x6ea8ff, 1.08f, 7.40f, 130, TEXT("rifle"), TEXT("male") },
			{ TEXT("valkyrie"), TEXT("VALKYRIE"), TEXT("medic"), TEXT("Medic"), TEXT("Biyotik Sis"), TEXT("VK"), 0x38bdf8, 0.98f, 5.60f, 95, TEXT("smg"), TEXT("female") },
			{ TEXT("breaker"), TEXT("BREAKER"), TEXT("breacher"), TEXT("Breacher"), TEXT("Sars\u0131c\u0131 Patlama"), TEXT("BR"), 0xfbbf24, 1.12f, 5.30f, 110, TEXT("shotgun"), TEXT("male") },
			{ TEXT("ghost"), TEXT("GHOST"), TEXT("ghost"), TEXT("Recon"), TEXT("Termal Delici"), TEXT("GH"), 0x88eeff, 0.98f, 5.90f, 85, TEXT("sniper"), TEXT("female") },
			{ TEXT("tox"), TEXT("TOX"), TEXT("alchemist"), TEXT("Alchemist"), TEXT("Zehir Bulutu"), TEXT("TX"), 0x84cc16, 0.96f, 6.10f, 90, TEXT("sirt_pompasi"), TEXT("female") },
			{ TEXT("spark"), TEXT("SPARK"), TEXT("engineer"), TEXT("Engineer"), TEXT("N\u00F6bet\u00E7i Darbe"), TEXT("SP"), 0xf97316, 1.00f, 5.80f, 100, TEXT("civi_tabancasi"), TEXT("female") },
			{ TEXT("warden"), TEXT("WARDEN"), TEXT("gunner"), TEXT("Gunner"), TEXT("A\u015F\u0131r\u0131 H\u0131z"), TEXT("WD"), 0x22d3ee, 1.15f, 5.00f, 125, TEXT("lmg"), TEXT("male") },
			{ TEXT("havoc"), TEXT("HAVOC"), TEXT("demolisher"), TEXT("Demolisher"), TEXT("Salk\u0131m Bombard\u0131man"), TEXT("HV"), 0xfb7185, 1.05f, 5.50f, 105, TEXT("boru_havan"), TEXT("male") },
			{ TEXT("reis"), TEXT("RE\u0130S"), TEXT("gunner"), TEXT("Gunner"), TEXT("Hal\u0131 Bombard\u0131man\u0131"), TEXT("RS"), 0xffa040, 1.06f, 5.40f, 135, TEXT("kara_tufek"), TEXT("male") },
			{ TEXT("sahin"), TEXT("\u015EAH\u0130N"), TEXT("engineer"), TEXT("Engineer"), TEXT("F\u00FCze S\u00FCr\u00FCs\u00FC"), TEXT("\u015EH"), 0x5ee0ff, 1.00f, 6.30f, 95, TEXT("sahin_karabina"), TEXT("female") },
			{ TEXT("kasap"), TEXT("KASAP"), TEXT("demolisher"), TEXT("Demolisher"), TEXT("K\u0131yma Makinesi"), TEXT("KS"), 0xff3b3b, 1.10f, 5.70f, 150, TEXT("mezbaha"), TEXT("male") },
			{ TEXT("cadi"), TEXT("CADI"), TEXT("alchemist"), TEXT("Alchemist"), TEXT("Ruh Hasad\u0131"), TEXT("CD"), 0xb26bff, 0.98f, 6.00f, 100, TEXT("nazar_puskurtucu"), TEXT("female") },
		};
		return List;
	}

	const TArray<FCBWebZombie>& Zombies()
	{
		static const TArray<FCBWebZombie> List = {
			{ TEXT("grunt"), TEXT("Le\u015F"), 105.0f, 2.575f, 5.0f, 1.030f, 1.15f, 3 },
			{ TEXT("runner"), TEXT("Ko\u015Fucu"), 90.0f, 4.625f, 4.0f, 0.870f, 1.35f, 5 },
			{ TEXT("tank"), TEXT("Tank"), 630.0f, 1.350f, 12.0f, 1.550f, 1.85f, 16 },
			{ TEXT("acid"), TEXT("Asit\u00E7i"), 210.0f, 2.900f, 8.0f, 1.150f, 7.50f, 8 },
			{ TEXT("boss"), TEXT("Mutant"), 1200.0f, 1.550f, 18.0f, 2.200f, 2.40f, 40 },
			{ TEXT("screamer"), TEXT("\u00C7\u0131\u011F\u0131rtkan"), 240.0f, 2.550f, 4.0f, 1.220f, 6.40f, 12 },
			{ TEXT("crawler"), TEXT("S\u00FCr\u00FCngen"), 105.0f, 3.100f, 6.0f, 0.950f, 1.20f, 5 },
			{ TEXT("bloater"), TEXT("\u015Ei\u015Fko"), 330.0f, 1.550f, 7.0f, 1.250f, 1.60f, 10 },
			{ TEXT("stalker"), TEXT("G\u00F6lge"), 165.0f, 3.600f, 7.0f, 0.950f, 1.15f, 9 },
			{ TEXT("burner"), TEXT("Kor"), 195.0f, 2.500f, 6.0f, 1.050f, 1.15f, 8 },
			{ TEXT("riot"), TEXT("\u00C7evik Kuvvet"), 450.0f, 1.900f, 9.0f, 1.120f, 1.60f, 14 },
			{ TEXT("hive"), TEXT("Kovan"), 510.0f, 1.450f, 7.0f, 1.250f, 1.60f, 16 },
			{ TEXT("volt"), TEXT("Voltaj"), 210.0f, 2.600f, 6.0f, 1.000f, 1.15f, 10 },
			{ TEXT("hooker"), TEXT("\u00C7engelci"), 825.0f, 1.700f, 12.0f, 1.000f, 2.20f, 26 },
			// A23.4 (id, name, hp, speed, damage, scale, engage m, xp)
			{ TEXT("leaper"), TEXT("S\u0131\u00E7rayan"), 120.0f, 3.400f, 9.0f, 0.950f, 1.20f, 8 },
			{ TEXT("armored"), TEXT("Z\u0131rhl\u0131"), 380.0f, 1.900f, 9.0f, 1.150f, 1.60f, 12 },
			{ TEXT("kamikaze"), TEXT("Canl\u0131 Bomba"), 70.0f, 4.200f, 6.0f, 0.950f, 1.10f, 7 },
			{ TEXT("regen"), TEXT("Yenilenen"), 260.0f, 2.400f, 7.0f, 1.050f, 1.20f, 10 },
			{ TEXT("toxtrail"), TEXT("Zehir \u0130zi"), 170.0f, 2.600f, 6.0f, 1.000f, 1.20f, 8 },
			{ TEXT("frost"), TEXT("Donuk"), 220.0f, 2.200f, 8.0f, 1.050f, 1.30f, 9 },
			{ TEXT("guardian"), TEXT("Koruyucu"), 300.0f, 1.800f, 6.0f, 1.100f, 1.40f, 14 },
			{ TEXT("shaman"), TEXT("\u015Eaman"), 180.0f, 2.000f, 5.0f, 1.000f, 1.30f, 14 },
			{ TEXT("splitter"), TEXT("B\u00F6l\u00FCnen"), 240.0f, 2.400f, 7.0f, 1.150f, 1.30f, 10 },
			{ TEXT("burrower"), TEXT("Kaz\u0131c\u0131"), 200.0f, 2.600f, 9.0f, 1.000f, 1.30f, 11 },
			{ TEXT("alpha"), TEXT("Alfa"), 420.0f, 2.900f, 11.0f, 1.250f, 1.50f, 18 },
			{ TEXT("blinker"), TEXT("Yans\u0131ma"), 140.0f, 2.700f, 8.0f, 0.950f, 1.20f, 10 },
			{ TEXT("charger"), TEXT("Ko\u00E7"), 520.0f, 2.000f, 14.0f, 1.350f, 1.70f, 18 },
			{ TEXT("blind"), TEXT("K\u00F6r"), 230.0f, 3.000f, 12.0f, 1.050f, 1.30f, 9 },
			{ TEXT("sticky"), TEXT("Yap\u0131\u015Fkan"), 210.0f, 2.200f, 6.0f, 1.050f, 1.30f, 9 },
			{ TEXT("radioactive"), TEXT("Radyoaktif"), 260.0f, 2.100f, 7.0f, 1.050f, 1.30f, 12 },
			{ TEXT("soldier"), TEXT("Asker"), 240.0f, 2.600f, 9.0f, 1.000f, 1.30f, 11 },
			{ TEXT("darkener"), TEXT("Karart\u0131c\u0131"), 190.0f, 2.400f, 6.0f, 1.000f, 1.30f, 11 },
			{ TEXT("giant"), TEXT("Dev"), 1500.0f, 1.400f, 22.0f, 1.900f, 2.60f, 45 },
			{ TEXT("larva"), TEXT("Larva"), 45.0f, 4.400f, 3.0f, 0.850f, 1.00f, 2 },
		};
		return List;
	}

}
