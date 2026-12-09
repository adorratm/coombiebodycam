// COOMBIE BODYCAM - hero abilities (ported from web heroAbilities.ts: Q / E / R + H shout)
#pragma once

#include "CoreMinimal.h"
#include "CBTypes.h"

enum class ECBAbilityEffect : uint8
{
	Grenade, Nova, Zone, Heal, Buff, Dash, Turret, Chain, Strike,
	Beam, Rampage, Bastion, Nuke, Angels, Reaper, Vortex, Storm
};

enum class ECBZoneKind : uint8 { None, Fire, Toxin, Cryo, Heal, Smoke /* grey screen: slows + blinds, no damage */ };

/** web AbilityAnim: drives the first-person arm animation */
enum class ECBAbilityAnim : uint8 { Throw, Dash, Cast, Shout };

struct FCBAbilityDef
{
	FString Id;
	FString Name;
	FString Desc;
	ECBAbilityAnim Anim = ECBAbilityAnim::Cast;
	/** > 0: the ability is aimed. Hold the key to see the target ring, release to cast (cm). */
	float AimRange = 0.f;
	FLinearColor Color = FLinearColor::White;
	float Cooldown = 10.f;
	ECBAbilityEffect Effect = ECBAbilityEffect::Nova;

	// all distances in cm, damage already scaled to bodycam HP
	float Radius = 0.f;
	float Damage = 0.f;
	float Knock = 0.f;
	float Duration = 0.f;
	float Amount = 0.f;     // heal fraction
	int32 Count = 0;        // strike bombs / dashes / reaper hits / drones / chain targets / cluster
	float Delay = 0.f;
	float Spacing = 0.f;
	float Rate = 0.f;       // seconds between turret shots / storm bolts per second
	float Range = 0.f;
	float Speed = 0.f;
	float Pull = 0.f;
	float Invuln = 0.f;
	int32 Chain = 0;

	ECBStatus Status = ECBStatus::None;
	float StatusPower = 0.f;

	ECBZoneKind ZoneKind = ECBZoneKind::None;
	float ZoneRadius = 0.f;
	float ZoneDps = 0.f;
	float ZoneDur = 0.f;
	bool bZoneAtSelf = false;
	bool bZoneFollow = false;

	float BuffDamage = 1.f;
	float BuffFireRate = 1.f;
	float BuffMove = 1.f;
	float BuffArmor = 0.f;
	float BuffCrit = 0.f;
	float BuffNova = 0.f;

	TArray<FString> Shouts;
};

namespace CBAbilities
{
	/** Slot 0 = ability 1 (web Q), 1 = ability 2 (web E), 2 = ultimate (web R), 3 = H shout */
	COOMBIEBODYCAM_API FCBAbilityDef Get(ECBOperator Operator, int32 Slot);
}
