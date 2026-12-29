#include "CBVehicleAssist.h"

#include "CBAudio.h"
#include "CBCharacter.h"
#include "CBFx.h"
#include "CBPropActor.h"
#include "CBVfx.h"
#include "CBZombie.h"

#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Engine/StaticMesh.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

// A23.1: assist damage scales with how much the zombie's health was scaled from its base (difficulty x wave) so the
// helicopters / vehicles stay lethal on Kıyamet and late waves; an active (B) call hits 1.5x inside its marked area.
static float CBAssistScale(const AActor* Victim, const FVector& Mark, bool bActiveCall)
{
	const ACBZombie* Z = Cast<ACBZombie>(Victim);
	if (!Z) return 1.f;
	const float Base = CBData::GetZombieStats(Z->GetKind()).Health;
	const float HpScale = Base > 1.f ? FMath::Clamp(Z->Stats.Health / Base, 1.f, 10.f) : 1.f;
	const float Area = (bActiveCall && FVector::Dist2D(Z->GetActorLocation(), Mark) <= 900.f) ? 1.5f : 1.f;
	return HpScale * Area;
}

static void CBAssistRadial(UWorld* W, float Dmg, const FVector& At, float Radius, AActor* Causer, AController* Inst, const FVector& Mark, bool bActiveCall)
{
	if (!W) return;
	for (TActorIterator<ACBZombie> It(W); It; ++It)
	{
		ACBZombie* Z = *It;
		if (!Z || Z->IsDead()) continue;
		const FVector L = Z->GetActorLocation();
		const float D = FVector::Dist2D(L, At);
		if (D > Radius || FMath::Abs(L.Z - At.Z) > 450.f) continue;
		const float Falloff = FMath::GetMappedRangeValueClamped(FVector2D(Radius * 0.35f, Radius), FVector2D(1.f, 0.6f), D);
		UGameplayStatics::ApplyDamage(Z, Dmg * Falloff * CBAssistScale(Z, Mark, bActiveCall), Inst, Causer, UDamageType::StaticClass());
	}
}

// A22.1: roll every split-out wheel (pivots tagged by CBProps::AddParts) by the distance moved along the body's
// forward. Models are nose +Y / up +Z, so rolling forward turns a wheel negatively about its axle.
static void CBRollWheels(AActor* Owner, float MovedCm)
{
	if (!Owner || FMath::Abs(MovedCm) < 0.01f) return;
	TArray<USceneComponent*> Comps;
	Owner->GetComponents(Comps);
	for (USceneComponent* P : Comps)
	{
		if (!P || P->ComponentTags.Num() < 3 || P->ComponentTags[0] != TEXT("cb_wheel")) continue;
		const FString RT = P->ComponentTags[1].ToString(), AT = P->ComponentTags[2].ToString();
		const float RLocal = FCString::Atof(*RT.RightChop(5)) * 0.1f;
		const int32 Axle = FCString::Atoi(*AT.RightChop(5));
		const float RWorld = RLocal * P->GetComponentScale().GetMax();
		if (RWorld < 1.f) continue;
		const FVector Axis = Axle == 1 ? FVector::YAxisVector : (Axle == 2 ? FVector::ZAxisVector : FVector::XAxisVector);
		P->AddLocalRotation(FQuat(Axis, -MovedCm / RWorld));
	}
}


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
	case ECBVehicleAssistKind::PatrolHeli: return 35.f;
	case ECBVehicleAssistKind::RoadRam: return 50.f;
	case ECBVehicleAssistKind::Technical: return 45.f;
	case ECBVehicleAssistKind::ArmedDrone: return 18.f; // A24.4
	case ECBVehicleAssistKind::MedHeli: return 40.f;    // more frequent heals
	case ECBVehicleAssistKind::Ambulance: return 35.f;  // more frequent heals
	case ECBVehicleAssistKind::SprayTruck: return 45.f;
	case ECBVehicleAssistKind::FireTruck: return 50.f;
	case ECBVehicleAssistKind::BucketTruck: return 55.f;
	case ECBVehicleAssistKind::Harvester: return 50.f;
	case ECBVehicleAssistKind::Minibus: return 45.f;
	default: return 42.f;
	}
}

ACBVehicleAssist* ACBVehicleAssist::SpawnFor(ACBCharacter* InCaller, bool bActiveIn)
{
	if (!InCaller || !InCaller->GetWorld()) return nullptr;
	const ECBVehicleAssistKind K = KindFor(InCaller->GetOperator());
	if (!HasRealModel(K)) return nullptr;
	// A39: a gunship over a closed building sees nobody (its bullets ended on the roof): the radio support takes over there
	if (CBData::IsIndoor(InCaller->GetWorld()) && (K == ECBVehicleAssistKind::PatrolHeli || K == ECBVehicleAssistKind::ArmedDrone)) return nullptr;
	// A24.4: the road vehicles (ram, technical, harvester, dolmuş, bucket / spray / fire truck) were replaced by
	// passive air / artillery support (CBCharacter); only the aircraft and the healers still fly in
	if (!bActiveIn && K != ECBVehicleAssistKind::PatrolHeli && K != ECBVehicleAssistKind::ArmedDrone
		&& K != ECBVehicleAssistKind::MedHeli && K != ECBVehicleAssistKind::Ambulance) return nullptr;
	// one flight at a time per caller: a passive flyby never stacks on another aircraft,
	// an active call sends the passive one home so the sky does not fill with copies
	for (TActorIterator<ACBVehicleAssist> It(InCaller->GetWorld()); It; ++It)
	{
		if (It->Caller != InCaller || It->Phase == ECBVehiclePhase::Done) continue;
		if (!bActiveIn) return nullptr;
		if (It->bActive) return *It; // already on station: no second flight, no fallback heli either
		It->Phase = ECBVehiclePhase::Leave;
		It->PhaseEnd = It->GetWorld()->GetTimeSeconds() + 14.f;
	}
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACBVehicleAssist* V = InCaller->GetWorld()->SpawnActor<ACBVehicleAssist>(ACBVehicleAssist::StaticClass(), FTransform(InCaller->GetActorLocation()), P);
	if (V && !V->Begin(InCaller, K, bActiveIn, 0.f)) { V->Destroy(); return nullptr; }
	// Warden's active call: a second gunship takes the opposite side of the target (crossfire), never stacked on the lead
	if (V && K == ECBVehicleAssistKind::PatrolHeli && bActiveIn)
	{
		if (ACBVehicleAssist* V2 = InCaller->GetWorld()->SpawnActor<ACBVehicleAssist>(ACBVehicleAssist::StaticClass(), FTransform(InCaller->GetActorLocation()), P))
			if (!V2->Begin(InCaller, K, bActiveIn, 1.f)) V2->Destroy();
	}
	return V;
}

