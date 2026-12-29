#include "CBAbilityComponent.h"

#include "CBCharacter.h"
#include "CBSupport.h"
#include "CBFx.h"
#include "CBTurret.h"
#include "CBPropActor.h"
#include "CBZombie.h"
#include "CBAudio.h"
#include "CBVfx.h"
#include "CBGameMode.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

UCBAbilityComponent::UCBAbilityComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

ACBCharacter* UCBAbilityComponent::GetHero() const
{
	return Cast<ACBCharacter>(GetOwner());
}

void UCBAbilityComponent::RefreshForOperator(ECBOperator Operator, const int32 InLevels[3])
{
	for (int32 i = 0; i < 3; ++i) Levels[i] = FMath::Clamp(InLevels[i], 1, 8);
	for (int32 i = 0; i < 4; ++i)
	{
		Defs[i] = CBAbilities::Get(Operator, i);
		ReadyAt[i] = 0.f;
	}
	CancelAim();
}

// web: levelPower 1 + 0.16 (L-1), levelSize 1 + 0.08 (L-1), levelCd max(0.55, 1 - 0.06 (L-1))
FCBAbilityDef UCBAbilityComponent::Scaled(int32 Slot) const
{
	FCBAbilityDef D = Defs[FMath::Clamp(Slot, 0, 3)];
	const int32 L = Levels[FMath::Min(Slot, 2)];
	// A14.3: L1→L5 readable — power +40%, area +24%, duration +20%, CD −24%
	const float Power = (1.f + 0.20f * (L - 1)) * PowerBonus;
	const float Size = (1.f + 0.12f * (L - 1)) * AreaBonus;
	const float Time = 1.f + 0.10f * (L - 1);
	const float Cd = FMath::Max(0.50f, 1.f - 0.08f * (L - 1)) * CooldownBonus;
	D.Damage *= Power;
	D.ZoneDps *= Power;
	D.Amount = FMath::Min(1.f, D.Amount * (1.f + 0.10f * (L - 1)));
	D.Radius *= Size;
	D.ZoneRadius *= Size;
	D.Range *= Size;
	D.Duration *= Time;
	D.ZoneDur *= Time;
	D.BuffDamage = 1.f + (D.BuffDamage - 1.f) * (1.f + 0.12f * (L - 1));
	D.BuffCrit = FMath::Min(0.85f, D.BuffCrit * (1.f + 0.15f * (L - 1)));
	D.BuffArmor = FMath::Min(0.75f, D.BuffArmor * (1.f + 0.08f * (L - 1)));
	if (D.Count > 0 && (D.Effect == ECBAbilityEffect::Strike || D.Effect == ECBAbilityEffect::Chain || D.Effect == ECBAbilityEffect::Reaper))
	{
		D.Count = FMath::Max(D.Count, FMath::RoundToInt(D.Count * (1.f + 0.15f * (L - 1))));
	}
	// A14.4: punchy but frequent — 32% under web base, further cut as the run levels
	float RunCd = 1.f;
	if (const ACBGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ACBGameMode>() : nullptr) RunCd = FMath::Max(0.68f, 1.f - 0.016f * (GM->GetLevel() - 1));
	D.Cooldown *= Cd * 0.68f * RunCd;
	return D;
}

float UCBAbilityComponent::EffectRadius(const FCBAbilityDef& D) const
{
	if (D.Effect == ECBAbilityEffect::Zone) return FMath::Max(150.f, D.ZoneRadius);
	if (D.Effect == ECBAbilityEffect::Turret) return 120.f;
	if (D.Effect == ECBAbilityEffect::Chain) return 200.f;
	return FMath::Max(150.f, D.Radius);
}

FVector UCBAbilityComponent::ClampedAim(float Range) const
{
	const ACBCharacter* H = GetHero();
	if (!H) return FVector::ZeroVector;
	FVector P = GroundAt(GetAimPoint(FMath::Max(Range * 1.6f, 2500.f)));
	const FVector Self = H->GetActorLocation();
	FVector Flat = P - Self;
	Flat.Z = 0.f;
	if (Range > 0.f && Flat.Size() > Range)
	{
		P = GroundAt(Self + Flat.GetSafeNormal() * Range);
	}
	return P;
}

void UCBAbilityComponent::Press(int32 Slot)
{
	Slot = FMath::Clamp(Slot, 0, 3);
	if (GetCooldownLeft(Slot) > 0.f)
	{
		UCBAudio::Play2D(this, TEXT("weapons/empty"), 0.4f, 1.4f);
		return;
	}
	const FCBAbilityDef D = Scaled(Slot);
	if (D.AimRange <= 0.f)
	{
		UseAbility(Slot);
		return;
	}
	CancelAim();
	AimSlot = Slot;
	const float R = EffectRadius(D);
	const FVector P = ClampedAim(D.AimRange);
	AimRing = ACBFx::Spawn(GetWorld(), ECBFxShape::Disc, P + FVector(0.f, 0.f, 6.f), R, R, 4.f, D.Color * 0.6f, 9999.f, 60.f);
	AimPillar = ACBFx::Spawn(GetWorld(), ECBFxShape::Pillar, P + FVector(0.f, 0.f, 150.f), 8.f, 8.f, 300.f, D.Color, 9999.f);
	UpdateAimPreview();
}

void UCBAbilityComponent::Release(int32 Slot)
{
	if (AimSlot == FMath::Clamp(Slot, 0, 3)) ConfirmAim();
}

void UCBAbilityComponent::ConfirmAim()
{
	if (AimSlot < 0) return;
	const int32 Slot = AimSlot;
	const FCBAbilityDef D = Scaled(Slot);
	AimPoint = ClampedAim(D.AimRange);
	bHasAimPoint = true;
	CancelAim();
	UseAbility(Slot);
	bHasAimPoint = false;
}

void UCBAbilityComponent::CancelAim()
{
	AimSlot = -1;
	if (ACBFx* F = AimRing.Get()) F->Destroy();
	if (ACBFx* F = AimPillar.Get()) F->Destroy();
	AimRing.Reset();
	AimPillar.Reset();
}

void UCBAbilityComponent::GetActiveBuffs(TArray<TTuple<FString, float, FLinearColor>>& Out) const
{
	const float Now = GetWorld()->GetTimeSeconds();
	for (const FTimedBuff& B : Buffs)
	{
		FString L = B.Name;
		if (B.Armor > 0.f) L += FString::Printf(TEXT("  -%%%d hasar"), FMath::RoundToInt(B.Armor * 100.f));
		if (B.Damage > 1.01f) L += FString::Printf(TEXT("  +%%%d g\u00FC\u00E7"), FMath::RoundToInt((B.Damage - 1.f) * 100.f));
		Out.Add(MakeTuple(L, B.End - Now, B.Color));
	}
	if (Now < BastionEnd) Out.Add(MakeTuple(FString::Printf(TEXT("Siper  -%%%d hasar"), FMath::RoundToInt(BastionArmor * 100.f)), BastionEnd - Now, FLinearColor(0.4f, 0.7f, 1.f)));
}

void UCBAbilityComponent::GrantInvulnerability(float Seconds)
{
	InvulnUntil = FMath::Max(InvulnUntil, GetWorld()->GetTimeSeconds() + Seconds);
}

void UCBAbilityComponent::UpdateAimPreview()
{
	if (AimSlot < 0) return;
	const FCBAbilityDef D = Scaled(AimSlot);
	const FVector P = ClampedAim(D.AimRange);
	if (ACBFx* F = AimRing.Get()) F->SetActorLocation(P + FVector(0.f, 0.f, 6.f));
	if (ACBFx* F = AimPillar.Get()) F->SetActorLocation(P + FVector(0.f, 0.f, 150.f));
}

float UCBAbilityComponent::GetCooldownLeft(int32 Slot) const
{
	return FMath::Max(0.f, ReadyAt[FMath::Clamp(Slot, 0, 3)] - GetWorld()->GetTimeSeconds());
}

float UCBAbilityComponent::GetShoutAge() const
{
	return GetWorld()->GetTimeSeconds() - ShoutTime;
}

// ------------------------------------------------------------------ modifiers

float UCBAbilityComponent::GetDamageMult() const
{
	float M = 1.f;
	for (const FTimedBuff& B : Buffs) M *= B.Damage;
	return M;
}
float UCBAbilityComponent::GetFireRateMult() const
{
	float M = 1.f;
	for (const FTimedBuff& B : Buffs) M *= B.Fire;
	return M;
}
float UCBAbilityComponent::GetMoveMult() const
{
	float M = 1.f;
	for (const FTimedBuff& B : Buffs) M *= B.Move;
	return M;
}
float UCBAbilityComponent::GetArmorBonus() const
{
	float Keep = 1.f;
	for (const FTimedBuff& B : Buffs) Keep *= (1.f - B.Armor);
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now < BastionEnd)
	{
		if (const ACBCharacter* H = GetHero())
		{
			if (FVector::Dist2D(H->GetActorLocation(), BastionLoc) <= BastionRadius) Keep *= (1.f - BastionArmor);
		}
	}
	return 1.f - Keep;
}
float UCBAbilityComponent::GetCritChance() const
{
	float C = 0.f;
	for (const FTimedBuff& B : Buffs) C += B.Crit;
	return FMath::Min(C, 0.9f);
}
bool UCBAbilityComponent::IsInvulnerable() const
{
	return GetWorld()->GetTimeSeconds() < InvulnUntil;
}

// ------------------------------------------------------------------ helpers

FVector UCBAbilityComponent::GetAimPoint(float MaxRange) const
{
	const ACBCharacter* H = GetHero();
	if (!H || !H->Camera) return FVector::ZeroVector;
	const FVector Start = H->Camera->GetComponentLocation();
	const FVector End = Start + H->Camera->GetForwardVector() * MaxRange;
	FHitResult Hit;
	FCollisionQueryParams P(SCENE_QUERY_STAT(CBAim), false, H);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, P))
	{
		return Hit.ImpactPoint;
	}
	return End;
}

