#include "CBVehicleAssist.h"

#include "CBAudio.h"
#include "CBCharacter.h"
#include "CBFx.h"
#include "CBPropActor.h"
#include "CBVfx.h"
#include "CBZombie.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

static UStaticMesh* VA_Shape(const TCHAR* N)
{
	return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), N, N));
}

ACBVehicleAssist::ACBVehicleAssist()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Body = CreateDefaultSubobject<USceneComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
}

ECBVehicleAssistKind ACBVehicleAssist::KindFor(ECBOperator Op)
{
	switch (Op)
	{
	case ECBOperator::Warden: return ECBVehicleAssistKind::PatrolHeli;
	case ECBOperator::Ironclad: return ECBVehicleAssistKind::RoadRam;
	case ECBOperator::Reis: return ECBVehicleAssistKind::Technical;
	case ECBOperator::Kasap: return ECBVehicleAssistKind::Harvester;
	case ECBOperator::Breaker: return ECBVehicleAssistKind::Minibus;
	case ECBOperator::Sahin: case ECBOperator::Ghost: return ECBVehicleAssistKind::ArmedDrone;
	case ECBOperator::Spark: return ECBVehicleAssistKind::BucketTruck;
	case ECBOperator::Tox: return ECBVehicleAssistKind::SprayTruck;
	case ECBOperator::Cadi: return ECBVehicleAssistKind::Ambulance;
	case ECBOperator::Havoc: return ECBVehicleAssistKind::FireTruck;
	case ECBOperator::Valkyrie: return ECBVehicleAssistKind::MedHeli;
	default: return ECBVehicleAssistKind::PatrolHeli;
	}
}

float ACBVehicleAssist::PassiveInterval(ECBOperator Op)
{
	switch (KindFor(Op))
	{
	case ECBVehicleAssistKind::PatrolHeli: return 38.f;
	case ECBVehicleAssistKind::RoadRam: return 55.f;
	case ECBVehicleAssistKind::Technical: return 48.f;
	case ECBVehicleAssistKind::ArmedDrone: return 28.f;
	case ECBVehicleAssistKind::MedHeli: return 50.f;
	case ECBVehicleAssistKind::Ambulance: return 45.f;
	default: return 42.f;
	}
}

ACBVehicleAssist* ACBVehicleAssist::SpawnFor(ACBCharacter* InCaller, bool bActiveIn)
{
	if (!InCaller || !InCaller->GetWorld()) return nullptr;
	const ECBVehicleAssistKind K = KindFor(InCaller->GetOperator());
	if (!HasRealModel(K)) return nullptr;
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACBVehicleAssist* V = InCaller->GetWorld()->SpawnActor<ACBVehicleAssist>(ACBVehicleAssist::StaticClass(), FTransform(InCaller->GetActorLocation()), P);
	if (V) V->Begin(InCaller, K, bActiveIn, 0.f);
	// Warden: two gunships, side by side (web: twin lane strafe)
	if (V && K == ECBVehicleAssistKind::PatrolHeli)
	{
		if (ACBVehicleAssist* V2 = InCaller->GetWorld()->SpawnActor<ACBVehicleAssist>(ACBVehicleAssist::StaticClass(), FTransform(InCaller->GetActorLocation()), P))
			V2->Begin(InCaller, K, bActiveIn, 700.f);
	}
	return V;
}

FVector ACBVehicleAssist::GroundNear(const FVector& P) const
{
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CBVehGround), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, P + FVector(0.f, 0.f, 800.f), P - FVector(0.f, 0.f, 4000.f), ECC_Visibility, Q))
		return Hit.ImpactPoint;
	return FVector(P.X, P.Y, 0.f);
}