FVector ACBVehicleAssist::GroundNear(const FVector& P) const
{
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CBVehGround), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, P + FVector(0.f, 0.f, CBData::IsIndoor(GetWorld()) ? 60.f : 800.f), P - FVector(0.f, 0.f, 4000.f), ECC_Visibility, Q))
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
	case ECBVehicleAssistKind::RoadRam: return TEXT("sf_mrap");            // Oshkosh M-ATV
	case ECBVehicleAssistKind::Technical: return TEXT("sf_technical");     // armed L200 pickup
	case ECBVehicleAssistKind::SprayTruck: return TEXT("sf_technical");
	case ECBVehicleAssistKind::Harvester: return TEXT("sf_harvester");     // John Deere combine
	case ECBVehicleAssistKind::Minibus: return TEXT("sf_minibus");         // Sprinter dolmuş
	case ECBVehicleAssistKind::BucketTruck: return TEXT("sf_bucket_truck");
	case ECBVehicleAssistKind::Ambulance: return TEXT("sf_ambulance");
	case ECBVehicleAssistKind::FireTruck: return TEXT("sf_firetruck");     // Ural fire engine
	default: return nullptr;
	}
}

void ACBVehicleAssist::BuildBody()
{
	const TCHAR* Name = ModelFor(Kind);
	UStaticMesh* M = Name ? CBProps::Load(Name) : nullptr;
	if (!M) return;
	const bool bAirKind = IsAir();
	const bool bHeli = bAirKind && Kind != ECBVehicleAssistKind::ArmedDrone;
	const FBox B = CBProps::Bounds(Name);
	// ground vehicles were normalised to their real size (metres -> cm on import): keep it
	const float SizeCm = bHeli ? 1650.f : (bAirKind ? 260.f : B.GetSize().GetMax());
	const float S = SizeCm / FMath::Max(1.f, B.GetSize().GetMax());
	const FRotator Nose(0.f, CBProps::NoseYaw(Name), 0.f);
	ModelExt = Nose.RotateVector(B.GetSize() * S).GetAbs(); // body frame: X = length, Y = width
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetupAttachment(Body);
	C->SetStaticMesh(M);
	C->SetRelativeScale3D(FVector(S));
	C->SetRelativeRotation(Nose);
	// aircraft: centred on the actor; ground vehicles: actor = centre of the wheelbase on the road
	C->SetRelativeLocation(Nose.RotateVector(bAirKind ? -B.GetCenter() * S : -FVector(B.GetCenter().X, B.GetCenter().Y, B.Min.Z) * S));
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(true);
	C->RegisterComponent();
	CBProps::AddParts(C, Name);
	ModelLenCm = bAirKind ? SizeCm : ModelExt.X;
	AddAirExtras(ModelLenCm);
	if (!bAirKind)
	{
		Alt = 0.f;
		switch (Kind)
		{
		case ECBVehicleAssistKind::Harvester: Speed = 650.f; break;
		case ECBVehicleAssistKind::BucketTruck: case ECBVehicleAssistKind::FireTruck: Speed = 1000.f; break;
		case ECBVehicleAssistKind::RoadRam: Speed = 1250.f; break;
		case ECBVehicleAssistKind::Ambulance: Speed = 1500.f; break;
		default: Speed = 1350.f; break;
		}
		if (!bActive) Speed *= 1.15f;
	}
	else if (bHeli)
	{
		Alt = bActive ? 2600.f : 3000.f; // above the rooftops
		Speed = bActive ? 2400.f : 2000.f; // cruise; the flight model slows down to hover on station
	}
	else
	{
		Alt = bActive ? 2800.f : 3200.f;
		Speed = 1600.f;
	}
}

bool ACBVehicleAssist::Begin(ACBCharacter* InCaller, ECBVehicleAssistKind InKind, bool bActiveIn, float LaneOffset)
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
	if (bAir)
	{
		Seed = FMath::FRandRange(0.f, 100.f);
		Alt = Alt + (LaneOffset != 0.f ? 350.f : 0.f) - (LaneOffset != 0.f ? 120.f : 0.f);
		OrbitRadius = Kind == ECBVehicleAssistKind::MedHeli ? 900.f : (Kind == ECBVehicleAssistKind::ArmedDrone ? 1200.f : (bActive ? 2400.f : 2900.f));
		OrbitDir = FMath::RandBool() ? 1.f : -1.f;
		// hold point: off to one side of the caller's view so the gunship is visible, wingman on the far side
		const float Base = Dir.Rotation().Yaw + 180.f + (FMath::RandBool() ? 55.f : -55.f);
		OrbitAngle = Base + (LaneOffset != 0.f ? 150.f : 0.f);
		const FVector Hold = Target + FRotator(0.f, OrbitAngle, 0.f).Vector() * OrbitRadius;
		const FVector In = (Hold - Target).GetSafeNormal2D();
		Start = Hold + In * (bActive ? 9000.f : 7000.f) + FVector(0.f, 0.f, Alt + 600.f) + (LaneOffset != 0.f ? In * 2500.f : FVector::ZeroVector);
		Exit = Target - In * 14000.f + FVector(0.f, 0.f, Alt + 1800.f);
		SetActorLocation(Start);
		Vel = -In * Speed * 0.9f;
		Att = FRotator(-8.f, (-In).Rotation().Yaw, 0.f);
		Body->SetWorldRotation(Att);
		Phase = ECBVehiclePhase::Approach;
		PhaseEnd = GetWorld()->GetTimeSeconds() + 40.f; // safety; the flight model decides when it is on station
		Age = 0.f;
		RocketSalvos = (bActive && Kind == ECBVehicleAssistKind::PatrolHeli) ? 2 : 0;
		return true;
	}
	// ground: only drive where a street actually runs through (no driving through houses)
	if (!PickRoadLane(bActive ? 4500.f : 3500.f, FMath::Max(ModelExt.Y, 180.f) * 0.5f) && !PickRoadLane(2200.f, FMath::Max(ModelExt.Y, 180.f) * 0.5f))
		return false;
	SetActorLocation(Start);
	Body->SetWorldRotation(Dir.Rotation());
	Phase = ECBVehiclePhase::Approach;
	PhaseEnd = GetWorld()->GetTimeSeconds() + (FVector::Dist(Start, Target + FVector(0.f, 0.f, Alt)) / Speed);
	Age = 0.f;

	const TCHAR* Sfx = bAir ? TEXT("support/heli") : TEXT("support/jet");
	UCBAudio::Play(this, Sfx, Target + FVector(0.f, 0.f, 200.f), bActive ? 1.2f : 0.7f, bAir ? 0.85f : 0.55f);
	if (Kind == ECBVehicleAssistKind::Ambulance || Kind == ECBVehicleAssistKind::FireTruck)
		UCBAudio::Play(this, TEXT("weapons/switch"), Target, 0.9f, 0.4f);
	return true;
}

