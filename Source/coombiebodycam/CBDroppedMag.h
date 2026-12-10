// COOMBIE BODYCAM - a spent magazine dropped during an empty reload: falls with physics, rests, fades out.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CBDroppedMag.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UStaticMesh;
class UMeshComponent;

UCLASS(NotPlaceable)
class COOMBIEBODYCAM_API ACBDroppedMag : public AActor
{
	GENERATED_BODY()
public:
	ACBDroppedMag();

	/** Spawn a copy of Source (mesh + materials) at its world transform and let it fall. Keeps at most 12 in the world. */
	static ACBDroppedMag* Drop(UWorld* World, const UStaticMeshComponent* Source, const FVector& Velocity);

	UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> Box;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Mesh;
};
