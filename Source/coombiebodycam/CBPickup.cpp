#include "CBPickup.h"

#include "CBPropActor.h"
#include "CBAudio.h"
#include "CBCharacter.h"
#include "CBGameMode.h"
#include "CBVfx.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

float ACBPickup::MagnetUntil = -1.f;

ACBPickup::ACBPickup()
{
	PrimaryActorTick.bCanEverTick = true;
	SetCanBeDamaged(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cyl(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	RootComponent = Body;
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetStaticMesh(Cyl.Object);
	Cap = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cap"));
	Cap->SetupAttachment(Body);
	Cap->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Cap->SetStaticMesh(Cube.Object);
	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Body);
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(6.f);
	Glow->SetAttenuationRadius(160.f);
	Glow->SetCastShadows(false);
}

ACBPickup* ACBPickup::Drop(UWorld* World, const FVector& At, ECBPickupKind InKind, int32 InValue)
{
	if (!World) return nullptr;
	// keep the ground tidy: merge XP into a nearby sample (web MAX_GEMS)
	if (InKind == ECBPickupKind::Xp)
	{
		int32 Count = 0;
		for (TActorIterator<ACBPickup> It(World); It; ++It)
		{
			if (It->Kind != ECBPickupKind::Xp) continue;
			++Count;
			if (Count > 60 || FVector::DistSquared(It->GetActorLocation(), At) < 120.f * 120.f)
			{
				It->Value += InValue;
				It->Life = FMath::Max(It->Life, 12.f);
				return *It;
			}
		}
	}
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACBPickup* A = World->SpawnActor<ACBPickup>(ACBPickup::StaticClass(), At + FVector(0.f, 0.f, 60.f), FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), P);
	if (!A) return nullptr;
	A->Kind = InKind;
	A->Value = InValue;
	A->Toss = FVector(FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(250.f, 380.f));
	A->Setup();
	return A;
}

void ACBPickup::MagnetAll(UWorld* World, float Seconds)
{
	if (World) MagnetUntil = World->GetTimeSeconds() + Seconds;
}

void ACBPickup::Setup()
{
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	UMaterialInterface* Fx = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/CB/Materials/M_CB_FX.M_CB_FX"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	auto Tint = [this](UStaticMeshComponent* C, UMaterialInterface* M, const FLinearColor& Col, float Opacity)
	{
		if (!M) return;
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(M, this);
		MID->SetVectorParameterValue(TEXT("Color"), Col);
		MID->SetScalarParameterValue(TEXT("Opacity"), Opacity);
		C->SetMaterial(0, MID);
	};
	switch (Kind)
	{
	case ECBPickupKind::Xp:
		// zombie sample vial: glass tube with glowing serum + metal cap
		Body->SetWorldScale3D(FVector(0.09f, 0.09f, 0.2f));
		Cap->SetRelativeLocation(FVector(0.f, 0.f, 55.f));
		Cap->SetRelativeScale3D(FVector(1.15f, 1.15f, 0.18f));
		Tint(Body, Fx ? Fx : Base, FLinearColor(0.35f, 1.f, 0.25f), 0.35f);
		Tint(Cap, Base, FLinearColor(0.25f, 0.25f, 0.27f), 1.f);
		Glow->SetLightColor(FLinearColor(0.4f, 1.f, 0.3f));
		Glow->SetIntensity(8.f + FMath::Min(30, Value) * 0.5f);
		Life = 30.f;
		break;
	case ECBPickupKind::Ammo:
		Body->SetStaticMesh(Cap->GetStaticMesh());
		Body->SetWorldScale3D(FVector(0.34f, 0.18f, 0.18f));
		Cap->SetRelativeLocation(FVector(0.f, 0.f, 52.f));
		Cap->SetRelativeScale3D(FVector(0.3f, 1.05f, 0.08f));
		Tint(Body, Base, FLinearColor(0.12f, 0.15f, 0.08f), 1.f);
		Tint(Cap, Base, FLinearColor(0.6f, 0.45f, 0.12f), 1.f);
		Glow->SetLightColor(FLinearColor(1.f, 0.8f, 0.4f));
		Life = 25.f;
		break;
	case ECBPickupKind::Medkit:
		Body->SetStaticMesh(Cap->GetStaticMesh());
		Body->SetWorldScale3D(FVector(0.3f, 0.22f, 0.12f));
		Cap->SetRelativeLocation(FVector(0.f, 0.f, 51.f));
		Cap->SetRelativeScale3D(FVector(0.18f, 0.6f, 0.05f));
		Tint(Body, Base, FLinearColor(0.75f, 0.75f, 0.72f), 1.f);
		Tint(Cap, Base, FLinearColor(0.7f, 0.04f, 0.03f), 1.f);
		Glow->SetLightColor(FLinearColor(1.f, 0.4f, 0.4f));
		Life = 25.f;
		break;
	case ECBPickupKind::Armor:
		Body->SetStaticMesh(Cap->GetStaticMesh());
		Body->SetWorldScale3D(FVector(0.28f, 0.06f, 0.34f));
		Cap->SetRelativeScale3D(FVector(0.f));
		Tint(Body, Base, FLinearColor(0.1f, 0.12f, 0.14f), 1.f);
		Glow->SetLightColor(FLinearColor(0.4f, 0.7f, 1.f));
		Life = 25.f;
		break;
	default:
		// scrap: a twisted metal plate worth credits
		Body->SetStaticMesh(Cap->GetStaticMesh());
		Body->SetWorldScale3D(FVector(0.2f, 0.14f, 0.04f));
		Body->SetRelativeRotation(FRotator(20.f, 0.f, 35.f));
		Cap->SetRelativeScale3D(FVector(0.f));
		Tint(Body, Base, FLinearColor(0.35f, 0.3f, 0.26f), 1.f);
		Glow->SetLightColor(FLinearColor(1.f, 0.85f, 0.4f));
		Life = 25.f;
		break;
	}
	// A35: real models on the ground instead of coloured boxes
	const TCHAR* Real = Kind == ECBPickupKind::Ammo ? TEXT("ammo_box") : Kind == ECBPickupKind::Medkit ? TEXT("medical_box") : Kind == ECBPickupKind::Armor ? TEXT("armor_plate") : nullptr;
	if (UStaticMesh* M = Real ? CBProps::Load(Real) : nullptr)
	{
		const float Size = Kind == ECBPickupKind::Ammo ? 34.f : Kind == ECBPickupKind::Armor ? 38.f : 32.f;
		Body->SetStaticMesh(M);
		Body->EmptyOverrideMaterials();
		Body->SetWorldScale3D(FVector(Size / FMath::Max(1.f, static_cast<float>(CBProps::Bounds(Real).GetSize().GetMax()))));
		CBProps::AddParts(Body, Real);
		Cap->SetRelativeScale3D(FVector::ZeroVector);
		Glow->SetIntensity(2.f);
	}
}

