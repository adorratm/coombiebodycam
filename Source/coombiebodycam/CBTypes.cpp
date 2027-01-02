#include "CBTypes.h"
#include "Engine/World.h"
#include "Misc/PackageName.h"
#include "CBWebData.h"

#if WITH_EDITOR
#include "HAL/IConsoleManager.h"
#include "UObject/UnrealType.h"
#include "WorldPartition/WorldPartition.h"
/** A29: World Partition loads and drops rooms while you walk (hitches of seconds). This makes the open level one always
 *  loaded piece; Python cannot reach the property. Editor: cb.wp.Static, then save the level. */
static FAutoConsoleCommandWithWorld GCBStaticWorld(TEXT("cb.wp.Static"), TEXT("switch World Partition streaming off in the open level"),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		UWorldPartition* WP = World ? World->GetWorldPartition() : nullptr;
		FBoolProperty* Prop = FindFProperty<FBoolProperty>(UWorldPartition::StaticClass(), TEXT("bEnableStreaming"));
		if (!WP || !Prop) { UE_LOG(LogTemp, Warning, TEXT("COOMBIE: cb.wp.Static: partition %d property %d"), WP != nullptr, Prop != nullptr); return; }
		const bool bWas = Prop->GetPropertyValue_InContainer(WP);
		WP->Modify();
		Prop->SetPropertyValue_InContainer(WP, false);
		World->MarkPackageDirty();
		UE_LOG(LogTemp, Log, TEXT("COOMBIE: cb.wp.Static: %s streaming %d -> 0"), *World->GetMapName(), bWas);
	}));
#endif

namespace
{
	FLinearColor HexColor(uint32 C)
	{
		return FLinearColor(FColor((C >> 16) & 255, (C >> 8) & 255, C & 255, 255));
	}

	/** web m/s (world is 1.15x real) -> Unreal cm/s */
	constexpr float WebSpeedToCm = 100.f / 1.15f;

	ECBWeaponArchetype ArchetypeFromFamily(const FString& Family, const FString& Grip)
	{
		if (Grip == TEXT("melee")) return ECBWeaponArchetype::Melee;
		if (Family == TEXT("smg")) return ECBWeaponArchetype::SMG;
		if (Family == TEXT("shotgun")) return ECBWeaponArchetype::Shotgun;
		if (Family == TEXT("sniper")) return ECBWeaponArchetype::Sniper;
		if (Family == TEXT("lmg")) return ECBWeaponArchetype::LMG;
		if (Family == TEXT("pistol")) return ECBWeaponArchetype::Pistol;
		return ECBWeaponArchetype::Rifle;
	}

	ECBImpact ImpactFromId(const FString& I)
	{
		if (I == TEXT("incendiary")) return ECBImpact::Incendiary;
		if (I == TEXT("shock")) return ECBImpact::Shock;
		if (I == TEXT("explosive")) return ECBImpact::Explosive;
		if (I == TEXT("cryo")) return ECBImpact::Cryo;
		if (I == TEXT("toxic")) return ECBImpact::Toxic;
		if (I == TEXT("heavy")) return ECBImpact::Heavy;
		return ECBImpact::Flesh;
	}

	FCBWeaponStats FromWeb(const FCBWebWeapon& W)
	{
		FCBWeaponStats S;
		S.Variant = W.Variant;
		S.Name = W.Name;
		S.Desc = W.Desc;
		S.Sfx = W.Sfx;
		S.HeroOnly = W.Hero;
		S.Archetype = ArchetypeFromFamily(W.Family, W.Grip);
		S.Impact = ImpactFromId(W.Impact);
		S.Damage = W.Damage;
		S.RPM = 60.f / FMath::Max(0.02f, W.FireInterval);
		S.MagSize = W.MagSize;
		S.ReserveAmmo = W.bMelee ? 0 : W.MagSize * 6;
		S.Pellets = FMath::Max(1, W.Pellets);
		S.SpreadHip = FMath::RadiansToDegrees(W.Spread) * 1.1f + 0.25f;
		S.SpreadADS = S.SpreadHip * 0.3f;
		S.RecoilPitch = W.Recoil * 5.f;
		S.RecoilYaw = W.Recoil * 2.f;
		S.Range = W.bMelee ? W.RangeM * 100.f : FMath::Max(6000.f, W.RangeM * 100.f * 6.f);
		S.FalloffStart = W.RangeM * 100.f * 1.5f;
		S.ReloadTime = W.ReloadTime;
		S.bAutomatic = W.bAuto;
		S.bMelee = W.bMelee;
		S.MeleeArcDeg = FMath::RadiansToDegrees(W.MeleeArc);
		S.HeadshotMultiplier = S.Archetype == ECBWeaponArchetype::Sniper ? 2.5f : 2.f;
		S.AoeRadius = W.AoeM * 100.f;
		S.Chain = W.Chain;
		S.StatusChance = W.StatusChance;
		S.Pierce = W.Pierce;
		S.TracerColor = HexColor(W.Tracer);
		S.FlashColor = HexColor(W.Flash);
		S.Tier = W.Tier;
		S.Cost = W.Cost;
		// A16/19/21: minigun spin-up
		S.bMinigunSpinUp = W.bMinigunSpinUp;
		S.SpinUpTime = W.SpinUpTime;
		S.SpinDownTime = W.SpinDownTime;
		// shotguns in the web fire automatically on hold; bolt / pump feel is better semi
		if (S.Archetype == ECBWeaponArchetype::Sniper || S.Archetype == ECBWeaponArchetype::Shotgun) S.bAutomatic = false;
		return S;
	}

