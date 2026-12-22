#include "CBWeather.h"

#include "CBAudio.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ACBWeather::ACBWeather()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics; // after ACBAtmosphere lighting
	Particles = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Particles"));
	RootComponent = Particles;
	Particles->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Particles->SetCastShadow(false);
	Particles->SetMobility(EComponentMobility::Movable);
	Particles->SetUsingAbsoluteLocation(true);
	Particles->SetUsingAbsoluteRotation(true);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube.Succeeded()) Particles->SetStaticMesh(Cube.Object);
}

void ACBWeather::BeginPlay()
{
	Super::BeginPlay();
	Rebuild();
}

void ACBWeather::SetKind(const FString& NewKind)
{
	Kind = NewKind;
	Rebuild();
}

void ACBWeather::Rebuild()
{
	const FString K = Kind.ToLower();
	Particles->ClearInstances();
	Offsets.Reset();
	Phase.Reset();
	Xf.Reset();
	NextFlash = 0.f;
	FlashEnd = 0.f;
	Moon.Reset();
	bBuilt = false;
	Sway = 0.f;

	FLinearColor Col(0.12f, 0.13f, 0.15f);
	if (K == TEXT("rain"))      { Fall = FVector(0.f, 0.f, -1100.f); Scale = FVector(0.004f, 0.004f, 0.55f); Col = FLinearColor(0.09f, 0.1f, 0.12f); Count = FMath::Min(Count, 650); }
	else if (K == TEXT("snow")) { Fall = FVector(0.f, 0.f, -130.f); Scale = FVector(0.03f); Sway = 60.f; Col = FLinearColor(0.35f, 0.37f, 0.4f); Count = FMath::Min(Count, 550); }
	else if (K == TEXT("dust")) { Fall = FVector(0.f, 0.f, -15.f); Scale = FVector(0.015f); Sway = 30.f; Wind = FVector(420.f, 140.f, 0.f); Col = FLinearColor(0.16f, 0.12f, 0.07f); Count = FMath::Min(Count, 450); }
	else if (K == TEXT("ash"))  { Fall = FVector(0.f, 0.f, -70.f); Scale = FVector(0.022f); Sway = 45.f; Col = FLinearColor(0.12f, 0.11f, 0.1f); Count = FMath::Min(Count, 500); }
	else
	{
		SetActorTickEnabled(false);
		SetActorHiddenInGame(true);
		return;
	}

	SetActorHiddenInGame(false);
	SetActorTickEnabled(true);

	UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/CB/Materials/M_CB_FX.M_CB_FX"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Mat) Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (Mat)
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Mat, this);
		MID->SetVectorParameterValue(TEXT("Color"), Col);
		Particles->SetMaterial(0, MID);
	}

	Offsets.SetNum(Count);
	Phase.SetNum(Count);
	Xf.SetNum(Count);
	for (int32 i = 0; i < Count; ++i)
	{
		Offsets[i] = FVector(FMath::FRandRange(-Extent, Extent), FMath::FRandRange(-Extent, Extent), FMath::FRandRange(-Extent * 0.5f, Extent * 0.7f));
		Phase[i] = FMath::FRandRange(0.f, 6.28f);
		Xf[i] = FTransform(FQuat::Identity, Offsets[i], Scale * FMath::FRandRange(0.7f, 1.3f));
	}
	Particles->AddInstances(Xf, false, true);
	bBuilt = true;

	if (K == TEXT("rain") && GetWorld())
	{
		NextFlash = GetWorld()->GetTimeSeconds() + FMath::FRandRange(15.f, 35.f);
		for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
		{
			Moon = Cast<UDirectionalLightComponent>(It->GetLightComponent());
			if (Moon.IsValid()) { MoonBase = Moon->Intensity; break; }
		}
	}
}

/** A26: it rained inside the buildings. Height of the topmost static surface per 1.5 m cell, traced once per cell (a few per frame). */
static float CBRoofHeight(UWorld* World, const FVector& P, float CamZ, int32& Budget)
{
	static TWeakObjectPtr<UWorld> For;
	static TMap<FIntPoint, float> Roof;
	if (For.Get() != World || Roof.Num() > 60000) { Roof.Reset(); For = World; }
	const FIntPoint Cell(FMath::FloorToInt(P.X / 150.f), FMath::FloorToInt(P.Y / 150.f));
	if (const float* Z = Roof.Find(Cell)) return *Z;
	if (Budget <= 0) return MAX_flt; // not known yet: no drop rather than a drop under a roof
	--Budget;
	const FVector C((Cell.X + 0.5f) * 150.f, (Cell.Y + 0.5f) * 150.f, CamZ);
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CBRainRoof), true);
	const bool bHit = World->LineTraceSingleByObjectType(Hit, C + FVector(0.f, 0.f, 6000.f), C - FVector(0.f, 0.f, 4000.f), FCollisionObjectQueryParams(ECC_WorldStatic), Q);
	return Roof.Add(Cell, bHit ? static_cast<float>(Hit.ImpactPoint.Z) : -MAX_flt);
}

void ACBWeather::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bBuilt || Offsets.Num() == 0) return;
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->PlayerCameraManager) return;
	const FVector Cam = PC->PlayerCameraManager->GetCameraLocation();
	const float Now = GetWorld()->GetTimeSeconds();
	const FVector Vel = Fall + Wind * (Fall.Z < -500.f ? 0.25f : 1.f);
	const FQuat Tilt = Fall.Z < -500.f ? FRotationMatrix::MakeFromZ(-Vel.GetSafeNormal()).ToQuat() : FQuat::Identity;
	const float E2 = Extent * 2.f;
	int32 RoofBudget = 48;

	for (int32 i = 0; i < Offsets.Num(); ++i)
	{
		FVector& O = Offsets[i];
		O += Vel * DeltaSeconds;
		if (Sway > 0.f) O += FVector(FMath::Sin(Now * 1.3f + Phase[i]), FMath::Cos(Now * 1.1f + Phase[i]), 0.f) * Sway * DeltaSeconds;
		FVector W = O;
		W.X = FMath::Fmod(W.X - Cam.X + Extent * 1000.f, E2) - Extent;
		W.Y = FMath::Fmod(W.Y - Cam.Y + Extent * 1000.f, E2) - Extent;
		W.Z = FMath::Fmod(W.Z - Cam.Z + Extent * 1000.f, Extent * 1.2f) - Extent * 0.5f;
		FVector At = Cam + W;
		if (At.Z < CBRoofHeight(GetWorld(), At, Cam.Z, RoofBudget)) At.Z -= 50000.f; // under a roof / below the ground
		Xf[i].SetLocation(At);
		Xf[i].SetRotation(Tilt);
	}
	Particles->BatchUpdateInstancesTransforms(0, Xf, true, true, true);

	// Lightning flash during rain \u2014 only bump intensity, atmosphere owns the base.
	if (Moon.IsValid() && NextFlash > 0.f)
	{
		if (Now >= NextFlash)
		{
			FlashEnd = Now + 0.18f;
			NextFlash = Now + FMath::FRandRange(18.f, 45.f);
			if (Moon->Mobility != EComponentMobility::Movable) Moon->SetMobility(EComponentMobility::Movable);
			UCBAudio::Play2D(this, TEXT("support/explosion"), 0.25f, 0.45f);
		}
		if (Now < FlashEnd && FMath::Fmod(Now * 23.f, 1.f) < 0.6f)
		{
			Moon->SetIntensity(Moon->Intensity + 8.f);
		}
	}
}