FVector UCBAbilityComponent::GroundAt(const FVector& P) const
{
	FHitResult Hit;
	FCollisionObjectQueryParams Obj;
	Obj.AddObjectTypesToQuery(ECC_WorldStatic);
	Obj.AddObjectTypesToQuery(ECC_WorldDynamic);
	if (GetWorld()->LineTraceSingleByObjectType(Hit, P + FVector(0.f, 0.f, 200.f), P - FVector(0.f, 0.f, 4000.f), Obj))
	{
		return Hit.ImpactPoint;
	}
	return P;
}

void UCBAbilityComponent::GetZombiesInRadius(const FVector& Center, float Radius, TArray<ACBZombie*>& Out) const
{
	const float R2 = Radius * Radius;
	for (TActorIterator<ACBZombie> It(GetWorld()); It; ++It)
	{
		if (It->IsDead()) continue;
		const FVector L = It->GetActorLocation();
		if (FVector::DistSquared2D(L, Center) <= R2 && FMath::Abs(L.Z - Center.Z) < 450.f) Out.Add(*It);
	}
}

ACBZombie* UCBAbilityComponent::NearestZombie(const FVector& From, float Range, const TArray<ACBZombie*>& Exclude) const
{
	ACBZombie* Best = nullptr;
	float BestD = Range * Range;
	for (TActorIterator<ACBZombie> It(GetWorld()); It; ++It)
	{
		if (It->IsDead() || Exclude.Contains(*It)) continue;
		const float D = FVector::DistSquared(It->GetActorLocation(), From);
		if (D < BestD) { BestD = D; Best = *It; }
	}
	return Best;
}

void UCBAbilityComponent::DamageZombie(ACBZombie* Z, float Amount, ECBStatus Status, float StatusPower)
{
	if (!Z || Z->IsDead()) return;
	ACBCharacter* H = GetHero();
	if (Status != ECBStatus::None) Z->ApplyStatus(Status, StatusPower, 4.f);
	if (Amount > 0.f)
	{
		const float Dealt = Amount * GetDamageMult();
		UGameplayStatics::ApplyDamage(Z, Dealt, H ? H->GetController() : nullptr, H, UDamageType::StaticClass());
		// A14.2 Kan Hırsı: visible blood + life steal per hit while buff is up
		bool bBloodLust = false;
		const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
		for (const FTimedBuff& B : Buffs)
		{
			if (Now < B.End && B.Name.Contains(TEXT("Kan"))) { bBloodLust = true; break; }
		}
		if (bBloodLust && H)
		{
			ACBVfx::Burst(this, Z->GetActorLocation() + FVector(0.f, 0.f, 40.f), ECBVfxKind::Blood, 55.f, 5);
			H->HealFraction(FMath::Clamp(Dealt * 0.00035f, 0.008f, 0.04f));
		}
	}
}

void UCBAbilityComponent::Shake(float Amount) const
{
	if (ACBCharacter* H = GetHero()) H->AddCameraShake(Amount);
}

void UCBAbilityComponent::ExplodeVisual(const FVector& Loc, float Radius, float Damage, const FLinearColor& Color, ECBStatus Status)
{
	switch (Status)
	{
	case ECBStatus::Chill:
		ACBVfx::Burst(this, Loc, ECBVfxKind::Cryo, Radius * 0.7f);
		ACBVfx::Ring(this, Loc, Radius, ECBVfxKind::Cryo);
		ACBVfx::Flash(this, Loc + FVector(0.f, 0.f, 60.f), FLinearColor(0.6f, 0.8f, 1.f), 2500.f, Radius * 4.f, 0.4f);
		break;
	case ECBStatus::Toxin:
		ACBVfx::Burst(this, Loc, ECBVfxKind::Toxic, Radius * 0.8f);
		ACBVfx::Burst(this, Loc, ECBVfxKind::Acid, Radius * 0.3f, 8);
		ACBVfx::Flash(this, Loc + FVector(0.f, 0.f, 60.f), FLinearColor(0.5f, 1.f, 0.2f), 1500.f, Radius * 3.f, 0.4f);
		break;
	default:
		if (Damage <= 40.f && Radius >= 400.f)
		{
			// flashbang: blinding flash, little blast
			ACBVfx::Flash(this, Loc + FVector(0.f, 0.f, 80.f), FLinearColor::White, 60000.f, Radius * 5.f, 0.35f);
			ACBVfx::Burst(this, Loc, ECBVfxKind::Smoke, Radius * 0.5f, 10);
		}
		else
		{
			const FLinearColor Tint = Status == ECBStatus::Burn ? FLinearColor(1.f, 0.4f, 0.08f) : FLinearColor(1.f, 0.5f, 0.15f);
			ACBVfx::Explosion(this, Loc, Radius, Tint, true, Damage > 60.f);
		}
		break;
	}
}

void UCBAbilityComponent::Explode(const FVector& Loc, float Radius, float Damage, const FLinearColor& Color, ECBStatus Status, float StatusPower, float Knock, bool bVisual)
{
	if (bVisual) ExplodeVisual(Loc, Radius, Damage, Color, Status);
	if (Damage > 0.f && bVisual) UCBAudio::Play(this, TEXT("support/explosion"), Loc, FMath::Clamp(Radius / 400.f, 0.5f, 1.2f));

	TArray<ACBZombie*> Hit;
	GetZombiesInRadius(Loc, Radius, Hit);
	for (ACBZombie* Z : Hit)
	{
		const float Falloff = FMath::GetMappedRangeValueClamped(FVector2D(0.0, Radius), FVector2D(1.0, 0.5), (double)FVector::Dist2D(Z->GetActorLocation(), Loc));
		DamageZombie(Z, Damage * Falloff, Status, StatusPower);
		if (Knock > 0.f)
		{
			const FVector Dir = (Z->GetActorLocation() - Loc).GetSafeNormal2D();
			Z->ApplyKnock(Dir * Knock * 260.f + FVector(0.f, 0.f, 120.f + Knock * 40.f));
		}
	}
	if (const ACBCharacter* H = GetHero())
	{
		const float D = FVector::Dist(H->GetActorLocation(), Loc);
		Shake(FMath::Clamp(1.2f - D / 3000.f, 0.f, 1.f) * FMath::Clamp(Radius / 400.f, 0.3f, 1.f));
	}
}

void UCBAbilityComponent::AddZone(const FVector& Loc, ECBZoneKind Kind, float Radius, float Dps, float Dur, bool bFollow, const FLinearColor& Color, bool bVisual)
{
	if (Kind == ECBZoneKind::None || Radius <= 0.f) return;
	FActiveZone Z;
	Z.Loc = Loc;
	Z.Radius = Radius;
	Z.Dps = Dps;
	Z.End = GetWorld()->GetTimeSeconds() + Dur;
	Z.Kind = Kind;
	Z.bFollow = bFollow;
	Z.bHeal = Kind == ECBZoneKind::Heal;
	Z.NextTick = 0.f;
	const FLinearColor C = Kind == ECBZoneKind::Fire ? FLinearColor(1.f, 0.35f, 0.08f) : Kind == ECBZoneKind::Toxin ? FLinearColor(0.45f, 1.f, 0.15f)
		: Kind == ECBZoneKind::Cryo ? FLinearColor(0.5f, 0.8f, 1.f) : Kind == ECBZoneKind::Smoke ? FLinearColor(0.55f, 0.56f, 0.58f) : Color;
	// no coloured disc: what the area does is shown by what is in it (flames + scorch, gas, frost mist, smoke, the gear)
	(void)C;
	if (Kind == ECBZoneKind::Fire) ACBVfx::Scorch(this, Loc, Radius * 0.8f, Dur + 15.f);
	if (!bVisual) { Zones.Add(Z); return; }
	const ECBVfxKind VK = Kind == ECBZoneKind::Fire ? ECBVfxKind::Fire : Kind == ECBZoneKind::Toxin ? ECBVfxKind::Toxic : Kind == ECBZoneKind::Cryo ? ECBVfxKind::Cryo
		: Kind == ECBZoneKind::Smoke ? ECBVfxKind::Smoke : ECBVfxKind::Heal;
	ACBVfx::Emitter(this, Loc, VK, Radius * 0.9f, Dur, bFollow ? GetOwner() : nullptr);
	Zones.Add(Z);
}

FString UCBAbilityComponent::GetZoneHint(const FVector& At) const
{
	for (const FActiveZone& Z : Zones)
	{
		if (Z.bCone) continue;
		const FVector C = Z.bFollow && GetOwner() ? GetOwner()->GetActorLocation() : Z.Loc;
		if (FVector::Dist2D(C, At) > Z.Radius) continue;
		switch (Z.Kind)
		{
		case ECBZoneKind::Heal: return TEXT("\u0130Y\u0130LE\u015eME ALANI  \u00b7  can dolar");
		case ECBZoneKind::Fire: return FString::Printf(TEXT("YANGIN  \u00b7  %.0f hasar/sn  \u00b7  zombiler tutu\u015fur"), Z.Dps);
		case ECBZoneKind::Toxin: return FString::Printf(TEXT("ZEH\u0130RL\u0130 GAZ  \u00b7  %.0f hasar/sn"), Z.Dps);
		case ECBZoneKind::Cryo: return TEXT("YAVA\u015eLATMA ALANI  \u00b7  zombiler yava\u015flar");
		case ECBZoneKind::Smoke: return TEXT("DUMAN  \u00b7  zombiler seni g\u00f6remez");
		default: break;
		}
	}
	return FString();
}