bool ACBVehicleAssist::PickRoadLane(float HalfLen, float HalfWidth)
{
	UWorld* W = GetWorld();
	const float TargetZ = Target.Z;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CBVehLane), false, this);
	if (Caller) Q.AddIgnoredActor(Caller);
	const FCollisionShape Box = FCollisionShape::MakeBox(FVector(60.f, HalfWidth, 90.f));
	const float Base = Dir.Rotation().Yaw + 90.f + (FMath::RandBool() ? 0.f : 180.f);
	static const float Offs[] = { 0.f, 180.f, 90.f, 270.f, 45.f, 225.f, 135.f, 315.f };
	for (float O : Offs)
	{
		const FVector D = FRotator(0.f, Base + O, 0.f).Vector();
		const FVector A = GroundNear(Target - D * HalfLen), Bp = GroundNear(Target + D * HalfLen);
		if (FMath::Abs(A.Z - TargetZ) > 250.f || FMath::Abs(Bp.Z - TargetZ) > 250.f) continue; // ramps / rooftops / holes
		// a box the size of the vehicle body must pass from one end to the other at bumper height
		const FVector Up(0.f, 0.f, 140.f);
		if (W->SweepTestByChannel(A + Up, Bp + Up, FRotationMatrix::MakeFromX(D).ToQuat(), ECC_WorldStatic, Box, Q)) continue;
		Dir = D;
		Start = A;
		Exit = Bp;
		return true;
	}
	return false;
}