UStaticMeshComponent* ACBVehicleAssist::Part(UStaticMesh* M, const FVector& Loc, const FRotator& Rot, const FVector& ScaleM, const FLinearColor& Color)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetupAttachment(Body);
	C->SetStaticMesh(M);
	C->SetRelativeLocation(Loc * 100.f);
	C->SetRelativeRotation(Rot);
	C->SetRelativeScale3D(ScaleM);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(true);
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		if (UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Base, C))
		{
			Mid->SetVectorParameterValue(TEXT("Color"), Color);
			C->SetMaterial(0, Mid);
		}
	}
	C->RegisterComponent();
	return C;
}

bool ACBVehicleAssist::HasRealModel(ECBVehicleAssistKind K)
{
	// No primitive cube/sphere stand-ins (user rule): only kinds with an imported real model may spawn.
	// Ground vehicles wait for their Sketchfab models (plan 16.4).
	return ModelFor(K) != nullptr && CBProps::Load(ModelFor(K)) != nullptr;
}

const TCHAR* ACBVehicleAssist::ModelFor(ECBVehicleAssistKind K)
{
	switch (K)
	{
	case ECBVehicleAssistKind::PatrolHeli: return TEXT("sf_apache");
	case ECBVehicleAssistKind::MedHeli: return TEXT("sf_huey");
	case ECBVehicleAssistKind::ArmedDrone: return TEXT("sf_recon_drone");
	default: return nullptr;
	}
}

void ACBVehicleAssist::BuildBody()
{
	const TCHAR* Name = ModelFor(Kind);
	UStaticMesh* M = Name ? CBProps::Load(Name) : nullptr;
	if (!M) return;
	const bool bHeli = Kind != ECBVehicleAssistKind::ArmedDrone;
	const FBox B = CBProps::Bounds(Name);
	const float SizeCm = bHeli ? 1650.f : 260.f;
	const float S = SizeCm / FMath::Max(1.f, B.GetSize().GetMax());
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetupAttachment(Body);
	C->SetStaticMesh(M);
	C->SetRelativeScale3D(FVector(S));
	C->SetRelativeLocation(-B.GetCenter() * S);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(true);
	C->RegisterComponent();
	CBProps::AddParts(C, Name);
	if (bHeli)
	{
		Alt = bActive ? 2600.f : 3000.f; // above the rooftops
		Speed = bActive ? 1500.f : 1100.f;
	}
	else
	{
		Alt = bActive ? 2800.f : 3200.f;
		Speed = 1600.f;
	}
}

void ACBVehicleAssist::Begin(ACBCharacter* InCaller, ECBVehicleAssistKind InKind, bool bActiveIn, float LaneOffset)
{
	Caller = InCaller;
	Kind = InKind;
	bActive = bActiveIn;
	BuildBody();

	Target = GroundNear(InCaller->GetActorLocation() + InCaller->GetActorForwardVector().GetSafeNormal2D() * (bActive ? 900.f : 500.f));
	Dir = InCaller->GetActorForwardVector().GetSafeNormal2D();
	if (Dir.IsNearlyZero()) Dir = FVector::ForwardVector;
	const FVector Side = FVector::CrossProduct(Dir, FVector::UpVector);
	const bool bAir = Kind == ECBVehicleAssistKind::PatrolHeli || Kind == ECBVehicleAssistKind::MedHeli || Kind == ECBVehicleAssistKind::ArmedDrone;
	if (!bAir)
	{
		// road pass: come from the side
		Dir = Side;
	}
	if (LaneOffset != 0.f)
	{
		Target += Side * LaneOffset;
		Alt += 120.f;
	}
	Start = Target - Dir * (bActive ? 4500.f : 3200.f) + FVector(0.f, 0.f, Alt);
	Exit = Target + Dir * (bActive ? 5200.f : 3800.f) + FVector(0.f, 0.f, Alt);
	SetActorLocation(Start);
	Body->SetWorldRotation(Dir.Rotation());
	Phase = ECBVehiclePhase::Approach;
	PhaseEnd = GetWorld()->GetTimeSeconds() + (FVector::Dist(Start, Target + FVector(0.f, 0.f, Alt)) / Speed);
	Age = 0.f;

	const TCHAR* Sfx = bAir ? TEXT("support/heli") : TEXT("support/jet");
	UCBAudio::Play(this, Sfx, Target + FVector(0.f, 0.f, 200.f), bActive ? 1.2f : 0.7f, bAir ? 0.85f : 0.55f);
	if (Kind == ECBVehicleAssistKind::Ambulance || Kind == ECBVehicleAssistKind::FireTruck)
		UCBAudio::Play(this, TEXT("weapons/switch"), Target, 0.9f, 0.4f);
}

