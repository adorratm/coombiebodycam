// COOMBIE BODYCAM - placed / flying gear that shoots on its own: sentry gun, manned-look M2 nest, taser trap,
// recon quadcopter, escort drones. Built from real-proportioned parts (tripod, receiver, barrel, ammo can) +
// Poly Haven props; no glowing primitives.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CBTurret.generated.h"

class UStaticMeshComponent;
class USceneComponent;
class UPointLightComponent;
class UStaticMesh;
class ACBZombie;

UENUM()
enum class ECBTurretStyle : uint8 { Sentry, HMG, ShockTrap, Drone, Escort };

UCLASS()
class COOMBIEBODYCAM_API ACBTurret : public AActor
{
	GENERATED_BODY()

public:
	ACBTurret();
	virtual void Tick(float DeltaSeconds) override;

	/** Damage per shot, seconds between shots, range in cm, extra chain jumps. bInDrone keeps the old orbiting escort. */
	void Init(AActor* InOwnerPawn, float InDamage, float InInterval, float InRange, int32 InChain, float InLifetime, const FLinearColor& InColor, bool bInDrone, float InOrbitAngle,
		ECBTurretStyle InStyle = ECBTurretStyle::Sentry);

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	/** yaw-rotating part (gun cradle / drone body) */
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Head;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> Glow;

private:
	ACBZombie* FindTarget(const FVector& From, float MaxRange, const TArray<ACBZombie*>& Exclude) const;
	UStaticMeshComponent* Part(USceneComponent* Parent, UStaticMesh* M, const FVector& Loc, const FRotator& Rot, const FVector& SizeCm, const FLinearColor& Col, float Metal, float Rough);
	void Build();

	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Rotors;
	TWeakObjectPtr<AActor> OwnerPawn;
	ECBTurretStyle Style = ECBTurretStyle::Sentry;
	FVector MuzzleLocal = FVector(60.f, 0.f, 0.f);
	FVector HoverAt = FVector::ZeroVector;
	float Damage = 15.f;
	float Interval = 0.2f;
	float Range = 1500.f;
	int32 Chain = 0;
	float Lifetime = 10.f;
	float Age = 0.f;
	float NextShot = 0.f;
	FLinearColor Color = FLinearColor::White;
	bool bDrone = false;
	float OrbitAngle = 0.f;
};