	struct FOpExtra { const TCHAR* DisplayName; const TCHAR* Passive; };
	FOpExtra OpExtra(ECBOperator Op)
	{
		switch (Op)
		{
		case ECBOperator::Ironclad: return { TEXT("Marcus Vance"), TEXT("+%40 z\u0131rh \u00B7 Jet bombard\u0131man\u0131 / 14 sn") };
		case ECBOperator::Valkyrie: return { TEXT("Elena Rostova"), TEXT("+%25 iyile\u015Ftirme \u00B7 \u0130kmal paketi / 40 sn") };
		case ECBOperator::Breaker:  return { TEXT("Jax Thorne"), TEXT("+%30 \u015Farj\u00F6r \u00B7 Top\u00E7u at\u0131\u015F\u0131 / 16 sn") };
		case ECBOperator::Tox:      return { TEXT("Dr. Sarah Chen"), TEXT("Asit hasar\u0131 zamanla \u00B7 \u0130la\u00E7lama u\u00E7a\u011F\u0131 / 18 sn") };
		case ECBOperator::Ghost:    return { TEXT("Vera Sokolov"), TEXT("+%50 kafa kriti\u011Fi \u00B7 Silahl\u0131 dron / 18 sn") };
		case ECBOperator::Spark:    return { TEXT("Maya Ramirez"), TEXT("Cephane dronu \u00B7 Trafo / 16 sn") };
		case ECBOperator::Warden:   return { TEXT("Kane Sterling"), TEXT("+%20 seri at\u0131\u015F \u00B7 Devriye helikopteri / 35 sn") };
		case ECBOperator::Havoc:    return { TEXT("Victor Reyes"), TEXT("+%15 patlama alan\u0131 \u00B7 Top\u00E7u at\u0131\u015F\u0131 / 14 sn") };
		case ECBOperator::Reis:     return { TEXT("Kemal Aydemir"), TEXT("Ekip z\u0131rh\u0131 \u00B7 S\u0130HA / 16 sn") };
		case ECBOperator::Sahin:    return { TEXT("Defne Y\u0131ld\u0131r\u0131m"), TEXT("Jet botlar\u0131 \u00B7 Silahl\u0131 dron / 18 sn") };
		case ECBOperator::Kasap:    return { TEXT("R\u0131za Demirkol"), TEXT("Kan h\u0131rs\u0131 \u00B7 Taarruz helikopteri / 26 sn") };
		case ECBOperator::Cadi:     return { TEXT("Nazl\u0131 Karaca"), TEXT("Buz m\u00FChr\u00FC \u00B7 \u0130la\u00E7lama u\u00E7a\u011F\u0131 / 20 sn") };
		default: break;
		}
		return { TEXT(""), TEXT("") };
	}

	const TCHAR* OpIds[] = { TEXT("ironclad"), TEXT("valkyrie"), TEXT("breaker"), TEXT("tox"), TEXT("ghost"), TEXT("spark"),
		TEXT("warden"), TEXT("havoc"), TEXT("reis"), TEXT("sahin"), TEXT("kasap"), TEXT("cadi") };

	const FCBWebWeapon* FindWeb(const FString& Variant)
	{
		for (const FCBWebWeapon& W : CBWeb::Weapons())
		{
			if (Variant.Equals(W.Variant, ESearchCase::IgnoreCase)) return &W;
		}
		return nullptr;
	}
}

namespace CBData
{
	FString ZombieKindId(ECBZombieKind Kind)
	{
		const int32 I = FMath::Clamp(static_cast<int32>(Kind), 0, CBWeb::Zombies().Num() - 1);
		return CBWeb::Zombies()[I].Id;
	}

