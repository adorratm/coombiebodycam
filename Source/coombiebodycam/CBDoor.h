// COOMBIE BODYCAM - hinged building door (A15.3/15.4): F open/close, HP, zombie break, nav block when shut.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CBDoor.generated.h"

class UStaticMeshComponent;
class UBoxComponent;

UCLASS()
class COOMBIEBODYCAM_API ACBDoor : public AActor
{
	GENERATED_BODY()

public:
	ACBDoor();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	static ACBDoor* SpawnAt(UWorld* World, const FVector& HingeWorld, float FaceYawDeg, float WidthCm = 130.f, float HeightCm = 230.f, bool bStartLocked = false);

	bool CanUse(const class ACBCharacter* By) const;
	FString GetPrompt() const;
	float GetHoldTime() const { return bBroken ? 0.f : 0.35f; }
	void Use(ACBCharacter* By);

	bool IsOpen() const { return bOpen || bBroken; }
	bool IsBroken() const { return bBroken; }
	bool BlocksPassage() const { return !bOpen && !bBroken; }

	UFUNCTION(BlueprintCallable, Category = "CB|Door")
	void Configure(float WidthCm, float HeightCm, bool bLockedIn);

private:
	void ApplyCollisionForState();
	void PlayDoorSound(bool bOpening);

	UPROPERTY() TObjectPtr<USceneComponent> Hinge;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Leaf;
	UPROPERTY() TObjectPtr<UBoxComponent> InteractBox;

	bool bOpen = false;
	bool bBroken = false;
	UPROPERTY() bool bLocked = false;
	float Health = 120.f;
	float MaxHealth = 120.f;
	float TargetYaw = 0.f;
	float CurrentYaw = 0.f;
	float SlamShake = 0.f;
	UPROPERTY() float Width = 130.f;
	UPROPERTY() float Height = 230.f;
};