bool UCBAbilityComponent::IsWearingGasMask() const
{
	for (const FActiveZone& Z : Zones) if (Z.bFollow && Z.Kind == ECBZoneKind::Toxin) return true;
	return false;
}

void UCBAbilityComponent::PlaceGear(const FCBAbilityDef& D, const FVector& Self, const FVector& Aim, float When)
{
	UWorld* W = GetWorld();
	if (!W) return;
	const float Now = W->GetTimeSeconds();
	const FVector Fwd = (Aim - Self).GetSafeNormal2D().IsNearlyZero() ? GetOwner()->GetActorForwardVector().GetSafeNormal2D() : (Aim - Self).GetSafeNormal2D();
	const float FacingYaw = Fwd.Rotation().Yaw;
	const float Life = FMath::Max(D.ZoneDur, D.Duration) + 0.5f;
	const FString& Id = D.Id;

	// thrown gear lands when the throw does
	auto Later = [this, W, Now, When](TFunction<void()> Fn)
	{
		if (When <= Now + 0.02f) { Fn(); return; }
		FTimerHandle T;
		W->GetTimerManager().SetTimer(T, FTimerDelegate::CreateWeakLambda(this, [Fn]() { Fn(); }), When - Now, false);
	};

	if (Id == TEXT("first_aid"))
	{
		Later([W, Aim, Life]() { ACBPropActor::Place(W, TEXT("medical_box"), Aim, FMath::FRandRange(0.f, 360.f), 42.f, Life); });
	}
	else if (Id == TEXT("field_station"))
	{
		const FVector At = Self + Fwd * 110.f;
		ACBPropActor::Place(W, TEXT("old_bed_frame"), At, FacingYaw + 90.f, 190.f, Life);
		ACBPropActor::Place(W, TEXT("medical_box"), At + Fwd.RotateAngleAxis(90.f, FVector::UpVector) * 80.f, FacingYaw, 45.f, Life);
		if (ACBPropActor* Crate = ACBPropActor::Place(W, TEXT("wooden_military_crate"), At - Fwd.RotateAngleAxis(90.f, FVector::UpVector) * 90.f, FacingYaw, 70.f, Life))
			Crate->AddGlow(FVector(0.f, 0.f, 60.f), 30.f, 450.f, FLinearColor(0.85f, 1.f, 0.9f));
	}
	else if (Id == TEXT("floodlight"))
	{
		// generator + searchlight next to the hero, beam on the aim point
		const FVector At = Self + Fwd * 90.f + Fwd.RotateAngleAxis(90.f, FVector::UpVector) * 60.f;
		ACBPropActor::Place(W, TEXT("portable_generator"), At - Fwd * 40.f + Fwd.RotateAngleAxis(90.f, FVector::UpVector) * 70.f, FacingYaw, 70.f, Life);
		if (ACBPropActor* L = ACBPropActor::Place(W, TEXT("portable_searchlight"), At, FacingYaw, 140.f, Life))
		{
			const FVector Lamp = L->Top() - FVector(0.f, 0.f, 15.f);
			const FRotator Rot = (Aim + FVector(0.f, 0.f, 80.f) - Lamp).Rotation();
			L->AddSpot(Lamp - L->GetActorLocation(), Rot - L->GetActorRotation(), 90000.f, 16.f, 2600.f, FLinearColor(1.f, 0.97f, 0.88f));
		}
		UCBAudio::Play(this, TEXT("weapons/switch"), At, 0.9f, 0.5f);
	}
	else if (Id == TEXT("suppression") || Id == TEXT("razor_wire"))
	{
		// wire barrier across the aim line: fence panels, zombies wading through slow down and bleed
		const FVector Side = Fwd.RotateAngleAxis(90.f, FVector::UpVector);
		for (int32 i = -1; i <= 1; ++i)
			ACBPropActor::Place(W, TEXT("modular_chainlink_fence"), Aim + Side * (i * 230.f) + Fwd * (FMath::Abs(i) * -40.f), FacingYaw + 90.f + i * 12.f, 240.f, Life);
	}
	else if (Id == TEXT("breach_charge"))
	{
		Later([W, Aim]() { ACBPropActor::Place(W, TEXT("sf_c4"), Aim, FMath::FRandRange(0.f, 360.f), 28.f, 0.6f); });
	}
	else if (Id == TEXT("liquid_nitrogen"))
	{
		Later([W, Aim, Life]() { ACBPropActor::Place(W, TEXT("korean_fire_extinguisher_01"), Aim, FMath::FRandRange(0.f, 360.f), 55.f, Life); });
	}
	else if (Id == TEXT("fuel_can"))
	{
		Later([W, Aim, Life]() { ACBPropActor::Place(W, TEXT("metal_jerrycan"), Aim, FMath::FRandRange(0.f, 360.f), 48.f, Life); });
	}
	else if (Id == TEXT("sandbags"))
	{
		// ring of sandbags, two courses, a gap to step out of
		const float R = FMath::Max(D.Radius, 250.f) * 0.8f;
		for (int32 Layer = 0; Layer < 2; ++Layer)
			for (int32 i = 0; i < 14; ++i)
			{
				const float A = 360.f * (i + Layer * 0.5f) / 14.f;
				if (FMath::Abs(FMath::FindDeltaAngleDegrees(A, FacingYaw + 180.f)) < 18.f) continue;
				const FVector P = Self + FRotator(0.f, A, 0.f).Vector() * R + FVector(0.f, 0.f, Layer * 28.f);
				ACBPropActor::Place(W, TEXT("cement_bag"), P, A + 90.f, 85.f, D.Duration + 0.5f, true);
			}
	}
	else if (Id == TEXT("h_warden"))
	{
		const float R = FMath::Max(D.Radius, 300.f) * 0.85f;
		for (int32 i = 0; i < 6; ++i)
		{
			const float A = FacingYaw + 30.f + 60.f * i;
			ACBPropActor::Place(W, TEXT("concrete_road_barrier"), Self + FRotator(0.f, A, 0.f).Vector() * R, A + 90.f, 200.f, D.Duration + 0.5f, true);
		}
	}
}

void UCBAbilityComponent::DoDash(float Distance, float Damage, float Invuln, const FLinearColor& Color)
{
	ACBCharacter* H = GetHero();
	if (!H) return;
	if (bDashing) EndDash(false);

	FVector Dir = H->Camera ? H->Camera->GetForwardVector() : H->GetActorForwardVector();
	Dir.Z = 0.f;
	Dir = Dir.GetSafeNormal();
	if (Dir.IsNearlyZero()) Dir = H->GetActorForwardVector().GetSafeNormal2D();

	const float Dist = FMath::Max(120.f, Distance);
	// ~0.22s shoulder charge — readable motion, not a teleport
	DashSpeed = Dist / 0.22f;
	DashLeft = Dist;
	DashDir = Dir;
	DashDamage = Damage;
	DashColor = Color;
	DashHitZombies.Reset();
	bDashing = true;

	if (UCharacterMovementComponent* Move = H->GetCharacterMovement())
	{
		DashSavedGravity = Move->GravityScale;
		Move->GravityScale = 0.05f;
		Move->Velocity = Dir * DashSpeed + FVector(0.f, 0.f, FMath::Max(0.f, Move->Velocity.Z) * 0.2f);
	}
	InvulnUntil = FMath::Max(InvulnUntil, GetWorld()->GetTimeSeconds() + FMath::Max(Invuln, 0.28f));
	H->AddDashCameraKick(10.f, FMath::RandBool() ? 6.f : -6.f);
	Shake(0.55f);

	const FVector Start = H->GetActorLocation();
	const bool bShadow = (Color.B > Color.R + 0.15f) && (Color.G > 0.4f);
	const bool bBrutal = Color.R > Color.G + 0.2f && Color.R > Color.B + 0.15f;
	if (bShadow)
	{
		ACBVfx::Burst(this, Start, ECBVfxKind::Smoke, 140.f, 14);
		ACBVfx::Burst(this, Start, ECBVfxKind::Cryo, 90.f, 6);
	}
	else if (bBrutal)
	{
		ACBVfx::Burst(this, Start, ECBVfxKind::Dust, 130.f, 12);
		ACBVfx::Burst(this, Start, ECBVfxKind::Blood, 70.f, 6);
	}
	else
	{
		ACBVfx::Burst(this, Start, ECBVfxKind::Dust, 120.f, 10);
	}
}