void ACBVehicleAssist::CrushNearby(float Radius, float Damage)
{
	for (TActorIterator<ACBZombie> It(GetWorld()); It; ++It)
	{
		if (It->IsDead()) continue;
		if (FVector::Dist2D(GetActorLocation(), It->GetActorLocation()) > Radius) continue;
		if (Crushed.Contains(*It)) continue;
		Crushed.Add(*It);
		UGameplayStatics::ApplyDamage(*It, Damage * CBAssistScale(*It, Target, bActive), Caller ? Caller->GetController() : nullptr, this, UDamageType::StaticClass());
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
	{
		// Active: 2 gunships crossfire, Passive: single heli strafe
		ACBZombie* Best = nullptr;
		float BestD = 2000.f;
		for (TActorIterator<ACBZombie> It(GetWorld()); It; ++It)
		{
			if (It->IsDead()) continue;
			const float D = FVector::Dist(At, It->GetActorLocation());
			if (D < BestD) { BestD = D; Best = *It; }
		}
		if (Best)
		{
			ACBFx::SpawnBeam(GetWorld(), At - FVector(0.f, 0.f, 40.f), Best->GetActorLocation() + FVector(0.f, 0.f, 40.f), bActive ? 4.f : 2.5f, FLinearColor(1.f, 0.85f, 0.4f), bActive ? 0.15f : 0.08f);
			UGameplayStatics::ApplyDamage(Best, (bActive ? 80.f : 30.f) * CBAssistScale(Best, Target, bActive), Caller ? Caller->GetController() : nullptr, this, UDamageType::StaticClass());
			UCBAudio::Play(this, TEXT("weapons/lmg"), At, bActive ? 0.5f : 0.35f, bActive ? 1.0f : 1.2f);
		}
		if (bActive && Caller) Caller->SetRadioSubtitle(TEXT("SALDIRı HELİ"), TEXT("İki helikopter çapraz ateş - hedef kilitlendi"), 2.5f);
		else if (!bActive && Caller) Caller->SetRadioSubtitle(TEXT("DEVRİYE"), TEXT("Helikopter tarıyor - hedef tespit edildi"), 1.5f);
		break;
	}
	case ECBVehicleAssistKind::ArmedDrone:
	{
		ACBZombie* Best = nullptr;
		float BestD = 1500.f;
		for (TActorIterator<ACBZombie> It(GetWorld()); It; ++It)
		{
			if (It->IsDead()) continue;
			const float D = FVector::Dist(At, It->GetActorLocation());
			if (D < BestD) { BestD = D; Best = *It; }
		}
		if (Best)
		{
			// Drone fires guided missile
			ACBFx::SpawnBeam(GetWorld(), At, Best->GetActorLocation() + FVector(0.f, 0.f, 50.f), 2.f, FLinearColor(1.f, 0.4f, 0.2f), 0.12f);
			UGameplayStatics::ApplyDamage(Best, (bActive ? 120.f : 45.f) * CBAssistScale(Best, Target, bActive), Caller ? Caller->GetController() : nullptr, this, UDamageType::StaticClass());
			UCBAudio::Play(this, TEXT("weapons/rocket"), At, 0.6f, 1.1f);
			ACBVfx::Burst(this, Best->GetActorLocation(), ECBVfxKind::Fire, 150.f, 12);
		}
		if (bActive && Caller) Caller->SetRadioSubtitle(TEXT("SİHA"), TEXT("Füze kilitlendi - hedef imha edildi"), 2.f);
		else if (!bActive && Caller) Caller->SetRadioSubtitle(TEXT("İHA"), TEXT("İHA hedef işaretliyor"), 1.5f);
		break;
	}
	case ECBVehicleAssistKind::RoadRam:
	{
		CrushNearby(bActive ? 250.f : 180.f, bActive ? 200.f : 90.f);
		// Audio: engine roar + crush
		UCBAudio::Play(this, TEXT("weapons/shotgun"), At, 0.5f, 0.6f);
		if (Caller) Caller->SetRadioSubtitle(TEXT("ZIRHLı"), TEXT("M-ATV yoldan geçiyor - zombiler eziliyor"), 2.f);
		break;
	}
	case ECBVehicleAssistKind::Minibus:
	{
		CrushNearby(bActive ? 220.f : 160.f, bActive ? 160.f : 80.f);
		// Dolmuş kapıları açılıp ekip atışı
		if (bActive)
		{
			ACBZombie* Z = nullptr;
			float Best = 1200.f;
			for (TActorIterator<ACBZombie> It(GetWorld()); It; ++It)
			{
				if (It->IsDead()) continue;
				const float D = FVector::Dist(At, It->GetActorLocation());
				if (D < Best) { Best = D; Z = *It; }
			}
			if (Z)
			{
				ACBFx::SpawnBeam(GetWorld(), At + FVector(0.f, 0.f, 140.f), Z->GetActorLocation(), 3.f, FLinearColor(1.f, 0.8f, 0.4f), 0.08f);
				UGameplayStatics::ApplyDamage(Z, 50.f * CBAssistScale(Z, Target, bActive), Caller ? Caller->GetController() : nullptr, this, UDamageType::StaticClass());
			}
		}
		UCBAudio::Play(this, TEXT("weapons/rifle"), At, 0.4f, 0.9f);
		if (Caller) Caller->SetRadioSubtitle(TEXT("DOLMUŞ"), TEXT("Ekip indi - ateş ediyorlar"), 2.f);
		break;
	}
	case ECBVehicleAssistKind::Harvester:
	{
		CrushNearby(bActive ? 280.f : 200.f, bActive ? 140.f : 70.f);
		// Biçerdöver sesi + kan efekti
		ACBVfx::Burst(this, At, ECBVfxKind::Blood, bActive ? 180.f : 120.f, bActive ? 20 : 12);
		UCBAudio::Play(this, TEXT("weapons/melee"), At, 0.6f, 0.4f); // heavy mechanical sound
		if (Caller) Caller->SetRadioSubtitle(TEXT("BİÇERDÖVER"), TEXT("Alnı süpürülüyor - et toplanıyor"), 2.5f);
		break;
	}
	case ECBVehicleAssistKind::Technical:
	{
		CrushNearby(bActive ? 200.f : 150.f, bActive ? 120.f : 60.f);
		if (bActive)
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
				UGameplayStatics::ApplyDamage(Z, 60.f * CBAssistScale(Z, Target, bActive), Caller ? Caller->GetController() : nullptr, this, UDamageType::StaticClass()); // heavier gun
			}
		}
		UCBAudio::Play(this, TEXT("weapons/lmg"), At, 0.5f, 0.7f); // MG sound
		if (Caller) Caller->SetRadioSubtitle(TEXT("TECHNİCAL"), TEXT("Kasadaki makineli ateş ediyor"), 2.f);
		break;
	}
	case ECBVehicleAssistKind::Ambulance:
	{
		if (Caller)
		{
			const float HealAmt = bActive ? 0.25f : 0.1f; // increased from 0.12/0.04
			Caller->HealFraction(HealAmt);
			// Visual: green healing beam from ambulance to player
			ACBFx::SpawnBeam(GetWorld(), At + FVector(0.f, 0.f, 120.f), Caller->GetActorLocation() + FVector(0.f, 0.f, 80.f), 4.f, FLinearColor(0.2f, 1.f, 0.3f), 0.15f);
			// Audio: siren fade + medical beep
			UCBAudio::Play(this, TEXT("player/hurt"), Caller->GetActorLocation(), 0.4f, 1.8f); // "heal beep"
		}
		ACBVfx::Burst(this, Caller ? Caller->GetActorLocation() : At, ECBVfxKind::Heal, 100.f, 12);
		// Radio call
		if (Caller) Caller->SetRadioSubtitle(TEXT("AMBULANS"), TEXT("İkmal tamam, sağlığınız yenilendi"), 2.5f);
		break;
	}
	case ECBVehicleAssistKind::MedHeli:
	{
		if (Caller)
		{
			const float HealAmt = bActive ? 0.35f : 0.15f; // increased from 0.12/0.04
			Caller->HealFraction(HealAmt);
			// Visual: rope-down effect + heal beam
			ACBFx::SpawnBeam(GetWorld(), At + FVector(0.f, 0.f, 200.f), Caller->GetActorLocation() + FVector(0.f, 0.f, 80.f), 5.f, FLinearColor(0.1f, 1.f, 0.2f), 0.2f);
			// Audio: heli winch + heal
			UCBAudio::Play(this, TEXT("player/hurt"), Caller->GetActorLocation(), 0.5f, 2.0f);
		}
		ACBVfx::Burst(this, Caller ? Caller->GetActorLocation() : At, ECBVfxKind::Heal, 120.f, 16);
		if (Caller) Caller->SetRadioSubtitle(TEXT("MEDEVAC"), TEXT("Tıbbi tahliye - can yenilendi"), 3.f);
		break;
	}
	case ECBVehicleAssistKind::SprayTruck:
	{
		// Visual: green gas cloud + audio
		ACBVfx::Burst(this, At, ECBVfxKind::Toxic, bActive ? 200.f : 140.f, bActive ? 14 : 10);
		UCBAudio::Play(this, TEXT("weapons/throw"), At, 0.5f, 0.7f);
		for (TActorIterator<ACBZombie> It(GetWorld()); It; ++It)
		{
			if (!It->IsDead() && FVector::Dist2D(At, It->GetActorLocation()) < (bActive ? 700.f : 500.f))
				It->ApplyStatus(ECBStatus::Toxin, bActive ? 4.f : 2.f, bActive ? 5.f : 3.f);
		}
		if (Caller) Caller->SetRadioSubtitle(TEXT("İLAÇLAMA"), TEXT("Zehir şeridi bırakıldı - zombiler yavaşlıyor"), 2.f);
		break;
	}
	case ECBVehicleAssistKind::FireTruck:
	{
		// Visual: water cannon + ice effect
		ACBVfx::Burst(this, At + Dir * 200.f, ECBVfxKind::Cryo, bActive ? 220.f : 160.f, bActive ? 16 : 12);
		UCBAudio::Play(this, TEXT("weapons/shotgun"), At, 0.6f, 0.6f); // water cannon sound
		CrushNearby(bActive ? 300.f : 280.f, bActive ? 60.f : 40.f);
		if (Caller) Caller->SetRadioSubtitle(TEXT("İTFAİYE"), TEXT("Su topu ateş söndürüyor, zombileri itiyor"), 2.f);
		break;
	}
	case ECBVehicleAssistKind::BucketTruck:
	{
		// Visual: big spotlight + electric arc
		ACBVfx::Flash(this, At + FVector(0.f, 0.f, 300.f), FLinearColor(1.f, 0.95f, 0.7f), bActive ? 6000.f : 4000.f, bActive ? 2400.f : 1800.f, bActive ? 0.6f : 0.4f);
		UCBAudio::Play(this, TEXT("weapons/rifle"), At, 0.4f, 0.5f); // electric hum
		for (TActorIterator<ACBZombie> It(GetWorld()); It; ++It)
		{
			if (!It->IsDead() && FVector::Dist2D(At, It->GetActorLocation()) < (bActive ? 900.f : 700.f))
				It->ApplyStatus(ECBStatus::Chill, bActive ? 4.f : 2.5f, bActive ? 4.f : 2.5f);
		}
		if (Caller) Caller->SetRadioSubtitle(TEXT("ELEKTRİK"), TEXT("Yüksek gerilim hattı - alan elektriklendi"), 2.5f);
		break;
	}
	default: break;
	}
}

