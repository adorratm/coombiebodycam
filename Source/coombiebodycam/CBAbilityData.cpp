// GENERATED from COOMBIE web heroAbilities.ts (HERO_ABILITIES + HERO_SHOUTS). Damage x15, metres x100.
#include "CBAbilityData.h"

#include <initializer_list>

namespace
{
	FLinearColor Hex(uint32 C) { return FLinearColor(FColor((C >> 16) & 255, (C >> 8) & 255, C & 255, 255)); }
}

namespace CBAbilities
{
	FCBAbilityDef Get(ECBOperator Op, int32 Slot)
	{
		FCBAbilityDef D;
		switch (Op)
		{
		case ECBOperator::Ironclad:
			switch (Slot)
			{
			case 0:
			{
				D.Id = TEXT("frag"); D.Name = TEXT("Par\u00E7a Bombas\u0131"); D.Desc = TEXT("Ni\u015Fan noktas\u0131na el bombas\u0131; alan hasar\u0131."); D.Color = Hex(0xffa040); D.Cooldown = 7.00f;
				D.Effect = ECBAbilityEffect::Grenade; D.Anim = ECBAbilityAnim::Throw; D.AimRange = 1600.0f;
				D.Radius = 340.0f; D.Damage = 135.0f; D.Count = 0;
				return D;
			}
			case 1:
			{
				D.Id = TEXT("bulwark"); D.Name = TEXT("Balistik Kalkan"); D.Desc = TEXT("5 sn %60 hasar azaltma, etraf\u0131 iter."); D.Color = Hex(0x6ea8ff); D.Cooldown = 14.00f;
				D.Effect = ECBAbilityEffect::Buff; D.Anim = ECBAbilityAnim::Shout; D.AimRange = 0.0f;
				D.Duration = 5.00f; D.BuffDamage = 1.00f; D.BuffFireRate = 1.00f; D.BuffMove = 1.00f; D.BuffArmor = 0.60f; D.BuffCrit = 0.00f; D.BuffNova = 350.0f;
				return D;
			}
			case 2:
			{
				D.Id = TEXT("m2_nest"); D.Name = TEXT("M2 A\u011F\u0131r Makineli"); D.Desc = TEXT("Tripodlu .50 makineli mevzi kurar: 10 sn arka arkaya a\u011F\u0131r mermi ya\u011Fd\u0131r\u0131r."); D.Color = Hex(0xffa040); D.Cooldown = 26.00f;
				D.Effect = ECBAbilityEffect::Turret; D.Anim = ECBAbilityAnim::Cast; D.AimRange = 500.0f;
				D.Duration = 10.00f; D.Damage = 95.0f; D.Rate = 0.110f; D.Range = 2400.0f; D.Chain = 0;
				return D;
			}
			default:
			{
				D.Id = TEXT("h_ironclad"); D.Name = TEXT("Hassiktir Ordan!"); D.Desc = TEXT("Kalkanla omuz darbesi: etraf\u0131ndakileri yere serer."); D.Color = Hex(0xffd36a); D.Cooldown = 32.00f;
				D.Effect = ECBAbilityEffect::Nova; D.Anim = ECBAbilityAnim::Shout; D.AimRange = 0.0f;
				D.Radius = 700.0f; D.Damage = 150.0f; D.Knock = 6.00f;
				for (const TCHAR* L : { TEXT("HASS\u0130KT\u0130R ORDAN!"), TEXT("Defolun lan!"), TEXT("Kim \u00E7a\u011F\u0131rd\u0131 sizi amk?!") }) D.Shouts.Add(L);
				return D;
			}
			}
		case ECBOperator::Valkyrie:
			switch (Slot)
			{
			case 0:
			{
				D.Id = TEXT("first_aid"); D.Name = TEXT("\u0130lk Yard\u0131m \u00C7antas\u0131"); D.Desc = TEXT("\u00C7antay\u0131 ekibe atar: alandaki herkes 6 sn boyunca iyile\u015Fir."); D.Color = Hex(0x5ad46a); D.Cooldown = 11.00f;
				D.Effect = ECBAbilityEffect::Zone; D.Anim = ECBAbilityAnim::Throw; D.AimRange = 1200.0f;
				D.ZoneKind = ECBZoneKind::Heal; D.ZoneRadius = 380.0f; D.ZoneDps = 0.06f; D.ZoneDur = 6.00f; D.Amount = 0.30f;
				return D;
			}
			case 1:
			{
				D.Id = TEXT("adrenaline"); D.Name = TEXT("Adrenalin \u0130\u011Fnesi"); D.Desc = TEXT("Ekip: h\u0131z \u00D71.3, ate\u015F h\u0131z\u0131 \u00D71.3."); D.Color = Hex(0x38bdf8); D.Cooldown = 12.00f;
				D.Effect = ECBAbilityEffect::Buff; D.Anim = ECBAbilityAnim::Shout; D.AimRange = 0.0f;
				D.Duration = 6.00f; D.BuffDamage = 1.00f; D.BuffFireRate = 1.30f; D.BuffMove = 1.30f; D.BuffArmor = 0.00f; D.BuffCrit = 0.00f; D.BuffNova = 0.0f;
				return D;
			}
			case 2:
			{
				D.Id = TEXT("field_station"); D.Name = TEXT("Sahra Sa\u011Fl\u0131k \u0130stasyonu"); D.Desc = TEXT("Sedye ve t\u0131bbi malzeme kurar: 12 sn i\u00E7indekiler iyile\u015Fir, d\u00FC\u015Fenler kalkar."); D.Color = Hex(0x5ad46a); D.Cooldown = 30.00f;
				D.Effect = ECBAbilityEffect::Zone; D.Anim = ECBAbilityAnim::Cast; D.AimRange = 0.0f;
				D.bZoneAtSelf = true; D.ZoneKind = ECBZoneKind::Heal; D.ZoneRadius = 520.0f; D.ZoneDps = 0.08f; D.ZoneDur = 12.00f; D.Amount = 0.40f;
				return D;
			}
			default:
			{
				D.Id = TEXT("h_valkyrie"); D.Name = TEXT("Kalk Lan Aya\u011Fa!"); D.Desc = TEXT("D\u00FC\u015Fenleri kald\u0131r\u0131r, ekibi %50 iyile\u015Ftirir."); D.Color = Hex(0x7cffb2); D.Cooldown = 40.00f;
				D.Effect = ECBAbilityEffect::Heal; D.Anim = ECBAbilityAnim::Shout; D.AimRange = 0.0f;
				D.Radius = 1100.0f; D.Amount = 0.50f;
				for (const TCHAR* L : { TEXT("KALK LAN AYA\u011EA!"), TEXT("\u00D6lmek yok, mesai var!"), TEXT("Anan\u0131z\u0131n ak s\u00FCt\u00FC gibi helal olsun bu i\u011Fne!") }) D.Shouts.Add(L);
				return D;
			}
			}
		case ECBOperator::Breaker:
			switch (Slot)
			{
			case 0:
			{
				D.Id = TEXT("breach_dash"); D.Name = TEXT("Kap\u0131 K\u0131rma Hamlesi"); D.Desc = TEXT("\u0130leri at\u0131l, yoldakileri ez."); D.Color = Hex(0xfbbf24); D.Cooldown = 5.00f;
				D.Effect = ECBAbilityEffect::Dash; D.Anim = ECBAbilityAnim::Dash; D.AimRange = 0.0f;
				D.Range = 700.0f; D.Damage = 105.0f; D.Invuln = 0.45f;
				return D;
			}
			case 1:
			{
				D.Id = TEXT("flashbang"); D.Name = TEXT("Fla\u015F Bombas\u0131"); D.Desc = TEXT("K\u00F6r eder: zombileri neredeyse durdurur."); D.Color = Hex(0xfff6c0); D.Cooldown = 12.00f;
				D.Effect = ECBAbilityEffect::Grenade; D.Anim = ECBAbilityAnim::Throw; D.AimRange = 1600.0f;
				D.Radius = 500.0f; D.Damage = 30.0f; D.Count = 0; D.Status = ECBStatus::Chill; D.StatusPower = 3.50f;
				return D;
			}
			case 2:
			{
				D.Id = TEXT("breach_charge"); D.Name = TEXT("Kap\u0131 K\u0131rma Patlay\u0131c\u0131s\u0131"); D.Desc = TEXT("\u015Eekilli patlay\u0131c\u0131: \u00F6n\u00FCndeki koniyi yarar, duvar\u0131n arkas\u0131ndakileri bile savurur."); D.Color = Hex(0xff9f1a); D.Cooldown = 22.00f;
				D.Effect = ECBAbilityEffect::Grenade; D.Anim = ECBAbilityAnim::Throw; D.AimRange = 700.0f;
				D.Radius = 520.0f; D.Damage = 420.0f; D.Knock = 3.0f; D.Count = 0;
				return D;
			}
			default:
			{
				D.Id = TEXT("h_breaker"); D.Name = TEXT("\u00C7ekil \u00D6n\u00FCmden!"); D.Desc = TEXT("K\u00F6r gibi dalar: uzun h\u00FCcum, b\u00FCy\u00FCk hasar."); D.Color = Hex(0xffb02e); D.Cooldown = 30.00f;
				D.Effect = ECBAbilityEffect::Rampage; D.Anim = ECBAbilityAnim::Dash; D.AimRange = 0.0f;
				D.Count = 3; D.Range = 900.0f; D.Damage = 330.0f; D.Delay = 0.30f;
				for (const TCHAR* L : { TEXT("\u00C7EK\u0130L \u00D6N\u00DCMDEN!"), TEXT("Kap\u0131 map\u0131 tan\u0131mam lan!"), TEXT("Geliyorum amk!") }) D.Shouts.Add(L);
				return D;
			}
			}
		case ECBOperator::Tox:
			switch (Slot)
			{
			case 0:
			{
				D.Id = TEXT("toxin_flask"); D.Name = TEXT("Zehir \u015Ei\u015Fesi"); D.Desc = TEXT("Zehirli bulut b\u0131rakan \u015Fi\u015Fe."); D.Color = Hex(0x9cff2e); D.Cooldown = 7.00f;
				D.Effect = ECBAbilityEffect::Grenade; D.Anim = ECBAbilityAnim::Throw; D.AimRange = 1600.0f;
				D.Radius = 220.0f; D.Damage = 30.0f; D.Count = 0; D.Status = ECBStatus::Toxin; D.StatusPower = 2.50f; D.ZoneKind = ECBZoneKind::Toxin; D.ZoneRadius = 360.0f; D.ZoneDps = 52.5f; D.ZoneDur = 6.00f;
				return D;
			}
			case 1:
			{
				D.Id = TEXT("gas_mask"); D.Name = TEXT("Gaz Maskesi + Duman Perdesi"); D.Desc = TEXT("Maskeyi takar, etraf\u0131na yo\u011Fun CS dumanl\u0131 perde \u00E7eker: i\u00E7indeki zombiler bo\u011Fulur."); D.Color = Hex(0x84cc16); D.Cooldown = 14.00f;
				D.Effect = ECBAbilityEffect::Zone; D.Anim = ECBAbilityAnim::Cast; D.AimRange = 0.0f;
				D.bZoneAtSelf = true; D.bZoneFollow = true; D.ZoneKind = ECBZoneKind::Toxin; D.ZoneRadius = 360.0f; D.ZoneDps = 45.0f; D.ZoneDur = 7.00f;
				return D;
			}
			case 2:
			{
				D.Id = TEXT("chem_mines"); D.Name = TEXT("Kimyasal May\u0131n Tarlas\u0131"); D.Desc = TEXT("Ni\u015Fan hatt\u0131na 3 may\u0131n d\u00F6ker: \u00FCst\u00FCne basan zombi zehir bulutunda kal\u0131r."); D.Color = Hex(0x9cff2e); D.Cooldown = 26.00f;
				D.Effect = ECBAbilityEffect::Strike; D.Anim = ECBAbilityAnim::Throw; D.AimRange = 1400.0f;
				D.Count = 3; D.Radius = 260.0f; D.Damage = 150.0f; D.Delay = 0.60f; D.Spacing = 260.0f; D.Status = ECBStatus::Toxin; D.StatusPower = 2.5f; D.ZoneKind = ECBZoneKind::Toxin; D.ZoneRadius = 280.0f; D.ZoneDps = 55.0f; D.ZoneDur = 6.00f;
				return D;
			}
			default:
			{
				D.Id = TEXT("h_tox"); D.Name = TEXT("Kokunu Sevsinler"); D.Desc = TEXT("Biber gaz\u0131 bidonunu patlat\u0131r: seni takip eden yak\u0131c\u0131 bulut."); D.Color = Hex(0x9cff2e); D.Cooldown = 32.00f;
				D.Effect = ECBAbilityEffect::Zone; D.Anim = ECBAbilityAnim::Shout; D.AimRange = 0.0f;
				D.bZoneAtSelf = true; D.bZoneFollow = true; D.ZoneKind = ECBZoneKind::Toxin; D.ZoneRadius = 600.0f; D.ZoneDps = 90.0f; D.ZoneDur = 7.00f;
				for (const TCHAR* L : { TEXT("KOKUNU SEVS\u0130NLER!"), TEXT("Pardon, fasulye yemi\u015Ftim."), TEXT("Burnunuzun dire\u011Fi k\u0131r\u0131ls\u0131n lan!") }) D.Shouts.Add(L);
				return D;
			}
			}
		case ECBOperator::Ghost:
			switch (Slot)
			{
			case 0:
			{
				D.Id = TEXT("smoke_grenade"); D.Name = TEXT("Sis Bombas\u0131"); D.Desc = TEXT("Yo\u011Fun duman: zombiler seni kaybeder, sen de geri \u00E7ekilirsin."); D.Color = Hex(0xcbd5e1); D.Cooldown = 9.00f;
				D.Effect = ECBAbilityEffect::Zone; D.Anim = ECBAbilityAnim::Throw; D.AimRange = 1400.0f;
				D.ZoneKind = ECBZoneKind::Smoke; D.ZoneRadius = 420.0f; D.ZoneDps = 0.0f; D.ZoneDur = 8.00f; D.Status = ECBStatus::Chill; D.StatusPower = 2.0f;
				return D;
			}
			case 1:
			{
				D.Id = TEXT("hunters_mark"); D.Name = TEXT("Avc\u0131 \u0130\u015Fareti"); D.Desc = TEXT("7 sn kritik +%35, hasar \u00D71.25."); D.Color = Hex(0xc4b5fd); D.Cooldown = 11.00f;
				D.Effect = ECBAbilityEffect::Buff; D.Anim = ECBAbilityAnim::Shout; D.AimRange = 0.0f;
				D.Duration = 7.00f; D.BuffDamage = 1.25f; D.BuffFireRate = 1.00f; D.BuffMove = 1.00f; D.BuffArmor = 0.00f; D.BuffCrit = 0.35f; D.BuffNova = 0.0f;
				return D;
			}
			case 2:
			{
				D.Id = TEXT("silent_exec"); D.Name = TEXT("Sessiz \u0130nfaz"); D.Desc = TEXT("Susturuculu seri at\u0131\u015F: zaman yava\u015Flar, en yak\u0131n 8 zombinin kafas\u0131na mermi."); D.Color = Hex(0x88eeff); D.Cooldown = 26.00f;
				D.Effect = ECBAbilityEffect::Chain; D.Anim = ECBAbilityAnim::Cast; D.AimRange = 0.0f;
				D.Count = 8; D.Damage = 330.0f; D.Range = 1600.0f;
				return D;
			}
			default:
			{
				D.Id = TEXT("h_ghost"); D.Name = TEXT("G\u00F6rmedin Beni"); D.Desc = TEXT("6 sn: kritik +%60, h\u0131z \u00D71.4, k\u0131sa dokunulmazl\u0131k."); D.Color = Hex(0xc4b5fd); D.Cooldown = 34.00f;
				D.Effect = ECBAbilityEffect::Buff; D.Anim = ECBAbilityAnim::Shout; D.AimRange = 0.0f;
				D.Duration = 6.00f; D.BuffDamage = 1.20f; D.BuffFireRate = 1.00f; D.BuffMove = 1.40f; D.BuffArmor = 0.00f; D.BuffCrit = 0.60f; D.BuffNova = 0.0f;
				for (const TCHAR* L : { TEXT("G\u00F6rmedin beni, tamam m\u0131?"), TEXT("P\u0131\u015F\u015Ft... arkanday\u0131m lan."), TEXT("Ninja de\u011Filim, sadece sessizim amk.") }) D.Shouts.Add(L);
				return D;
			}
			}
		case ECBOperator::Spark:
			switch (Slot)
			{
			case 0:
			{
				D.Id = TEXT("shock_trap"); D.Name = TEXT("\u015Eok Kapan\u0131"); D.Desc = TEXT("Yere taser kapan\u0131 kurar: yak\u0131n\u0131ndaki 3 zombiyi \u015Fokla durdurur."); D.Color = Hex(0x7cd4ff); D.Cooldown = 15.00f;
				D.Effect = ECBAbilityEffect::Turret; D.Anim = ECBAbilityAnim::Throw; D.AimRange = 700.0f;
				D.Duration = 10.00f; D.Damage = 33.0f; D.Rate = 0.550f; D.Range = 500.0f; D.Chain = 3;
				return D;
			}
			case 1:
			{
				D.Id = TEXT("taser_gun"); D.Name = TEXT("Taser Tabancas\u0131"); D.Desc = TEXT("Elektrotlar 3 zombiye s\u0131\u00E7rar, hepsini k\u0131sa s\u00FCre kilitler."); D.Color = Hex(0x9be7ff); D.Cooldown = 9.00f;
				D.Effect = ECBAbilityEffect::Chain; D.Anim = ECBAbilityAnim::Cast; D.AimRange = 1100.0f;
				D.Count = 3; D.Damage = 110.0f; D.Range = 900.0f; D.Status = ECBStatus::Chill; D.StatusPower = 3.0f;
				return D;
			}
			case 2:
			{
				D.Id = TEXT("floodlight"); D.Name = TEXT("Projekt\u00F6r + Jenerat\u00F6r"); D.Desc = TEXT("Jenerat\u00F6rl\u00FC projekt\u00F6r kurar: 8 sn \u0131\u015F\u0131\u011Fa bakan zombiler k\u00F6r olur ve yava\u015Flar."); D.Color = Hex(0xfff6c0); D.Cooldown = 28.00f;
				D.Effect = ECBAbilityEffect::Zone; D.Anim = ECBAbilityAnim::Cast; D.AimRange = 900.0f;
				D.ZoneKind = ECBZoneKind::Cryo; D.ZoneRadius = 900.0f; D.ZoneDps = 20.0f; D.ZoneDur = 8.00f; D.Status = ECBStatus::Chill; D.StatusPower = 3.0f;
				return D;
			}
			default:
			{
				D.Id = TEXT("h_spark"); D.Name = TEXT("Elektrik Faturas\u0131"); D.Desc = TEXT("12 zombiye s\u0131\u00E7rayan dev y\u0131ld\u0131r\u0131m."); D.Color = Hex(0x7cd4ff); D.Cooldown = 30.00f;
				D.Effect = ECBAbilityEffect::Chain; D.Anim = ECBAbilityAnim::Cast; D.AimRange = 1100.0f;
				D.Count = 12; D.Damage = 210.0f; D.Range = 1400.0f; D.Status = ECBStatus::Chill; D.StatusPower = 2.0f;
				for (const TCHAR* L : { TEXT("FATURAYI S\u0130Z \u00D6DEY\u0130N!"), TEXT("Ka\u00E7ak elektrik bu, kimseye s\u00F6ylemeyin."), TEXT("\u00C7arp\u0131l\u0131n lan hepiniz!") }) D.Shouts.Add(L);
				return D;
			}
			}
		case ECBOperator::Warden:
			switch (Slot)
			{
			case 0:
			{
				D.Id = TEXT("sentry"); D.Name = TEXT("N\u00F6bet\u00E7i Taret"); D.Desc = TEXT("12 sn otomatik ate\u015F eden taret."); D.Color = Hex(0x22d3ee); D.Cooldown = 16.00f;
				D.Effect = ECBAbilityEffect::Turret; D.Anim = ECBAbilityAnim::Cast; D.AimRange = 600.0f;
				D.Duration = 12.00f; D.Damage = 19.5f; D.Rate = 0.140f; D.Range = 1500.0f; D.Chain = 0;
				return D;
			}
			case 1:
			{
				D.Id = TEXT("razor_wire"); D.Name = TEXT("Tel Barikat"); D.Desc = TEXT("Ni\u015Fan noktas\u0131na tel \u00F6rg\u00FC barikat kurar: i\u00E7inden ge\u00E7en zombiler yava\u015Flar ve kanar."); D.Color = Hex(0x9be7ff); D.Cooldown = 13.00f;
				D.Effect = ECBAbilityEffect::Zone; D.Anim = ECBAbilityAnim::Throw; D.AimRange = 1400.0f;
				D.bZoneAtSelf = false; D.bZoneFollow = false; D.ZoneKind = ECBZoneKind::Cryo; D.ZoneRadius = 500.0f; D.ZoneDps = 22.5f; D.ZoneDur = 6.00f;
				return D;
			}
			case 2:
			{
				D.Id = TEXT("sandbags"); D.Name = TEXT("Kum Torbas\u0131 Mevzisi"); D.Desc = TEXT("Kum torbas\u0131 halkas\u0131 dizer: 9 sn i\u00E7erideki ekip %65 az hasar al\u0131r, zombiler a\u015Famaz."); D.Color = Hex(0xc2a36b); D.Cooldown = 28.00f;
				D.Effect = ECBAbilityEffect::Bastion; D.Anim = ECBAbilityAnim::Cast; D.AimRange = 0.0f;
				D.Duration = 9.00f; D.Radius = 550.0f; D.BuffArmor = 0.65f; D.Damage = 0.0f;
				return D;
			}
			default:
			{
				D.Id = TEXT("h_warden"); D.Name = TEXT("Buras\u0131 Benim Mahallem"); D.Desc = TEXT("Kubbe: 6 sn i\u00E7eride %70 az hasar, girenler yanar."); D.Color = Hex(0x7cc4ff); D.Cooldown = 38.00f;
				D.Effect = ECBAbilityEffect::Bastion; D.Anim = ECBAbilityAnim::Cast; D.AimRange = 0.0f;
				D.Duration = 6.00f; D.Radius = 450.0f; D.BuffArmor = 0.70f; D.Damage = 105.0f;
				for (const TCHAR* L : { TEXT("BURASI BEN\u0130M MAHALLEM!"), TEXT("Bu taraftan ge\u00E7i\u015F yok lan!"), TEXT("Kimlik kontrol\u00FC amk, da\u011F\u0131l\u0131n!") }) D.Shouts.Add(L);
				return D;
			}
			}
		case ECBOperator::Havoc:
			switch (Slot)
			{
			case 0:
			{
				D.Id = TEXT("molotov"); D.Name = TEXT("Molotof"); D.Desc = TEXT("Yanan alan b\u0131rak\u0131r."); D.Color = Hex(0xff5a1f); D.Cooldown = 8.00f;
				D.Effect = ECBAbilityEffect::Grenade; D.Anim = ECBAbilityAnim::Throw; D.AimRange = 1600.0f;
				D.Radius = 260.0f; D.Damage = 45.0f; D.Count = 0; D.Status = ECBStatus::Burn; D.StatusPower = 2.00f; D.ZoneKind = ECBZoneKind::Fire; D.ZoneRadius = 320.0f; D.ZoneDps = 67.5f; D.ZoneDur = 5.00f;
				return D;
			}
			case 1:
			{
				D.Id = TEXT("fuel_can"); D.Name = TEXT("Benzin Bidonu"); D.Desc = TEXT("Benzin bidonu f\u0131rlat\u0131r: yere d\u00F6k\u00FCl\u00FCr, tutu\u015Fur ve alan\u0131 yakar."); D.Color = Hex(0xff7a2a); D.Cooldown = 11.00f;
				D.Effect = ECBAbilityEffect::Grenade; D.Anim = ECBAbilityAnim::Throw; D.AimRange = 1300.0f;
				D.Radius = 360.0f; D.Damage = 90.0f; D.Count = 0; D.Status = ECBStatus::Burn; D.StatusPower = 3.00f; D.ZoneKind = ECBZoneKind::Fire; D.ZoneRadius = 380.0f; D.ZoneDps = 70.0f; D.ZoneDur = 6.00f;
				return D;
			}
			case 2:
			{
				D.Id = TEXT("flamethrower"); D.Name = TEXT("Alev Makinesi"); D.Desc = TEXT("6 sn alev p\u00FCsk\u00FCrt\u00FCr: \u00F6n\u00FCndeki her \u015Feyi tutu\u015Fturur."); D.Color = Hex(0xff3d1a); D.Cooldown = 26.00f;
				D.Effect = ECBAbilityEffect::Zone; D.Anim = ECBAbilityAnim::Cast; D.AimRange = 0.0f;
				D.bZoneAtSelf = true; D.bZoneFollow = true; D.ZoneKind = ECBZoneKind::Fire; D.ZoneRadius = 520.0f; D.ZoneDps = 160.0f; D.ZoneDur = 6.00f; D.Status = ECBStatus::Burn; D.StatusPower = 3.5f;
				return D;
			}
			default:
			{
				D.Id = TEXT("h_havoc"); D.Name = TEXT("Yak Lan Hepsini!"); D.Desc = TEXT("Ni\u015Fana dev alev \u015Feridi."); D.Color = Hex(0xff5a1f); D.Cooldown = 32.00f;
				D.Effect = ECBAbilityEffect::Strike; D.Anim = ECBAbilityAnim::Shout; D.AimRange = 1800.0f;
				D.Count = 5; D.Radius = 280.0f; D.Damage = 210.0f; D.Delay = 0.50f; D.Spacing = 220.0f; D.Status = ECBStatus::Burn; D.StatusPower = 2.5f; D.ZoneKind = ECBZoneKind::Fire; D.ZoneRadius = 260.0f; D.ZoneDps = 90.0f; D.ZoneDur = 5.00f;
				for (const TCHAR* L : { TEXT("YAK LAN HEPS\u0130N\u0130!"), TEXT("Mangal yakt\u0131k, buyrun!"), TEXT("K\u0131zarm\u0131\u015F zombi isteyen?!") }) D.Shouts.Add(L);
				return D;
			}
			}
		case ECBOperator::Reis:
			switch (Slot)
			{
			case 0:
			{
				D.Id = TEXT("mortar"); D.Name = TEXT("Havan At\u0131\u015F\u0131"); D.Desc = TEXT("K\u0131rm\u0131z\u0131 duman i\u015Faretine 3 havan mermisi d\u00FC\u015Fer."); D.Color = Hex(0xff9a3c); D.Cooldown = 9.00f;
				D.Effect = ECBAbilityEffect::Strike; D.Anim = ECBAbilityAnim::Throw; D.AimRange = 1800.0f;
				D.Count = 3; D.Radius = 300.0f; D.Damage = 210.0f; D.Delay = 1.40f; D.Spacing = 220.0f;
				return D;
			}
			case 1:
			{
				D.Id = TEXT("take_cover"); D.Name = TEXT("Siper Al!"); D.Desc = TEXT("\u00D6ne kum torbas\u0131 duvar\u0131 kurar; ekip 6 sn: %35 az hasar, ate\u015F \u00D71.25."); D.Color = Hex(0xd8a24a); D.Cooldown = 12.00f;
				D.Effect = ECBAbilityEffect::Buff; D.Anim = ECBAbilityAnim::Shout; D.AimRange = 0.0f;
				D.Duration = 6.00f; D.BuffDamage = 1.00f; D.BuffFireRate = 1.25f; D.BuffMove = 1.00f; D.BuffArmor = 0.35f; D.BuffCrit = 0.00f; D.BuffNova = 0.0f;
				return D;
			}
			case 2:
			{
				D.Id = TEXT("air_support"); D.Name = TEXT("Hava Deste\u011Fi"); D.Desc = TEXT("Jet ni\u015Fan hatt\u0131 boyunca top at\u0131\u015F\u0131 yapar: 10 patlama, yanan \u015Ferit."); D.Color = Hex(0xff6a2a); D.Cooldown = 27.00f;
				D.Effect = ECBAbilityEffect::Strike; D.Anim = ECBAbilityAnim::Shout; D.AimRange = 1800.0f;
				D.Count = 10; D.Radius = 300.0f; D.Damage = 360.0f; D.Delay = 1.20f; D.Spacing = 210.0f; D.Status = ECBStatus::Burn; D.StatusPower = 2.5f; D.ZoneKind = ECBZoneKind::Fire; D.ZoneRadius = 220.0f; D.ZoneDps = 60.0f; D.ZoneDur = 4.00f;
				return D;
			}
			default:
			{
				D.Id = TEXT("h_reis"); D.Name = TEXT("Anan\u0131 Da Al Git!"); D.Desc = TEXT("Top\u00E7u deste\u011Fi: ni\u015Fana 3 dev mermi."); D.Color = Hex(0xffa040); D.Cooldown = 34.00f;
				D.Effect = ECBAbilityEffect::Strike; D.Anim = ECBAbilityAnim::Shout; D.AimRange = 1800.0f;
				D.Count = 3; D.Radius = 420.0f; D.Damage = 600.0f; D.Delay = 1.10f; D.Spacing = 300.0f;
				for (const TCHAR* L : { TEXT("ANANI DA AL G\u0130T!"), TEXT("Top\u00E7u, ver ate\u015Fi amk!"), TEXT("Reis konu\u015Ftu, susun lan!") }) D.Shouts.Add(L);
				return D;
			}
			}
		case ECBOperator::Sahin:
			switch (Slot)
			{
			case 0:
			{
				D.Id = TEXT("recon_drone"); D.Name = TEXT("Ke\u015Fif Dronu"); D.Desc = TEXT("11 sn: iki hedefe s\u0131\u00E7rayan at\u0131\u015F yapan dron kulesi."); D.Color = Hex(0x5ee0ff); D.Cooldown = 14.00f;
				D.Effect = ECBAbilityEffect::Turret; D.Anim = ECBAbilityAnim::Cast; D.AimRange = 600.0f;
				D.Duration = 11.00f; D.Damage = 27.0f; D.Rate = 0.220f; D.Range = 1400.0f; D.Chain = 2;
				return D;
			}
			case 1:
			{
				D.Id = TEXT("grapple"); D.Name = TEXT("Kanca Halat"); D.Desc = TEXT("Kancay\u0131 f\u0131rlat\u0131r ve ileri/yukar\u0131 \u00E7ekilir: \u00E7at\u0131lara, duvarlar\u0131n \u00FCst\u00FCne \u00E7\u0131k."); D.Color = Hex(0x9be7ff); D.Cooldown = 5.50f;
				D.Effect = ECBAbilityEffect::Dash; D.Anim = ECBAbilityAnim::Dash; D.AimRange = 0.0f;
				D.Range = 1000.0f; D.Damage = 90.0f; D.Invuln = 0.55f;
				return D;
			}
			case 2:
			{
				D.Id = TEXT("fpv_drones"); D.Name = TEXT("FPV Kamikaze Dronlar\u0131"); D.Desc = TEXT("5 FPV dronu s\u0131rayla ni\u015Fana dalar ve patlar."); D.Color = Hex(0x7cd4ff); D.Cooldown = 24.00f;
				D.Effect = ECBAbilityEffect::Strike; D.Anim = ECBAbilityAnim::Cast; D.AimRange = 1800.0f;
				D.Count = 5; D.Radius = 300.0f; D.Damage = 420.0f; D.Delay = 0.90f; D.Spacing = 160.0f;
				return D;
			}
			default:
			{
				D.Id = TEXT("h_sahin"); D.Name = TEXT("Hadi Lan Oradan!"); D.Desc = TEXT("Helikopter al\u00E7aktan ge\u00E7er: kap\u0131 ni\u015Fanc\u0131s\u0131 ni\u015Fan alan\u0131n\u0131 tarar."); D.Color = Hex(0x5ee0ff); D.Cooldown = 32.00f;
				D.Effect = ECBAbilityEffect::Strike; D.Anim = ECBAbilityAnim::Cast; D.AimRange = 1800.0f;
				D.Count = 6; D.Radius = 260.0f; D.Damage = 270.0f; D.Delay = 0.40f; D.Spacing = 140.0f;
				for (const TCHAR* L : { TEXT("HAD\u0130 LAN ORADAN!"), TEXT("Kule, al\u00E7ak ge\u00E7i\u015F istiyorum amk!"), TEXT("Kanatlar\u0131m\u0131n alt\u0131nda \u00F6l\u00FCn!") }) D.Shouts.Add(L);
				return D;
			}
			}
		case ECBOperator::Kasap:
			switch (Slot)
			{
			case 0:
			{
				D.Id = TEXT("cleaver_slam"); D.Name = TEXT("Sat\u0131r Darbesi"); D.Desc = TEXT("Yere sat\u0131r vurur: \u00E7evredekileri iter ve kanat\u0131r."); D.Color = Hex(0xd23b3b); D.Cooldown = 6.00f;
				D.Effect = ECBAbilityEffect::Nova; D.Anim = ECBAbilityAnim::Cast; D.AimRange = 0.0f;
				D.Radius = 340.0f; D.Damage = 180.0f; D.Knock = 2.20f; D.Status = ECBStatus::Burn; D.StatusPower = 1.50f;
				return D;
			}
			case 1:
			{
				D.Id = TEXT("blood_lust"); D.Name = TEXT("Kan H\u0131rs\u0131"); D.Desc = TEXT("7 sn: hasar \u00D71.5, h\u0131z \u00D71.25, vuru\u015Fta kan + can \u00E7alma."); D.Color = Hex(0xb91c1c); D.Cooldown = 11.00f;
				D.Effect = ECBAbilityEffect::Buff; D.Anim = ECBAbilityAnim::Shout; D.AimRange = 0.0f;
				D.Duration = 7.00f; D.BuffDamage = 1.50f; D.BuffFireRate = 1.00f; D.BuffMove = 1.25f; D.BuffArmor = 0.25f; D.BuffCrit = 0.00f; D.BuffNova = 0.0f;
				return D;
			}
			case 2:
			{
				D.Id = TEXT("chainsaw"); D.Name = TEXT("Motorlu Testere"); D.Desc = TEXT("Testereyi \u00E7al\u0131\u015Ft\u0131r\u0131r: 6 sn \u00F6n\u00FCne gelen her \u015Feyi do\u011Frar."); D.Color = Hex(0xff3b3b); D.Cooldown = 24.00f;
				D.Effect = ECBAbilityEffect::Rampage; D.Anim = ECBAbilityAnim::Dash; D.AimRange = 0.0f;
				D.Count = 6; D.Range = 550.0f; D.Damage = 225.0f; D.Delay = 0.26f;
				return D;
			}
			default:
			{
				D.Id = TEXT("h_kasap"); D.Name = TEXT("Gel Buraya Gel!"); D.Desc = TEXT("Kanl\u0131 et yemi atar: \u00E7evredeki zombiler yeme \u00FC\u015F\u00FC\u015F\u00FCr."); D.Color = Hex(0xff3b3b); D.Cooldown = 30.00f;
				D.Effect = ECBAbilityEffect::Vortex; D.Anim = ECBAbilityAnim::Shout; D.AimRange = 1500.0f;
				D.Radius = 700.0f; D.Duration = 2.60f; D.Damage = 120.0f; D.Pull = 700.0f;
				for (const TCHAR* L : { TEXT("GEL BURAYA GEL!"), TEXT("K\u0131yma olacaks\u0131n\u0131z lan!"), TEXT("Kasaba gelen eli bo\u015F d\u00F6nmez amk!") }) D.Shouts.Add(L);
				return D;
			}
			}
		case ECBOperator::Cadi:
			switch (Slot)
			{
			case 0:
			{
				D.Id = TEXT("acid_flask"); D.Name = TEXT("Asit \u015Ei\u015Fesi"); D.Desc = TEXT("Laboratuvar asidi: patlar ve 5 sn a\u015F\u0131nd\u0131r\u0131c\u0131 g\u00F6let b\u0131rak\u0131r."); D.Color = Hex(0xb26bff); D.Cooldown = 8.00f;
				D.Effect = ECBAbilityEffect::Grenade; D.Anim = ECBAbilityAnim::Throw; D.AimRange = 1600.0f;
				D.Radius = 280.0f; D.Damage = 60.0f; D.Count = 0; D.Status = ECBStatus::Toxin; D.StatusPower = 2.20f; D.ZoneKind = ECBZoneKind::Toxin; D.ZoneRadius = 300.0f; D.ZoneDps = 60.0f; D.ZoneDur = 5.00f;
				return D;
			}
			case 1:
			{
				D.Id = TEXT("liquid_nitrogen"); D.Name = TEXT("S\u0131v\u0131 Azot T\u00FCp\u00FC"); D.Desc = TEXT("T\u00FCp\u00FC ni\u015Fana atar: patlay\u0131p alan\u0131 dondurur."); D.Color = Hex(0xa5b4fc); D.Cooldown = 14.00f;
				D.Effect = ECBAbilityEffect::Zone; D.Anim = ECBAbilityAnim::Throw; D.AimRange = 1300.0f;
				D.ZoneKind = ECBZoneKind::Cryo; D.ZoneRadius = 420.0f; D.ZoneDps = 30.0f; D.ZoneDur = 6.00f;
				return D;
			}
			case 2:
			{
				D.Id = TEXT("tranq_darts"); D.Name = TEXT("Sakinle\u015Ftirici Dart Tabancas\u0131"); D.Desc = TEXT("8 zombiye dart s\u0131kar: uyu\u015Fur, yava\u015Flar ve a\u011F\u0131r hasar al\u0131r."); D.Color = Hex(0xc084fc); D.Cooldown = 24.00f;
				D.Effect = ECBAbilityEffect::Chain; D.Anim = ECBAbilityAnim::Cast; D.AimRange = 0.0f;
				D.Count = 8; D.Damage = 240.0f; D.Range = 1400.0f; D.Status = ECBStatus::Chill; D.StatusPower = 3.0f;
				return D;
			}
			default:
			{
				D.Id = TEXT("h_cadi"); D.Name = TEXT("Saha Ameliyat\u0131"); D.Desc = TEXT("Acil m\u00FCdahale: ekip %30 iyile\u015Fir, yak\u0131ndaki zombiler sakinle\u015Ftirici gazla yava\u015Flar."); D.Color = Hex(0xb26bff); D.Cooldown = 36.00f;
				D.Effect = ECBAbilityEffect::Heal; D.Anim = ECBAbilityAnim::Cast; D.AimRange = 0.0f;
				D.Radius = 1000.0f; D.Amount = 0.30f; D.ZoneKind = ECBZoneKind::Cryo; D.ZoneRadius = 600.0f; D.ZoneDps = 37.5f; D.ZoneDur = 6.00f;
				for (const TCHAR* L : { TEXT("NAZAR DE\u011EMES\u0130N!"), TEXT("Ma\u015Fallah deyin lan!"), TEXT("Kur\u015Fun d\u00F6kerim size!") }) D.Shouts.Add(L);
				return D;
			}
			}
		default:
			break;
		}
		return Get(ECBOperator::Ironclad, Slot);
	}
}