void ACBPickup::Tick(float Dt)
{
	Super::Tick(Dt);
	UWorld* W = GetWorld();
	const float Now = W->GetTimeSeconds();
	Age += Dt;
	Life -= Dt;
	if (Life <= 0.f) { Destroy(); return; }
	SetActorHiddenInGame(Life < 4.f && FMath::Sin(Life * 14.f) < -0.3f);

	FVector P = GetActorLocation();
	if (!bLanded)
	{
		// small toss out of the corpse
		Toss.Z -= 980.f * Dt;
		P += Toss * Dt;
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(CBLoot), false, this);
		if (Toss.Z < 0.f && W->LineTraceSingleByChannel(Hit, P + FVector(0.f, 0.f, 40.f), P - FVector(0.f, 0.f, 12.f), ECC_Visibility, Q) && !Cast<APawn>(Hit.GetActor()))
		{
			bLanded = true;
			BaseZ = Hit.ImpactPoint.Z + 14.f;
			P.Z = BaseZ;
		}
		else if (Age > 2.f) { bLanded = true; BaseZ = P.Z; }
	}
	else
	{
		P.Z = BaseZ + FMath::Sin(Age * 3.f) * 3.f;
	}
	AddActorWorldRotation(FRotator(0.f, 60.f * Dt, 0.f));

	ACBCharacter* Best = nullptr;
	float BestD = 1e12f;
	for (TActorIterator<ACBCharacter> It(W); It; ++It)
	{
		if (It->IsDead()) continue;
		const float D = FVector::Dist(It->GetActorLocation() - FVector(0.f, 0.f, 70.f), P);
		if (D < BestD) { BestD = D; Best = *It; }
	}
	if (Best)
	{
		const bool bVac = Now < MagnetUntil && Kind == ECBPickupKind::Xp;
		const float Pull = Kind == ECBPickupKind::Xp ? 500.f : 260.f;
		if ((BestD < Pull || bVac) && bLanded)
		{
			// web: samples fly to the player once close
			const FVector To = Best->GetActorLocation() - FVector(0.f, 0.f, 40.f);
			const float Speed = bVac ? 3000.f : 800.f + (Pull - FMath::Min(BestD, Pull)) * 3.f;
			P += (To - P).GetSafeNormal() * Speed * Dt;
			BaseZ = P.Z;
		}
		if (BestD < 110.f) { Collect(Best); return; }
	}
	SetActorLocation(P);
}

void ACBPickup::Collect(ACBCharacter* By)
{
	ACBGameMode* GM = GetWorld()->GetAuthGameMode<ACBGameMode>();
	switch (Kind)
	{
	case ECBPickupKind::Xp:
		if (GM) GM->AddXpPublic(Value);
		UCBAudio::Play2D(this, TEXT("ui/gem"), 0.55f, FMath::FRandRange(0.95f, 1.15f));
		break;
	case ECBPickupKind::Ammo:
		By->AddAmmoFraction(0.35f);
		UCBAudio::Play2D(this, TEXT("weapons/reload"), 0.6f, 1.3f);
		if (GM) GM->NotePickup(TEXT("Cephane"), TEXT("+%35 yedek mermi"));
		break;
	case ECBPickupKind::Medkit:
		By->HealFraction(0.3f);
		UCBAudio::Play2D(this, TEXT("ui/levelup"), 0.4f, 1.6f);
		ACBVfx::Burst(this, By->GetActorLocation(), ECBVfxKind::Heal, 80.f, 10);
		if (GM) GM->NotePickup(TEXT("Sahra \u00C7antas\u0131"), TEXT("+%30 can"));
		break;
	case ECBPickupKind::Armor:
		By->BonusArmor += 10.f;
		UCBAudio::Play2D(this, TEXT("weapons/switch"), 0.7f, 0.8f);
		if (GM) GM->NotePickup(TEXT("Z\u0131rh Plakas\u0131"), TEXT("+10 z\u0131rh"));
		break;
	default:
		if (GM) GM->AddCredits(Value);
		UCBAudio::Play2D(this, TEXT("ui/gem"), 0.5f, 0.7f);
		if (GM) GM->NotePickup(TEXT("Hurda"), FString::Printf(TEXT("+%d kredi"), Value));
		break;
	}
	Destroy();
}