	FString MapPath(const FString& MapId)
	{
		FString Id = MapId.ToLower();
		if (Id.IsEmpty()) Id = TEXT("city");
		// A29: the hand-made level takes the place of the generated one as soon as it is on the disk
		if (Id == TEXT("village") && FPackageName::DoesPackageExist(TEXT("/Game/Maps/MedievalVillage_P_WP"))) return TEXT("/Game/Maps/MedievalVillage_P_WP");
		static const TCHAR* WildLevelTable[][2] = { { TEXT("fortress"), TEXT("Castle") }, { TEXT("snow"), TEXT("FrostForest") }, { TEXT("lab"), TEXT("DerelictLab") }, { TEXT("hospital"), TEXT("DerelictHospital") },
			{ TEXT("forest"), TEXT("WildForest") }, { TEXT("canyon"), TEXT("WildCanyon") }, { TEXT("volcano"), TEXT("WildVolcano") }, { TEXT("mall"), TEXT("DerelictMall") },
			{ TEXT("desert"), TEXT("WildDesert") }, { TEXT("river"), TEXT("WildRiver") }, { TEXT("highway"), TEXT("WildHighway") }, { TEXT("maze"), TEXT("WildMaze") },
			{ TEXT("military"), TEXT("WildMilitary") }, { TEXT("airport"), TEXT("WildAirport") }, { TEXT("harbor"), TEXT("WildHarbor") } }; // A43
		for (const auto& B : WildLevelTable)
		{
			const FString Path = FString::Printf(TEXT("/Game/CB/Maps/L_%s"), B[1]);
			if (Id == B[0] && FPackageName::DoesPackageExist(Path)) return Path;
		}
		Id[0] = FChar::ToUpper(Id[0]);
		return FString::Printf(TEXT("/Game/CB/Maps/L_%s"), *Id);
	}

	bool IsAuthored(const UWorld* World)
	{
		if (!World) return false;
		const FString N = World->GetMapName();
		return N.Contains(TEXT("Derelict")) || N.Contains(TEXT("Castle")) || N.Contains(TEXT("FrostForest")) || N.Contains(TEXT("MedievalVillage")) || N.Contains(TEXT("L_Mine")) || N.Contains(TEXT("L_Wild"));
	}

	bool IsIndoor(const UWorld* World)
	{
		return World && (World->GetMapName().Contains(TEXT("Derelict")) || World->GetMapName().Contains(TEXT("L_Mine")));
	}

	float LightGain(const UWorld* World) { return IsIndoor(World) ? 18.f : 1.f; }