void UCBAbilityComponent::TickDash(float Dt)
{
	if (!bDashing) return;
	ACBCharacter* H = GetHero();
	if (!H || !GetWorld())
	{
		EndDash(false);
		return;
	}

	const float Step = FMath::Min(DashLeft, DashSpeed * Dt);
	if (Step <= 1.f)
	{
		EndDash(false);
		return;
	}

	const FVector Start = H->GetActorLocation();
	const FVector Want = Start + DashDir * Step;
	FHitResult Hit;
	FCollisionQueryParams P(SCENE_QUERY_STAT(CBDashTick), false, H);
	const float R = H->GetCapsuleComponent()->GetScaledCapsuleRadius() * 0.92f;
	const float HH = H->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 0.92f;
	FCollisionObjectQueryParams Obj;
	Obj.AddObjectTypesToQuery(ECC_WorldStatic);
	Obj.AddObjectTypesToQuery(ECC_WorldDynamic);
	const bool bWall = GetWorld()->SweepSingleByObjectType(Hit, Start, Want, FQuat::Identity, Obj, FCollisionShape::MakeCapsule(R, HH), P);

	FVector End = bWall ? Hit.Location : Want;
	FHitResult MoveHit;
	H->SetActorLocation(End, true, &MoveHit, ETeleportType::None);
	if (UCharacterMovementComponent* Move = H->GetCharacterMovement())
	{
		Move->Velocity = DashDir * DashSpeed;
	}

	const float Traveled = FVector::Dist2D(Start, H->GetActorLocation());
	DashLeft -= FMath::Max(Traveled, Step * 0.35f);

	// scrape dust under the feet while charging
	if (FMath::FRand() < 0.45f)
	{
		ACBVfx::Burst(this, H->GetActorLocation() - FVector(0.f, 0.f, HH * 0.85f), ECBVfxKind::Dust, 55.f, 3);
	}

	for (TActorIterator<ACBZombie> It(GetWorld()); It; ++It)
	{
		if (It->IsDead()) continue;
		if (FVector::Dist2D(H->GetActorLocation(), It->GetActorLocation()) > 160.f) continue;
		bool bAlready = false;
		for (const TWeakObjectPtr<ACBZombie>& Prev : DashHitZombies)
		{
			if (Prev.Get() == *It) { bAlready = true; break; }
		}
		if (bAlready) continue;
		DashHitZombies.Add(*It);
		DamageZombie(*It, DashDamage);
		const FVector Side = (It->GetActorLocation() - H->GetActorLocation()).GetSafeNormal2D();
		It->ApplyKnock(Side * 520.f + DashDir * 380.f + FVector(0.f, 0.f, 240.f));
		Shake(0.2f);
	}

	if (bWall || MoveHit.bBlockingHit || DashLeft <= 8.f)
	{
		EndDash(bWall || MoveHit.bBlockingHit);
	}
}

void UCBAbilityComponent::EndDash(bool bHitWall)
{
	if (!bDashing && DashLeft <= 0.f) return;
	bDashing = false;
	DashLeft = 0.f;
	ACBCharacter* H = GetHero();
	if (!H) return;

	if (UCharacterMovementComponent* Move = H->GetCharacterMovement())
	{
		Move->GravityScale = DashSavedGravity > 0.f ? DashSavedGravity : 1.f;
		Move->Velocity = DashDir * FMath::Min(420.f, DashSpeed * 0.25f) + FVector(0.f, 0.f, bHitWall ? 80.f : 40.f);
	}

	const FVector End = H->GetActorLocation();
	const bool bShadow = (DashColor.B > DashColor.R + 0.15f) && (DashColor.G > 0.4f);
	const bool bBrutal = DashColor.R > DashColor.G + 0.2f && DashColor.R > DashColor.B + 0.15f;
	if (bShadow)
	{
		ACBVfx::Burst(this, End, ECBVfxKind::Smoke, 160.f, 14);
		ACBVfx::Burst(this, End, ECBVfxKind::Shock, 70.f, 5);
		ACBVfx::Flash(this, End + FVector(0.f, 0.f, 60.f), DashColor, 1600.f, 600.f, 0.18f);
	}
	else if (bBrutal)
	{
		ACBVfx::Burst(this, End, ECBVfxKind::Dust, 150.f, 12);
		ACBVfx::Burst(this, End, ECBVfxKind::Blood, 80.f, 6);
		ACBVfx::Ring(this, End - FVector(0.f, 0.f, 40.f), 200.f, ECBVfxKind::Dust);
	}
	else
	{
		ACBVfx::Burst(this, End, ECBVfxKind::Dust, 140.f, 10);
	}
	if (bHitWall)
	{
		Shake(0.65f);
		H->AddDashCameraKick(4.f, DashDir.Y >= 0.f ? -8.f : 8.f);
	}
}

// ------------------------------------------------------------------ activation

namespace
{
	struct FCBAbilitySfx
	{
		const TCHAR* Start = nullptr;
		const TCHAR* Impact = nullptr;
		float StartPitch = 1.f;
		float ImpactPitch = 1.f;
		float StartVol = 0.75f;
		float ImpactVol = 0.85f;
	};

	/** A11.2 — start/impact cues from existing banks (no new assets required). */
	static FCBAbilitySfx AbilitySfxFor(const FString& Id, ECBAbilityEffect Effect)
	{
		FCBAbilitySfx S;
		S.Start = TEXT("ui/ability");
		if (Id == TEXT("frag") || Id == TEXT("breach_charge") || Id == TEXT("c4") || Id == TEXT("door_charge"))
		{ S.Start = TEXT("weapons/switch"); S.Impact = TEXT("support/explosion"); S.ImpactPitch = 1.f; }
		else if (Id == TEXT("molotov") || Id == TEXT("jerrycan") || Id == TEXT("flamethrower"))
		{ S.Start = TEXT("weapons/switch"); S.Impact = TEXT("support/explosion"); S.ImpactPitch = 1.25f; S.ImpactVol = 0.7f; }
		else if (Id == TEXT("flashbang") || Id == TEXT("flash"))
		{ S.Start = TEXT("weapons/switch"); S.Impact = TEXT("support/explosion"); S.ImpactPitch = 1.55f; S.ImpactVol = 0.55f; }
		else if (Id == TEXT("toxin") || Id == TEXT("acid") || Id == TEXT("poison") || Id.Contains(TEXT("chem")) || Id.Contains(TEXT("gas")))
		{ S.Start = TEXT("weapons/empty"); S.StartPitch = 0.7f; S.Impact = TEXT("support/explosion"); S.ImpactPitch = 0.75f; }
		else if (Id == TEXT("cryo") || Id == TEXT("nitrogen") || Id.Contains(TEXT("frost")) || Id.Contains(TEXT("azot")))
		{ S.Start = TEXT("weapons/switch"); S.StartPitch = 1.4f; S.Impact = TEXT("support/whistle"); S.ImpactPitch = 1.3f; }
		else if (Id == TEXT("taser_gun") || Id == TEXT("tranq_darts") || Id.Contains(TEXT("shock")) || Id.Contains(TEXT("taser")))
		{ S.Start = TEXT("weapons/empty"); S.StartPitch = 1.6f; S.StartVol = 0.9f; S.Impact = TEXT("weapons/empty"); S.ImpactPitch = 1.35f; }
		else if (Id == TEXT("chainsaw"))
		{ S.Start = TEXT("weapons/melee"); S.StartPitch = 0.65f; S.StartVol = 1.f; S.Impact = TEXT("combat/hit_melee"); S.ImpactPitch = 0.7f; }
		else if (Id == TEXT("bulwark") || Id.Contains(TEXT("shield")))
		{ S.Start = TEXT("weapons/switch"); S.StartPitch = 0.55f; S.StartVol = 0.95f; }
		else if (Id == TEXT("gas_mask"))
		{ S.Start = TEXT("weapons/switch"); S.StartPitch = 1.5f; S.StartVol = 0.5f; }
		else if (Id == TEXT("grapple") || Id.Contains(TEXT("dash")) || Id.Contains(TEXT("breach")))
		{ S.Start = TEXT("weapons/switch"); S.StartPitch = 1.2f; }
		else if (Id.Contains(TEXT("drone")) || Id.Contains(TEXT("fpv")) || Id == TEXT("recon"))
		{ S.Start = TEXT("support/heli"); S.StartPitch = 1.45f; S.StartVol = 0.45f; S.Impact = TEXT("support/explosion"); }
		else if (Id.Contains(TEXT("heli")) || Id.Contains(TEXT("huey")))
		{ S.Start = TEXT("support/heli"); S.StartPitch = 0.95f; S.Impact = TEXT("support/heli"); }
		else if (Id.Contains(TEXT("jet")) || Id.Contains(TEXT("air")) || Id.Contains(TEXT("havan")) || Id.Contains(TEXT("strike")))
		{ S.Start = TEXT("support/whistle"); S.Impact = TEXT("support/missile"); }
		else if (Id.Contains(TEXT("turret")) || Id.Contains(TEXT("m2")) || Id.Contains(TEXT("sentry")) || Id.Contains(TEXT("nest")))
		{ S.Start = TEXT("weapons/switch"); S.StartPitch = 0.8f; S.Impact = TEXT("weapons/lmg"); S.ImpactPitch = 0.9f; S.ImpactVol = 0.5f; }
		else if (Id.Contains(TEXT("heal")) || Id.Contains(TEXT("aid")) || Id.Contains(TEXT("field")) || Id.Contains(TEXT("adrenaline")) || Id.Contains(TEXT("valk")))
		{ S.Start = TEXT("ui/levelup"); S.StartPitch = 1.15f; S.StartVol = 0.55f; }
		else if (Id.Contains(TEXT("mine")))
		{ S.Start = TEXT("weapons/switch"); S.StartPitch = 0.9f; S.Impact = TEXT("support/explosion"); S.ImpactPitch = 1.1f; }
		else if (Effect == ECBAbilityEffect::Grenade || Effect == ECBAbilityEffect::Nova)
		{ S.Impact = TEXT("support/explosion"); }
		else if (Effect == ECBAbilityEffect::Heal)
		{ S.Start = TEXT("ui/levelup"); S.StartPitch = 1.1f; }
		else if (Effect == ECBAbilityEffect::Dash)
		{ S.Start = TEXT("weapons/switch"); S.StartPitch = 1.25f; }
		else if (Effect == ECBAbilityEffect::Strike)
		{ S.Start = TEXT("support/whistle"); S.Impact = TEXT("support/missile"); }
		return S;
	}
}