void ACBVehicleAssist::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	const float Now = GetWorld()->GetTimeSeconds();
	if (IsAir()) { TickAir(DeltaSeconds, Now); return; }
	if (RotorSound && !RotorSound->IsPlaying()) RotorSound->Play();
	if (Strobe && Beacon)
	{
		// alternating emergency lights
		const bool bOn = FMath::Fmod(Age * 3.2f, 2.f) < 1.f;
		Strobe->SetIntensity(bOn ? 600.f : 0.f);
		Beacon->SetIntensity(bOn ? 0.f : 600.f);
	}

	if (SpinA) SpinA->AddLocalRotation(FRotator(0.f, (Kind == ECBVehicleAssistKind::ArmedDrone ? 0.f : 1400.f) * DeltaSeconds, Kind == ECBVehicleAssistKind::ArmedDrone ? 2200.f * DeltaSeconds : 0.f));
	if (SpinB)
	{
		if (Alt > 10.f) SpinB->AddLocalRotation(FRotator(0.f, 0.f, 2400.f * DeltaSeconds));
		else SpinB->AddLocalRotation(FRotator(0.f, Speed * 0.2f * DeltaSeconds, 0.f));
	}

	const FVector Goal = (Phase == ECBVehiclePhase::Leave) ? Exit : (Target + FVector(0.f, 0.f, Alt));
	const FVector Cur = GetActorLocation();
	FVector Next = FMath::VInterpConstantTo(Cur, Goal, DeltaSeconds, Speed);
	if (Alt < 10.f) Next.Z = GroundNear(Next).Z + 2.f;
	SetActorLocation(Next);
	CBRollWheels(this, FVector::DotProduct(Next - Cur, Body->GetForwardVector()));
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

// ---------------------------------------------------------------------------------------------
// A16.5: aircraft. A real helicopter never slides at constant speed: it accelerates nose-down,
// flares nose-up to stop, banks into turns, sways a little in the hover and keeps its nose on
// the target while it works. Lights + rotor noise follow the airframe.
// ---------------------------------------------------------------------------------------------

bool ACBVehicleAssist::IsAir() const
{
	return Kind == ECBVehicleAssistKind::PatrolHeli || Kind == ECBVehicleAssistKind::MedHeli || Kind == ECBVehicleAssistKind::ArmedDrone;
}

FVector ACBVehicleAssist::BodyPoint(const FVector& LocalCm) const
{
	return Body->GetComponentTransform().TransformPosition(LocalCm);
}

static UMaterialInterface* VA_FxMat()
{
	if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/CB/Materials/M_CB_FX.M_CB_FX"), nullptr, LOAD_NoWarn | LOAD_Quiet)) return M;
	return LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
}