	FCBZombieStats GetZombieStats(ECBZombieKind Kind)
	{
		const int32 I = FMath::Clamp(static_cast<int32>(Kind), 0, CBWeb::Zombies().Num() - 1);
		const FCBWebZombie& W = CBWeb::Zombies()[I];
		FCBZombieStats S;
		S.Name = W.Name;
		S.Health = W.Hp;
		S.MoveSpeed = W.Speed * WebSpeedToCm;
		S.Damage = W.Damage;
		S.AttackRange = FMath::Max(140.f, FMath::Min(W.EngageM, 2.6f) * 100.f);
		S.Scale = FMath::Clamp(W.Scale, 0.85f, 1.9f);
		S.Xp = W.Xp;
		switch (Kind)
		{
		case ECBZombieKind::Runner:   S.SpecialCooldown = 5.f; S.AttackWindup = 0.3f; S.AttackRecover = 0.5f; S.Tint = FLinearColor(0.3f, 0.2f, 0.18f); break;
		case ECBZombieKind::Tank:     S.SpecialCooldown = 9.f; S.AttackWindup = 0.8f; S.AttackRecover = 1.1f; S.Armor = 35.f; S.Tint = FLinearColor(0.18f, 0.18f, 0.2f); break;
		case ECBZombieKind::Acid:     S.SpecialCooldown = 6.f; S.Tint = FLinearColor(0.25f, 0.38f, 0.1f); break;
		case ECBZombieKind::Boss:     S.SpecialCooldown = 8.f; S.AttackWindup = 0.9f; S.AttackRecover = 1.2f; S.Armor = 40.f; S.Tint = FLinearColor(0.3f, 0.08f, 0.06f); break;
		case ECBZombieKind::Screamer: S.SpecialCooldown = 9.f; S.Tint = FLinearColor(0.28f, 0.16f, 0.34f); break;
		case ECBZombieKind::Crawler:  S.SpecialCooldown = 4.f; S.AttackWindup = 0.35f; S.Tint = FLinearColor(0.22f, 0.2f, 0.16f); break;
		case ECBZombieKind::Bloater:  S.SpecialCooldown = 7.f; S.AttackWindup = 0.7f; S.Tint = FLinearColor(0.32f, 0.36f, 0.16f); break;
		case ECBZombieKind::Stalker:  S.SpecialCooldown = 6.f; S.Tint = FLinearColor(0.16f, 0.17f, 0.19f); break;
		case ECBZombieKind::Burner:   S.SpecialCooldown = 5.f; S.Tint = FLinearColor(0.35f, 0.14f, 0.06f); break;
		case ECBZombieKind::Riot:     S.SpecialCooldown = 8.f; S.Armor = 20.f; S.Tint = FLinearColor(0.2f, 0.22f, 0.2f); break;
		case ECBZombieKind::Hive:     S.SpecialCooldown = 9.f; S.Tint = FLinearColor(0.34f, 0.29f, 0.2f); break;
		case ECBZombieKind::Volt:     S.SpecialCooldown = 6.f; S.Tint = FLinearColor(0.22f, 0.26f, 0.32f); break;
		case ECBZombieKind::Hooker:   S.SpecialCooldown = 7.f; S.AttackWindup = 0.6f; S.Tint = FLinearColor(0.24f, 0.09f, 0.08f); break;
		// A23.4 - specials with a cooldown go through TryStartSpecial; auras / trails tick in TickKind
		case ECBZombieKind::Leaper:      S.SpecialCooldown = 4.f; S.AttackWindup = 0.35f; S.Tint = FLinearColor(0.3f, 0.24f, 0.16f); break;
		case ECBZombieKind::Armored:     S.Armor = 15.f; S.AttackWindup = 0.6f; S.Tint = FLinearColor(0.26f, 0.27f, 0.28f); break;
		case ECBZombieKind::Kamikaze:    S.AttackWindup = 0.3f; S.Tint = FLinearColor(0.4f, 0.12f, 0.05f); break;
		case ECBZombieKind::Regen:       S.Tint = FLinearColor(0.22f, 0.3f, 0.16f); break;
		case ECBZombieKind::Toxtrail:    S.Tint = FLinearColor(0.2f, 0.34f, 0.12f); break;
		case ECBZombieKind::Frost:       S.Tint = FLinearColor(0.5f, 0.62f, 0.72f); break;
		case ECBZombieKind::Guardian:    S.Armor = 10.f; S.Tint = FLinearColor(0.3f, 0.34f, 0.45f); break;
		case ECBZombieKind::Shaman:      S.SpecialCooldown = 3.f; S.Tint = FLinearColor(0.34f, 0.3f, 0.12f); break;
		case ECBZombieKind::Splitter:    S.Tint = FLinearColor(0.36f, 0.2f, 0.22f); break;
		case ECBZombieKind::Burrower:    S.SpecialCooldown = 7.f; S.Tint = FLinearColor(0.32f, 0.25f, 0.17f); break;
		case ECBZombieKind::Alpha:       S.SpecialCooldown = 10.f; S.AttackWindup = 0.5f; S.Tint = FLinearColor(0.3f, 0.12f, 0.1f); break;
		case ECBZombieKind::Blinker:     S.SpecialCooldown = 4.f; S.Tint = FLinearColor(0.3f, 0.18f, 0.4f); break;
		case ECBZombieKind::Charger:     S.SpecialCooldown = 7.f; S.AttackWindup = 0.7f; S.AttackRecover = 1.0f; S.Armor = 25.f; S.Tint = FLinearColor(0.22f, 0.18f, 0.16f); break;
		case ECBZombieKind::Blind:       S.AttackWindup = 0.4f; S.Tint = FLinearColor(0.42f, 0.4f, 0.38f); break;
		case ECBZombieKind::Sticky:      S.Tint = FLinearColor(0.4f, 0.38f, 0.12f); break;
		case ECBZombieKind::Radioactive: S.Tint = FLinearColor(0.3f, 0.5f, 0.1f); break;
		case ECBZombieKind::Soldier:     S.Armor = 10.f; S.Tint = FLinearColor(0.22f, 0.25f, 0.17f); break;
		case ECBZombieKind::Darkener:    S.Tint = FLinearColor(0.08f, 0.08f, 0.1f); break;
		case ECBZombieKind::Giant:       S.SpecialCooldown = 6.f; S.AttackWindup = 0.9f; S.AttackRecover = 1.2f; S.Armor = 30.f; S.Tint = FLinearColor(0.28f, 0.16f, 0.12f); break;
		case ECBZombieKind::Larva:       S.AttackWindup = 0.25f; S.AttackRecover = 0.4f; S.Tint = FLinearColor(0.45f, 0.4f, 0.3f); break;
		default: break;
		}
		return S;
	}

	int32 NumWeapons() { return CBWeb::Weapons().Num(); }

	FCBWeaponStats GetWeaponByIndex(int32 Index)
	{
		const TArray<FCBWebWeapon>& L = CBWeb::Weapons();
		return FromWeb(L[FMath::Clamp(Index, 0, L.Num() - 1)]);
	}

	FCBWeaponStats GetWeaponByVariant(const FString& Variant)
	{
		if (const FCBWebWeapon* W = FindWeb(Variant)) return FromWeb(*W);
		return FromWeb(CBWeb::Weapons()[0]);
	}

	FCBWeaponStats GetWeaponStats(ECBWeaponArchetype Archetype)
	{
		switch (Archetype)
		{
		case ECBWeaponArchetype::SMG: return GetWeaponByVariant(TEXT("smg"));
		case ECBWeaponArchetype::Shotgun: return GetWeaponByVariant(TEXT("shotgun"));
		case ECBWeaponArchetype::Sniper: return GetWeaponByVariant(TEXT("sniper"));
		case ECBWeaponArchetype::LMG: return GetWeaponByVariant(TEXT("lmg"));
		case ECBWeaponArchetype::Pistol: return GetWeaponByVariant(TEXT("pistol"));
		case ECBWeaponArchetype::Melee: return GetWeaponByVariant(TEXT("knife"));
		default: return GetWeaponByVariant(TEXT("rifle"));
		}
	}

