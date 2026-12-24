#include "CBFx.h"
#include "CBTypes.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
	UStaticMesh* LoadShape(ECBFxShape Shape)
	{
		static const TCHAR* SpherePath = TEXT("/Engine/BasicShapes/Sphere.Sphere");
		static const TCHAR* CylPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
		return LoadObject<UStaticMesh>(nullptr, Shape == ECBFxShape::Sphere ? SpherePath : CylPath);
	}

	UMaterialInterface* LoadFxMaterial()
	{
		// Additive glow material created by SourceArt/cb_build_world.py; falls back to the engine shape material.
		if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/CB/Materials/M_CB_FX.M_CB_FX"), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			return M;
		}
		return LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	}
}

ACBFx::ACBFx()
{
	PrimaryActorTick.bCanEverTick = true;
	SetCanBeDamaged(false);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	Mesh->SetGenerateOverlapEvents(false);

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Mesh);
	Light->SetCastShadows(false);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(0.f);
	Light->SetVisibility(false);
	Light->SetAbsolute(false, false, true);
}

ACBFx* ACBFx::Spawn(UWorld* World, ECBFxShape InShape, const FVector& Location, float InStart, float InEnd, float InHeight,
	const FLinearColor& InColor, float InDuration, float InLight, AActor* Follow)
{
	if (!World) return nullptr;
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACBFx* Fx = World->SpawnActor<ACBFx>(ACBFx::StaticClass(), Location, FRotator::ZeroRotator, P);
	if (!Fx) return nullptr;
	Fx->FollowTarget = Follow;
	Fx->Setup(InShape, InStart, InEnd, InHeight, InColor, InDuration, InLight);
	return Fx;
}

ACBFx* ACBFx::SpawnBeam(UWorld* World, const FVector& From, const FVector& To, float Thickness, const FLinearColor& InColor, float InDuration, float InLight)
{
	const FVector Mid = (From + To) * 0.5f;
	ACBFx* Fx = Spawn(World, ECBFxShape::Beam, Mid, Thickness, Thickness, FVector::Dist(From, To), InColor, InDuration, InLight);
	if (Fx)
	{
		// cylinder axis is Z -> point it along the segment
		Fx->SetActorRotation(FRotationMatrix::MakeFromZ((To - From).GetSafeNormal()).Rotator());
	}
	return Fx;
}

void ACBFx::Setup(ECBFxShape InShape, float InStart, float InEnd, float InHeight, const FLinearColor& InColor, float InDuration, float InLight)
{
	Shape = InShape;
	StartRadius = InStart;
	EndRadius = InEnd;
	Height = InHeight;
	Color = InColor;
	Duration = FMath::Max(0.02f, InDuration);
	BaseLight = InLight;

	Mesh->SetStaticMesh(LoadShape(Shape));
	if (UMaterialInterface* Mat = LoadFxMaterial())
	{
		MID = UMaterialInstanceDynamic::Create(Mat, this);
		MID->SetVectorParameterValue(TEXT("Color"), Color);
		MID->SetScalarParameterValue(TEXT("Opacity"), 1.f);
		Mesh->SetMaterial(0, MID);
	}
	if (BaseLight > 0.f)
	{
		Light->SetVisibility(true);
		Light->SetLightColor(Color);
		Light->SetIntensity(BaseLight * CBData::LightGain(GetWorld()));
		Light->SetAttenuationRadius(FMath::Max(400.f, EndRadius * 3.f));
	}
	ApplyScale(StartRadius);
}

void ACBFx::SetRadius(float Radius)
{
	bManualRadius = true;
	ApplyScale(Radius);
}

void ACBFx::ApplyScale(float Radius)
{
	const float D = Radius * 2.f / 100.f;
	switch (Shape)
	{
	case ECBFxShape::Sphere: SetActorScale3D(FVector(D)); break;
	case ECBFxShape::Disc:   SetActorScale3D(FVector(D, D, FMath::Max(0.02f, Height / 100.f))); break;
	case ECBFxShape::Pillar: SetActorScale3D(FVector(D, D, Height / 100.f)); break;
	case ECBFxShape::Beam:   SetActorScale3D(FVector(D, D, Height / 100.f)); break;
	}
}

void ACBFx::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	const float T = FMath::Clamp(Age / Duration, 0.f, 1.f);

	if (AActor* F = FollowTarget.Get())
	{
		FVector L = F->GetActorLocation();
		if (Shape == ECBFxShape::Disc) L.Z = GetActorLocation().Z;
		SetActorLocation(L);
	}

	if (!bManualRadius && StartRadius != EndRadius)
	{
		ApplyScale(FMath::Lerp(StartRadius, EndRadius, FMath::InterpEaseOut(0.f, 1.f, T, 2.f)));
	}

	// fade out over the last 40% of life
	const float Fade = T < 0.6f ? 1.f : 1.f - (T - 0.6f) / 0.4f;
	if (MID) MID->SetScalarParameterValue(TEXT("Opacity"), Fade);
	if (BaseLight > 0.f) Light->SetIntensity(BaseLight * Fade * CBData::LightGain(GetWorld()));

	if (Age >= Duration)
	{
		Destroy();
	}
}