void ACBVehicleAssist::AddAirExtras(float L)
{
	if (!IsAir())
	{
		// ground vehicle: headlights, tail lights, emergency beacons, engine rumble
		const FVector E = ModelExt;
		auto Head = [&](float Side)
		{
			USpotLightComponent* H = NewObject<USpotLightComponent>(this);
			H->SetupAttachment(Body);
			H->SetRelativeLocation(FVector(E.X * 0.49f, Side * E.Y * 0.33f, E.Z * 0.33f));
			H->SetRelativeRotation(FRotator(-7.f, Side * 3.f, 0.f));
			H->SetIntensityUnits(ELightUnits::Candelas);
			H->SetIntensity(2600.f);
			H->SetOuterConeAngle(32.f);
			H->SetInnerConeAngle(16.f);
			H->SetAttenuationRadius(3200.f);
			H->SetLightColor(FLinearColor(1.f, 0.95f, 0.85f));
			H->SetCastShadows(false);
			H->RegisterComponent();
		};
		Head(-1.f); Head(1.f);
		UPointLightComponent* Tail = NewObject<UPointLightComponent>(this);
		Tail->SetupAttachment(Body);
		Tail->SetRelativeLocation(FVector(-E.X * 0.5f - 20.f, 0.f, E.Z * 0.3f));
		Tail->SetIntensityUnits(ELightUnits::Candelas);
		Tail->SetIntensity(20.f);
		Tail->SetAttenuationRadius(350.f);
		Tail->SetLightColor(FLinearColor(1.f, 0.05f, 0.02f));
		Tail->SetCastShadows(false);
		Tail->RegisterComponent();
		if (Kind == ECBVehicleAssistKind::Ambulance || Kind == ECBVehicleAssistKind::FireTruck || Kind == ECBVehicleAssistKind::BucketTruck)
		{
			const bool bAmber = Kind == ECBVehicleAssistKind::BucketTruck;
			auto Beac = [&](float Side, const FLinearColor& C) -> UPointLightComponent*
			{
				UPointLightComponent* P = NewObject<UPointLightComponent>(this);
				P->SetupAttachment(Body);
				P->SetRelativeLocation(FVector(E.X * 0.25f, Side * E.Y * 0.3f, E.Z + 25.f));
				P->SetIntensityUnits(ELightUnits::Candelas);
				P->SetIntensity(0.f);
				P->SetAttenuationRadius(1400.f);
				P->SetLightColor(C);
				P->SetCastShadows(false);
				P->RegisterComponent();
				return P;
			};
			Strobe = Beac(-1.f, bAmber ? FLinearColor(1.f, 0.55f, 0.05f) : FLinearColor(0.1f, 0.25f, 1.f));
			Beacon = Beac(1.f, bAmber ? FLinearColor(1.f, 0.55f, 0.05f) : FLinearColor(1.f, 0.05f, 0.05f));
		}
		if (UCBAudio* A = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCBAudio>() : nullptr)
		{
			if (USoundBase* S = A->Get(TEXT("support/jet")))
			{
				USoundAttenuation* Att2 = NewObject<USoundAttenuation>(this);
				FSoundAttenuationSettings& St = Att2->Attenuation;
				St.bAttenuate = true;
				St.bSpatialize = true;
				St.AttenuationShape = EAttenuationShape::Sphere;
				St.AttenuationShapeExtents = FVector(500.f, 0.f, 0.f);
				St.FalloffDistance = 6000.f;
				St.bAttenuateWithLPF = true;
				St.LPFRadiusMin = 1500.f;
				St.LPFRadiusMax = 6000.f;
				const float EnginePitch = Kind == ECBVehicleAssistKind::Harvester ? 0.3f : (Kind == ECBVehicleAssistKind::RoadRam || Kind == ECBVehicleAssistKind::FireTruck ? 0.34f : 0.42f);
				RotorSound = UGameplayStatics::SpawnSoundAttached(S, Body, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, true,
					0.55f, EnginePitch, 0.f, Att2, nullptr, false);
			}
		}
		return;
	}
	const bool bHeli = Kind != ECBVehicleAssistKind::ArmedDrone;
	UStaticMesh* Sph = VA_Shape(TEXT("Sphere"));
	UMaterialInterface* Fx = VA_FxMat();
	// small glowing bulb + its light
	auto Lamp = [&](const FVector& Local, const FLinearColor& C, float Cd, float Radius, UMaterialInstanceDynamic** OutMat) -> UPointLightComponent*
	{
		if (Sph)
		{
			UStaticMeshComponent* Bulb = NewObject<UStaticMeshComponent>(this);
			Bulb->SetupAttachment(Body);
			Bulb->SetStaticMesh(Sph);
			Bulb->SetRelativeLocation(Local);
			Bulb->SetRelativeScale3D(FVector(bHeli ? 0.16f : 0.05f));
			Bulb->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Bulb->SetCastShadow(false);
			if (UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Fx, Bulb))
			{
				M->SetVectorParameterValue(TEXT("Color"), C * 6.f);
				M->SetScalarParameterValue(TEXT("Opacity"), 1.f);
				Bulb->SetMaterial(0, M);
				if (OutMat) *OutMat = M;
			}
			Bulb->RegisterComponent();
		}
		UPointLightComponent* P = NewObject<UPointLightComponent>(this);
		P->SetupAttachment(Body);
		P->SetRelativeLocation(Local);
		P->SetIntensityUnits(ELightUnits::Candelas);
		P->SetIntensity(Cd);
		P->SetAttenuationRadius(Radius);
		P->SetLightColor(C);
		P->SetCastShadows(false);
		P->RegisterComponent();
		return P;
	};
	// position lights: red left / green right, white strobe on the tail, red anti-collision beacon underneath
	Lamp(FVector(0.06f * L, -0.11f * L, -0.03f * L), FLinearColor(1.f, 0.05f, 0.03f), 25.f, 500.f, nullptr);
	Lamp(FVector(0.06f * L, 0.11f * L, -0.03f * L), FLinearColor(0.05f, 1.f, 0.2f), 25.f, 500.f, nullptr);
	UMaterialInstanceDynamic* SM = nullptr;
	UMaterialInstanceDynamic* BM = nullptr;
	Strobe = Lamp(FVector(-0.48f * L, 0.f, 0.03f * L), FLinearColor(1.f, 1.f, 1.f), 0.f, 900.f, &SM);
	Beacon = Lamp(FVector(-0.05f * L, 0.f, -0.12f * L), FLinearColor(1.f, 0.08f, 0.02f), 0.f, 800.f, &BM);
	StrobeMat = SM;
	BeaconMat = BM;

	// nose searchlight, aimed at the work area every tick
	if (bHeli)
	{
		Search = NewObject<USpotLightComponent>(this);
		Search->SetupAttachment(Body);
		Search->SetRelativeLocation(FVector(0.30f * L, 0.f, -0.12f * L));
		Search->SetIntensityUnits(ELightUnits::Candelas);
		Search->SetIntensity(bActive ? 2200.f : 1400.f);
		Search->SetOuterConeAngle(9.f);
		Search->SetInnerConeAngle(5.f);
		Search->SetAttenuationRadius(9000.f);
		Search->SetLightColor(FLinearColor(1.f, 0.96f, 0.88f));
		Search->SetCastShadows(true);
		Search->SetVolumetricScatteringIntensity(0.25f); // rain fog made the beam a white wall
		Search->SetAbsolute(false, true, false); // world rotation: aimed by hand
		Search->RegisterComponent();
	}

	// continuous rotor / engine noise riding on the airframe (restarted when the sample ends)
	if (UCBAudio* A = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCBAudio>() : nullptr)
	{
		if (USoundBase* S = A->Get(TEXT("support/heli")))
		{
			USoundAttenuation* Att2 = NewObject<USoundAttenuation>(this);
			FSoundAttenuationSettings& St = Att2->Attenuation;
			St.bAttenuate = true;
			St.bSpatialize = true;
			St.AttenuationShape = EAttenuationShape::Sphere;
			St.AttenuationShapeExtents = FVector(1500.f, 0.f, 0.f);
			St.FalloffDistance = 14000.f; // you hear a helicopter long before you see it
			St.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
			St.bAttenuateWithLPF = true;
			St.LPFRadiusMin = 3000.f;
			St.LPFRadiusMax = 14000.f;
			RotorSound = UGameplayStatics::SpawnSoundAttached(S, Body, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, true,
				bHeli ? (bActive ? 1.3f : 0.9f) : 0.5f, bHeli ? (Kind == ECBVehicleAssistKind::MedHeli ? 0.78f : 0.9f) : 1.7f, 0.f, Att2, nullptr, false);
		}
	}
}

