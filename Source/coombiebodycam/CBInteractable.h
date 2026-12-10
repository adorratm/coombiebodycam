// COOMBIE BODYCAM - things on the map you hold F on: supply crates, ammo caches, med cabinets, weapon crates,
// a generator that lights the block (and draws the horde), and a radio mast that re-arms the support call.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CBInteractable.generated.h"

class ACBCharacter;
class UStaticMeshComponent;
class UStaticMesh;
class UPointLightComponent;

UENUM()
enum class ECBInteractKind : uint8 { Crate, Ammo, Medic, Weapon, Generator, Radio };

UCLASS()
class COOMBIEBODYCAM_API ACBInteractable : public AActor
{
	GENERATED_BODY()

public:
	ACBInteractable();
	virtual void Tick(float DeltaSeconds) override;

	static ACBInteractable* SpawnAt(UWorld* World, ECBInteractKind Kind, const FVector& Ground, float Yaw);

	bool CanUse(const ACBCharacter* By) const;
	FString GetPrompt() const;
	float GetHoldTime() const;
	void Use(ACBCharacter* By);
	ECBInteractKind GetKind() const { return Kind; }

private:
	void Build();
	/** real Poly Haven prop fitted to SizeCm (largest side), base at Loc.Z; null if not imported */
	UStaticMeshComponent* Real(const TCHAR* Name, const FVector& Loc, float Yaw, float SizeCm, bool bCollide = true);
	UStaticMeshComponent* Part(UStaticMesh* M, const FVector& Loc, const FRotator& Rot, const FVector& ScaleM, const FLinearColor& Color, bool bCollide = true);

	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Lid;
	UPROPERTY() TObjectPtr<UPointLightComponent> Glow;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lamps;

	ECBInteractKind Kind = ECBInteractKind::Crate;
	bool bSpent = false;
	float ReadyAt = 0.f;
	float LidAlpha = 0.f;
	float RunUntil = 0.f;
	float NextNoise = 0.f;
};