	FString OperatorId(ECBOperator Op)
	{
		return OpIds[FMath::Clamp(static_cast<int32>(Op), 0, 11)];
	}

	ECBOperator OperatorFromId(const FString& Id)
	{
		for (int32 i = 0; i < 12; ++i)
		{
			if (Id.Equals(OpIds[i], ESearchCase::IgnoreCase)) return static_cast<ECBOperator>(i);
		}
		return ECBOperator::Reis;
	}

	FCBOperatorDef GetOperator(ECBOperator Op)
	{
		const FString Id = OperatorId(Op);
		FCBOperatorDef D;
		for (const FCBWebOperator& W : CBWeb::Operators())
		{
			if (Id != W.Id) continue;
			D.Id = W.Id;
			D.Codename = W.Name;
			D.Role = W.Role;
			D.ClassId = W.ClassId;
			D.Special = W.Special;
			D.Icon = W.Icon;
			D.Accent = HexColor(W.Accent);
			D.Health = static_cast<float>(W.Hp);
			D.WalkSpeed = W.Speed * WebSpeedToCm * 0.62f; // web speeds are run speeds; walk = ~62 %
			D.DefaultWeapon = W.Weapon;
			D.bFemale = FString(W.Gender) == TEXT("female");
			break;
		}
		const FOpExtra X = OpExtra(Op);
		D.DisplayName = X.DisplayName;
		D.Passive = X.Passive;
		const FCBWeaponStats W = GetWeaponByVariant(D.DefaultWeapon);
		D.Weapon = W.Archetype;
		D.WeaponName = W.Name;
		return D;
	}

	FCBDifficultyDef GetDifficulty(ECBDifficulty Diff)
	{
		auto Mk = [](const TCHAR* N, const TCHAR* Ds, float Hp, float Dmg, float Count, float Speed, float Reward, int32 Revives, const FLinearColor& C)
		{
			FCBDifficultyDef R;
			R.Name = N; R.Desc = Ds; R.Hp = Hp; R.Dmg = Dmg; R.Count = Count; R.Speed = Speed; R.Reward = Reward; R.Revives = Revives; R.Color = C;
			return R;
		};
		FCBDifficultyDef D;
		switch (Diff)
		{
		case ECBDifficulty::Easy:       D = Mk(TEXT("Kolay"), TEXT("Zay\u0131f zombiler, s\u0131n\u0131rs\u0131z dirilme."), 0.7f, 0.65f, 0.8f, 0.92f, 0.7f, 99, FLinearColor(0.29f, 0.87f, 0.5f)); break;
		case ECBDifficulty::Hard:       D = Mk(TEXT("Zor"), TEXT("Daha dayan\u0131kl\u0131 ve kalabal\u0131k s\u00FCr\u00FCler. 2 dirilme."), 1.4f, 1.3f, 1.2f, 1.06f, 1.5f, 2, FLinearColor(0.98f, 0.75f, 0.14f)); break;
		case ECBDifficulty::Nightmare:  D = Mk(TEXT("K\u00E2bus"), TEXT("Ac\u0131mas\u0131z. 1 dirilme."), 1.9f, 1.65f, 1.4f, 1.12f, 2.2f, 1, FLinearColor(0.98f, 0.45f, 0.09f)); break;
		case ECBDifficulty::Apocalypse: D = Mk(TEXT("K\u0131yamet"), TEXT("Tek can. Sadece efsaneler i\u00E7in."), 2.6f, 2.1f, 1.6f, 1.18f, 3.2f, 0, FLinearColor(0.94f, 0.27f, 0.27f)); break;
		default:                        D = Mk(TEXT("Normal"), TEXT("Dengeli deneyim. 3 dirilme."), 1.f, 1.f, 1.f, 1.f, 1.f, 3, FLinearColor(0.38f, 0.65f, 0.98f)); break;
		}
		return D;
	}