ACBZombie* ACBVehicleAssist::PickAim(float Radius) const
{
	ACBZombie* Best = nullptr;
	float BestScore = TNumericLimits<float>::Max();
	for (TActorIterator<ACBZombie> It(GetWorld()); It; ++It)
	{
		if (It->IsDead()) continue;
		const float D = FVector::Dist2D(Target, It->GetActorLocation());
		if (D > Radius) continue;
		// never shoot right next to the player
		if (Caller && FVector::Dist2D(Caller->GetActorLocation(), It->GetActorLocation()) < 250.f) continue;
		const float Score = D + FMath::FRandRange(0.f, 400.f);
		if (Score < BestScore) { BestScore = Score; Best = *It; }
	}
	return Best;
}

void ACBVehicleAssist::FireCannonRound()
{
	// M230 30 mm chain gun under the nose
	const FVector Muzzle = BodyPoint(FVector(0.27f * ModelLenCm, 0.f, -0.13f * ModelLenCm));
	ACBZombie* Z = AimZombie.Get();
	if (!Z || Z->IsDead()) { Z = PickAim(2600.f); AimZombie = Z; }
	FVector Aim = Z ? Z->GetActorLocation() + FVector(0.f, 0.f, 40.f) : Target + FMath::VRand() * 300.f;
	Aim += FVector(FMath::FRandRange(-90.f, 90.f), FMath::FRandRange(-90.f, 90.f), 0.f); // 30 mm dispersion at this range
	const FVector ShotDir = (Aim - Muzzle).GetSafeNormal();
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CBHeliGun), true, this);
	if (Caller) Q.AddIgnoredActor(Caller);
	FVector Impact = Muzzle + ShotDir * 12000.f;
	FVector Normal = -ShotDir;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Muzzle, Impact, ECC_Visibility, Q)) { Impact = Hit.ImpactPoint; Normal = Hit.ImpactNormal; }
	ACBVfx::MuzzleBurst(this, Muzzle, ShotDir, FLinearColor(1.f, 0.7f, 0.3f), 2.2f);
	if (FMath::FRand() < 0.5f) ACBFx::SpawnBeam(GetWorld(), Muzzle + ShotDir * 150.f, Impact, 3.5f, FLinearColor(1.f, 0.55f, 0.2f), 0.06f);
	ACBVfx::Impact(this, Impact, Normal, false);
	ACBVfx::Burst(this, Impact, ECBVfxKind::Dust, 90.f, 4);
	// HEDP: small blast, not a sniper bullet
	CBAssistRadial(GetWorld(), bActive ? 70.f : 30.f, Impact, 170.f, this, Caller ? Caller->GetController() : nullptr, Target, bActive);
	UCBAudio::Play(this, UCBAudio::Variant(this, TEXT("weapons/lmg_far"), 2), Muzzle, 1.4f, 0.55f);
	if (FMath::FRand() < 0.35f) UCBAudio::Play(this, TEXT("support/explosion"), Impact, 0.25f, 2.2f);
}

void ACBVehicleAssist::FireRockets()
{
	// two Hydra 70 rockets, one from each stub-wing pod
	for (int32 Side = -1; Side <= 1; Side += 2)
	{
		const FVector From = BodyPoint(FVector(0.10f * ModelLenCm, Side * 0.10f * ModelLenCm, -0.05f * ModelLenCm));
		ACBZombie* Z = PickAim(2600.f);
		const FVector To = (Z ? Z->GetActorLocation() : Target) + FVector(FMath::FRandRange(-150.f, 150.f), FMath::FRandRange(-150.f, 150.f), 0.f);
		const float T = FVector::Dist(From, To) / 7000.f;
		TWeakObjectPtr<ACBVehicleAssist> Self(this);
		TWeakObjectPtr<ACBCharacter> Who(Caller);
		UWorld* W = GetWorld();
		const FVector Mark = Target;
		const bool bAct = bActive;
		ACBVfx::Projectile(this, From, To, T, 0.f, ECBProjKind::Missile, [W, To, Self, Who, Mark, bAct]()
		{
			if (!W) return;
			ACBVfx::Explosion(W, To, 380.f);
			UCBAudio::Play(W, TEXT("support/explosion"), To, 1.1f, 1.f);
			CBAssistRadial(W, 220.f, To, 380.f, Self.Get(), Who.IsValid() ? Who->GetController() : nullptr, Mark, bAct);
		});
		UCBAudio::Play(this, TEXT("support/missile"), From, 1.f, 1.05f);
	}
}