bool UCBAbilityComponent::UseAbility(int32 Slot)
{
	Slot = FMath::Clamp(Slot, 0, 3);
	ACBCharacter* H = GetHero();
	if (!H || H->IsDead()) return false;
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now < ReadyAt[Slot]) return false;

	const FCBAbilityDef D = Scaled(Slot);
	ReadyAt[Slot] = Now + D.Cooldown;
	H->PlayAbilityAnim(D.Anim);
	const FCBAbilitySfx Sfx = AbilitySfxFor(D.Id, D.Effect);
	UCBAudio::Play2D(this, Sfx.Start ? Sfx.Start : TEXT("ui/ability"), Sfx.StartVol, Sfx.StartPitch);
	if (D.Shouts.Num() > 0)
	{
		ShoutText = D.Shouts[FMath::RandRange(0, D.Shouts.Num() - 1)];
		ShoutTime = Now;
	}
	Execute(D, Slot);
	// delayed blasts (grenade) and kinetic novas already play their own boom inside Execute
	if (Sfx.Impact && D.Effect != ECBAbilityEffect::Nova && D.Effect != ECBAbilityEffect::Grenade)
	{
		const FVector At = bHasAimPoint ? AimPoint : H->GetActorLocation();
		UCBAudio::Play(this, Sfx.Impact, At, Sfx.ImpactVol, Sfx.ImpactPitch);
	}
	return true;
}

