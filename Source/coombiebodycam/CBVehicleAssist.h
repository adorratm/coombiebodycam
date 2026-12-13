// COOMBIE BODYCAM - A16: character vehicle assist (arrive → work → leave). Passiveive flybys + active B hooks.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CBTypes.h"
#include "CBVehicleAssist.generated.h"

class ACBCharacter;
class ACBZombie;
class UStaticMeshComponent;
class UAudioComponent;
class UPointLightComponent;
class USpotLightComponent;
class UMaterialInstanceDynamic;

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
	bool Begin(ACBCharacter* InCaller, ECBVehicleAssistKind InKind, bool bActiveIn, float LaneOffset);
	bool PickRoadLane(float HalfLen, float HalfWidth);
	void BuildBody();
	UStaticMeshComponent* Part(UStaticMesh* M, const FVector& Loc, const FRotator& Rot, const FVector& ScaleM, const FLinearColor& Color);
	void CrushNearby(float Radius, float Damage);
	void WorkPulse();
	FVector GroundNear(const FVector& P) const;
	// A16.5: helicopter flight model (accelerate / decelerate, nose-down pitch, banked turns, hover sway)
	bool IsAir() const;
	void TickAir(float Dt, float Now);
	void AddAirExtras(float ModelLen);
	void FireCannonRound();
	void FireRockets();
	class ACBZombie* PickAim(float Radius) const;
	FVector BodyPoint(const FVector& LocalCm) const;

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

	// air
	FVector Vel = FVector::ZeroVector;
	FVector Accel = FVector::ZeroVector;
	FRotator Att = FRotator::ZeroRotator;
	float OrbitAngle = 0.f;
	float OrbitDir = 1.f;
	float OrbitRadius = 2400.f;
	float MaxAccel = 520.f;
	float Seed = 0.f;
	float ModelLenCm = 1650.f;
	FVector ModelExt = FVector(600.f, 220.f, 250.f);
	int32 BurstLeft = 0;
	float NextRound = 0.f;
	float NextBurst = 0.f;
	int32 RocketSalvos = 0;
	float NextRocket = 0.f;
	TWeakObjectPtr<ACBZombie> AimZombie;
	UPROPERTY() TObjectPtr<UAudioComponent> RotorSound;
	UPROPERTY() TObjectPtr<UPointLightComponent> Strobe;
	UPROPERTY() TObjectPtr<UPointLightComponent> Beacon;
	UPROPERTY() TObjectPtr<USpotLightComponent> Search;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> StrobeMat;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> BeaconMat;
};