void ACBVehicleAssist::TickAir(float Dt, float Now)
{
	Dt = FMath::Min(Dt, 0.05f);
	const bool bHeli = Kind != ECBVehicleAssistKind::ArmedDrone;
	const FVector Pos = GetActorLocation();

	// --- where to be -------------------------------------------------------------------------
	FVector Goal;
	bool bFaceTarget = false;
	if (Phase == ECBVehiclePhase::Leave || Phase == ECBVehiclePhase::Done) Goal = Exit;
	else
	{
		if (Phase == ECBVehiclePhase::Work) OrbitAngle += OrbitDir * (bHeli ? 6.f : 14.f) * Dt; // slow pedal turn around the area
		FVector Centre = Target;
		if (Kind == ECBVehicleAssistKind::MedHeli && Caller) Centre = Caller->GetActorLocation();
		Goal = Centre + FRotator(0.f, OrbitAngle, 0.f).Vector() * OrbitRadius + FVector(0.f, 0.f, Alt + FMath::Sin(Age * 0.7f + Seed) * 60.f);
		bFaceTarget = Phase == ECBVehiclePhase::Work || FVector::Dist2D(Pos, Goal) < 2500.f;
	}

	// --- arrival steering with limited acceleration -----------------------------------------
	const FVector ToGoal = Goal - Pos;
	const float Dist = ToGoal.Size();
	const float Cruise = Speed * (Phase == ECBVehiclePhase::Leave ? 1.25f : 1.f);
	const float WantSpeed = FMath::Min(Cruise, FMath::Sqrt(2.f * MaxAccel * 0.8f * Dist));
	const FVector WantVel = Dist > 1.f ? ToGoal / Dist * WantSpeed : FVector::ZeroVector;
	FVector Dv = WantVel - Vel;
	const float MaxDv = MaxAccel * Dt;
	if (Dv.Size() > MaxDv) Dv = Dv.GetSafeNormal() * MaxDv;
	const FVector NewVel = Vel + Dv;
	Accel = FMath::VInterpTo(Accel, Dv / FMath::Max(Dt, 0.001f), Dt, 4.f);
	Vel = NewVel;
	SetActorLocation(Pos + Vel * Dt);

	// --- attitude: heading, nose pitch from speed + acceleration, bank from sideways accel ------
	const FVector Fwd2 = Vel.GetSafeNormal2D();
	float WantYaw = Att.Yaw;
	if (bFaceTarget)
	{
		FVector Look = Target;
		if (ACBZombie* Z = AimZombie.Get()) Look = Z->GetActorLocation();
		if (Kind == ECBVehicleAssistKind::MedHeli && Caller) Look = Caller->GetActorLocation();
		WantYaw = (Look - Pos).Rotation().Yaw;
	}
	else if (Vel.Size2D() > 300.f) WantYaw = Fwd2.Rotation().Yaw;
	const float YawStep = FMath::Clamp(FMath::FindDeltaAngleDegrees(Att.Yaw, WantYaw), -45.f * Dt, 45.f * Dt);
	const float YawRate = YawStep / FMath::Max(Dt, 0.001f);
	const float NewYaw = Att.Yaw + YawStep;
	const FRotator YawOnly(0.f, NewYaw, 0.f);
	const FVector BF = YawOnly.Vector(), BR = FRotationMatrix(YawOnly).GetUnitAxis(EAxis::Y);
	const float VF = FVector::DotProduct(Vel, BF), AF = FVector::DotProduct(Accel, BF), AR = FVector::DotProduct(Accel, BR);
	const float VR = FVector::DotProduct(Vel, BR);
	float WantPitch = -(VF * 0.0042f + AF * 0.011f);           // nose down to go, nose up to flare
	float WantRoll = AR * 0.022f + VR * 0.0025f + YawRate * 0.18f; // bank into the turn / sideslip
	WantPitch += FMath::Sin(Age * 0.9f + Seed) * 0.8f;           // hover wobble
	WantRoll += FMath::Sin(Age * 1.3f + Seed * 2.f) * 1.2f;
	WantPitch = FMath::Clamp(WantPitch, -20.f, 12.f);
	WantRoll = FMath::Clamp(WantRoll, -28.f, 28.f);
	Att.Yaw = NewYaw;
	Att.Pitch = FMath::FInterpTo(Att.Pitch, WantPitch, Dt, 2.2f);
	Att.Roll = FMath::FInterpTo(Att.Roll, WantRoll, Dt, 2.2f);
	Body->SetWorldRotation(Att);

	// --- lights ------------------------------------------------------------------------------
	const float Ph = FMath::Fmod(Age + Seed, 1.2f);
	const bool bStrobe = Ph < 0.06f || (Ph > 0.16f && Ph < 0.22f);
	if (Strobe) Strobe->SetIntensity(bStrobe ? 900.f : 0.f);
	if (StrobeMat) StrobeMat->SetScalarParameterValue(TEXT("Opacity"), bStrobe ? 1.f : 0.05f);
	const float Bc = FMath::Max(0.f, FMath::Sin((Age + Seed) * 5.2f));
	if (Beacon) Beacon->SetIntensity(Bc * 300.f);
	if (BeaconMat) BeaconMat->SetScalarParameterValue(TEXT("Opacity"), 0.1f + Bc * 0.9f);
	if (Search)
	{
		FVector Look = Target;
		if (ACBZombie* Z = AimZombie.Get()) Look = Z->GetActorLocation();
		if (Kind == ECBVehicleAssistKind::MedHeli && Caller) Look = Caller->GetActorLocation();
		if (Phase == ECBVehiclePhase::Leave) Look = Search->GetComponentLocation() + Vel.GetSafeNormal() * 3000.f - FVector(0.f, 0.f, 2000.f);
		const FRotator WantRot = (Look - Search->GetComponentLocation()).Rotation();
		Search->SetWorldRotation(FMath::RInterpTo(Search->GetComponentRotation(), WantRot, Dt, 3.f));
	}
	if (RotorSound && !RotorSound->IsPlaying()) RotorSound->Play();

	// --- phases ------------------------------------------------------------------------------
	if (Phase == ECBVehiclePhase::Approach)
	{
		if ((FVector::Dist(Pos, Goal) < 450.f && Vel.Size() < 350.f) || Now >= PhaseEnd)
		{
			Phase = ECBVehiclePhase::Work;
			PhaseEnd = Now + (bActive ? 12.f : 6.f);
			NextWork = Now;
			NextBurst = Now + 0.6f;
			NextRocket = Now + 1.4f;
		}
	}
	else if (Phase == ECBVehiclePhase::Work)
	{
		if (Kind == ECBVehicleAssistKind::PatrolHeli)
		{
			// chain gun in short bursts, nose on the target
			if (BurstLeft <= 0 && Now >= NextBurst)
			{
				BurstLeft = FMath::RandRange(bActive ? 10 : 6, bActive ? 16 : 9);
				NextRound = Now;
				AimZombie = PickAim(2600.f);
			}
			if (BurstLeft > 0 && Now >= NextRound && AimZombie.IsValid())
			{
				FireCannonRound();
				--BurstLeft;
				NextRound = Now + 0.1f; // ~600 rpm
				if (BurstLeft == 0) NextBurst = Now + FMath::FRandRange(0.9f, 1.6f);
			}
			else if (BurstLeft > 0 && !AimZombie.IsValid()) { BurstLeft = 0; NextBurst = Now + 0.8f; }
			if (RocketSalvos > 0 && Now >= NextRocket && PickAim(2600.f))
			{
				FireRockets();
				--RocketSalvos;
				NextRocket = Now + 3.5f;
			}
		}
		else if (Now >= NextWork)
		{
			NextWork = Now + (bActive ? 0.5f : 0.9f);
			WorkPulse();
		}
		if (Now >= PhaseEnd)
		{
			Phase = ECBVehiclePhase::Leave;
			PhaseEnd = Now + 20.f;
		}
	}
	else if (Phase == ECBVehiclePhase::Leave)
	{
		if (Now >= PhaseEnd || FVector::Dist(Pos, Exit) < 600.f)
		{
			Phase = ECBVehiclePhase::Done;
			Destroy();
		}
	}
}