	FCBModeDef GetMode(ECBMode M)
	{
		static const TArray<FCBModeDef> Modes = [] {
			TArray<FCBModeDef> L;
			auto Add = [&L](const TCHAR* I, const TCHAR* N, const TCHAR* Ds) { FCBModeDef M; M.Id = I; M.Name = N; M.Desc = Ds; L.Add(M); };
			Add(TEXT("survival"), TEXT("Hayatta Kal"), TEXT("20 dakika dayan, her 5 dakikada mutant gelir, sonda son boss."));
			Add(TEXT("horde"), TEXT("Horde"), TEXT("20 s\u00FCr\u00FC dalgas\u0131. Bir s\u00FCr\u00FC tamamen \u00F6lmeden sonraki gelmez; 10. ve 20. dalgada boss."));
			Add(TEXT("defense"), TEXT("Savunma"), TEXT("Jenerat\u00F6r\u00FC 15 dakika koru."));
			Add(TEXT("rescue"), TEXT("Kurtarma"), TEXT("3 hayatta kalan\u0131 kurtar, tahliye noktas\u0131n\u0131 tut."));
			Add(TEXT("evac"), TEXT("Tahliye"), TEXT("4 yak\u0131t bidonu topla, helikopter gelene kadar dayan."));
			Add(TEXT("boss"), TEXT("Boss Av\u0131"), TEXT("\u00DC\u00E7 dev mutant s\u0131rayla geliyor."));
			Add(TEXT("endless"), TEXT("Sonsuz"), TEXT("Biti\u015F yok. Ne kadar dayanabilirsin?"));
			Add(TEXT("zones"), TEXT("B\u00F6lge Kontrol"), TEXT("4 b\u00F6lgeyi s\u0131rayla ele ge\u00E7ir: halkan\u0131n i\u00E7inde 35 sn dur, \u00E7\u0131karsan ilerleme erir."));
			Add(TEXT("hunt"), TEXT("\u0130nfaz Listesi"), TEXT("6 i\u015Faretli hedefi s\u0131rayla avla. Sonuncusu boss."));
			Add(TEXT("blitz"), TEXT("Katliam"), TEXT("7 dakikada \u00F6ld\u00FCrme kotas\u0131n\u0131 doldur. Her boss +25 sn kazand\u0131r\u0131r."));
			Add(TEXT("convoy"), TEXT("Konvoy"), TEXT("Z\u0131rhl\u0131 kamyonu tahliye noktas\u0131na g\u00F6t\u00FCr. Sadece yan\u0131nda biri varken ilerler."));
			Add(TEXT("supply"), TEXT("\u0130kmal Av\u0131"), TEXT("10 dakikada 8 ikmal sand\u0131\u011F\u0131n\u0131 topla."));
			Add(TEXT("king"), TEXT("Tepenin Kral\u0131"), TEXT("Gezen b\u00F6lgeyi toplam 2 dk 30 sn tut. B\u00F6lge belli aral\u0131klarla yer de\u011Fi\u015Ftirir."));
			Add(TEXT("nests"), TEXT("Yuva Av\u0131"), TEXT("5 zombi yuvas\u0131na patlay\u0131c\u0131 kur. Yuvalar yok edilene kadar zombi do\u011Furur."));
			Add(TEXT("darkness"), TEXT("Karanl\u0131k \u00C7\u00F6k\u00FCyor"), TEXT("Gece gittik\u00E7e karar\u0131yor, g\u00F6r\u00FC\u015F daral\u0131yor. 12 dakika dayan, sonra boss."));
			Add(TEXT("siege"), TEXT("Ku\u015Fatma"), TEXT("\u00DC\u00E7 jenerat\u00F6r\u00FC 12 dakika savun; en az biri ayakta kalmal\u0131."));
			Add(TEXT("mutation"), TEXT("Mutasyon"), TEXT("S\u00FCr\u00FC her 90 saniyede yeni bir mutasyon kazan\u0131r. 15 dakika dayan."));
			Add(TEXT("onelife"), TEXT("Tek Can"), TEXT("Dirilme yok. 12 dakika dayan ve son boss'u indir."));
			Add(TEXT("delivery"), TEXT("Kurye"), TEXT("4 paketi al\u0131m noktas\u0131ndan teslim noktas\u0131na ta\u015F\u0131."));
			Add(TEXT("infection"), TEXT("Salg\u0131n"), TEXT("Enfektesin: numune toplamazsan can\u0131n erir, her numune iyile\u015Ftirir. 12 dakika dayan."));
			return L;
		}();
		return Modes[FMath::Clamp(static_cast<int32>(M), 0, Modes.Num() - 1)];
	}

	ECBMode ModeFromId(const FString& Id)
	{
		for (int32 i = 0; i < static_cast<int32>(ECBMode::Count); ++i)
		{
			if (GetMode(static_cast<ECBMode>(i)).Id.Equals(Id, ESearchCase::IgnoreCase)) return static_cast<ECBMode>(i);
		}
		return ECBMode::Survival;
	}

