// COOMBIE BODYCAM - loot on the ground (web arena.ts gems + items): XP samples, ammo, medkits, scrap credits.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CBPickup.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;

UENUM()
enum class ECBPickupKind : uint8 { Xp, Ammo, Medkit, Scrap, Armor };

UCLASS()
class COOMBIEBODYCAM_API ACBPickup : public AActor
{
	GENERATED_BODY()

public:
	ACBPickup();
	virtual void Tick(float DeltaSeconds) override;

	static ACBPickup* Drop(UWorld* World, const FVector& At, ECBPickupKind Kind, int32 Value);
	/** pulls every sample on the map to the player (magnet item) */
	static void MagnetAll(UWorld* World, float Seconds);

	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Cap;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> Glow;

	ECBPickupKind Kind = ECBPickupKind::Xp;
	int32 Value = 1;

private:
	void Setup();
	void Collect(class ACBCharacter* By);
	float Life = 30.f;
	float Age = 0.f;
	float BaseZ = 0.f;
	FVector Toss = FVector::ZeroVector;
	bool bLanded = false;
	static float MagnetUntil;
};