void UCBAbilityComponent::Execute(const FCBAbilityDef& D, int32 Slot)
{
	ACBCharacter* H = GetHero();
	UWorld* W = GetWorld();
	const float Now = W->GetTimeSeconds();
	const FVector Self = H->GetActorLocation();
	const FVector SelfGround = GroundAt(Self);
	const FVector Aim = bHasAimPoint ? AimPoint : ClampedAim(D.AimRange > 0.f ? D.AimRange : 1600.f);

	// gear that shows up in the hands while the ability runs
	if (D.Id == TEXT("taser_gun") || D.Id == TEXT("tranq_darts")) H->ShowHeldGear(TEXT("sf_taser"), 1.1f, 0, 20.f);
	else if (D.Id == TEXT("flamethrower")) H->ShowHeldGear(TEXT("sf_flamethrower"), D.ZoneDur, 0, 95.f);
	else if (D.Id == TEXT("chainsaw")) H->ShowHeldGear(TEXT("sf_chainsaw"), D.Count * 1.f + 0.3f, 0, 80.f);
	else if (D.Id == TEXT("bulwark")) H->ShowHeldGear(TEXT("sf_riot_shield"), D.Duration, 1, 95.f);
	else if (D.Id == TEXT("gas_mask")) H->ShowHeldGear(TEXT("sf_gas_mask"), 0.9f, 2, 26.f);

	switch (D.Effect)
	{
	case ECBAbilityEffect::Grenade:
	{
		FPendingBlast B;
		B.At = Now + 0.3f + FVector::Dist(Self, Aim) / 2600.f;
		B.Loc = Aim + FVector(0.f, 0.f, 20.f);
		B.Radius = D.Radius; B.Damage = D.Damage; B.Status = D.Status; B.StatusPower = D.StatusPower;
		B.Zone = D.ZoneKind; B.ZoneRadius = D.ZoneRadius; B.ZoneDps = D.ZoneDps; B.ZoneDur = D.ZoneDur;
		B.Color = D.Color; B.Knock = 0.8f; B.Cluster = D.Count;
		Blasts.Add(B);
		{
			const FVector Hand = (H->Camera ? H->Camera->GetComponentLocation() : Self) + H->GetActorRightVector() * 18.f - FVector(0.f, 0.f, 15.f);
			const bool bFlask = D.Status == ECBStatus::Toxin || D.ZoneKind == ECBZoneKind::Fire || D.ZoneKind == ECBZoneKind::Toxin;
			ACBVfx::Projectile(this, Hand, B.Loc, B.At - Now, FMath::Max(120.f, FVector::Dist2D(Self, B.Loc) * 0.28f), bFlask ? ECBProjKind::Flask : ECBProjKind::Grenade);
		}
		PlaceGear(D, SelfGround, GroundAt(B.Loc), B.At);
		break;
	}
	case ECBAbilityEffect::Nova:
		Explode(SelfGround + FVector(0.f, 0.f, 30.f), D.Radius, D.Damage, D.Color, D.Status, D.StatusPower, D.Knock, D.Status != ECBStatus::None);
		if (D.Status == ECBStatus::None)
		{
			// kinetic / slam nova: shock ring of dust, no fireball on top of the hero
			ACBVfx::Ring(this, SelfGround + FVector(0.f, 0.f, 20.f), D.Radius, ECBVfxKind::Dust);
			ACBVfx::Flash(this, SelfGround + FVector(0.f, 0.f, 80.f), D.Color, 2500.f, D.Radius * 3.f, 0.3f);
			UCBAudio::Play(this, TEXT("support/explosion"), SelfGround, 0.7f, 1.3f);
		}
		break;

	case ECBAbilityEffect::Zone:
	{
		// gear-driven areas: the floodlight / wire is the visual, not a frost cloud
		const bool bGear = D.Id == TEXT("floodlight") || D.Id == TEXT("razor_wire") || D.Id == TEXT("suppression");
		const bool bCone = D.Id == TEXT("flamethrower");
		AddZone(D.bZoneAtSelf ? SelfGround : Aim, D.ZoneKind, D.ZoneRadius, D.ZoneDps, D.ZoneDur, D.bZoneFollow, D.Color, !bGear && !bCone);
		if (bCone && Zones.Num() > 0) Zones.Last().bCone = true;
		PlaceGear(D, SelfGround, GroundAt(Aim), Now);
		break;
	}

	case ECBAbilityEffect::Heal:
		H->HealFraction(D.Amount);
		ACBVfx::Burst(this, SelfGround, ECBVfxKind::Heal, FMath::Min(D.Radius, 300.f), 30);
		ACBVfx::Ring(this, SelfGround + FVector(0.f, 0.f, 20.f), FMath::Min(D.Radius, 600.f), ECBVfxKind::Heal);
		ACBVfx::Emitter(this, SelfGround, ECBVfxKind::Heal, 90.f, 1.5f, H);
		if (D.ZoneKind != ECBZoneKind::None) AddZone(SelfGround, D.ZoneKind, D.ZoneRadius, D.ZoneDps, D.ZoneDur, true, D.Color);
		break;

	case ECBAbilityEffect::Buff:
		Buffs.Add({ Now + D.Duration, D.BuffDamage, D.BuffFireRate, D.BuffMove, D.BuffArmor, D.BuffCrit, D.Name, D.Color });
		if (D.Id == TEXT("take_cover"))
		{
			// A14.2: real sandbag wall in front of the squad
			const FVector Fwd = H->GetActorForwardVector().GetSafeNormal2D();
			const FVector Side = Fwd.RotateAngleAxis(90.f, FVector::UpVector);
			const FVector WallAt = SelfGround + Fwd * 140.f;
			for (int32 i = -2; i <= 2; ++i)
			{
				ACBPropActor::Place(W, TEXT("cement_bag"), WallAt + Side * (i * 55.f), Fwd.Rotation().Yaw + 90.f, 90.f, D.Duration + 0.5f, true);
				if (FMath::Abs(i) <= 1)
					ACBPropActor::Place(W, TEXT("cement_bag"), WallAt + Side * (i * 55.f) + FVector(0.f, 0.f, 28.f), Fwd.Rotation().Yaw + 90.f, 90.f, D.Duration + 0.5f, true);
			}
			Explode(SelfGround + FVector(0.f, 0.f, 30.f), 320.f, 0.f, D.Color, ECBStatus::None, 0.f, 2.5f, false);
			ACBVfx::Ring(this, SelfGround + FVector(0.f, 0.f, 20.f), 300.f, ECBVfxKind::Dust);
			GrantInvulnerability(0.5f);
		}
		else if (D.Id == TEXT("blood_lust"))
		{
			ACBVfx::Burst(this, SelfGround + FVector(0.f, 0.f, 50.f), ECBVfxKind::Blood, 120.f, 16);
			ACBVfx::Ring(this, SelfGround + FVector(0.f, 0.f, 10.f), 220.f, ECBVfxKind::Blood);
			Explode(SelfGround + FVector(0.f, 0.f, 20.f), 280.f, D.Damage * 0.15f, D.Color, ECBStatus::Burn, 1.f, 2.f, false);
			Shake(0.4f);
		}
		else if (D.Id == TEXT("hunters_mark"))
		{
			TArray<ACBZombie*> Marked;
			GetZombiesInRadius(SelfGround, 1600.f, Marked);
			for (int32 n = 0; n < 5 && Marked.Num() > 0; ++n)
			{
				int32 BestI = 0;
				float BestD = TNumericLimits<float>::Max();
				for (int32 i = 0; i < Marked.Num(); ++i)
				{
					const float Dist = FVector::DistSquared(Marked[i]->GetActorLocation(), SelfGround);
					if (Dist < BestD) { BestD = Dist; BestI = i; }
				}
				ACBZombie* Z = Marked[BestI];
				Marked.RemoveAtSwap(BestI);
				Z->ApplyStatus(ECBStatus::Chill, 1.2f, D.Duration);
				ACBVfx::Flash(this, Z->GetActorLocation() + FVector(0.f, 0.f, 90.f), D.Color, 900.f, 350.f, 0.35f);
				ACBVfx::Burst(this, Z->GetActorLocation(), ECBVfxKind::Shock, 40.f, 4);
			}
			ACBVfx::Burst(this, SelfGround + FVector(0.f, 0.f, 60.f), ECBVfxKind::Shock, 70.f, 8);
		}
		else if (D.Id == TEXT("adrenaline"))
		{
			ACBPropActor::Place(W, TEXT("medical_box"), SelfGround + H->GetActorForwardVector().GetSafeNormal2D() * 40.f, 0.f, 35.f, 2.5f);
			ACBVfx::Burst(this, SelfGround + FVector(0.f, 0.f, 70.f), ECBVfxKind::Heal, 90.f, 12);
			ACBVfx::Flash(this, SelfGround + FVector(0.f, 0.f, 80.f), D.Color, 1400.f, 500.f, 0.25f);
			if (H) H->HealFraction(0.08f);
		}
		else if (D.Id == TEXT("h_ghost") || D.Name.Contains(TEXT("G\u00F6rmedin")))
		{
			ACBVfx::Burst(this, SelfGround, ECBVfxKind::Smoke, 180.f, 18);
			ACBVfx::Burst(this, SelfGround, ECBVfxKind::Cryo, 100.f, 8);
			GrantInvulnerability(FMath::Min(1.2f, D.Duration * 0.25f));
		}
		else if (D.BuffArmor > 0.f)
		{
			Explode(SelfGround + FVector(0.f, 0.f, 30.f), 380.f, 0.f, D.Color, ECBStatus::None, 0.f, 3.f, false);
			ACBVfx::Ring(this, SelfGround + FVector(0.f, 0.f, 20.f), 380.f, ECBVfxKind::Dust);
			GrantInvulnerability(0.6f);
			UCBAudio::Play2D(this, TEXT("weapons/switch"), 0.8f, 0.6f);
		}
		else
		{
			ECBVfxKind Aura = ECBVfxKind::Holy;
			if (D.Color.B > D.Color.R + 0.12f) Aura = ECBVfxKind::Cryo;
			else if (D.Color.R > D.Color.G + 0.15f) Aura = ECBVfxKind::Shock;
			else if (D.Color.G > D.Color.R + 0.1f && D.Color.G > D.Color.B) Aura = ECBVfxKind::Heal;
			ACBVfx::Burst(this, SelfGround + FVector(0.f, 0.f, 60.f), Aura == ECBVfxKind::Holy ? ECBVfxKind::Dust : Aura, 50.f, 6);
			if (Aura == ECBVfxKind::Cryo) ACBVfx::Burst(this, SelfGround, ECBVfxKind::Smoke, 100.f, 10);
		}
		if (D.BuffNova > 0.f) Explode(SelfGround + FVector(0.f, 0.f, 30.f), D.BuffNova, 0.f, D.Color, ECBStatus::None, 0.f, 3.f);
		break;

	case ECBAbilityEffect::Dash:
		if (D.Id == TEXT("grapple") && H->Camera)
		{
			// hook flies out on a rope: dark line from the hand to the anchor point, metal clank where it bites
			const FVector Hand = H->Camera->GetComponentLocation() + H->Camera->GetRightVector() * 15.f - FVector(0.f, 0.f, 18.f);
			FHitResult RopeHit;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(CBGrapple), false, H);
			FVector Anchor = Hand + H->Camera->GetForwardVector() * FMath::Max(D.Range, 600.f);
			if (W->LineTraceSingleByChannel(RopeHit, Hand, Anchor, ECC_Visibility, Q)) Anchor = RopeHit.ImpactPoint;
			ACBFx::SpawnBeam(W, Hand, Anchor, 0.45f, FLinearColor(0.08f, 0.07f, 0.05f), 0.55f, 0.f);
			ACBVfx::Burst(this, Anchor, ECBVfxKind::Dust, 25.f, 4);
			UCBAudio::Play(this, TEXT("weapons/switch"), Anchor, 0.8f, 0.6f);
		}
		DoDash(D.Range, D.Damage, D.Invuln, D.Color);
		break;

	case ECBAbilityEffect::Turret:
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FVector At = (FVector::Dist2D(Aim, Self) > 900.f ? SelfGround + (Aim - SelfGround).GetSafeNormal2D() * 400.f : Aim);
		const ECBTurretStyle Style = D.Id == TEXT("m2_nest") ? ECBTurretStyle::HMG
			: D.Id == TEXT("shock_trap") ? ECBTurretStyle::ShockTrap
			: D.Id == TEXT("recon_drone") ? ECBTurretStyle::Drone : ECBTurretStyle::Sentry;
		const FVector SpawnAt = GroundAt(At);
		const float Yaw = (SpawnAt - SelfGround).Rotation().Yaw;
		if (ACBTurret* T = W->SpawnActor<ACBTurret>(ACBTurret::StaticClass(), SpawnAt, FRotator(0.f, Yaw, 0.f), P))
		{
			T->Init(H, D.Damage * GetDamageMult(), D.Rate, D.Range, D.Chain, D.Duration, D.Color, false, 0.f, Style);
		}
		break;
	}
	case ECBAbilityEffect::Chain:
	{
		TArray<ACBZombie*> Hit;
		ACBZombie* Cur = NearestZombie(Aim, D.Range, Hit);
		if (!Cur) Cur = NearestZombie(Self, D.Range, Hit);
		FVector From = H->Camera ? H->Camera->GetComponentLocation() - FVector(0.f, 0.f, 20.f) : Self;
		for (int32 i = 0; i < D.Count && Cur; ++i)
		{
			const FVector To = Cur->GetActorLocation() + FVector(0.f, 0.f, 30.f);
			ACBVfx::Lightning(this, From, To, D.Color, i == 0 ? 4.f : 3.f);
			ACBVfx::Burst(this, To, ECBVfxKind::Shock, 60.f, 6);
			DamageZombie(Cur, D.Damage, D.Status != ECBStatus::None ? D.Status : ECBStatus::Chill, 1.5f);
			Hit.Add(Cur);
			From = To;
			Cur = NearestZombie(To, D.Range * 0.6f, Hit);
		}
		break;
	}
	case ECBAbilityEffect::Strike:
	{
		FVector Dir = Aim - Self;
		Dir.Z = 0.f;
		if (Dir.SizeSquared() < 1.f) Dir = H->GetActorForwardVector();
		Dir = Dir.GetSafeNormal2D();
		const FVector StartAt = Self + Dir * 300.f;
		UCBAudio::Play(this, TEXT("support/whistle"), StartAt, 0.8f);
		if (D.Id == TEXT("h_sahin"))
		{
			// AH-64 gun run along the aim line, just over the rooftops
			const FVector A0 = SelfGround - Dir * 4500.f + FVector(0.f, 0.f, 2800.f);
			const FVector A1 = SelfGround + Dir * (D.Count * D.Spacing + 5000.f) + FVector(0.f, 0.f, 3000.f);
			const float Pass = D.Delay + D.Count * 0.12f + 2.5f;
			if (ACBPropActor* Heli = ACBPropActor::Place(W, TEXT("sf_apache"), A0, 0.f, -1550.f, Pass + 0.1f))
			{
				Heli->FlyYawOffset = CBProps::NoseYaw(TEXT("sf_apache"));
				Heli->FlyTo(A0, A1, Pass, 10.f);
				Heli->AddGlow(FVector(0.f, 0.f, -150.f), 300.f, 1200.f, FLinearColor(1.f, 0.3f, 0.2f));
			}
			UCBAudio::Play(this, TEXT("support/heli"), SelfGround, 1.f);
		}
		for (int32 i = 0; i < D.Count; ++i)
		{
			const FVector L = GroundAt(StartAt + Dir * (i * D.Spacing) + FVector(FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(-60.f, 60.f), 0.f));
			FPendingBlast B;
			B.At = Now + D.Delay + i * 0.12f;
			B.Loc = L + FVector(0.f, 0.f, 20.f);
			B.Radius = D.Radius; B.Damage = D.Damage; B.Status = D.Status; B.StatusPower = D.StatusPower;
			B.Zone = D.ZoneKind; B.ZoneRadius = D.ZoneRadius; B.ZoneDps = D.ZoneDps; B.ZoneDur = D.ZoneDur;
			B.Color = D.Color; B.Knock = 1.5f; B.Cluster = 0;
			Blasts.Add(B);
			if (D.Id == TEXT("chem_mines"))
				ACBPropActor::Place(W, TEXT("can_rusted"), L, FMath::FRandRange(0.f, 360.f), 22.f, B.At - Now + 0.05f);
			else if (i == 0)
			{
				// signal smoke on the target + a red flare light so the team sees where it lands
				ACBVfx::Emitter(this, L, ECBVfxKind::Smoke, 80.f, FMath::Max(1.f, B.At - Now));
				ACBVfx::Flash(this, L + FVector(0.f, 0.f, 30.f), FLinearColor(1.f, 0.08f, 0.04f), 1800.f, 500.f, FMath::Max(0.5f, B.At - Now));
			}
			// missile / bomb streaking in from the sky behind the hero
			const FVector Sky = L - Dir * 2200.f + FVector(FMath::FRandRange(-300.f, 300.f), FMath::FRandRange(-300.f, 300.f), 3000.f);
			if (D.Id == TEXT("fpv_drones"))
			{
				// a real FPV quad diving onto the target, not a missile
				const FVector From = L - Dir * 1600.f + FVector(FMath::FRandRange(-400.f, 400.f), FMath::FRandRange(-400.f, 400.f), 900.f);
				if (ACBPropActor* Q = ACBPropActor::Place(W, TEXT("sf_fpv_drone"), From, 0.f, -35.f, FMath::Max(0.2f, B.At - Now) + 0.05f))
					Q->FlyTo(From, B.Loc, FMath::Max(0.2f, B.At - Now), 25.f);
				else ACBVfx::Projectile(this, Sky, B.Loc, FMath::Max(0.2f, B.At - Now), 0.f, ECBProjKind::Missile);
			}
			else if (D.Id == TEXT("h_sahin"))
			{
				// door gunner: tracers from the helicopter's flight line
				ACBVfx::Projectile(this, L - Dir * 600.f + FVector(0.f, 0.f, 1400.f), B.Loc, FMath::Max(0.2f, B.At - Now), 0.f, ECBProjKind::Bolt);
			}
			else ACBVfx::Projectile(this, Sky, B.Loc, FMath::Max(0.2f, B.At - Now), 0.f, ECBProjKind::Missile);
		}
		break;
	}
	case ECBAbilityEffect::Nuke:
	{
		FPendingBlast B;
		B.At = Now + D.Delay;
		B.Loc = Aim + FVector(0.f, 0.f, 30.f);
		B.Radius = D.Radius; B.Damage = D.Damage; B.Status = ECBStatus::Burn; B.StatusPower = 3.f;
		B.Zone = ECBZoneKind::Fire; B.ZoneRadius = D.Radius * 0.6f; B.ZoneDps = 6.f * 12.f; B.ZoneDur = 6.f;
		B.Color = D.Color; B.Knock = 5.f; B.Cluster = 0;
		Blasts.Add(B);
		ACBFx::Spawn(W, ECBFxShape::Disc, Aim + FVector(0.f, 0.f, 6.f), D.Radius, D.Radius * 0.2f, 2.f, FLinearColor(1.f, 0.05f, 0.02f), D.Delay);
		ACBVfx::Projectile(this, Aim + FVector(-1500.f, 600.f, 6000.f), B.Loc, D.Delay, 0.f, ECBProjKind::Missile);
		UCBAudio::Play(this, TEXT("support/missile"), Aim, 1.f);
		break;
	}
	case ECBAbilityEffect::Angels:
	{
		H->HealFraction(D.Amount);
		for (int32 i = 0; i < D.Count; ++i)
		{
			FActorSpawnParameters P;
			P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (ACBTurret* T = W->SpawnActor<ACBTurret>(ACBTurret::StaticClass(), Self + FVector(0.f, 0.f, 120.f), FRotator::ZeroRotator, P))
			{
				T->Init(H, D.Damage * GetDamageMult(), 0.3f, 1400.f, 0, D.Duration, D.Color, true, 360.f * i / FMath::Max(1, D.Count));
			}
		}
		ACBVfx::Burst(this, SelfGround, ECBVfxKind::Holy, 250.f, 40);
		ACBVfx::Ring(this, SelfGround + FVector(0.f, 0.f, 20.f), 500.f, ECBVfxKind::Heal);
		ACBVfx::Flash(this, SelfGround + FVector(0.f, 0.f, 200.f), FLinearColor(1.f, 0.9f, 0.6f), 4000.f, 1500.f, 0.8f);
		break;
	}
	case ECBAbilityEffect::Bastion:
	case ECBAbilityEffect::Beam:
	case ECBAbilityEffect::Rampage:
	case ECBAbilityEffect::Reaper:
	case ECBAbilityEffect::Vortex:
	case ECBAbilityEffect::Storm:
	{
		if (D.Effect == ECBAbilityEffect::Bastion)
		{
			BastionEnd = Now + D.Duration;
			BastionArmor = D.BuffArmor;
			BastionLoc = SelfGround;
			BastionRadius = D.Radius;
		}
		FChannel C;
		C.Effect = D.Effect;
		C.Def = D;
		C.Start = Now;
		C.NextTick = Now;
		C.Remaining = D.Count;
		C.Loc = (D.Effect == ECBAbilityEffect::Vortex && !D.bZoneAtSelf) ? Aim : SelfGround;
		if (D.Effect == ECBAbilityEffect::Beam) C.Loc = Aim;
		switch (D.Effect)
		{
		// A24.5: a rampage is a real run now - one second per Count (chainsaw 6 s), untouchable the whole way
		case ECBAbilityEffect::Rampage: C.End = Now + D.Count * 1.f; InvulnUntil = FMath::Max(InvulnUntil, C.End + 0.4f); break;
		case ECBAbilityEffect::Reaper:  C.End = Now + D.Count * D.Delay + 0.3f; InvulnUntil = FMath::Max(InvulnUntil, C.End); break;
		default: C.End = Now + D.Duration; break;
		}
		if (D.Effect == ECBAbilityEffect::Bastion)
			PlaceGear(D, SelfGround, Aim, Now);
		else if (D.Effect == ECBAbilityEffect::Beam)
		{
			C.Fx = ACBFx::Spawn(W, ECBFxShape::Pillar, Aim + FVector(0.f, 0.f, 1500.f), D.Radius * 0.55f, D.Radius * 0.55f, 3000.f, D.Color, D.Duration, 700.f);
			ACBVfx::Flash(this, Aim + FVector(0.f, 0.f, 40.f), D.Color, 5000.f, 1200.f, 0.45f);
			ACBVfx::Burst(this, Aim, ECBVfxKind::Fire, D.Radius * 0.8f, 16);
			ACBVfx::Burst(this, Aim, ECBVfxKind::Smoke, D.Radius * 0.6f, 8);
			ACBVfx::Ring(this, Aim, D.Radius * 1.2f, ECBVfxKind::Dust);
		}
		else if (D.Effect == ECBAbilityEffect::Vortex)
		{
			// bloody bait on the ground: blood pool + mist, zombies crowd it
			ACBVfx::BloodSplat(this, C.Loc + FVector(0.f, 0.f, 5.f), FVector::UpVector, 120.f, D.Duration + 10.f);
			ACBVfx::Emitter(this, C.Loc, ECBVfxKind::Blood, 60.f, D.Duration);
			PlaceGear(D, SelfGround, C.Loc, Now);
		}
		Channels.Add(C);
		break;
	}
	}
}

