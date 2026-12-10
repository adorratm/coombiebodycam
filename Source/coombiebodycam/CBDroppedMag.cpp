#include "CBDroppedMag.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

namespace
{
	TArray<TWeakObjectPtr<ACBDroppedMag>> GDropped;
}

ACBDroppedMag::ACBDroppedMag()
{
	PrimaryActorTick.bCanEverTick = false;
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetCollisionProfileName(TEXT("PhysicsActor"));
	Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	Box->SetGenerateOverlapEvents(false);
	Box->BodyInstance.bUseCCD = true;
	SetRootComponent(Box);
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Box);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(true);
	InitialLifeSpan = 20.f;
}

ACBDroppedMag* ACBDroppedMag::Drop(UWorld* World, const UStaticMeshComponent* Source, const FVector& Velocity)
{
	if (!World || !Source || !Source->GetStaticMesh()) return nullptr;
	const FTransform Xf = Source->GetComponentTransform();
	const FBox LocalBox = Source->GetStaticMesh()->GetBoundingBox();
	const FVector Scale = Xf.GetScale3D();
	const FVector Center = Xf.TransformPosition(LocalBox.GetCenter());

	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACBDroppedMag* M = World->SpawnActor<ACBDroppedMag>(ACBDroppedMag::StaticClass(), FTransform(Xf.GetRotation(), Center), P);
	if (!M) return nullptr;
	M->Box->SetBoxExtent((LocalBox.GetExtent() * Scale).ComponentMax(FVector(0.6f)));
	M->Mesh->SetStaticMesh(Source->GetStaticMesh());
	M->Mesh->SetRelativeScale3D(Scale);
	M->Mesh->SetRelativeLocation(-(LocalBox.GetCenter() * Scale));
	for (int32 i = 0; i < Source->GetNumMaterials(); ++i) M->Mesh->SetMaterial(i, Source->GetMaterial(i));
	M->Box->SetMassOverrideInKg(NAME_None, 0.45f, true);
	M->Box->SetSimulatePhysics(true);
	M->Box->SetPhysicsLinearVelocity(Velocity);
	M->Box->SetPhysicsAngularVelocityInDegrees(FVector(FMath::FRandRange(-180.f, 180.f), FMath::FRandRange(-90.f, 90.f), FMath::FRandRange(-120.f, 120.f)));

	GDropped.RemoveAll([](const TWeakObjectPtr<ACBDroppedMag>& W) { return !W.IsValid(); });
	GDropped.Add(M);
	while (GDropped.Num() > 12)
	{
		if (GDropped[0].IsValid()) GDropped[0]->Destroy();
		GDropped.RemoveAt(0);
	}
	return M;
}
