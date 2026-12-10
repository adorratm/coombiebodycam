#include "CBTurret.h"

#include "CBAudio.h"
#include "CBFx.h"
#include "CBPropActor.h"
#include "CBVfx.h"
#include "CBZombie.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
	UStaticMesh* TurretShape(const TCHAR* N) { return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), N, N)); }
	const FLinearColor TGunmetal(0.035f, 0.037f, 0.04f);
	const FLinearColor TOlive(0.09f, 0.1f, 0.06f);
	const FLinearColor TSteel(0.18f, 0.18f, 0.19f);
	const FLinearColor TPolymer(0.025f, 0.025f, 0.027f);
}

ACBTurret::ACBTurret()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Head = CreateDefaultSubobject<USceneComponent>(TEXT("Head"));
	Head->SetupAttachment(Root);
	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Head);
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(0.f);
	Glow->SetAttenuationRadius(60.f);
	Glow->SetCastShadows(false);
}

UStaticMeshComponent* ACBTurret::Part(USceneComponent* Parent, UStaticMesh* M, const FVector& Loc, const FRotator& Rot, const FVector& SizeCm, const FLinearColor& Col, float Metal, float Rough)
{
	if (!M) return nullptr;
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(M);
	C->SetupAttachment(Parent);
	C->SetRelativeLocation(Loc);
	C->SetRelativeRotation(Rot);
	C->SetRelativeScale3D(SizeCm / 100.f); // basic shapes are 100 cm
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(true);
	static TWeakObjectPtr<UMaterialInterface> Base;
	if (!Base.IsValid())
	{
		Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/CB/Materials/M_CB_Color.M_CB_Color"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Base.IsValid()) Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	}
	if (Base.IsValid())
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base.Get(), C);
		MID->SetVectorParameterValue(TEXT("Color"), Col);
		MID->SetScalarParameterValue(TEXT("Metallic"), Metal);
		MID->SetScalarParameterValue(TEXT("Roughness"), Rough);
		C->SetMaterial(0, MID);
	}
	C->RegisterComponent();
	return C;
}

