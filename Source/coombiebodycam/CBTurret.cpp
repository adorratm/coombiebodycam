#include "CBTurret.h"

#include "CBFx.h"
#include "CBZombie.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ACBTurret::ACBTurret()
{
	PrimaryActorTick.bCanEverTick = true;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cyl(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));

	Base = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Base"));
	RootComponent = Base;
	Base->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (Cyl.Succeeded()) Base->SetStaticMesh(Cyl.Object);
	Base->SetRelativeScale3D(FVector(0.35f, 0.35f, 0.9f));

	Head = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Head"));
	Head->SetupAttachment(Base);
	Head->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Head->SetAbsolute(false, false, true);
	if (Cube.Succeeded()) Head->SetStaticMesh(Cube.Object);
	Head->SetRelativeScale3D(FVector(0.55f, 0.22f, 0.22f));
	Head->SetRelativeLocation(FVector(0.f, 0.f, 60.f));

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Head);
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(15.f);
	Glow->SetAttenuationRadius(500.f);
	Glow->SetCastShadows(false);
}

void ACBTurret::Init(AActor* InOwnerPawn, float InDamage, float InInterval, float InRange, int32 InChain, float InLifetime, const FLinearColor& InColor, bool bInDrone, float InOrbitAngle)
{
	OwnerPawn = InOwnerPawn;
	Damage = InDamage;
	Interval = FMath::Max(0.05f, InInterval);
	Range = InRange;
	Chain = InChain;
	Lifetime = InLifetime;
	Color = InColor;
	bDrone = bInDrone;
	OrbitAngle = InOrbitAngle;
	Glow->SetLightColor(Color);
	Glow->SetIntensity(bDrone ? 22.f : 28.f);
	Glow->SetAttenuationRadius(bDrone ? 650.f : 800.f);

	auto Paint = [this](UStaticMeshComponent* Mesh, float Metal, float Emissive)
	{
		if (!Mesh) return;
		UMaterialInterface* Src = LoadObject<UMaterialInterface>(
			nullptr, TEXT("/Engine/EngineMaterials/DefaultMaterial.DefaultMaterial"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Src) Src = Mesh->GetMaterial(0);
		if (!Src) return;
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Src, this);
		if (!MID) return;
		const FLinearColor Body = FLinearColor(0.08f, 0.09f, 0.1f) + this->Color * 0.25f;
		MID->SetVectorParameterValue(TEXT("BaseColor"), Body);
		MID->SetVectorParameterValue(TEXT("Color"), Body);
		MID->SetVectorParameterValue(TEXT("EmissiveColor"), this->Color * Emissive);
		MID->SetScalarParameterValue(TEXT("Metallic"), Metal);
		MID->SetScalarParameterValue(TEXT("Roughness"), 0.28f);
		Mesh->SetMaterial(0, MID);
	};
	Paint(Base, 0.75f, 0.15f);
	Paint(Head, 0.55f, 1.8f);

	if (bDrone)
	{
		Base->SetRelativeScale3D(FVector(0.28f, 0.28f, 0.1f));
		Head->SetRelativeScale3D(FVector(0.36f, 0.36f, 0.12f));
	}
	else
	{
		Base->SetRelativeScale3D(FVector(0.42f, 0.42f, 1.05f));
		Head->SetRelativeScale3D(FVector(0.7f, 0.28f, 0.28f));
		Head->SetRelativeLocation(FVector(8.f, 0.f, 62.f));
	}
	ACBFx::Spawn(GetWorld(), ECBFxShape::Disc, GetActorLocation() - FVector(0.f, 0.f, 40.f), 28.f, 200.f, 6.f, Color, 0.65f, 80.f);
	ACBFx::Spawn(GetWorld(), ECBFxShape::Sphere, GetActorLocation() + FVector(0.f, 0.f, 40.f), 40.f, 90.f, 0.f, Color * 0.5f, 0.35f, 50.f);
}

ACBZombie* ACBTurret::FindTarget(const FVector& From, float MaxRange, const TArray<ACBZombie*>& Exclude) const
{
	ACBZombie* Best = nullptr;
	float BestD = MaxRange * MaxRange;
	for (TActorIterator<ACBZombie> It(GetWorld()); It; ++It)
	{
		ACBZombie* Z = *It;
		if (!Z || Z->IsDead() || Exclude.Contains(Z)) continue;
		const float D = FVector::DistSquared(Z->GetActorLocation(), From);
		if (D < BestD)
		{
			BestD = D;
			Best = Z;
		}
	}
	return Best;
}

void ACBTurret::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (Age >= Lifetime || (bDrone && !OwnerPawn.IsValid()))
	{
		ACBFx::Spawn(GetWorld(), ECBFxShape::Sphere, GetActorLocation(), 30.f, 120.f, 0.f, Color, 0.3f, 40.f);
		Destroy();
		return;
	}

	if (bDrone)
	{
		if (AActor* O = OwnerPawn.Get())
		{
			OrbitAngle += DeltaSeconds * 90.f;
			const FVector Off = FRotator(0.f, OrbitAngle, 0.f).RotateVector(FVector(180.f, 0.f, 0.f));
			SetActorLocation(O->GetActorLocation() + Off + FVector(0.f, 0.f, 120.f + 15.f * FMath::Sin(Age * 3.f)));
		}
	}

	const FVector Muzzle = Head->GetComponentLocation();
	TArray<ACBZombie*> Hit;
	ACBZombie* T = FindTarget(Muzzle, Range, Hit);
	if (!T) return;

	const FVector Aim = T->GetActorLocation() - Muzzle;
	Head->SetWorldRotation(FRotator(0.f, Aim.Rotation().Yaw, 0.f));

	if (Age < NextShot) return;
	NextShot = Age + Interval;

	AController* ShooterController = nullptr;
	if (APawn* P = Cast<APawn>(OwnerPawn.Get())) ShooterController = P->GetController();

	FVector From = Muzzle;
	ACBZombie* Cur = T;
	for (int32 i = 0; i <= Chain && Cur; ++i)
	{
		const FVector To = Cur->GetActorLocation() + FVector(0.f, 0.f, 30.f);
		ACBFx::SpawnBeam(GetWorld(), From, To, Chain > 0 ? 3.f : 1.2f, Color, Chain > 0 ? 0.12f : 0.05f, i == 0 ? 25.f : 0.f);
		UGameplayStatics::ApplyDamage(Cur, Damage, ShooterController, OwnerPawn.Get(), UDamageType::StaticClass());
		Hit.Add(Cur);
		From = To;
		Cur = FindTarget(To, 900.f, Hit);
	}
}