void ACBVehicleAssist::CrushNearby(float Radius, float Damage)
{
	for (TActorIterator<ACBZombie> It(GetWorld()); It; ++It)
	{
		if (It->IsDead()) continue;
		if (FVector::Dist2D(GetActorLocation(), It->GetActorLocation()) > Radius) continue;
		if (Crushed.Contains(*It)) continue;
		Crushed.Add(*It);
		UGameplayStatics::ApplyDamage(*It, Damage, Caller ? Caller->GetController() : nullptr, this, UDamageType::StaticClass());
		It->ApplyKnock(Dir * 700.f + FVector(0.f, 0.f, 220.f));
		ACBVfx::Burst(this, It->GetActorLocation(), ECBVfxKind::Dust, 70.f, 5);
	}
}

void ACBVehicleAssist::WorkPulse()
{
	const FVector At = GetActorLocation();
	switch (Kind)
	{
	case ECBVehicleAssistKind::PatrolHeli:
	case ECBVehicleAssistKind::ArmedDrone:
	{
		ACBZombie* Best = nullptr;
		float BestD = 1800.f;
		for (TActorIterator<ACBZombie> It(GetWorld()); It; ++It)
		{
			if (It->IsDead()) continue;
			const float D = FVector::Dist(At, It->GetActorLocation());
			if (D < BestD) { BestD = D; Best = *It; }
		}
		if (Best)
		{
			ACBFx::SpawnBeam(GetWorld(), At - FVector(0.f, 0.f, 40.f), Best->GetActorLocation() + FVector(0.f, 0.f, 40.f), 2.5f, FLinearColor(1.f, 0.85f, 0.4f), 0.08f);
			UGameplayStatics::ApplyDamage(Best, bActive ? 55.f : 22.f, Caller ? Caller->GetController() : nullptr, this, UDamageType::StaticClass());
			UCBAudio::Play(this, TEXT("weapons/rifle"), At, 0.35f, 1.2f);
		}
		break;
	}
	case ECBVehicleAssistKind::RoadRam:
	case ECBVehicleAssistKind::Minibus:
	case ECBVehicleAssistKind::Harvester:
	case ECBVehicleAssistKind::Technical:
		CrushNearby(bActive ? 220.f : 160.f, bActive ? 180.f : 70.f);
		if (Kind == ECBVehicleAssistKind::Technical && bActive)
		{
			ACBZombie* Z = nullptr;
			float Best = 1400.f;
			for (TActorIterator<ACBZombie> It(GetWorld()); It; ++It)
			{
				if (It->IsDead()) continue;
				const float D = FVector::Dist(At, It->GetActorLocation());
				if (D < Best) { Best = D; Z = *It; }
			}
			if (Z)
			{
				ACBFx::SpawnBeam(GetWorld(), At + FVector(0.f, 0.f, 180.f), Z->GetActorLocation(), 3.f, FLinearColor(1.f, 0.9f, 0.5f), 0.07f);
				UGameplayStatics::ApplyDamage(Z, 40.f, Caller ? Caller->GetController() : nullptr, this, UDamageType::StaticClass());
			}
		}
		break;
	case ECBVehicleAssistKind::Ambulance:
	case ECBVehicleAssistKind::MedHeli:
		if (Caller) Caller->HealFraction(bActive ? 0.12f : 0.04f);
		ACBVfx::Burst(this, Caller ? Caller->GetActorLocation() : At, ECBVfxKind::Heal, 80.f, 8);
		break;
	case ECBVehicleAssistKind::SprayTruck:
		ACBVfx::Burst(this, At, ECBVfxKind::Toxic, 140.f, 10);
		for (TActorIterator<ACBZombie> It(GetWorld()); It; ++It)
		{
			if (!It->IsDead() && FVector::Dist2D(At, It->GetActorLocation()) < 500.f)
				It->ApplyStatus(ECBStatus::Toxin, 2.f, 3.f);
		}
		break;
	case ECBVehicleAssistKind::FireTruck:
		ACBVfx::Burst(this, At + Dir * 200.f, ECBVfxKind::Cryo, 160.f, 12);
		CrushNearby(280.f, 40.f);
		break;
	case ECBVehicleAssistKind::BucketTruck:
		ACBVfx::Flash(this, At + FVector(0.f, 0.f, 300.f), FLinearColor(1.f, 0.95f, 0.7f), 4000.f, 1800.f, 0.4f);
		for (TActorIterator<ACBZombie> It(GetWorld()); It; ++It)
		{
			if (!It->IsDead() && FVector::Dist2D(At, It->GetActorLocation()) < 700.f)
				It->ApplyStatus(ECBStatus::Chill, 2.5f, 2.5f);
		}
		break;
	default: break;
	}
}

