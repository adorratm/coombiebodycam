// COOMBIE BODYCAM - per-operator abilities: 1 / 2 / 3 (web Q / E / R) + H shout
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CBAbilityData.h"
#include "CBAbilityComponent.generated.h"

class ACBCharacter;
class ACBZombie;
class ACBFx;

UCLASS(ClassGroup = (COOMBIE), meta = (BlueprintSpawnableComponent))
class COOMBIEBODYCAM_API UCBAbilityComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCBAbilityComponent();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Levels 1..5 for slots 0..2 (H uses the ultimate's level, like the web). */
	void RefreshForOperator(ECBOperator Operator, const int32 InLevels[3]);
	bool UseAbility(int32 Slot);

	/** Key down: aimed abilities show their target ring, others fire at once. */
	void Press(int32 Slot);
	/** Key up: cast the aimed ability at the ring. */
	void Release(int32 Slot);
	bool IsAiming() const { return AimSlot >= 0; }
	int32 GetAimSlot() const { return AimSlot; }
	/** what the area around a point does ("Zehir gazı · 52 hasar/sn"), empty if none */
	FString GetZoneHint(const FVector& At) const;
	/** a gas cloud that rides with the hero is up (Tox mask on): HUD draws the mask frame */
	bool IsWearingGasMask() const;
	void ConfirmAim();
	void CancelAim();
	void GrantInvulnerability(float Seconds);
	/** HUD: active buffs as (label, seconds left, colour) */
	void GetActiveBuffs(TArray<TTuple<FString, float, FLinearColor>>& Out) const;
	/** Run-time multipliers from level-up passives */
	float PowerBonus = 1.f;
	float AreaBonus = 1.f;
	float CooldownBonus = 1.f;
	int32 GetLevel(int32 Slot) const { return Levels[FMath::Clamp(Slot, 0, 2)]; }
	void SetLevel(int32 Slot, int32 Level) { Levels[FMath::Clamp(Slot, 0, 2)] = FMath::Clamp(Level, 1, 8); }

	const FCBAbilityDef& GetDef(int32 Slot) const { return Defs[FMath::Clamp(Slot, 0, 3)]; }
	float GetCooldownLeft(int32 Slot) const;

	// active modifiers read by the character
	float GetDamageMult() const;
	float GetFireRateMult() const;
	float GetMoveMult() const;
	float GetArmorBonus() const;   // 0..1 extra damage reduction
	float GetCritChance() const;
	bool IsInvulnerable() const;

	/** Last H shout line + when it was said (HUD shows it). */
	const FString& GetShoutText() const { return ShoutText; }
	float GetShoutAge() const;

	friend class ACBSupport;
private:
	struct FTimedBuff { float End; float Damage; float Fire; float Move; float Armor; float Crit; FString Name; FLinearColor Color; };
	struct FActiveZone { FVector Loc; float Radius; float Dps; float End; ECBZoneKind Kind; bool bFollow; bool bHeal; float NextTick; TWeakObjectPtr<ACBFx> Fx; bool bCone = false; };
	struct FPendingBlast { float At; FVector Loc; float Radius; float Damage; ECBStatus Status; float StatusPower; ECBZoneKind Zone; float ZoneRadius; float ZoneDps; float ZoneDur; FLinearColor Color; float Knock; int32 Cluster; };
	struct FChannel
	{
		ECBAbilityEffect Effect; FCBAbilityDef Def; float Start; float End; float NextTick; int32 Remaining; FVector Loc; TWeakObjectPtr<ACBFx> Fx;
	};

	ACBCharacter* GetHero() const;
	FVector GetAimPoint(float MaxRange = 3500.f) const;
	FVector GroundAt(const FVector& P) const;
	void GetZombiesInRadius(const FVector& Center, float Radius, TArray<ACBZombie*>& Out) const;
	ACBZombie* NearestZombie(const FVector& From, float Range, const TArray<ACBZombie*>& Exclude) const;
	void DamageZombie(ACBZombie* Z, float Amount, ECBStatus Status = ECBStatus::None, float StatusPower = 0.f);
	void Explode(const FVector& Loc, float Radius, float Damage, const FLinearColor& Color, ECBStatus Status, float StatusPower, float Knock, bool bVisual = true);
	void ExplodeVisual(const FVector& Loc, float Radius, float Damage, const FLinearColor& Color, ECBStatus Status);
	/** bVisual false: the gear placed with it (floodlight, wire) is the visual, no gas / frost particles */
	void AddZone(const FVector& Loc, ECBZoneKind Kind, float Radius, float Dps, float Dur, bool bFollow, const FLinearColor& Color, bool bVisual = true);
	/** real props that come with an ability (medical box, generator + searchlight, sandbag ring ...) */
	void PlaceGear(const FCBAbilityDef& D, const FVector& Self, const FVector& Aim, float Now);
	void DoDash(float Distance, float Damage, float Invuln, const FLinearColor& Color);
	void TickDash(float Dt);
	void EndDash(bool bHitWall);
	void Execute(const FCBAbilityDef& D, int32 Slot);
	void TickChannel(FChannel& C, float Now, float Dt);
	void Shake(float Amount) const;

	FCBAbilityDef Scaled(int32 Slot) const;
	FVector ClampedAim(float Range) const;
	void UpdateAimPreview();
	float EffectRadius(const FCBAbilityDef& D) const;

	FCBAbilityDef Defs[4];
	int32 Levels[3] = { 1, 1, 1 };
	int32 AimSlot = -1;
	FVector AimPoint = FVector::ZeroVector;
	bool bHasAimPoint = false;
	TWeakObjectPtr<ACBFx> AimRing;
	TWeakObjectPtr<ACBFx> AimPillar;
	float ReadyAt[4] = { 0.f, 0.f, 0.f, 0.f };

	TArray<FTimedBuff> Buffs;
	TArray<FActiveZone> Zones;
	TArray<FPendingBlast> Blasts;
	TArray<FChannel> Channels;
	float InvulnUntil = 0.f;
	/** A14.1 — physics dash (not teleport) */
	bool bDashing = false;
	FVector DashDir = FVector::ZeroVector;
	float DashSpeed = 0.f;
	float DashLeft = 0.f;
	float DashDamage = 0.f;
	float DashSavedGravity = 1.f;
	FLinearColor DashColor = FLinearColor::White;
	TArray<TWeakObjectPtr<ACBZombie>> DashHitZombies;
	float BastionArmor = 0.f;
	float BastionEnd = 0.f;
	FVector BastionLoc = FVector::ZeroVector;
	float BastionRadius = 0.f;

	FString ShoutText;
	float ShoutTime = -100.f;
};
