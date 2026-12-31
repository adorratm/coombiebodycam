// COOMBIE BODYCAM - shared gameplay data (1:1 with the COOMBIE web client, see CBWebData)
#pragma once

#include "CoreMinimal.h"
#include "CBTypes.generated.h"

UENUM(BlueprintType)
enum class ECBZombieKind : uint8
{
	Grunt, Runner, Tank, Acid, Boss, Screamer,
	Crawler, Bloater, Stalker, Burner, Riot, Hive, Volt, Hooker,
	// A23.4: 20 more kinds (order must match CBWeb::Zombies())
	Leaper, Armored, Kamikaze, Regen, Toxtrail, Frost, Guardian, Shaman, Splitter, Burrower,
	Alpha, Blinker, Charger, Blind, Sticky, Radioactive, Soldier, Darkener, Giant, Larva,
	Count UMETA(Hidden)
};

UENUM(BlueprintType)
enum class ECBWaveKind : uint8
{
	Normal,
	Elite,
	Horde
};

UENUM(BlueprintType)
enum class ECBStatus : uint8
{
	None,
	Burn,
	Toxin,
	Chill
};

UENUM(BlueprintType)
enum class ECBWeaponArchetype : uint8
{
	Rifle, Carbine, SMG, Shotgun, Sniper, LMG, Pistol, Melee
};

UENUM(BlueprintType)
enum class ECBImpact : uint8
{
	Flesh, Incendiary, Shock, Explosive, Cryo, Toxic, Heavy
};

UENUM(BlueprintType)
enum class ECBOperator : uint8
{
	Ironclad, Valkyrie, Breaker, Tox, Ghost, Spark, Warden, Havoc, Reis, Sahin, Kasap, Cadi,
	Count UMETA(Hidden)
};

UENUM(BlueprintType)
enum class ECBMode : uint8
{
	Survival, Horde, Defense, Rescue, Evac, Boss, Endless, Zones, Hunt, Blitz,
	Convoy, Supply, King, Nests, Darkness, Siege, Mutation, OneLife, Delivery, Infection,
	Count UMETA(Hidden)
};

UENUM(BlueprintType)
enum class ECBDifficulty : uint8
{
	Easy, Normal, Hard, Nightmare, Apocalypse,
	Count UMETA(Hidden)
};

USTRUCT(BlueprintType)
struct FCBZombieStats
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Name;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float Health = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float Armor = 0.f;
	/** cm/s */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float MoveSpeed = 200.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float Damage = 5.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float AttackRange = 150.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float AttackWindup = 0.45f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float AttackRecover = 0.7f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float SpecialCooldown = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float Scale = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Xp = 3;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FLinearColor Tint = FLinearColor(0.25f, 0.3f, 0.22f);
};

USTRUCT(BlueprintType)
struct FCBWeaponStats
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Variant;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Name;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Desc;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Sfx;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FString HeroOnly;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) ECBWeaponArchetype Archetype = ECBWeaponArchetype::Rifle;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) ECBImpact Impact = ECBImpact::Flesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float Damage = 18.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float RPM = 545.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 MagSize = 30;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 ReserveAmmo = 180;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Pellets = 1;
	/** Half-angle degrees */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float SpreadHip = 1.1f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float SpreadADS = 0.3f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float RecoilPitch = 0.6f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float RecoilYaw = 0.25f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float Range = 15000.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float FalloffStart = 4200.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float ReloadTime = 1.55f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bAutomatic = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bMelee = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float MeleeArcDeg = 55.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float HeadshotMultiplier = 2.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float AoeRadius = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Chain = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float StatusChance = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Pierce = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FLinearColor TracerColor = FLinearColor(1.f, 0.88f, 0.54f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FLinearColor FlashColor = FLinearColor(1.f, 0.8f, 0.45f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Tier = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Cost = 0;
	/** Minigun: sağ tık tut = spin-up, sol tık = sadece spin-up tamamlanınca ateş */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bMinigunSpinUp = false;
	/** Spin-up süresi (saniye) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float SpinUpTime = 0.7f;
	/** Spin-down süresi (saniye) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float SpinDownTime = 0.5f;
};

USTRUCT(BlueprintType)
struct FCBOperatorDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Id;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Codename;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FString DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Role;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FString ClassId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Special;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Icon;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FLinearColor Accent = FLinearColor::White;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float Health = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float Armor = 0.f;
	/** cm/s */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float WalkSpeed = 260.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FString DefaultWeapon;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bFemale = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Passive;

	// kept for older code paths
	UPROPERTY(EditAnywhere, BlueprintReadWrite) ECBWeaponArchetype Weapon = ECBWeaponArchetype::Rifle;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FString WeaponName;
};

USTRUCT(BlueprintType)
struct FCBDifficultyDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Name;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Desc;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float Hp = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float Dmg = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float Count = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float Speed = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float Reward = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 Revives = 3;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FLinearColor Color = FLinearColor::White;
};

USTRUCT(BlueprintType)
struct FCBModeDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Id;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Name;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Desc;
};

