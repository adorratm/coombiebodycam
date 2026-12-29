// COOMBIE BODYCAM - web support.ts: radio-called fire support (B). Each hero has one: jet bomb run, gunship,
// artillery barrage, SIHA drone strikes, supply drop, crop duster, dolmus ram, trafo chain lightning.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CBTypes.h"
#include "CBSupport.generated.h"

class ACBCharacter;
class ACBZombie;
class UStaticMeshComponent;
class UStaticMesh;

enum class ECBSupportKind : uint8 { Jet, Heli, Artillery, Siha, Supply, Duster, Dolmus, Trafo };

namespace CBSupport
{
	COOMBIEBODYCAM_API ECBSupportKind ForOperator(ECBOperator Op);
	COOMBIEBODYCAM_API float Cooldown(ECBSupportKind Kind);
	COOMBIEBODYCAM_API const TCHAR* Name(ECBSupportKind Kind);
	COOMBIEBODYCAM_API const TCHAR* Key(ECBSupportKind Kind);
}

/** A39: closed maps give way under heavy fire: the ceiling comes down and lets daylight in, inner walls are breached, lamps die; in the mine rock falls */
namespace CBCollapse
{
	/** a heavy blast at floor point At; does nothing on open maps */
	void Blast(UWorld* World, const FVector& At, float Radius);
	/** the building shakes: dust trickles from the ceiling round the player */
	void Rumble(UWorld* World, float Seconds);
	void Tick(UWorld* World, const APawn* Player, float Dt);
	/** ground under P; indoors searched from head height, not from the roof */
	FVector Ground(UWorld* World, const FVector& P);
}

/** A41: the playable part of a map is what can be walked to from the start; whoever climbs or jumps out of it is held at its edge */
namespace CBBounds
{
	/** true = time to tell the player where he stands */
	bool Tick(UWorld* World);
}

UCLASS()
class COOMBIEBODYCAM_API ACBSupport : public AActor
{
	GENERATED_BODY()

public:
	ACBSupport();
	virtual void Tick(float DeltaSeconds) override;

	/** radio call -> reply -> vehicle. Target = where the caller pointed. */
	static ACBSupport* Call(ACBCharacter* Caller, ECBSupportKind Kind, const FVector& Target);

private:
	void Begin(ACBCharacter* InCaller, ECBSupportKind InKind, const FVector& InTarget);
	void BuildVehicle();
	UStaticMeshComponent* Part(UStaticMesh* M, const FVector& Loc, const FRotator& Rot, const FVector& ScaleM, const FLinearColor& Color, float Metal = 0.2f);
	void Damage(const FVector& Loc, float Radius, float Amount, ECBStatus Status = ECBStatus::None, float Knock = 0.f, bool bVisual = true);
	void Bullet(const FVector& From, ACBZombie* Z, float Amount);
	ACBZombie* PickTarget(const FVector& Around, float Radius, bool bStrongest) const;
	void TickVehicle(float T, float Dt);
	float Power() const;

	UPROPERTY() TObjectPtr<ACBCharacter> Caller;
	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<USceneComponent> Vehicle;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Rotor;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> TailRotor;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Cargo;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Chute;

	ECBSupportKind Kind = ECBSupportKind::Jet;
	FVector Target = FVector::ZeroVector;
	FVector Dir = FVector::ForwardVector;
	float Age = 0.f;
	float ArriveAt = 3.2f;
	float Life = 12.f;
	bool bReplied = false;
	bool bArrived = false;
	float NextShot = 0.f;
	float NextTick = 0.f;
	float NextVoice = 0.f;
	int32 Dropped = 0;
	int32 Smoke = -1;
	TArray<int32> Clouds;
	TArray<FVector> CloudPts;
	FVector CargoVel = FVector::ZeroVector;
	bool bCargoLanded = false;
	TSet<TWeakObjectPtr<ACBZombie>> Rammed;
};
