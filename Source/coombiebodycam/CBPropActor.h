// COOMBIE BODYCAM - a real (Poly Haven CC0) prop placed by an ability or the world: medical box, generator,
// searchlight, sandbags, jerrycan ... Fitted to a target size, sat on the ground, optional light, lifetime.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CBPropActor.generated.h"

class UStaticMeshComponent;
class UStaticMesh;
class USpotLightComponent;
class UPointLightComponent;

namespace CBProps
{
	/** /Game/CB/Env/Props/<Name> (imported from SourceArt/PolyHaven/models/<Name>), null if missing. */
	COOMBIEBODYCAM_API UStaticMesh* Load(const TCHAR* Name);
	/** every static mesh of the prop folder (multi-part props share one origin), biggest first */
	COOMBIEBODYCAM_API const TArray<UStaticMesh*>& LoadAll(const TCHAR* Name);
	/** union bounds of all parts */
	COOMBIEBODYCAM_API FBox Bounds(const TCHAR* Name);
	/** put the other parts of Name on Main as child components (same transform) */
	COOMBIEBODYCAM_API void AddParts(UStaticMeshComponent* Main, const TCHAR* Name);
	/** yaw that turns the model's nose onto the actor's +X (vehicles/aircraft normalised nose +Z in glTF import with the nose on +Y) */
	COOMBIEBODYCAM_API float NoseYaw(const TCHAR* Name);
}

UCLASS(NotPlaceable)
class COOMBIEBODYCAM_API ACBPropActor : public AActor
{
	GENERATED_BODY()
public:
	ACBPropActor();

	/** Spawn Name scaled so its largest side is SizeCm, base on the ground under Loc. Life <= 0: stays. bBlock: zombies collide with it. */
	static ACBPropActor* Place(UWorld* World, const TCHAR* Name, const FVector& Loc, float Yaw, float SizeCm, float Life, bool bBlock = false);

	/** cone light (searchlight / floodlight); position / rotation are offsets from the actor in world axes */
	void AddSpot(const FVector& LocalPos, const FRotator& LocalRot, float Candelas, float OuterAngle, float Radius, const FLinearColor& Color);
	/** small point light (status LED, burning) */
	void AddGlow(const FVector& LocalPos, float Candelas, float Radius, const FLinearColor& Color);
	/** move from A to B over Duration (drones, helicopter pass), facing the direction of travel; Bank rolls into it */
	void FlyTo(const FVector& From, const FVector& To, float Duration, float Bank = 0.f);
	virtual void Tick(float DeltaSeconds) override;
	/** top of the fitted mesh in world space */
	FVector Top() const;

	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY() TObjectPtr<USpotLightComponent> Spot;
	UPROPERTY() TObjectPtr<UPointLightComponent> Glow;
private:
	FVector FlyA = FVector::ZeroVector, FlyB = FVector::ZeroVector;
	float FlyT = -1.f, FlyDur = 1.f, FlyBank = 0.f;
public:
	/** added to the travel heading in FlyTo (model nose not on +X) */
	float FlyYawOffset = 0.f;
};