USTRUCT(BlueprintType)
struct FCBMapInfo
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Id;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Name;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FString Tagline;
};

namespace CBData
{
	/** capitals the Turkish way: FString::ToUpper leaves \u015F, \u00F6, \u00FC ... small and makes I out of i */
	inline FString Upper(const FString& In)
	{
		static const TCHAR* Small = TEXT("i\u0131\u015F\u00F6\u00FC\u00E7\u011F");
		static const TCHAR* Big = TEXT("\u0130I\u015E\u00D6\u00DC\u00C7\u011E");
		FString Out = In;
		for (TCHAR& Ch : Out)
		{
			const TCHAR* At = FCString::Strchr(Small, Ch);
			Ch = Ch != 0 && At ? Big[At - Small] : FChar::ToUpper(Ch);
		}
		return Out;
	}

	/** A28: level package of a map id ("city" -> /Game/CB/Maps/L_City; the scanned corridor lives in its own pack) */
	COOMBIEBODYCAM_API FString MapPath(const FString& MapId);
	/** A28: a map that is one closed building with its own authored lighting: no sun / weather, spawns come from the nav mesh */
	COOMBIEBODYCAM_API bool IsIndoor(const UWorld* World);
	/** A29: a level built by hand from a Fab pack (castle, frozen forest, village...): no clean-up of our box cities in it,
	 *  and spawns / goals must be reachable on the nav mesh, because it has walls, cliffs and closed gates */
	COOMBIEBODYCAM_API bool IsAuthored(const UWorld* World);
	/** A28: that building is lit in real units (EV 8-12); our lamps and flashes were set for EV -1..4 and would vanish in it */
	COOMBIEBODYCAM_API float LightGain(const UWorld* World);

	COOMBIEBODYCAM_API FCBZombieStats GetZombieStats(ECBZombieKind Kind);
	COOMBIEBODYCAM_API FString ZombieKindId(ECBZombieKind Kind);

	COOMBIEBODYCAM_API int32 NumWeapons();
	COOMBIEBODYCAM_API FCBWeaponStats GetWeaponByIndex(int32 Index);
	COOMBIEBODYCAM_API FCBWeaponStats GetWeaponByVariant(const FString& Variant);
	/** legacy: default weapon of a family */
	COOMBIEBODYCAM_API FCBWeaponStats GetWeaponStats(ECBWeaponArchetype Archetype);

	COOMBIEBODYCAM_API FCBOperatorDef GetOperator(ECBOperator Operator);
	COOMBIEBODYCAM_API FString OperatorId(ECBOperator Operator);
	COOMBIEBODYCAM_API ECBOperator OperatorFromId(const FString& Id);

	COOMBIEBODYCAM_API FCBDifficultyDef GetDifficulty(ECBDifficulty D);
	COOMBIEBODYCAM_API FCBModeDef GetMode(ECBMode M);
	COOMBIEBODYCAM_API ECBMode ModeFromId(const FString& Id);
	COOMBIEBODYCAM_API const TArray<FCBMapInfo>& Maps();

	// ---- spawn pacing, ported 1:1 from the web spawnDirector.ts ----
	constexpr float WaveSeconds = 45.f;
	constexpr int32 HordeEvery = 4;
	constexpr float HordeWarnSeconds = 6.f;
	constexpr float RampSeconds = 210.f;
	COOMBIEBODYCAM_API bool IsHordeWave(int32 Wave);
	COOMBIEBODYCAM_API float OpeningRamp(float SimTime);
	COOMBIEBODYCAM_API int32 AliveTarget(float SimTime, int32 Wave, float CountMul, float ModeMul = 1.f);
	COOMBIEBODYCAM_API int32 AliveSlack(int32 Wave, bool bHorde);
	COOMBIEBODYCAM_API float SpawnRate(float SimTime, int32 Wave, bool bHorde);
	COOMBIEBODYCAM_API int32 WaveBudget(int32 Wave);
	COOMBIEBODYCAM_API float EarlyDamageMul(float SimTime);
	COOMBIEBODYCAM_API float ZombieHpMul(int32 Wave);
	COOMBIEBODYCAM_API float HordeSpeedMul(int32 Wave);
	COOMBIEBODYCAM_API float LateHpMul(float Minutes);
	COOMBIEBODYCAM_API float LateDamageMul(float Minutes);
	COOMBIEBODYCAM_API float LateSpeedMul(float Minutes);
	COOMBIEBODYCAM_API ECBZombieKind RollZombieKind(int32 Wave, bool bHorde);

	// legacy helpers still used by older code
	COOMBIEBODYCAM_API ECBWaveKind GetWaveKind(int32 Wave);
	COOMBIEBODYCAM_API float HealthScale(int32 Wave);
	COOMBIEBODYCAM_API float DamageScale(int32 Wave);
	COOMBIEBODYCAM_API float SpeedScale(int32 Wave);

	/** XP needed for the next level (web: 100 * 1.35^(level-1)) */
	COOMBIEBODYCAM_API int32 XpForLevel(int32 Level);
}
