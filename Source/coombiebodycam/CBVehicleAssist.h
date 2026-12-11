// COOMBIE BODYCAM - A16: character vehicle assist (arrive → work → leave). Passiveive flybys + active B hooks.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CBTypes.h"
#include "CBVehicleAssist.generated.h"

class ACBCharacter;
class ACBZombie;
class UStaticMeshComponent;

UENUM()
enum class ECBVehicleAssistKind : uint8
{
	PatrolHeli,   // Warden
	RoadRam,      // Ironclad MRAP pass
	Technical,    // Reis pickup
	Harvester,    // Kasap
	Minibus,      // Breaker dolmuş
	ArmedDrone,   // Şahin / Ghost
	BucketTruck,  // Spark
	SprayTruck,   // Tox
	Ambulance,    // Cadı
	FireTruck,    // Havoc
	MedHeli,      // Valkyrie
	Count
};

UENUM()
enum class ECBVehiclePhase : uint8 { Approach, Work, Leave, Done };

UCLASS()
class COOMBIEBODYCAM_API ACBVehicleAssist : public AActor
{
	GENERATED_BODY()

public:
	ACBVehicleAssist();
	virtual void Tick(float DeltaSeconds) override;

	/** Spawn a pass near Caller. bActive=true = B-key big help; false = quieter passive. */
	static ACBVehicleAssist* SpawnFor(ACBCharacter* Caller, bool bActive);
	static ECBVehicleAssistKind KindFor(ECBOperator Op);
	static float PassiveInterval(ECBOperator Op);
	/** only kinds with an imported real model spawn (no primitive stand-ins) */
	static bool HasRealModel(ECBVehicleAssistKind K);
	static const TCHAR* ModelFor(ECBVehicleAssistKind K);

private:
	void Begin(ACBCharacter* InCaller, ECBVehicleAssistKind InKind, bool bActiveIn, float LaneOffset);
	void BuildBody();
	UStaticMeshComponent* Part(UStaticMesh* M, const FVector& Loc, const FRotator& Rot, const FVector& ScaleM, const FLinearColor& Color);
	void CrushNearby(float Radius, float Damage);
	void WorkPulse();
	FVector GroundNear(const FVector& P) const;

	UPROPERTY() TObjectPtr<ACBCharacter> Caller;
	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<USceneComponent> Body;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> SpinA;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> SpinB;

	ECBVehicleAssistKind Kind = ECBVehicleAssistKind::PatrolHeli;
	ECBVehiclePhase Phase = ECBVehiclePhase::Approach;
	bool bActive = false;
	FVector Target = FVector::ZeroVector;
	FVector Dir = FVector::ForwardVector;
	FVector Start = FVector::ZeroVector;
	FVector Exit = FVector::ZeroVector;
	float Age = 0.f;
	float PhaseEnd = 0.f;
	float NextWork = 0.f;
	float Speed = 1800.f;
	float Alt = 400.f;
	TSet<TWeakObjectPtr<ACBZombie>> Crushed;
};