	const TArray<FCBMapInfo>& Maps()
	{
		// A28: no guarded static here - Live Coding keeps the old one, and a new one stays unconstructed in a patched editor
		static TArray<FCBMapInfo>* MapRows = nullptr;
		if (!MapRows)
		{
			TArray<FCBMapInfo> R;
			auto Add = [&R](const TCHAR* I, const TCHAR* N, const TCHAR* T) { FCBMapInfo M; M.Id = I; M.Name = N; M.Tagline = T; R.Add(M); };
			Add(TEXT("city"), TEXT("\u00D6l\u00FC \u015Eehir"), TEXT("Gece \u00B7 Ya\u011Fmur"));
			if (FPackageName::DoesPackageExist(MapPath(TEXT("derelict")))) Add(TEXT("derelict"), TEXT("Terk Edilmi\u015F Koridor"), TEXT("Kapal\u0131 mek\u00E2n \u00B7 Foto-ger\u00E7ek\u00E7i"));
			if (FPackageName::DoesPackageExist(MapPath(TEXT("mine")))) Add(TEXT("mine"), TEXT("Eski Maden"), TEXT("Yer alt\u0131 \u00B7 K\u00FCt\u00FCk t\u00FCneller"));
			Add(TEXT("hospital"), TEXT("Karantina Hastanesi"), TEXT("Kapal\u0131 mek\u00E2n \u00B7 Ko\u011Fu\u015Flar"));
			Add(TEXT("military"), TEXT("Askeri \u00DCs"), TEXT("Hangarlar \u00B7 Barakalar"));
			Add(TEXT("harbor"), TEXT("Liman"), TEXT("R\u0131ht\u0131m \u00B7 Konteynerler"));
			Add(TEXT("forest"), TEXT("Orman"), TEXT("350 m \u00B7 Ladin orman\u0131"));
			Add(TEXT("highway"), TEXT("Otoyol"), TEXT("350 m \u00B7 Terk edilmi\u015F trafik"));
			Add(TEXT("industrial"), TEXT("Sanayi"), TEXT("Fabrikalar \u00B7 Borular"));
			Add(TEXT("snow"), TEXT("Karl\u0131 Orman"), TEXT("400 m \u00B7 Donmu\u015F g\u00F6l"));
			Add(TEXT("desert"), TEXT("\u00C7\u00F6l"), TEXT("350 m \u00B7 Kumullar"));
			Add(TEXT("lab"), TEXT("Laboratuvar"), TEXT("Kapal\u0131 mek\u00E2n \u00B7 Deney salonlar\u0131"));
			Add(TEXT("village"), TEXT("K\u00F6y"), TEXT("Orta\u00E7a\u011F k\u00F6y\u00FC"));
			Add(TEXT("mall"), TEXT("AVM"), TEXT("Kapal\u0131 mek\u00E2n \u00B7 Ma\u011Fazalar"));
			Add(TEXT("airport"), TEXT("Havaliman\u0131"), TEXT("Pist \u00B7 Hangarlar"));
			Add(TEXT("campus"), TEXT("Kamp\u00FCs"), TEXT("\u00DCniversite"));
			Add(TEXT("river"), TEXT("Nehir"), TEXT("350 m \u00B7 \u00DC\u00E7 k\u00F6pr\u00FC"));
			Add(TEXT("canyon"), TEXT("Kanyon"), TEXT("350 m \u00B7 K\u0131z\u0131l kaya"));
			Add(TEXT("fortress"), TEXT("Kale"), TEXT("Orta\u00E7a\u011F surlar\u0131"));
			Add(TEXT("volcano"), TEXT("Volkan"), TEXT("Lav \u00B7 K\u00FCl"));
			Add(TEXT("maze"), TEXT("Labirent"), TEXT("Ta\u015F duvarl\u0131 bah\u00E7e"));
			Add(TEXT("lunapark"), TEXT("Terk Edilmi\u015F Lunapark"), TEXT("Gece \u00B7 Renkli ampuller"));
			MapRows = new TArray<FCBMapInfo>(MoveTemp(R));
		}
		return *MapRows;
	}

	// ---------------------------------------------------------------- web spawnDirector.ts
	bool IsHordeWave(int32 Wave) { return Wave >= HordeEvery && Wave % HordeEvery == 0; }
	float OpeningRamp(float SimTime) { return FMath::Clamp(SimTime / RampSeconds, 0.f, 1.f); }

	int32 AliveTarget(float SimTime, int32 Wave, float CountMul, float ModeMul)
	{
		// A24.2: gentler early climb (was +1.8 per wave from wave 2) - a solo player could not hold wave 3
		const float W = FMath::Max(0, Wave - 1);
		const float Base = 4.f + 6.f * OpeningRamp(SimTime) + FMath::Min(40.f, W <= 6.f ? W * 1.1f : 6.6f + (W - 6.f) * 1.8f);
		return FMath::RoundToInt(Base * CountMul * FMath::Min(1.8f, ModeMul));
	}

	int32 AliveSlack(int32 Wave, bool bHorde) { return (bHorde ? 14 : 4) + FMath::Min(6, FMath::Max(0, Wave - 1)); }

	float SpawnRate(float SimTime, int32 Wave, bool bHorde)
	{
		const float R = 0.5f + OpeningRamp(SimTime) * 1.2f + Wave * 0.05f;
		return bHorde ? R * 1.8f : R;
	}

	int32 WaveBudget(int32 Wave)
	{
		const int32 Base = FMath::RoundToInt(6.f + Wave * 3.2f);
		if (IsHordeWave(Wave)) return FMath::Min(120, FMath::RoundToInt(Base * 2.2f));
		return FMath::Min(100, Base);
	}

	float EarlyDamageMul(float SimTime) { return 0.65f + 0.35f * OpeningRamp(SimTime); }