void ACBTurret::Build()
{
	UStaticMesh* Cyl = TurretShape(TEXT("Cylinder"));
	UStaticMesh* Cube = TurretShape(TEXT("Cube"));
	UStaticMesh* Sph = TurretShape(TEXT("Sphere"));
	auto Tripod = [&](float H, float Spread, float LegR)
	{
		// three legs from the mount down and out to the ground
		for (int32 i = 0; i < 3; ++i)
		{
			const float A = FMath::DegreesToRadians(90.f + 120.f * i);
			const FVector Foot(FMath::Cos(A) * Spread, FMath::Sin(A) * Spread, 0.f);
			const FVector Top(0.f, 0.f, H);
			const FVector Mid = (Foot + Top) * 0.5f;
			const FRotator R = FRotationMatrix::MakeFromZ(Top - Foot).Rotator();
			Part(Root, Cyl, Mid, R, FVector(LegR * 2.f, LegR * 2.f, (Top - Foot).Size()), TOlive, 0.6f, 0.55f);
			Part(Root, Cube, Foot + FVector(0.f, 0.f, 1.f), FRotator(0.f, 90.f + 120.f * i, 0.f), FVector(10.f, 4.f, 2.f), TGunmetal, 0.7f, 0.5f);
		}
		Part(Root, Cyl, FVector(0.f, 0.f, H + 6.f), FRotator::ZeroRotator, FVector(7.f, 7.f, 14.f), TGunmetal, 0.8f, 0.4f);
	};

	switch (Style)
	{
	case ECBTurretStyle::Sentry:
	{
		Tripod(58.f, 42.f, 2.2f);
		Head->SetRelativeLocation(FVector(0.f, 0.f, 72.f));
		Part(Head, Cube, FVector(4.f, 0.f, 6.f), FRotator::ZeroRotator, FVector(46.f, 13.f, 15.f), TGunmetal, 0.75f, 0.45f);    // receiver
		Part(Head, Cube, FVector(-2.f, 0.f, 15.f), FRotator::ZeroRotator, FVector(14.f, 6.f, 5.f), TPolymer, 0.2f, 0.6f);      // optic / camera
		Part(Head, Sph, FVector(5.f, 0.f, 15.5f), FRotator::ZeroRotator, FVector(4.f), FLinearColor(0.01f, 0.01f, 0.015f), 0.9f, 0.05f);
		Part(Head, Cyl, FVector(40.f, 0.f, 6.f), FRotator(-90.f, 0.f, 0.f), FVector(6.f, 6.f, 22.f), TSteel, 0.85f, 0.35f);    // shroud
		Part(Head, Cyl, FVector(60.f, 0.f, 6.f), FRotator(-90.f, 0.f, 0.f), FVector(2.8f, 2.8f, 22.f), TGunmetal, 0.9f, 0.3f); // barrel
		Part(Head, Cube, FVector(2.f, -13.f, 2.f), FRotator::ZeroRotator, FVector(22.f, 10.f, 16.f), TOlive, 0.5f, 0.6f);       // ammo can
		MuzzleLocal = FVector(72.f, 0.f, 6.f);
		Glow->SetRelativeLocation(FVector(-10.f, 0.f, 15.f));
		Glow->SetLightColor(FLinearColor(1.f, 0.1f, 0.05f));
		Glow->SetIntensity(2.f);
		if (UStaticMesh* Box = CBProps::Load(TEXT("metal_toolbox")))
		{
			UStaticMeshComponent* T = Part(Root, Box, FVector(30.f, 35.f, 0.f), FRotator(0.f, 25.f, 0.f), FVector(100.f), FLinearColor::White, 0.f, 0.f);
			if (T) { T->EmptyOverrideMaterials(); T->SetRelativeScale3D(FVector(45.f / FMath::Max(1.f, Box->GetBoundingBox().GetSize().GetMax()))); }
		}
		break;
	}
	case ECBTurretStyle::HMG:
	{
		// M2 .50 on a low tripod: long perforated barrel jacket, spade grips, ammo can on the left
		Tripod(42.f, 55.f, 2.6f);
		Head->SetRelativeLocation(FVector(0.f, 0.f, 56.f));
		Part(Head, Cube, FVector(0.f, 0.f, 6.f), FRotator::ZeroRotator, FVector(62.f, 15.f, 18.f), TGunmetal, 0.75f, 0.5f);
		Part(Head, Cyl, FVector(46.f, 0.f, 8.f), FRotator(-90.f, 0.f, 0.f), FVector(8.f, 8.f, 32.f), TSteel, 0.8f, 0.45f);
		Part(Head, Cyl, FVector(82.f, 0.f, 8.f), FRotator(-90.f, 0.f, 0.f), FVector(3.6f, 3.6f, 50.f), TGunmetal, 0.9f, 0.3f);
		Part(Head, Cyl, FVector(110.f, 0.f, 8.f), FRotator(-90.f, 0.f, 0.f), FVector(6.f, 6.f, 7.f), TGunmetal, 0.9f, 0.3f);   // flash hider
		for (int32 s = -1; s <= 1; s += 2) Part(Head, Cyl, FVector(-36.f, s * 7.f, 6.f), FRotator::ZeroRotator, FVector(3.5f, 3.5f, 14.f), TPolymer, 0.1f, 0.8f);
		Part(Head, Cube, FVector(-4.f, 0.f, 17.f), FRotator::ZeroRotator, FVector(14.f, 4.f, 6.f), TGunmetal, 0.7f, 0.5f);     // rear sight
		MuzzleLocal = FVector(115.f, 0.f, 8.f);
		if (UStaticMesh* Box = CBProps::Load(TEXT("ammo_box")))
		{
			UStaticMeshComponent* A = Part(Head, Box, FVector(0.f, -24.f, -10.f), FRotator::ZeroRotator, FVector(100.f), FLinearColor::White, 0.f, 0.f);
			if (A) { A->EmptyOverrideMaterials(); A->SetRelativeScale3D(FVector(32.f / FMath::Max(1.f, Box->GetBoundingBox().GetSize().GetMax()))); }
		}
		break;
	}
	case ECBTurretStyle::ShockTrap:
	{
		// taser trap: weatherproof box on the ground, two electrode prongs, a blinking blue LED
		if (UStaticMesh* Box = CBProps::Load(TEXT("power_box_01")))
		{
			UStaticMeshComponent* B = Part(Root, Box, FVector::ZeroVector, FRotator::ZeroRotator, FVector(100.f), FLinearColor::White, 0.f, 0.f);
			if (B)
			{
				B->EmptyOverrideMaterials();
				const FBox BB = Box->GetBoundingBox();
				const float S = 34.f / FMath::Max(1.f, BB.GetSize().GetMax());
				B->SetRelativeScale3D(FVector(S));
				B->SetRelativeLocation(FVector(0.f, 0.f, -BB.Min.Z * S));
			}
		}
		else Part(Root, Cube, FVector(0.f, 0.f, 9.f), FRotator::ZeroRotator, FVector(30.f, 22.f, 18.f), FLinearColor(0.35f, 0.33f, 0.1f), 0.3f, 0.6f);
		for (int32 s = -1; s <= 1; s += 2)
		{
			Part(Root, Cyl, FVector(0.f, s * 8.f, 30.f), FRotator::ZeroRotator, FVector(1.2f, 1.2f, 18.f), TSteel, 0.9f, 0.25f);
			Part(Root, Sph, FVector(0.f, s * 8.f, 40.f), FRotator::ZeroRotator, FVector(2.4f), TSteel, 0.9f, 0.2f);
		}
		Head->SetRelativeLocation(FVector(0.f, 0.f, 40.f));
		MuzzleLocal = FVector::ZeroVector;
		Glow->SetLightColor(FLinearColor(0.4f, 0.7f, 1.f));
		Glow->SetIntensity(6.f);
		Glow->SetAttenuationRadius(120.f);
		break;
	}
	case ECBTurretStyle::Drone:
	case ECBTurretStyle::Escort:
	{
		if (UStaticMesh* RD = CBProps::LoadAll(TEXT("sf_recon_drone")).Num() > 0 ? CBProps::LoadAll(TEXT("sf_recon_drone"))[0] : nullptr)
		{
			// real quadcopter model (Sketchfab, CC BY) fitted to ~55 cm
			UStaticMeshComponent* Q = Part(Head, RD, FVector::ZeroVector, FRotator::ZeroRotator, FVector(100.f), FLinearColor::White, 0.f, 0.f);
			if (Q)
			{
				Q->EmptyOverrideMaterials();
				CBProps::AddParts(Q, TEXT("sf_recon_drone"));
				const FBox BB = CBProps::Bounds(TEXT("sf_recon_drone"));
				const float S = 55.f / FMath::Max(1.f, BB.GetSize().GetMax());
				Q->SetRelativeScale3D(FVector(S));
				Q->SetRelativeLocation(-BB.GetCenter() * S);
			}
			MuzzleLocal = FVector(12.f, 0.f, -8.f);
			Glow->SetRelativeLocation(FVector(-11.f, 0.f, 0.f));
			Glow->SetLightColor(Style == ECBTurretStyle::Escort ? FLinearColor(0.3f, 1.f, 0.4f) : FLinearColor(1.f, 0.1f, 0.05f));
			Glow->SetIntensity(4.f);
			Glow->SetAttenuationRadius(80.f);
			break;
		}
		// quadcopter: flat body, four arms on the diagonals, spinning props, camera gimbal underneath
		Part(Head, Cube, FVector::ZeroVector, FRotator::ZeroRotator, FVector(22.f, 14.f, 7.f), TPolymer, 0.2f, 0.5f);
		Part(Head, Cube, FVector(0.f, 0.f, 5.f), FRotator::ZeroRotator, FVector(12.f, 9.f, 4.f), FLinearColor(0.06f, 0.06f, 0.065f), 0.3f, 0.4f);
		for (int32 i = 0; i < 4; ++i)
		{
			const float Yaw = 45.f + 90.f * i;
			const FVector Dir = FRotator(0.f, Yaw, 0.f).Vector();
			Part(Head, Cyl, Dir * 14.f, FRotator(90.f, Yaw, 0.f), FVector(2.2f, 2.2f, 22.f), TPolymer, 0.2f, 0.5f);
			Part(Head, Cyl, Dir * 25.f + FVector(0.f, 0.f, 2.f), FRotator::ZeroRotator, FVector(4.f, 4.f, 5.f), TGunmetal, 0.8f, 0.4f); // motor
			if (UStaticMeshComponent* P = Part(Head, Cube, Dir * 25.f + FVector(0.f, 0.f, 5.f), FRotator::ZeroRotator, FVector(26.f, 2.2f, 0.4f), FLinearColor(0.05f, 0.05f, 0.05f), 0.1f, 0.5f))
				Rotors.Add(P);
		}
		Part(Head, Sph, FVector(8.f, 0.f, -6.f), FRotator::ZeroRotator, FVector(6.f), TPolymer, 0.2f, 0.3f);
		Part(Head, Sph, FVector(10.5f, 0.f, -6.f), FRotator::ZeroRotator, FVector(2.5f), FLinearColor(0.01f, 0.01f, 0.02f), 0.9f, 0.05f);
		MuzzleLocal = FVector(12.f, 0.f, -8.f);
		Glow->SetRelativeLocation(FVector(-11.f, 0.f, 0.f));
		Glow->SetLightColor(Style == ECBTurretStyle::Escort ? FLinearColor(0.3f, 1.f, 0.4f) : FLinearColor(1.f, 0.1f, 0.05f));
		Glow->SetIntensity(4.f);
		Glow->SetAttenuationRadius(80.f);
		break;
	}
	}
}