// ------------------------------------------------------------------ tick

void UCBAbilityComponent::TickChannel(FChannel& C, float Now, float Dt)
{
	const FCBAbilityDef& D = C.Def;
	ACBCharacter* H = GetHero();
	UWorld* W = GetWorld();

	switch (C.Effect)
	{
	case ECBAbilityEffect::Beam:
	{
		const FVector Target = ClampedAim(2200.f);
		C.Loc = FMath::VInterpConstantTo(C.Loc, Target, Dt, D.Speed);
		if (ACBFx* Fx = C.Fx.Get()) Fx->SetActorLocation(C.Loc + FVector(0.f, 0.f, 1500.f));
		if (Now >= C.NextTick)
		{
			C.NextTick = Now + 0.2f;
			TArray<ACBZombie*> Hit;
			GetZombiesInRadius(C.Loc, D.Radius, Hit);
			for (ACBZombie* Z : Hit) DamageZombie(Z, D.Damage * 0.2f, ECBStatus::Burn, 2.f);
			ACBVfx::Burst(this, C.Loc, ECBVfxKind::Fire, D.Radius * 0.7f, 12);
			ACBVfx::Burst(this, C.Loc, ECBVfxKind::Smoke, D.Radius * 0.55f, 6);
			ACBVfx::Flash(this, C.Loc + FVector(0.f, 0.f, 30.f), D.Color, 2200.f, 800.f, 0.12f);
			Shake(0.18f);
		}
		break;
	}
	case ECBAbilityEffect::Rampage:
		// A24.5: no more short teleport-like dashes - the operator RUNS at the nearest zombie, the view turns onto
		// it on its own, and everything in front gets cut while he ploughs through (invulnerable, see Execute)
		if (H && Now < C.End)
		{
			const FVector Pos = H->GetActorLocation();
			TArray<ACBZombie*> NoneEx;
			ACBZombie* Prey = NearestZombie(Pos, 1800.f, NoneEx);
			FVector RunDir = H->Camera ? H->Camera->GetForwardVector() : H->GetActorForwardVector();
			float PreyDist = 99999.f;
			if (Prey)
			{
				RunDir = Prey->GetActorLocation() - Pos;
				PreyDist = RunDir.Size2D();
			}
			RunDir.Z = 0.f;
			RunDir = RunDir.GetSafeNormal();
			if (!RunDir.IsNearlyZero())
			{
				if (AController* Ctrl = H->GetController())
				{
					FRotator CR = Ctrl->GetControlRotation();
					CR.Yaw = FMath::FixedTurn(CR.Yaw, RunDir.Rotation().Yaw, 600.f * Dt);
					CR.Pitch = FMath::FInterpTo(FRotator::NormalizeAxis(CR.Pitch), -6.f, Dt, 6.f);
					Ctrl->SetControlRotation(CR);
				}
				if (UCharacterMovementComponent* Move = H->GetCharacterMovement())
				{
					const float RunSpeed = FMath::Clamp(D.Range * 1.45f, 700.f, 1250.f);
					// slow to a grinding walk once the blade is in the target, keep charging otherwise
					const float Want = PreyDist < 120.f ? 140.f : RunSpeed;
					Move->Velocity.X = RunDir.X * Want;
					Move->Velocity.Y = RunDir.Y * Want;
				}
			}
			if (FMath::FRand() < 0.4f) ACBVfx::Burst(this, GroundAt(Pos) + FVector(0.f, 0.f, 10.f), ECBVfxKind::Dust, 50.f, 2);
			if (Now >= C.NextTick)
			{
				C.NextTick = Now + 0.2f;
				const FVector Fwd = H->GetActorForwardVector().GetSafeNormal2D();
				TArray<ACBZombie*> Near;
				GetZombiesInRadius(Pos, 210.f, Near);
				bool bCut = false;
				for (ACBZombie* Z : Near)
				{
					const FVector To = (Z->GetActorLocation() - Pos).GetSafeNormal2D();
					if (FVector::DotProduct(To, Fwd) < -0.2f && FVector::Dist2D(Z->GetActorLocation(), Pos) > 110.f) continue;
					DamageZombie(Z, D.Damage * 0.32f);
					if (!Z->IsDead() && !Z->IsHeavy()) Z->LaunchCharacter(To * 260.f + FVector(0.f, 0.f, 90.f), true, false);
					ACBVfx::Burst(this, Z->GetActorLocation() + FVector(0.f, 0.f, 30.f), ECBVfxKind::Blood, 70.f, 8);
					bCut = true;
				}
				if (bCut)
				{
					Shake(0.22f);
					UCBAudio::Play(this, TEXT("combat/hit_melee"), Pos, 0.7f, FMath::FRandRange(0.6f, 0.8f));
				}
			}
		}
		if (H && C.Remaining > 0 && Now >= C.End - 0.12f)
		{
			// finisher where the run ended
			C.Remaining = 0;
			const FVector Fin = GroundAt(H->GetActorLocation()) + FVector(0.f, 0.f, 30.f);
			Explode(Fin, 450.f, D.Damage, D.Color, ECBStatus::None, 0.f, 3.f);
			ACBVfx::Burst(this, Fin, ECBVfxKind::Dust, 220.f, 20);
			ACBVfx::Ring(this, Fin, 420.f, ECBVfxKind::Dust);
		}
		break;

	case ECBAbilityEffect::Reaper:
		if (C.Remaining > 0 && Now >= C.NextTick && H)
		{
			C.NextTick = Now + D.Delay;
			--C.Remaining;
			TArray<ACBZombie*> None;
			if (ACBZombie* Z = NearestZombie(H->GetActorLocation(), D.Range, None))
			{
				const FVector From = H->GetActorLocation();
				const FVector Behind = Z->GetActorLocation() + (Z->GetActorLocation() - From).GetSafeNormal2D() * 110.f;
				H->SetActorLocation(FVector(Behind.X, Behind.Y, FMath::Max(Behind.Z, From.Z)), true, nullptr, ETeleportType::TeleportPhysics);
				ACBFx::SpawnBeam(W, From, H->GetActorLocation(), 4.f, D.Color * 0.6f, 0.2f, 120.f);
				ACBVfx::Burst(this, Z->GetActorLocation(), ECBVfxKind::Blood, 60.f, 6);
				DamageZombie(Z, D.Damage);
				Shake(0.25f);
			}
		}
		break;

	case ECBAbilityEffect::Bastion:
		if (Now >= C.NextTick)
		{
			C.NextTick = Now + 0.25f;
			TArray<ACBZombie*> Hit;
			GetZombiesInRadius(C.Loc, D.Radius, Hit);
			for (ACBZombie* Z : Hit)
			{
				// the wall holds: zombies climbing in are shoved back out (team inside fires over it)
				DamageZombie(Z, D.Damage * 0.15f, ECBStatus::None, 0.f);
				Z->ApplyKnock((Z->GetActorLocation() - C.Loc).GetSafeNormal2D() * 700.f + FVector(0.f, 0.f, 80.f));
				Z->Stagger(0.4f);
				ACBVfx::Burst(this, Z->GetActorLocation(), ECBVfxKind::Dust, 40.f, 4);
			}
			// standing inside the bastion patches you up
			if (H && FVector::Dist2D(H->GetActorLocation(), C.Loc) <= D.Radius) H->HealFraction(0.006f);
		}
		break;

	case ECBAbilityEffect::Vortex:
	{
		if (D.bZoneAtSelf && H) C.Loc = GroundAt(H->GetActorLocation());
		TArray<ACBZombie*> Hit;
		GetZombiesInRadius(C.Loc, D.Radius, Hit);
		for (ACBZombie* Z : Hit)
		{
			FVector ToC = C.Loc - Z->GetActorLocation();
			ToC.Z = 0.f;
			if (ToC.Size() > 80.f) Z->ApplyPull(ToC.GetSafeNormal() * D.Pull);
		}
		if (Now >= C.NextTick)
		{
			C.NextTick = Now + 0.25f;
			for (ACBZombie* Z : Hit) DamageZombie(Z, D.Damage * 0.25f, ECBStatus::Toxin, 1.5f);
			ACBVfx::Burst(this, C.Loc, ECBVfxKind::Toxic, D.Radius * 0.7f, 6);
		}
		break;
	}
	case ECBAbilityEffect::Storm:
		if (Now >= C.NextTick && H)
		{
			C.NextTick = Now + 1.f / FMath::Max(0.5f, D.Rate);
			TArray<ACBZombie*> Hit;
			GetZombiesInRadius(H->GetActorLocation(), D.Radius, Hit);
			if (Hit.Num() > 0)
			{
				ACBZombie* Z = Hit[FMath::RandRange(0, Hit.Num() - 1)];
				const FVector P = Z->GetActorLocation();
				ACBVfx::Lightning(this, P + FVector(FMath::FRandRange(-200.f, 200.f), FMath::FRandRange(-200.f, 200.f), 1600.f), P, D.Color, 6.f);
				ACBVfx::Burst(this, P, ECBVfxKind::Shock, 160.f, 14);
				ACBVfx::Ring(this, GroundAt(P) + FVector(0.f, 0.f, 15.f), 200.f, ECBVfxKind::Dust);
				UCBAudio::Play(this, TEXT("support/explosion"), P, 0.5f, 1.6f);
				Explode(P, 160.f, D.Damage, D.Color, ECBStatus::Chill, 1.f, 0.5f, false);
			}
		}
		break;

	default:
		break;
	}
}

void UCBAbilityComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const float Now = GetWorld()->GetTimeSeconds();

	TickDash(DeltaTime);
	Buffs.RemoveAll([Now](const FTimedBuff& B) { return Now >= B.End; });
	UpdateAimPreview();

	// pending explosions (grenades, strikes, nukes)
	for (int32 i = Blasts.Num() - 1; i >= 0; --i)
	{
		if (Now < Blasts[i].At) continue;
		const FPendingBlast B = Blasts[i];
		Blasts.RemoveAtSwap(i);
		Explode(B.Loc, B.Radius, B.Damage, B.Color, B.Status, B.StatusPower, B.Knock);
		if (B.Radius >= 340.f && B.Damage >= 150.f && (B.Status == ECBStatus::None || B.Status == ECBStatus::Burn)) CBCollapse::Blast(GetWorld(), B.Loc, B.Radius); // A39
		if (B.Zone != ECBZoneKind::None) AddZone(GroundAt(B.Loc), B.Zone, B.ZoneRadius, B.ZoneDps, B.ZoneDur, false, B.Color);
		for (int32 k = 0; k < B.Cluster; ++k)
		{
			FPendingBlast Sub = B;
			Sub.At = Now + 0.25f + k * 0.08f;
			Sub.Loc = GroundAt(B.Loc + FVector(FMath::FRandRange(-260.f, 260.f), FMath::FRandRange(-260.f, 260.f), 0.f)) + FVector(0.f, 0.f, 20.f);
			Sub.Radius = B.Radius * 0.8f;
			Sub.Cluster = 0;
			Sub.Zone = ECBZoneKind::None;
			Blasts.Add(Sub);
		}
	}

	// damage / heal zones
	ACBCharacter* H = GetHero();
	for (int32 i = Zones.Num() - 1; i >= 0; --i)
	{
		FActiveZone& Z = Zones[i];
		if (Now >= Z.End)
		{
			Zones.RemoveAtSwap(i);
			continue;
		}
		if (Z.bFollow && H) Z.Loc = GroundAt(H->GetActorLocation());
		if (Z.bCone && H)
		{
			// flamethrower: a jet in front of the nozzle, not a ring around the hero
			const FVector ConeFwd = (H->Camera ? H->Camera->GetForwardVector() : H->GetActorForwardVector()).GetSafeNormal2D();
			const FVector Nozzle = H->GetActorLocation() + ConeFwd * 60.f;
			if (Now >= Z.NextTick)
			{
				Z.NextTick = Now + 0.12f;
				for (int32 k = 1; k <= 4; ++k)
					ACBVfx::Burst(this, Nozzle + ConeFwd * (Z.Radius * 0.22f * k) + FVector(0.f, 0.f, 10.f * k), ECBVfxKind::Fire, 25.f + 18.f * k, 3);
				ACBVfx::Flash(this, Nozzle + ConeFwd * Z.Radius * 0.4f, FLinearColor(1.f, 0.5f, 0.15f), 2500.f, 900.f, 0.15f);
				TArray<ACBZombie*> Burnt;
				GetZombiesInRadius(Nozzle + ConeFwd * Z.Radius * 0.5f, Z.Radius * 0.6f, Burnt);
				for (ACBZombie* Zm : Burnt)
				{
					const FVector To = (Zm->GetActorLocation() - Nozzle).GetSafeNormal2D();
					if (FVector::DotProduct(To, ConeFwd) > 0.55f) DamageZombie(Zm, Z.Dps * 0.12f, ECBStatus::Burn, 1.5f);
				}
				if (FMath::FRand() < 0.4f) ACBVfx::Scorch(this, GroundAt(Nozzle + ConeFwd * Z.Radius * FMath::FRandRange(0.3f, 0.9f)), 60.f, 12.f);
			}
			continue;
		}
		if (Now < Z.NextTick) continue;
		Z.NextTick = Now + 0.25f;

		if (Z.bHeal)
		{
			if (H && FVector::Dist2D(H->GetActorLocation(), Z.Loc) <= Z.Radius) H->HealFraction(0.01f);
			continue;
		}
		const ECBStatus St = Z.Kind == ECBZoneKind::Fire ? ECBStatus::Burn : Z.Kind == ECBZoneKind::Toxin ? ECBStatus::Toxin : ECBStatus::Chill;
		TArray<ACBZombie*> Hit;
		GetZombiesInRadius(Z.Loc, Z.Radius, Hit);
		for (ACBZombie* Zm : Hit) DamageZombie(Zm, Z.Dps * 0.25f, St, (Z.Kind == ECBZoneKind::Cryo || Z.Kind == ECBZoneKind::Smoke) ? 3.f : 1.5f);
	}

	for (int32 i = Channels.Num() - 1; i >= 0; --i)
	{
		if (Now >= Channels[i].End)
		{
			Channels.RemoveAtSwap(i);
			continue;
		}
		TickChannel(Channels[i], Now, DeltaTime);
	}
}
