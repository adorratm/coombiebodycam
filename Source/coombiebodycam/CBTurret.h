// COOMBIE BODYCAM - deployable turret / tesla coil / healing drone
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CBTurret.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class ACBZombie;

UCLASS()
class COOMBIEBODYCAM_API ACBTurret : public AActor
{
	GENERATED_BODY()

public:
	ACBTurret();
	virtual void Tick(float DeltaSeconds) override;

	/** Damage per shot, seconds between shots, range in cm, extra chain jumps. */
	void Init(AActor* InOwnerPawn, float InDamage, float InInterval, float InRange, int32 InChain, float InLifetime, const FLinearColor& InColor, bool bInDrone, float InOrbitAngle);

	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Base;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Head;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> Glow;

private:
	ACBZombie* FindTarget(const FVector& From, float MaxRange, const TArray<ACBZombie*>& Exclude) const;

	TWeakObjectPtr<AActor> OwnerPawn;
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