void ACBTurret::Init(AActor* InOwnerPawn, float InDamage, float InInterval, float InRange, int32 InChain, float InLifetime, const FLinearColor& InColor, bool bInDrone, float InOrbitAngle, ECBTurretStyle InStyle)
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
	Style = bInDrone ? ECBTurretStyle::Escort : InStyle;
	HoverAt = GetActorLocation();
	Build();
	// set-up dust where it touches down; drones spin up with a short whir
	if (Style == ECBTurretStyle::Drone || Style == ECBTurretStyle::Escort)
	{
		UCBAudio::Play(this, TEXT("weapons/switch"), GetActorLocation(), 0.5f, 1.8f);
	}
	else
	{
		ACBVfx::Ring(this, GetActorLocation() + FVector(0.f, 0.f, 4.f), 90.f, ECBVfxKind::Dust);
		UCBAudio::Play(this, TEXT("weapons/reload"), GetActorLocation(), 0.8f, 0.7f);
	}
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
	const bool bAir = Style == ECBTurretStyle::Drone || Style == ECBTurretStyle::Escort;
	if (Age >= Lifetime || (bDrone && !OwnerPawn.IsValid()))
	{
		// packs up: a puff of dust / the drone flies off
		ACBVfx::Burst(this, GetActorLocation(), bAir ? ECBVfxKind::Smoke : ECBVfxKind::Dust, 60.f, 6);
		Destroy();
		return;
	}
	for (UStaticMeshComponent* R : Rotors) if (R) R->AddRelativeRotation(FRotator(0.f, 2400.f * DeltaSeconds, 0.f));
	if (Style == ECBTurretStyle::ShockTrap) Glow->SetIntensity(FMath::Frac(Age * 1.5f) < 0.15f ? 14.f : 1.f);

	if (Style == ECBTurretStyle::Escort)
	{
		if (AActor* O = OwnerPawn.Get())
		{
			OrbitAngle += DeltaSeconds * 70.f;
			const FVector Off = FRotator(0.f, OrbitAngle, 0.f).RotateVector(FVector(220.f, 0.f, 0.f));
			SetActorLocation(O->GetActorLocation() + Off + FVector(0.f, 0.f, 170.f + 12.f * FMath::Sin(Age * 2.3f)));
		}
	}
	else if (Style == ECBTurretStyle::Drone)
	{
		// climbs to ~3 m over the spot, holds with a little drift
		const float Climb = FMath::Clamp(Age / 1.2f, 0.f, 1.f);
		SetActorLocation(HoverAt + FVector(FMath::Sin(Age * 0.7f) * 25.f, FMath::Cos(Age * 0.9f) * 25.f, 40.f + 260.f * Climb + 8.f * FMath::Sin(Age * 3.f)));
	}

	const FVector MuzzleW = Head->GetComponentTransform().TransformPosition(MuzzleLocal);
	TArray<ACBZombie*> Hit;
	ACBZombie* T = FindTarget(MuzzleW, Range, Hit);
	if (!T) return;

	const FVector Aim = T->GetActorLocation() + FVector(0.f, 0.f, 40.f) - MuzzleW;
	if (Style != ECBTurretStyle::ShockTrap)
	{
		const FRotator Want(bAir ? FMath::Clamp(Aim.Rotation().Pitch * 0.3f, -20.f, 0.f) : 0.f, Aim.Rotation().Yaw, 0.f);
		Head->SetWorldRotation(FMath::RInterpTo(Head->GetComponentRotation(), Want, DeltaSeconds, 10.f));
	}

	if (Age < NextShot || Age < 0.8f) return;
	NextShot = Age + Interval;

	AController* ShooterController = nullptr;
	if (APawn* P = Cast<APawn>(OwnerPawn.Get())) ShooterController = P->GetController();

	FVector From = MuzzleW;
	ACBZombie* Cur = T;
	for (int32 i = 0; i <= Chain && Cur; ++i)
	{
		const FVector To = Cur->GetActorLocation() + FVector(0.f, 0.f, 30.f);
		if (Style == ECBTurretStyle::ShockTrap)
		{
			// short jittery arcs, white-blue
			ACBVfx::Lightning(this, From, To, FLinearColor(0.75f, 0.88f, 1.f), 1.6f);
			ACBVfx::Burst(this, To, ECBVfxKind::Shock, 35.f, 4);
			if (i == 0) UCBAudio::Play(this, TEXT("weapons/empty"), From, 0.7f, 2.2f);
		}
		else
		{
			// tracer + muzzle flash, gun report
			const FVector Dir = (To - From).GetSafeNormal();
			ACBFx::SpawnBeam(GetWorld(), From, To, Style == ECBTurretStyle::HMG ? 0.9f : 0.5f, FLinearColor(1.f, 0.78f, 0.45f), 0.03f, 0.f);
			if (i == 0)
			{
				ACBVfx::MuzzleBurst(this, From, Dir, FLinearColor(1.f, 0.7f, 0.35f), Style == ECBTurretStyle::HMG ? 1.2f : (bAir ? 0.4f : 0.7f));
				UCBAudio::Play(this, UCBAudio::Variant(this, TEXT("weapons/rifle"), 3), From, Style == ECBTurretStyle::HMG ? 0.9f : 0.6f, Style == ECBTurretStyle::HMG ? 0.7f : (bAir ? 1.3f : 1.f));
			}
			ACBVfx::Impact(this, To, -Dir, true);
		}
		UGameplayStatics::ApplyDamage(Cur, Damage, ShooterController, OwnerPawn.Get(), UDamageType::StaticClass());
		Hit.Add(Cur);
		From = To;
		Cur = FindTarget(To, 900.f, Hit);
	}
}
