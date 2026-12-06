#include "CBExplosive.h"

#include "CBAudio.h"
#include "CBCharacter.h"
#include "CBFx.h"
#include "CBZombie.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ACBExplosive::ACBExplosive()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	SetCanBeDamaged(true);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
	Mesh->SetMobility(EComponentMobility::Movable);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cyl(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (Cyl.Succeeded())
	{
		Mesh->SetStaticMesh(Cyl.Object);
		Mesh->SetRelativeScale3D(FVector(0.58f, 0.58f, 0.88f));
	}
}

void ACBExplosive::BeginPlay()
{
	Super::BeginPlay();
	if (UStaticMesh* M = BarrelMesh.LoadSynchronous())
	{
		if (Mesh->GetStaticMesh() != M)
		{
			Mesh->SetStaticMesh(M);
			Mesh->SetRelativeScale3D(FVector(1.f));
		}
	}
	else
	{
		// placeholder: red hazard drum
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		if (Base)
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, this);
			MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.45f, 0.04f, 0.02f));
			Mesh->SetMaterial(0, MID);
		}
	}
}

float ACBExplosive::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (bExploded) return 0.f;
	Health -= DamageAmount;
	if (EventInstigator) LastInstigator = EventInstigator;
	if (Health <= 0.f && !bFuse)
	{
		// short fuse so chains ripple instead of popping all at once
		bFuse = true;
		FuseAt = GetWorld()->GetTimeSeconds() + (DamageCauser && DamageCauser->IsA<ACBExplosive>() ? 0.18f : 0.05f);
		SetActorTickEnabled(true);
	}
	return DamageAmount;
}

void ACBExplosive::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bFuse && !bExploded && GetWorld()->GetTimeSeconds() >= FuseAt) Explode();
}

void ACBExplosive::Explode()
{
	bExploded = true;
	UWorld* W = GetWorld();
	const FVector L = GetActorLocation() + FVector(0.f, 0.f, 50.f);
	ACBFx::Spawn(W, ECBFxShape::Sphere, L, 40.f, Radius, 0.f, FLinearColor(1.f, 0.45f, 0.1f), 0.55f, 2500.f);
	ACBFx::Spawn(W, ECBFxShape::Sphere, L, 30.f, Radius * 0.6f, 0.f, FLinearColor(0.15f, 0.12f, 0.1f), 1.6f);
	ACBFx::Spawn(W, ECBFxShape::Disc, L - FVector(0.f, 0.f, 45.f), Radius * 0.4f, Radius * 0.55f, 2.f, FLinearColor(1.f, 0.3f, 0.05f), 5.f, 300.f);
	UCBAudio::Play(this, TEXT("support/explosion"), L, 1.2f);

	AController* Inst = LastInstigator.Get();
	for (TActorIterator<ACBZombie> It(W); It; ++It)
	{
		if (It->IsDead()) continue;
		const float D = FVector::Dist(It->GetActorLocation(), L);
		if (D > Radius) continue;
		const float F = 1.f - 0.6f * (D / Radius);
		UGameplayStatics::ApplyDamage(*It, ZombieDamage * F, Inst, this, UDamageType::StaticClass());
		It->ApplyStatus(ECBStatus::Burn, 2.f, 4.f);
		It->ApplyKnock((It->GetActorLocation() - L).GetSafeNormal2D() * 600.f * F + FVector(0.f, 0.f, 350.f * F));
	}
	for (TActorIterator<ACBCharacter> It(W); It; ++It)
	{
		const float D = FVector::Dist(It->GetActorLocation(), L);
		if (D < Radius * 2.5f) It->AddCameraShake(FMath::Clamp(1.2f - D / (Radius * 2.5f), 0.f, 1.f));
		if (D > Radius || It->IsDead()) continue;
		UGameplayStatics::ApplyDamage(*It, PlayerDamage * (1.f - 0.7f * (D / Radius)), nullptr, this, UDamageType::StaticClass());
	}
	for (TActorIterator<ACBExplosive> It(W); It; ++It)
	{
		if (*It == this) continue;
		if (FVector::Dist(It->GetActorLocation(), L) < Radius * 0.9f) UGameplayStatics::ApplyDamage(*It, 999.f, Inst, this, UDamageType::StaticClass());
	}
	Destroy();
}