void ACBVehicleAssist::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	const float Now = GetWorld()->GetTimeSeconds();

	if (SpinA) SpinA->AddLocalRotation(FRotator(0.f, (Kind == ECBVehicleAssistKind::ArmedDrone ? 0.f : 1400.f) * DeltaSeconds, Kind == ECBVehicleAssistKind::ArmedDrone ? 2200.f * DeltaSeconds : 0.f));
	if (SpinB)
	{
		if (Alt > 10.f) SpinB->AddLocalRotation(FRotator(0.f, 0.f, 2400.f * DeltaSeconds));
		else SpinB->AddLocalRotation(FRotator(0.f, Speed * 0.2f * DeltaSeconds, 0.f));
	}

	const FVector Goal = (Phase == ECBVehiclePhase::Leave) ? Exit : (Target + FVector(0.f, 0.f, Alt));
	const FVector Cur = GetActorLocation();
	FVector Next = FMath::VInterpConstantTo(Cur, Goal, DeltaSeconds, Speed);
	if (Alt < 10.f) Next.Z = GroundNear(Next).Z + 90.f;
	SetActorLocation(Next);
	const FVector MoveDir = (Goal - Cur).GetSafeNormal2D();
	if (!MoveDir.IsNearlyZero()) Body->SetWorldRotation(FMath::RInterpTo(Body->GetComponentRotation(), MoveDir.Rotation(), DeltaSeconds, 4.f));

	if (Phase == ECBVehiclePhase::Approach && Now >= PhaseEnd)
	{
		Phase = ECBVehiclePhase::Work;
		PhaseEnd = Now + (bActive ? 6.5f : 2.8f);
		NextWork = Now;
		ACBVfx::Ring(this, Target + FVector(0.f, 0.f, 10.f), 180.f, ECBVfxKind::Dust);
	}
	else if (Phase == ECBVehiclePhase::Work)
	{
		if (Now >= NextWork)
		{
			NextWork = Now + (bActive ? 0.35f : 0.7f);
			WorkPulse();
		}
		if (Now >= PhaseEnd)
		{
			Phase = ECBVehiclePhase::Leave;
			PhaseEnd = Now + FVector::Dist(GetActorLocation(), Exit) / Speed + 0.2f;
		}
	}
	else if (Phase == ECBVehiclePhase::Leave && Now >= PhaseEnd)
	{
		Phase = ECBVehiclePhase::Done;
		Destroy();
	}
}