	float ZombieHpMul(int32 Wave)
	{
		const float W = FMath::Max(0, Wave - 1);
		const float Late = FMath::Max(0, Wave - 15);
		return 1.f + W * (Wave <= 8 ? 0.08f : 0.12f) - (Wave > 8 ? 0.28f : 0.f) + Late * Late * 0.003f; // A24.2: softer early HP climb, same from wave 9
	}

	float HordeSpeedMul(int32 Wave) { return 1.15f + FMath::Min(0.15f, FMath::Max(0, Wave) * 0.005f); }

	float LateHpMul(float Min)
	{
		const float A = FMath::Max(0.f, Min - 12.f);
		const float B = FMath::Max(0.f, Min - 30.f);
		return 1.f + A * 0.045f + B * B * 0.0012f;
	}
	float LateDamageMul(float Min) { return 1.f + FMath::Max(0.f, Min - 15.f) * 0.03f; }
	float LateSpeedMul(float Min) { return 1.f + FMath::Min(0.3f, FMath::Max(0.f, Min - 15.f) * 0.007f); }

	ECBZombieKind RollZombieKind(int32 Wave, bool bHorde)
	{
		// web zombieKinds.ts pickWaveSpawnKind
		// A23.4: specials are a bigger share now that there are 34 kinds, and they unlock by wave
		// A24.2: specials come in slower (wave 3 ~13 %, was 20 %) and the heavy ones unlock later
		const float Sp = FMath::Min(0.4f, 0.04f + Wave * 0.03f);
		if (Wave >= 2 && FMath::FRand() < Sp)
		{
			TArray<ECBZombieKind, TInlineAllocator<32>> Pool = { ECBZombieKind::Stalker, ECBZombieKind::Burner, ECBZombieKind::Volt,
				ECBZombieKind::Leaper, ECBZombieKind::Toxtrail, ECBZombieKind::Blind, ECBZombieKind::Larva, ECBZombieKind::Sticky };
			if (Wave >= 3) Pool.Append({ ECBZombieKind::Kamikaze, ECBZombieKind::Hive, ECBZombieKind::Frost, ECBZombieKind::Regen, ECBZombieKind::Splitter });
			if (Wave >= 5) Pool.Append({ ECBZombieKind::Riot, ECBZombieKind::Armored, ECBZombieKind::Blinker, ECBZombieKind::Soldier,
				ECBZombieKind::Darkener, ECBZombieKind::Hooker, ECBZombieKind::Shaman });
			if (Wave >= 6) Pool.Append({ ECBZombieKind::Guardian, ECBZombieKind::Burrower, ECBZombieKind::Radioactive, ECBZombieKind::Alpha });
			if (Wave >= 7) Pool.Add(ECBZombieKind::Charger);
			return Pool[FMath::RandRange(0, Pool.Num() - 1)];
		}
		const float R = FMath::FRand();
		if (bHorde)
		{
			if (R < 0.4f) return ECBZombieKind::Runner;
			if (R < 0.62f) return ECBZombieKind::Grunt;
			if (R < 0.72f) return ECBZombieKind::Crawler;
			if (R < 0.8f) return ECBZombieKind::Screamer;
			if (R < 0.87f) return ECBZombieKind::Acid;
			if (R < 0.93f) return ECBZombieKind::Bloater;
			return ECBZombieKind::Tank;
		}
		if (R < 0.4f) return ECBZombieKind::Grunt;
		if (R < 0.54f) return ECBZombieKind::Runner;
		if (R < 0.63f) return ECBZombieKind::Crawler;
		if (R < 0.71f) return ECBZombieKind::Acid;
		if (R < 0.79f) return ECBZombieKind::Screamer;
		if (R < 0.86f) return ECBZombieKind::Bloater;
		// A24.2: tanks rarer early; no boss in a normal wave before wave 7 (a wave-3 boss ended most solo runs)
		if (R < (Wave <= 4 ? 0.88f : 0.96f)) return Wave <= 2 ? ECBZombieKind::Grunt : ECBZombieKind::Tank;
		if (R < 0.96f) return ECBZombieKind::Grunt;
		if (Wave >= 7 && FMath::FRand() < 0.4f) return ECBZombieKind::Giant;
		return Wave >= 7 ? ECBZombieKind::Boss : (Wave >= 4 ? ECBZombieKind::Tank : ECBZombieKind::Runner);
	}

	ECBWaveKind GetWaveKind(int32 Wave) { return IsHordeWave(Wave) ? ECBWaveKind::Horde : ECBWaveKind::Normal; }
	float HealthScale(int32 Wave) { return ZombieHpMul(Wave); }
	float DamageScale(int32 Wave) { return 1.f; }
	float SpeedScale(int32 Wave) { return 1.f; }

	int32 XpForLevel(int32 Level) { return FMath::FloorToInt(100.f * FMath::Pow(1.35f, FMath::Max(0, Level - 1)) / 10.f); }
}
