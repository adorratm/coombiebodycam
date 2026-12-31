#include "CBSupport.h"

#include "CBAbilityComponent.h"
#include "CBAudio.h"
#include "CBCharacter.h"
#include "CBPickup.h"
#include "CBPropActor.h"
#include "CBVfx.h"
#include "CBZombie.h"

#include "Camera/CameraComponent.h"
#include "Components/BrushComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LocalLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/BlockingVolume.h"
#include "Engine/Light.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NavMesh/RecastNavMesh.h"
#include "NavigationSystem.h"
#include "UObject/UObjectIterator.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace CBSupport
{
	ECBSupportKind ForOperator(ECBOperator Op)
	{
		switch (Op)
		{
		case ECBOperator::Ironclad: case ECBOperator::Reis: return ECBSupportKind::Jet;
		case ECBOperator::Warden: return ECBSupportKind::Heli;
		case ECBOperator::Havoc: return ECBSupportKind::Artillery;
		case ECBOperator::Ghost: case ECBOperator::Sahin: return ECBSupportKind::Siha;
		case ECBOperator::Valkyrie: return ECBSupportKind::Supply;
		case ECBOperator::Tox: case ECBOperator::Cadi: return ECBSupportKind::Duster;
		// A24.4: the Dolmuş run did next to nothing after the first waves - Breaker calls a barrage, Kasap a gunship
		case ECBOperator::Breaker: return ECBSupportKind::Artillery;
		case ECBOperator::Kasap: return ECBSupportKind::Heli;
		case ECBOperator::Spark: return ECBSupportKind::Trafo;
		default: return ECBSupportKind::Jet;
		}
	}
	float Cooldown(ECBSupportKind K)
	{
		switch (K)
		{
		case ECBSupportKind::Jet: return 26.f;
		case ECBSupportKind::Heli: return 24.f;
		case ECBSupportKind::Artillery: return 22.f;
		case ECBSupportKind::Siha: return 18.f;
		case ECBSupportKind::Supply: return 45.f;
		case ECBSupportKind::Duster: return 24.f;
		case ECBSupportKind::Dolmus: return 20.f;
		default: return 22.f;
		}
	}
	const TCHAR* Key(ECBSupportKind K)
	{
		static const TCHAR* Keys[] = { TEXT("jet"), TEXT("heli"), TEXT("artillery"), TEXT("siha"), TEXT("supply"), TEXT("duster"), TEXT("dolmus"), TEXT("trafo") };
		return Keys[(int32)K];
	}
	const TCHAR* Name(ECBSupportKind K)
	{
		static const TCHAR* Names[] = { TEXT("JET BOMBARDIMANI"), TEXT("TAARRUZ HELIKOPTERI"), TEXT("TOPCU ATISI"), TEXT("SIHA"), TEXT("IKMAL PAKETI"), TEXT("ILACLAMA UCAGI"), TEXT("DOLMUS"), TEXT("TRAFO") };
		return Names[(int32)K];
	}
	static const TCHAR* Lines[8][2] = {
		{ TEXT("\u0130ki g\u00F6z\u00FCm, ayd\u0131nlat hele \u015Furalar\u0131!"), TEXT("Anla\u015F\u0131ld\u0131, \u015Fahin geliyor. Ba\u015F\u0131n\u0131z\u0131 e\u011Fin!") },
		{ TEXT("Kirvem, \u015Furalar\u0131 bir ayd\u0131nlat hele!"), TEXT("Kirve geliyor, tar\u0131yoruz!") },
		{ TEXT("Top\u00E7u abi, koordinatlar\u0131 att\u0131m, yak gitsin!"), TEXT("At\u0131\u015F serbest, mermiler yolda!") },
		{ TEXT("S\u0130HA, hedefler i\u015Faretli. Vur hepsini!"), TEXT("Hedefler kilitlendi, angajman ba\u015Flad\u0131.") },
		{ TEXT("Karde\u015Fim bir paket at, mermi bitti burada!"), TEXT("Paket yolda, sinyal duman\u0131n\u0131 yak\u0131n!") },
		{ TEXT("Day\u0131, \u015Fu tarlay\u0131 bir ila\u00E7la, ha\u015Fere bast\u0131!"), TEXT("\u0130la\u00E7lama ba\u015Fl\u0131yor ye\u011Fenim, maskeni tak!") },
		{ TEXT("Kaptan, m\u00FCsait bir yerde zombileri indir!"), TEXT("Arkaya do\u011Fru ilerleyelim beyler, bas\u0131yorum!") },
		{ TEXT("Usta, \u015Falteri indir, trafoyu sal!"), TEXT("Trafo geliyor, sigortalar atacak, uzak dur!") } };
	static const TCHAR* Callsign[8] = { TEXT("\u015EAH\u0130N-1"), TEXT("K\u0130RVE"), TEXT("BATARYA"), TEXT("S\u0130HA KONTROL"), TEXT("\u0130KMAL"), TEXT("DAYI"), TEXT("KAPTAN"), TEXT("USTA") };
}

static UStaticMesh* Shape(const TCHAR* N)
{
	return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), N, N));
}

ACBSupport::ACBSupport()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Vehicle = CreateDefaultSubobject<USceneComponent>(TEXT("Vehicle"));
	Vehicle->SetupAttachment(Root);
	Vehicle->SetUsingAbsoluteLocation(true);
	Vehicle->SetUsingAbsoluteRotation(true);
	Vehicle->SetVisibility(false, true);
}

// A24.4: passive support - the same strike, arriving on its own on the operator's passive interval (no radio
// chatter, shorter approach). CBCharacter calls this (declared there, no header change).
static bool GCBSupportPassiveCall = false;
ACBSupport* CBCallPassiveSupport(ACBCharacter* InCaller, ECBSupportKind InKind, const FVector& InTarget)
{
	GCBSupportPassiveCall = true;
	ACBSupport* S = ACBSupport::Call(InCaller, InKind, InTarget);
	GCBSupportPassiveCall = false;
	return S;
}

ACBSupport* ACBSupport::Call(ACBCharacter* InCaller, ECBSupportKind InKind, const FVector& InTarget)
{
	if (!InCaller || !InCaller->GetWorld()) return nullptr;
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACBSupport* S = InCaller->GetWorld()->SpawnActor<ACBSupport>(ACBSupport::StaticClass(), FTransform(InTarget), P);
	if (S) S->Begin(InCaller, InKind, InTarget);
	return S;
}

float ACBSupport::Power() const
{
	if (!Caller || !Caller->Abilities) return 1.f;
	const int32 Sum = Caller->Abilities->GetLevel(0) + Caller->Abilities->GetLevel(1) + Caller->Abilities->GetLevel(2);
	return 1.f + 0.09f * FMath::Max(0, Sum - 3);
}

static FVector GroundAt(UWorld* W, const FVector& P)
{
	if (CBData::IsIndoor(W)) return CBCollapse::Ground(W, P); // A39: the ray from above ended on the roof
	FHitResult Hit;
	FCollisionObjectQueryParams Q(ECC_WorldStatic);
	if (W && W->LineTraceSingleByObjectType(Hit, P + FVector(0.f, 0.f, 3000.f), P - FVector(0.f, 0.f, 6000.f), Q)) return Hit.ImpactPoint;
	return P;
}

void ACBSupport::Begin(ACBCharacter* InCaller, ECBSupportKind InKind, const FVector& InTarget)
{
	Caller = InCaller;
	Kind = InKind;
	Target = GroundAt(GetWorld(), InTarget);
	// vehicles cross the target sideways so nothing drives / bombs through the caller
	const FVector ToT = (Target - Caller->GetActorLocation()).GetSafeNormal2D();
	Dir = FVector::CrossProduct(ToT.IsNearlyZero() ? FVector::ForwardVector : ToT, FVector::UpVector).GetSafeNormal();
	if (FMath::RandBool()) Dir = -Dir;

	switch (Kind)
	{
	case ECBSupportKind::Jet: ArriveAt = 4.6f; Life = 8.f; break;
	case ECBSupportKind::Heli: ArriveAt = 5.0f; Life = 20.f; break;
	case ECBSupportKind::Artillery: ArriveAt = 4.4f; Life = 11.f; break;
	case ECBSupportKind::Siha: ArriveAt = 4.2f; Life = 16.f; break;
	case ECBSupportKind::Supply: ArriveAt = 4.8f; Life = 32.f; break;
	case ECBSupportKind::Duster: ArriveAt = 4.4f; Life = 16.f; break;
	case ECBSupportKind::Dolmus: ArriveAt = 4.2f; Life = 8.f; break;
	case ECBSupportKind::Trafo: ArriveAt = 4.2f; Life = 14.f; break;
	}

	if (GCBSupportPassiveCall)
	{
		// passive run: no radio call / reply, it is already inbound
		bReplied = true;
		ArriveAt = FMath::Max(1.6f, ArriveAt * 0.5f);
		Caller->SetRadioSubtitle(CBSupport::Callsign[(int32)Kind], TEXT("Destek bölgede, hedefler işaretlendi."), 1.8f);
	}
	else
	{
		// caller keys the radio (left hand to the chest), voice + subtitle
		Caller->StartRadioCall(2.4f);
		UCBAudio::Play2D(this, FString::Printf(TEXT("voice/%s_call"), CBSupport::Key(Kind)), 1.f);
		Caller->SetRadioSubtitle(TEXT("SEN"), CBSupport::Lines[(int32)Kind][0], 2.9f);
	}
	// target marker: signal smoke + a flare ring
	Smoke = ACBVfx::Emitter(this, Target + FVector(0.f, 0.f, 20.f), Kind == ECBSupportKind::Supply ? ECBVfxKind::Heal : ECBVfxKind::Smoke, 90.f, ArriveAt + 3.f);
	ACBVfx::Ring(this, Target + FVector(0.f, 0.f, 8.f), 380.f, ECBVfxKind::Fire);
	ACBVfx::Flash(this, Target + FVector(0.f, 0.f, 40.f), FLinearColor(1.f, 0.25f, 0.15f), 2500.f, 700.f, ArriveAt);
	BuildVehicle();
	Vehicle->SetVisibility(false, true);
}

UStaticMeshComponent* ACBSupport::Part(UStaticMesh* M, const FVector& Loc, const FRotator& Rot, const FVector& ScaleM, const FLinearColor& Color, float Metal)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(M);
	C->SetupAttachment(Vehicle);
	C->SetRelativeLocation(Loc * 100.f);
	C->SetRelativeRotation(Rot);
	C->SetRelativeScale3D(ScaleM);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetGenerateOverlapEvents(false);
	C->SetCastShadow(true);
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, C);
		MID->SetVectorParameterValue(TEXT("Color"), Color);
		C->SetMaterial(0, MID);
	}
	C->RegisterComponent();
	return C;
}

// Real aircraft (Sketchfab CC BY, see SourceArt/Sketchfab/CREDITS.md): nose +X, centred on the vehicle pivot.
static bool SupportRealBody(USceneComponent* Vehicle, AActor* Owner, const TCHAR* Prop, float LengthCm)
{
	UStaticMesh* M = CBProps::Load(Prop);
	if (!M || !Vehicle || !Owner) return false;
	const FBox B = CBProps::Bounds(Prop);
	const float S = LengthCm / FMath::Max(1.f, B.GetSize().GetMax());
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner);
	C->SetStaticMesh(M);
	C->SetupAttachment(Vehicle);
	const FRotator Nose(0.f, CBProps::NoseYaw(Prop), 0.f);
	C->SetRelativeScale3D(FVector(S));
	C->SetRelativeRotation(Nose);
	C->SetRelativeLocation(Nose.RotateVector(-B.GetCenter() * S));
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetGenerateOverlapEvents(false);
	C->SetCastShadow(true);
	C->RegisterComponent();
	CBProps::AddParts(C, Prop);
	return true;
}

void ACBSupport::BuildVehicle()
{
	UStaticMesh* Cube = Shape(TEXT("Cube"));
	UStaticMesh* Cyl = Shape(TEXT("Cylinder"));
	UStaticMesh* Sph = Shape(TEXT("Sphere"));
	UStaticMesh* Cone = Shape(TEXT("Cone"));
	const FRotator AlongX(-90.f, 0.f, 0.f); // cylinder / cone axis Z -> X
	const FLinearColor Glass(0.03f, 0.04f, 0.05f);
	const FLinearColor Black(0.02f, 0.02f, 0.02f);

	auto Plane = [&](const FLinearColor& Body, bool bCargoPlane)
	{
		Part(Cyl, FVector(0, 0, 0), AlongX, FVector(bCargoPlane ? 1.4f : 0.95f, bCargoPlane ? 1.4f : 0.95f, bCargoPlane ? 11.f : 9.f), Body);
		Part(Cone, FVector(bCargoPlane ? 5.9f : 5.0f, 0, 0), AlongX, FVector(0.95f, 0.95f, 1.4f), Body);
		Part(Sph, FVector(bCargoPlane ? 4.8f : 2.4f, 0, bCargoPlane ? 0.45f : 0.42f), FRotator::ZeroRotator, FVector(1.6f, 0.62f, 0.5f), Glass);
		Part(Cube, FVector(bCargoPlane ? 0.4f : -0.8f, 0, bCargoPlane ? 0.55f : 0.f), FRotator(0, bCargoPlane ? 0.f : 8.f, 0), FVector(bCargoPlane ? 2.2f : 3.0f, bCargoPlane ? 22.f : 9.6f, 0.14f), Body);
		Part(Cube, FVector(bCargoPlane ? -5.2f : -4.1f, 0, 1.0f), FRotator(0, 0, 0), FVector(1.6f, 0.12f, 2.0f), Body);
		Part(Cube, FVector(bCargoPlane ? -5.2f : -4.1f, 0, 0.2f), FRotator::ZeroRotator, FVector(1.2f, bCargoPlane ? 7.f : 3.8f, 0.1f), Body);
		if (bCargoPlane)
		{
			for (int32 s = -1; s <= 1; s += 2)
				for (int32 e = 1; e <= 2; ++e)
					Part(Cyl, FVector(1.f, s * 2.8f * e, 0.15f), AlongX, FVector(0.6f, 0.6f, 1.8f), Body * 0.7f);
		}
		else Part(Cyl, FVector(-4.7f, 0, 0), AlongX, FVector(0.7f, 0.7f, 0.4f), FLinearColor(0.08f, 0.06f, 0.05f));
	};

	switch (Kind)
	{
	case ECBSupportKind::Jet:
		if (!SupportRealBody(Vehicle, this, TEXT("sf_f16"), 1500.f)) Plane(FLinearColor(0.3f, 0.32f, 0.34f), false);
		break;
	case ECBSupportKind::Supply: Plane(FLinearColor(0.28f, 0.31f, 0.24f), true); break;
	case ECBSupportKind::Duster:
	{
		const FLinearColor Y(0.85f, 0.62f, 0.08f);
		Part(Cyl, FVector(0, 0, 0), AlongX, FVector(0.8f, 0.8f, 6.f), Y);
		Part(Cube, FVector(0.6f, 0, 0.7f), FRotator::ZeroRotator, FVector(1.4f, 10.f, 0.08f), Y);
		Part(Cube, FVector(0.6f, 0, -0.4f), FRotator::ZeroRotator, FVector(1.4f, 9.f, 0.08f), Y);
		Part(Sph, FVector(1.0f, 0, 0.55f), FRotator::ZeroRotator, FVector(1.0f, 0.55f, 0.45f), Glass);
		Part(Cube, FVector(-2.8f, 0, 0.6f), FRotator::ZeroRotator, FVector(1.0f, 0.08f, 1.2f), Y);
		Part(Cube, FVector(-2.8f, 0, 0.1f), FRotator::ZeroRotator, FVector(0.9f, 3.2f, 0.08f), Y);
		Rotor = Part(Cyl, FVector(3.1f, 0, 0), FRotator(0, 0, 90), FVector(2.2f, 2.2f, 0.03f), Black);
		Rotor->SetRelativeRotation(FRotator(0.f, 90.f, 90.f));
		// spray bar
		Part(Cyl, FVector(0.2f, 0, -0.6f), FRotator(0, 0, 90), FVector(0.06f, 0.06f, 8.f), Black);
		break;
	}
	case ECBSupportKind::Heli:
	{
		if (SupportRealBody(Vehicle, this, TEXT("sf_apache"), 1550.f)) break; // AH-64D gunship
		const FLinearColor O(0.19f, 0.22f, 0.15f);
		Part(Sph, FVector(0, 0, 0), FRotator::ZeroRotator, FVector(4.2f, 2.0f, 2.1f), O);
		Part(Sph, FVector(1.3f, 0, 0.2f), FRotator::ZeroRotator, FVector(1.9f, 1.7f, 1.4f), Glass);
		Part(Cyl, FVector(-4.2f, 0, 0.35f), AlongX, FVector(0.42f, 0.42f, 5.f), O);
		Part(Cube, FVector(-6.5f, 0, 1.0f), FRotator(-18.f, 0, 0), FVector(0.9f, 0.1f, 1.7f), O);
		Part(Cube, FVector(-5.8f, 0, 0.35f), FRotator::ZeroRotator, FVector(0.6f, 2.2f, 0.08f), O);
		Part(Cyl, FVector(0, 0, 1.15f), FRotator::ZeroRotator, FVector(0.35f, 0.35f, 0.5f), Black);
		Rotor = Part(Cyl, FVector(0, 0, 1.45f), FRotator::ZeroRotator, FVector(11.f, 11.f, 0.02f), FLinearColor(0.03f, 0.03f, 0.03f));
		TailRotor = Part(Cyl, FVector(-6.6f, 0.25f, 0.9f), FRotator(0, 0, 90), FVector(1.7f, 1.7f, 0.03f), FLinearColor(0.03f, 0.03f, 0.03f));
		for (int32 s = -1; s <= 1; s += 2)
		{
			Part(Cube, FVector(0.2f, s * 1.05f, -1.25f), FRotator::ZeroRotator, FVector(3.8f, 0.12f, 0.12f), Black);
			Part(Cube, FVector(0.9f, s * 0.95f, -0.9f), FRotator::ZeroRotator, FVector(0.1f, 0.1f, 0.7f), Black);
			Part(Cube, FVector(-0.6f, s * 0.95f, -0.9f), FRotator::ZeroRotator, FVector(0.1f, 0.1f, 0.7f), Black);
			// stub wings with rocket pods
			Part(Cube, FVector(-0.3f, s * 1.5f, -0.1f), FRotator::ZeroRotator, FVector(0.8f, 1.4f, 0.1f), O);
			Part(Cyl, FVector(-0.2f, s * 2.0f, -0.35f), AlongX, FVector(0.4f, 0.4f, 1.3f), Black);
		}
		// chin gun
		Part(Cyl, FVector(2.6f, 0, -0.75f), AlongX, FVector(0.12f, 0.12f, 1.2f), Black);
		break;
	}
	case ECBSupportKind::Siha:
	{
		const FLinearColor W(0.62f, 0.64f, 0.66f);
		Part(Cyl, FVector(0, 0, 0), AlongX, FVector(0.55f, 0.55f, 6.5f), W);
		Part(Sph, FVector(3.2f, 0, 0.05f), FRotator::ZeroRotator, FVector(0.8f, 0.55f, 0.6f), W);
		Part(Cube, FVector(0.3f, 0, 0.25f), FRotator::ZeroRotator, FVector(1.0f, 12.f, 0.1f), W);
		for (int32 s = -1; s <= 1; s += 2)
		{
			Part(Cyl, FVector(-0.2f, s * 1.3f, 0.2f), AlongX, FVector(0.18f, 0.18f, 4.4f), W);
			Part(Cube, FVector(-2.4f, s * 1.3f, 0.6f), FRotator(0, 0, s * 35.f), FVector(0.8f, 0.08f, 1.0f), W);
			Part(Cyl, FVector(0.4f, s * 2.6f, -0.35f), AlongX, FVector(0.22f, 0.22f, 1.4f), FLinearColor(0.1f, 0.1f, 0.1f));
		}
		Part(Sph, FVector(2.4f, 0, -0.4f), FRotator::ZeroRotator, FVector(0.45f, 0.45f, 0.45f), FLinearColor(0.05f, 0.05f, 0.06f));
		Rotor = Part(Cyl, FVector(-3.35f, 0, 0), FRotator(0, 0, 90), FVector(1.7f, 1.7f, 0.03f), FLinearColor(0.08f, 0.08f, 0.08f));
		Rotor->SetRelativeRotation(FRotator(0.f, 90.f, 90.f));
		break;
	}
	case ECBSupportKind::Dolmus:
	{
		const FLinearColor Y(0.9f, 0.7f, 0.08f);
		Part(Cube, FVector(0, 0, 1.4f), FRotator::ZeroRotator, FVector(5.4f, 2.1f, 2.2f), Y);
		Part(Cube, FVector(-0.2f, 0, 1.95f), FRotator::ZeroRotator, FVector(4.6f, 2.14f, 0.62f), Glass);
		Part(Cube, FVector(2.62f, 0, 1.9f), FRotator(-12.f, 0, 0), FVector(0.1f, 1.9f, 0.85f), Glass);
		Part(Cube, FVector(0, 0, 0.75f), FRotator::ZeroRotator, FVector(5.45f, 2.15f, 0.12f), FLinearColor(0.08f, 0.08f, 0.08f));
		Part(Cube, FVector(2.75f, 0, 0.55f), FRotator::ZeroRotator, FVector(0.2f, 2.1f, 0.35f), FLinearColor(0.15f, 0.15f, 0.16f), 0.8f);
		Part(Cube, FVector(0.5f, 0, 2.6f), FRotator::ZeroRotator, FVector(0.9f, 0.5f, 0.2f), FLinearColor(0.95f, 0.95f, 0.9f));
		for (int32 s = -1; s <= 1; s += 2)
		{
			Part(Sph, FVector(2.72f, s * 0.75f, 0.95f), FRotator::ZeroRotator, FVector(0.22f, 0.22f, 0.22f), FLinearColor(3.f, 3.f, 2.6f));
			for (int32 f = -1; f <= 1; f += 2)
				Part(Cyl, FVector(f * 1.75f, s * 1.0f, 0.38f), FRotator(0, 0, 90), FVector(0.76f, 0.76f, 0.3f), Black);
		}
		break;
	}
	case ECBSupportKind::Trafo:
	{
		const FLinearColor G(0.36f, 0.38f, 0.36f);
		Part(Cube, FVector(0, 0, 1.1f), FRotator::ZeroRotator, FVector(1.6f, 1.4f, 2.2f), G, 0.7f);
		for (int32 i = -2; i <= 2; ++i) Part(Cube, FVector(0, i * 0.28f, 1.0f), FRotator::ZeroRotator, FVector(1.8f, 0.05f, 1.6f), G * 0.8f, 0.7f);
		for (int32 i = -1; i <= 1; ++i)
		{
			Part(Cyl, FVector(i * 0.45f, 0, 2.45f), FRotator::ZeroRotator, FVector(0.18f, 0.18f, 0.55f), FLinearColor(0.75f, 0.55f, 0.35f));
			Part(Sph, FVector(i * 0.45f, 0, 2.75f), FRotator::ZeroRotator, FVector(0.14f, 0.14f, 0.14f), FLinearColor(0.2f, 0.6f, 1.6f));
		}
		Part(Cube, FVector(0.81f, 0, 1.5f), FRotator::ZeroRotator, FVector(0.02f, 0.6f, 0.5f), FLinearColor(0.9f, 0.75f, 0.05f));
		break;
	}
	case ECBSupportKind::Artillery: default: break;
	}

	if (Kind == ECBSupportKind::Supply)
	{
		Cargo = NewObject<UStaticMeshComponent>(this);
		Cargo->SetStaticMesh(Cube);
		Cargo->SetupAttachment(Root);
		Cargo->SetUsingAbsoluteLocation(true);
		Cargo->SetRelativeScale3D(FVector(1.2f, 1.2f, 0.9f));
		Cargo->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, Cargo);
			MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.2f, 0.24f, 0.14f));
			Cargo->SetMaterial(0, MID);
		}
		Cargo->RegisterComponent();
		if (CBProps::Load(TEXT("old_military_crate")))
		{
			// A35: a real army crate under the parachute instead of a plain box
			Cargo->SetStaticMesh(nullptr);
			Cargo->SetRelativeScale3D(FVector::OneVector);
			SupportRealBody(Cargo, this, TEXT("old_military_crate"), 150.f);
		}
		Cargo->SetVisibility(false, true);
		Chute = NewObject<UStaticMeshComponent>(this);
		Chute->SetStaticMesh(Sph);
		Chute->SetupAttachment(Cargo);
		Chute->SetUsingAbsoluteScale(true);
		Chute->SetRelativeLocation(FVector(0.f, 0.f, 520.f));
		Chute->SetRelativeScale3D(FVector(6.f, 6.f, 2.4f));
		Chute->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, Chute);
			MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.75f, 0.32f, 0.08f));
			Chute->SetMaterial(0, MID);
		}
		Chute->RegisterComponent();
		Chute->SetVisibility(false);
	}
	if (Kind == ECBSupportKind::Supply) Vehicle->SetRelativeScale3D(FVector(1.f));
}

// A23.1: support damage keeps its lethality on every difficulty / wave - it is multiplied by how much this zombie's
// health was scaled up from its base (Kıyamet x2.6, late waves more), so a bomb that kills a grunt on Normal still
// kills it on Kıyamet. Inside the marked area (the smoke / red ring the caller pointed at) it hits 1.5x harder.
static constexpr float CBSupportMarkRadius = 700.f;
static float CBSupportScale(const ACBZombie* Z, const FVector& Mark, bool bLockedTarget)
{
	if (!Z) return 1.f;
	const float Base = CBData::GetZombieStats(Z->GetKind()).Health;
	const float HpScale = Base > 1.f ? FMath::Clamp(Z->Stats.Health / Base, 1.f, 10.f) : 1.f;
	const float Area = FVector::Dist2D(Z->GetActorLocation(), Mark) <= CBSupportMarkRadius ? 1.5f : 1.f;
	return HpScale * Area * (bLockedTarget ? 1.35f : 1.f);
}

void ACBSupport::Damage(const FVector& Loc, float Radius, float Amount, ECBStatus Status, float Knock, bool bVisual)
{
	if (!Caller || !Caller->Abilities)
	{
		if (bVisual) ACBVfx::Explosion(this, Loc, Radius);
		return;
	}
	UCBAbilityComponent* A = Caller->Abilities;
	const FLinearColor C = Status == ECBStatus::Toxin ? FLinearColor(0.4f, 1.f, 0.2f) : FLinearColor(1.f, 0.5f, 0.15f);
	if (bVisual)
	{
		A->ExplodeVisual(Loc, Radius, Amount, C, Status);
		if (Amount > 0.f) UCBAudio::Play(this, TEXT("support/explosion"), Loc, FMath::Clamp(Radius / 400.f, 0.5f, 1.2f));
	}
	if (bVisual && Amount > 100.f && Radius >= 290.f) CBCollapse::Blast(GetWorld(), Loc, Radius);
	TArray<ACBZombie*> Hit;
	A->GetZombiesInRadius(Loc, Radius, Hit);
	for (ACBZombie* Z : Hit)
	{
		// lethal core, 60 % at the rim (was 50 %)
		const float Falloff = FMath::GetMappedRangeValueClamped(FVector2D(Radius * 0.35, Radius), FVector2D(1.0, 0.6), (double)FVector::Dist2D(Z->GetActorLocation(), Loc));
		A->DamageZombie(Z, Amount * Falloff * CBSupportScale(Z, Target, false), Status, Status != ECBStatus::None ? 1.f : 0.f);
		if (Knock > 0.f)
		{
			const FVector KDir = (Z->GetActorLocation() - Loc).GetSafeNormal2D();
			Z->ApplyKnock(KDir * Knock * 260.f + FVector(0.f, 0.f, 120.f + Knock * 40.f));
		}
	}
	if (const ACBCharacter* H = Caller)
	{
		const float D = FVector::Dist(H->GetActorLocation(), Loc);
		A->Shake(FMath::Clamp(1.2f - D / 3000.f, 0.f, 1.f) * FMath::Clamp(Radius / 400.f, 0.3f, 1.f));
	}
}

ACBZombie* ACBSupport::PickTarget(const FVector& Around, float Radius, bool bStrongest) const
{
	ACBZombie* Best = nullptr;
	float BestScore = -1.f;
	for (TActorIterator<ACBZombie> It(GetWorld()); It; ++It)
	{
		ACBZombie* Z = *It;
		if (!Z || Z->IsDead()) continue;
		const float D = FVector::Dist2D(Z->GetActorLocation(), Around);
		if (D > Radius) continue;
		const float Score = bStrongest ? Z->Health + (Z->IsBoss() ? 100000.f : 0.f) : (Radius - D) + FMath::FRand() * Radius * 0.6f;
		if (Score > BestScore) { BestScore = Score; Best = Z; }
	}
	return Best;
}

void ACBSupport::Bullet(const FVector& From, ACBZombie* Z, float Amount)
{
	if (!Z) return;
	const FVector To = Z->GetActorLocation() + FVector(FMath::FRandRange(-30.f, 30.f), FMath::FRandRange(-30.f, 30.f), FMath::FRandRange(-20.f, 50.f));
	ACBVfx::Lightning(this, From, To, FLinearColor(3.f, 2.2f, 0.8f), 1.6f);
	ACBVfx::Impact(this, To, (From - To).GetSafeNormal(), true);
	if (Caller && Caller->Abilities) Caller->Abilities->DamageZombie(Z, Amount * CBSupportScale(Z, Target, true));
	// misses chew up the ground around them
	const FVector G = GroundAt(GetWorld(), To + FVector(FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(-120.f, 120.f), 0.f));
	ACBVfx::Impact(this, G, FVector::UpVector, false);
}

void ACBSupport::Tick(float Dt)
{
	Super::Tick(Dt);
	Age += Dt;
	if (!bReplied && Age >= 3.0f)
	{
		bReplied = true;
		UCBAudio::Play2D(this, FString::Printf(TEXT("voice/%s_reply"), CBSupport::Key(Kind)), 0.95f);
		if (Caller) Caller->SetRadioSubtitle(CBSupport::Callsign[(int32)Kind], CBSupport::Lines[(int32)Kind][1], 3.2f);
	}
	if (Age - ArriveAt > -1.8f && Age - ArriveAt < 4.f && Kind != ECBSupportKind::Supply && Kind != ECBSupportKind::Trafo) CBCollapse::Rumble(GetWorld(), 0.5f);
	TickVehicle(Age - ArriveAt, Dt);
	if (Age > ArriveAt + Life)
	{
		for (int32 Id : Clouds) ACBVfx::StopEmitter(this, Id);
		if (Smoke >= 0) ACBVfx::StopEmitter(this, Smoke);
		Destroy();
	}
}

void ACBSupport::TickVehicle(float T, float Dt)
{
	UWorld* W = GetWorld();
	const float P = Power();
	const FRotator Face = Dir.Rotation();
	auto Show = [&](bool b) { if (Vehicle->IsVisible() != b) Vehicle->SetVisibility(b, true); };
	if (Rotor) Rotor->AddLocalRotation(FRotator(0.f, (Kind == ECBSupportKind::Heli ? 1500.f : 0.f) * Dt, 0.f));
	if (Rotor && Kind != ECBSupportKind::Heli) Rotor->AddLocalRotation(FRotator(0.f, 0.f, 2400.f * Dt));
	if (TailRotor) TailRotor->AddLocalRotation(FRotator(0.f, 0.f, 2600.f * Dt));

	switch (Kind)
	{
	case ECBSupportKind::Jet:
	case ECBSupportKind::Supply:
	case ECBSupportKind::Duster:
	{
		// A16.3: jet flies low enough to read on screen (was 2600 cm / invisible)
		const float Speed = Kind == ECBSupportKind::Jet ? 9500.f : (Kind == ECBSupportKind::Supply ? 5200.f : 4200.f);
		// clear the rooftops (city blocks reach ~25 m): attack run at 45 m, bombs fall the rest
		const float Alt = Kind == ECBSupportKind::Jet ? 4500.f : (Kind == ECBSupportKind::Supply ? 3200.f : 3000.f);
		const FVector Pos = Target + Dir * (T * Speed) + FVector(0.f, 0.f, Alt);
		const bool bOn = T > -2.8f && T < 3.0f;
		Show(bOn);
		const float Bank = Kind == ECBSupportKind::Jet ? FMath::Sin(T * 1.4f) * 18.f : 0.f;
		Vehicle->SetWorldLocationAndRotation(Pos, FRotator(Kind == ECBSupportKind::Jet ? -6.f : 0.f, Face.Yaw, Bank));
		if (bOn && NextTick <= Age)
		{
			NextTick = Age + 0.035f;
			// contrail / exhaust
			if (Kind == ECBSupportKind::Jet) ACBVfx::MuzzleSmoke(this, Pos - Dir * 520.f, -Dir);
		}
		if (NextVoice == 0.f && T > -1.6f)
		{
			NextVoice = 1.f;
			UCBAudio::Play(this, Kind == ECBSupportKind::Jet ? TEXT("support/jet") : TEXT("support/heli"), Target + FVector(0.f, 0.f, 600.f), Kind == ECBSupportKind::Jet ? 1.6f : 1.1f, Kind == ECBSupportKind::Jet ? 1.f : 0.7f);
		}
		if (Kind == ECBSupportKind::Jet)
		{
			// stick of 7 bombs released just before the target, walking across it
			while (Dropped < 7 && T >= -0.55f + Dropped * 0.13f)
			{
				const FVector From = Pos - FVector(0.f, 0.f, 120.f);
				const FVector To = GroundAt(W, Target + Dir * ((Dropped - 3) * 360.f + 260.f) + FVector::CrossProduct(Dir, FVector::UpVector) * FMath::FRandRange(-160.f, 160.f));
				++Dropped;
				TWeakObjectPtr<ACBSupport> Self(this);
				const float Dmg = 340.f * P;
				ACBVfx::Projectile(this, From, To, 0.95f, 0.f, ECBProjKind::Missile, [Self, To, Dmg]()
				{
					if (Self.IsValid()) Self->Damage(To, 480.f, Dmg, ECBStatus::Burn, 2.2f);
				});
				UCBAudio::Play(this, TEXT("support/whistle"), To, 0.7f, FMath::FRandRange(0.9f, 1.15f));
			}
		}
		else if (Kind == ECBSupportKind::Supply)
		{
			if (!Cargo) break;
			if (Dropped == 0 && T >= 0.f)
			{
				Dropped = 1;
				Cargo->SetWorldLocation(Pos - FVector(0.f, 0.f, 250.f));
				Cargo->SetVisibility(true, true);
				CargoVel = Dir * 900.f;
				if (CBData::IsIndoor(W)) // A39: through the ceiling, without its parachute
				{
					Cargo->SetWorldLocation(Target + FVector(0.f, 0.f, 330.f));
					CargoVel = FVector(0.f, 0.f, -500.f);
					CBCollapse::Blast(W, Target, 330.f);
				}
			}
			if (Dropped == 1 && !bCargoLanded)
			{
				const float ChuteOpen = FMath::Clamp((T - 0.6f) / 0.5f, 0.f, 1.f);
				if (Chute) { Chute->SetVisibility(ChuteOpen > 0.f && !CBData::IsIndoor(W)); Chute->SetRelativeScale3D(FVector(6.f, 6.f, 2.4f) * FMath::Max(0.05f, ChuteOpen)); }
				const float Fall = FMath::Lerp(1400.f, 380.f, ChuteOpen);
				CargoVel = FMath::VInterpTo(CargoVel, FVector(0.f, 0.f, -Fall), Dt, 2.f);
				FVector L = Cargo->GetComponentLocation() + CargoVel * Dt;
				// steer gently onto the smoke
				L += (Target - L).GetSafeNormal2D() * 120.f * Dt;
				const FVector G = GroundAt(W, L);
				Cargo->SetWorldRotation(FRotator(FMath::Sin(Age * 1.7f) * 6.f, Face.Yaw, FMath::Cos(Age * 1.3f) * 6.f));
				const FVector CrateSize = Cargo->GetStaticMesh() ? FVector(0.f, 0.f, 90.f) : CBProps::Bounds(TEXT("old_military_crate")).GetSize();
				const float CrateHalf = Cargo->GetStaticMesh() ? 45.f : 0.5f * CrateSize.Z * 150.f / FMath::Max(1.f, static_cast<float>(CrateSize.GetMax()));
				if (L.Z <= G.Z + CrateHalf)
				{
					L.Z = G.Z + CrateHalf;
					bCargoLanded = true;
					Cargo->SetWorldRotation(FRotator(0.f, Face.Yaw + 15.f, 0.f));
					if (Chute) Chute->SetVisibility(false);
					ACBVfx::Burst(this, G, ECBVfxKind::Dust, 260.f, 18);
					UCBAudio::Play(this, TEXT("weapons/melee"), G, 1.f, 0.5f);
					// web supply: ammo + med + armor
					ACBPickup::Drop(W, G + FVector(90.f, 0.f, 30.f), ECBPickupKind::Ammo, 1);
					ACBPickup::Drop(W, G + FVector(-90.f, 40.f, 30.f), ECBPickupKind::Ammo, 1);
					ACBPickup::Drop(W, G + FVector(0.f, 100.f, 30.f), ECBPickupKind::Medkit, 1);
					ACBPickup::Drop(W, G + FVector(0.f, -100.f, 30.f), ECBPickupKind::Armor, 1);
					ACBPickup::Drop(W, G + FVector(70.f, -70.f, 30.f), ECBPickupKind::Medkit, 1);
					if (Smoke >= 0) ACBVfx::StopEmitter(this, Smoke);
					Smoke = ACBVfx::Emitter(this, G + FVector(0.f, 0.f, 60.f), ECBVfxKind::Heal, 80.f, Life);
				}
				Cargo->SetWorldLocation(L);
			}
		}
		else // duster: lays a toxic strip under its path, then it festers
		{
			if (T > -0.9f && T < 0.9f && NextShot <= Age)
			{
				NextShot = Age + 0.09f;
				const FVector G = GroundAt(W, FVector(Pos.X, Pos.Y, Target.Z));
				CloudPts.Add(G);
				Clouds.Add(ACBVfx::Emitter(this, G + FVector(0.f, 0.f, 60.f), ECBVfxKind::Toxic, 300.f, 9.f));
				ACBVfx::MuzzleSmoke(this, Pos - FVector(0.f, 0.f, 80.f), FVector(0.f, 0.f, -1.f));
			}
			if (T > 0.f && T < 9.5f && Age >= NextTick + 0.45f && CloudPts.Num() > 0 && Caller && Caller->Abilities)
			{
				NextTick = Age;
				for (TActorIterator<ACBZombie> It(W); It; ++It)
				{
					ACBZombie* Z = *It;
					if (!Z || Z->IsDead()) continue;
					for (const FVector& C : CloudPts)
						if (FVector::Dist2D(C, Z->GetActorLocation()) < 300.f) { Caller->Abilities->DamageZombie(Z, 24.f * P * CBSupportScale(Z, Target, false), ECBStatus::Toxin, 1.f); break; }
				}
			}
		}
		break;
	}
	case ECBSupportKind::Heli:
	{
		const float Stay = 12.f;
		const float Ang = T * 0.33f;
		const FVector Orbit = Target + FVector(FMath::Cos(Ang), FMath::Sin(Ang), 0.f) * 1500.f + FVector(0.f, 0.f, 3000.f);
		FVector Pos;
		if (T < 0.f) Pos = FMath::Lerp(Orbit - Dir * 7000.f + FVector(0.f, 0.f, 900.f), Orbit, FMath::Clamp(1.f + T / 3.f, 0.f, 1.f));
		else if (T < Stay) Pos = Orbit;
		else Pos = Orbit + Dir * FMath::Square(T - Stay) * 900.f + FVector(0.f, 0.f, (T - Stay) * 300.f);
		Show(T > -3.f && T < Stay + 6.f);
		const FVector Look = (T < Stay) ? (Target - Pos) : Dir;
		Vehicle->SetWorldLocationAndRotation(Pos, FRotator(T < 0.f ? -10.f : -6.f, Look.Rotation().Yaw, FMath::Sin(T * 0.8f) * 6.f));
		if (T > -3.f && Age >= NextVoice)
		{
			NextVoice = Age + 2.3f;
			UCBAudio::Play(this, TEXT("support/heli"), Pos, 1.2f);
		}
		if (T > 0.f && T < Stay && Age >= NextShot)
		{
			const bool bBurst = FMath::Fmod(T, 3.2f) < 2.2f;
			NextShot = Age + (bBurst ? 0.075f : 0.3f);
			if (bBurst)
			{
				const FVector Gun = Vehicle->GetComponentTransform().TransformPosition(FVector(330.f, 0.f, -80.f));
				if (ACBZombie* Z = PickTarget(Target, 2300.f, false)) Bullet(Gun, Z, 30.f * P);
				if (FMath::Fmod(Age, 0.15f) < 0.08f) UCBAudio::Play(this, TEXT("weapons/lmg"), Pos, 0.9f, 0.85f);
			}
		}
		if (T > 1.f && T < Stay && FMath::Fmod(T, 4.f) < Dt)
		{
			// rocket pods
			if (ACBZombie* Z = PickTarget(Target, 2300.f, true))
			{
				const FVector To = Z->GetActorLocation();
				TWeakObjectPtr<ACBSupport> Self(this);
				const float Dmg = 220.f * P;
				ACBVfx::Projectile(this, Pos + FVector(0.f, 0.f, -60.f), To, 0.6f, 0.f, ECBProjKind::Missile, [Self, To, Dmg]() { if (Self.IsValid()) Self->Damage(To, 300.f, Dmg, ECBStatus::None, 1.5f); });
				UCBAudio::Play(this, TEXT("support/missile"), Pos, 0.9f);
			}
		}
		if (T > 1.5f && T < Stay && FMath::Fmod(T, 4.5f) < Dt)
			UCBAudio::Play2D(this, FString::Printf(TEXT("voice/hover_%d"), FMath::RandRange(1, 3)), 0.8f);
		break;
	}
	case ECBSupportKind::Siha:
	{
		const float Stay = 10.f;
		const float Ang = T * 0.22f;
		const FVector Orbit = Target + FVector(FMath::Cos(Ang), FMath::Sin(Ang), 0.f) * 1100.f + FVector(0.f, 0.f, 3000.f);
		FVector Pos = Orbit;
		if (T < 0.f) Pos = FMath::Lerp(Orbit - Dir * 8000.f, Orbit, FMath::Clamp(1.f + T / 3.f, 0.f, 1.f));
		else if (T > Stay) Pos = Orbit + Dir * FMath::Square(T - Stay) * 700.f;
		Show(T > -3.f && T < Stay + 6.f);
		const FVector Tangent(-FMath::Sin(Ang), FMath::Cos(Ang), 0.f);
		Vehicle->SetWorldLocationAndRotation(Pos, FRotator(0.f, (T < 0.f || T > Stay ? Dir : Tangent).Rotation().Yaw, T >= 0.f && T <= Stay ? -14.f : 0.f));
		if (T > 0.f && T < Stay && Age >= NextShot)
		{
			NextShot = Age + 1.6f;
			if (ACBZombie* Z = PickTarget(Target, 2600.f, true))
			{
				const FVector To = Z->GetActorLocation();
				TWeakObjectPtr<ACBSupport> Self(this);
				const float Dmg = 480.f * P;
				ACBVfx::Ring(this, GroundAt(W, To) + FVector(0.f, 0.f, 6.f), 260.f, ECBVfxKind::Shock);
				ACBVfx::Projectile(this, Pos - FVector(0.f, 0.f, 60.f), To, 1.1f, 0.f, ECBProjKind::Missile, [Self, To, Dmg]() { if (Self.IsValid()) Self->Damage(To, 330.f, Dmg, ECBStatus::Burn, 2.f); });
				UCBAudio::Play(this, TEXT("support/missile"), To, 0.8f);
			}
		}
		break;
	}
	case ECBSupportKind::Artillery:
	{
		if (NextVoice == 0.f && T > -1.2f) { NextVoice = 1.f; UCBAudio::Play(this, TEXT("support/whistle"), Target, 1.3f); }
		while (Dropped < 12 && T >= Dropped * 0.38f)
		{
			const float R = 950.f * FMath::Sqrt(FMath::FRand());
			const float A = FMath::FRand() * 2.f * PI;
			const FVector To = GroundAt(W, Target + FVector(FMath::Cos(A) * R, FMath::Sin(A) * R, 0.f));
			const FVector From = To + FVector(-Dir.X * 900.f, -Dir.Y * 900.f, 4200.f);
			++Dropped;
			TWeakObjectPtr<ACBSupport> Self(this);
			const float Dmg = 260.f * P;
			ACBVfx::Projectile(this, From, To, 0.75f, 0.f, ECBProjKind::Missile, [Self, To, Dmg]() { if (Self.IsValid()) Self->Damage(To, 440.f, Dmg, ECBStatus::None, 2.4f); });
			if (Dropped % 3 == 0) UCBAudio::Play(this, TEXT("support/whistle"), To, 0.8f, FMath::FRandRange(0.85f, 1.1f));
		}
		break;
	}
	case ECBSupportKind::Dolmus:
	{
		const FVector Flat = Target + Dir * (T * 1900.f);
		const FVector G = GroundAt(W, Flat);
		Show(T > -1.9f && T < 1.9f);
		Vehicle->SetWorldLocationAndRotation(G, FRotator(FMath::Sin(T * 9.f) * 1.2f, Face.Yaw, FMath::Cos(T * 7.f) * 1.5f));
		if (NextVoice == 0.f && T > -1.9f) { NextVoice = 1.f; UCBAudio::Play(this, TEXT("support/heli"), G, 0.8f, 0.45f); }
		if (T > -1.9f && T < 1.9f && Caller && Caller->Abilities)
		{
			for (TActorIterator<ACBZombie> It(W); It; ++It)
			{
				ACBZombie* Z = *It;
				if (!Z || Z->IsDead() || Rammed.Contains(Z)) continue;
				const FVector D = Z->GetActorLocation() - G;
				if (FMath::Abs(FVector::DotProduct(D, Dir)) < 300.f && FMath::Abs(FVector::DotProduct(D, FVector::CrossProduct(Dir, FVector::UpVector))) < 150.f)
				{
					Rammed.Add(Z);
					Caller->Abilities->DamageZombie(Z, 650.f * P * CBSupportScale(Z, Target, false));
					const float Side = FVector::DotProduct(D, FVector::CrossProduct(Dir, FVector::UpVector)) >= 0.f ? 1.f : -1.f;
					Z->ApplyKnock(Dir * 1100.f + FVector::CrossProduct(Dir, FVector::UpVector) * Side * 500.f + FVector(0.f, 0.f, 520.f));
					ACBVfx::Burst(this, Z->GetActorLocation(), ECBVfxKind::Blood, 120.f, 10);
					UCBAudio::Play(this, TEXT("weapons/melee"), Z->GetActorLocation(), 1.f, 0.7f);
				}
			}
			if (Age >= NextTick) { NextTick = Age + 0.08f; ACBVfx::Burst(this, G - Dir * 280.f, ECBVfxKind::Dust, 90.f, 2); }
		}
		break;
	}
	case ECBSupportKind::Trafo:
	{
		const FVector G = Target;
		if (T < 0.f)
		{
			Show(T > -0.7f);
			Vehicle->SetWorldLocationAndRotation(G + FVector(0.f, 0.f, FMath::Square(-T / 0.7f) * 2800.f), FRotator(0.f, Face.Yaw + T * 200.f, 0.f));
		}
		else
		{
			Show(T < Life - 0.5f);
			Vehicle->SetWorldLocationAndRotation(G, FRotator(0.f, Face.Yaw, 3.f));
			if (Dropped == 0)
			{
				Dropped = 1;
				Damage(G, 360.f, 180.f * P, ECBStatus::None, 2.f);
				ACBVfx::Burst(this, G + FVector(0.f, 0.f, 120.f), ECBVfxKind::Shock, 300.f, 30);
				ACBVfx::Flash(this, G + FVector(0.f, 0.f, 200.f), FLinearColor(0.4f, 0.7f, 1.f), 60000.f, 1600.f, 0.25f);
			}
			if (T < 9.f && Age >= NextShot && Caller && Caller->Abilities)
			{
				NextShot = Age + 0.55f;
				FVector From = G + FVector(0.f, 0.f, 275.f);
				TSet<ACBZombie*> Hit;
				for (int32 Hop = 0; Hop < 5; ++Hop)
				{
					ACBZombie* Best = nullptr;
					float BestD = Hop == 0 ? 1500.f : 600.f;
					for (TActorIterator<ACBZombie> It(W); It; ++It)
					{
						ACBZombie* Z = *It;
						if (!Z || Z->IsDead() || Hit.Contains(Z)) continue;
						const float D = FVector::Dist(Z->GetActorLocation(), From);
						if (D < BestD) { BestD = D; Best = Z; }
					}
					if (!Best) break;
					Hit.Add(Best);
					const FVector To = Best->GetActorLocation() + FVector(0.f, 0.f, 40.f);
					ACBVfx::Lightning(this, From, To, FLinearColor(0.5f, 0.8f, 3.f), 4.f);
					ACBVfx::Burst(this, To, ECBVfxKind::Shock, 80.f, 6);
					Caller->Abilities->DamageZombie(Best, 110.f * P * CBSupportScale(Best, Target, true));
					Best->Stagger(0.45f);
					From = To;
				}
				if (Hit.Num() > 0) ACBVfx::Flash(this, G + FVector(0.f, 0.f, 260.f), FLinearColor(0.4f, 0.7f, 1.f), 12000.f, 900.f, 0.08f);
			}
		}
		break;
	}
	}
}

// ------------------------------------------------------------------ A39: collapsing rooms
namespace CBCollapse
{
	struct FPiece
	{
		TWeakObjectPtr<UStaticMeshComponent> C;
		FVector V = FVector::ZeroVector;
		FRotator Spin = FRotator::ZeroRotator;
		float Floor = 0.f;
		float Rest = 5.f;
		bool bRest = false;
	};
	struct FHit { FVector At; float Radius; };
	static TArray<FPiece> Pieces;
	static TArray<FHit> Queue;
	static TArray<FVector> Holes, Breaches;
	static TArray<TWeakObjectPtr<USpotLightComponent>> Shafts;
	static TWeakObjectPtr<AActor> Holder;
	static TWeakObjectPtr<UWorld> HolderWorld;
	static float RumbleUntil = -1.f, NextDust = 0.f, NextBreak = 0.f;
	static TAutoConsoleVariable<int32> CVarCollapse(TEXT("cb.world.Collapse"), 1, TEXT("1 = ceilings and inner walls of closed maps break under heavy fire (A39)"));

	static bool IsMine(const UWorld* W) { return W && W->GetMapName().Contains(TEXT("L_Mine")); }

	static AActor* GetHolder(UWorld* World)
	{
		if (HolderWorld.Get() != World || !Holder.IsValid())
		{
			Pieces.Reset(); Queue.Reset(); Holes.Reset(); Breaches.Reset(); Shafts.Reset();
			RumbleUntil = -1.f; NextDust = NextBreak = 0.f;
			HolderWorld = World;
			FActorSpawnParameters SP;
			SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AActor* A = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, SP);
			if (!A) return nullptr;
			USceneComponent* R = NewObject<USceneComponent>(A);
			R->SetMobility(EComponentMobility::Movable);
			A->SetRootComponent(R);
			R->RegisterComponent();
			Holder = A;
		}
		return Holder.Get();
	}

	FVector Ground(UWorld* World, const FVector& P)
	{
		if (!World) return P;
		const APawn* Pawn = UGameplayStatics::GetPlayerPawn(World, 0);
		const float Base = Pawn ? static_cast<float>(Pawn->GetActorLocation().Z) : static_cast<float>(P.Z) + 90.f;
		FHitResult Hit;
		const FCollisionObjectQueryParams Q(ECC_WorldStatic);
		const FVector From(P.X, P.Y, Base + 40.f);
		if (World->LineTraceSingleByObjectType(Hit, From, From - FVector(0.f, 0.f, 700.f), Q) && !Hit.bStartPenetrating) return Hit.ImpactPoint;
		return FVector(P.X, P.Y, Base - 90.f);
	}

	static UStaticMeshComponent* Add(UWorld* World, UStaticMesh* M, const FTransform& T, bool bBlock = false)
	{
		AActor* A = GetHolder(World);
		if (!A || !M) return nullptr;
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(A);
		C->SetMobility(EComponentMobility::Movable);
		C->SetStaticMesh(M);
		C->SetupAttachment(A->GetRootComponent());
		C->SetWorldTransform(T);
		if (bBlock) C->SetCollisionProfileName(TEXT("BlockAll"));
		else C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetGenerateOverlapEvents(false);
		C->RegisterComponent();
		return C;
	}

	static void Throw(UStaticMeshComponent* C, const FVector& V, float FloorZ)
	{
		if (!C || !C->GetStaticMesh()) return;
		const FVector E = C->GetStaticMesh()->GetBoundingBox().GetExtent() * C->GetComponentScale().GetAbs();
		FPiece P;
		P.C = C;
		P.V = V;
		P.Spin = FRotator(FMath::FRandRange(-150.f, 150.f), FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(-150.f, 150.f)) * (E.GetMax() > 90.f ? 0.35f : 1.f);
		P.Floor = FloorZ;
		P.Rest = static_cast<float>(E.GetMin()) * 0.7f + FMath::FRandRange(0.f, 12.f);
		Pieces.Add(P);
		while (Pieces.Num() > 160)
		{
			if (UStaticMeshComponent* Old = Pieces[0].C.Get()) Old->DestroyComponent();
			Pieces.RemoveAt(0);
		}
	}

	static UStaticMesh* Kit(const TCHAR* Sub)
	{
		const FString S(Sub);
		int32 Slash = INDEX_NONE;
		S.FindLastChar(TEXT('/'), Slash);
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/%s.%s"), *S, *S.RightChop(Slash + 1)), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	static UStaticMesh* Chunk(bool bMine)
	{
		static const TCHAR* House[] = {
			TEXT("DerelictCorridor/Assets/Fab/Megascans/3D/Ind_Rubble_Debris_Concrete_Pack_01/SM_Ind_Rubble_Debris_Concrete_Pack_01_A"),
			TEXT("DerelictCorridor/Assets/Fab/Megascans/3D/Ind_Rubble_Debris_Concrete_Pack_01/SM_Ind_Rubble_Debris_Concrete_Pack_01_B"),
			TEXT("DerelictCorridor/Assets/Fab/Megascans/3D/Ind_Rubble_Debris_Concrete_Pack_01/SM_Ind_Rubble_Debris_Concrete_Pack_01_C"),
			TEXT("DerelictCorridor/Assets/Fab/Megascans/3D/Ind_Rubble_Debris_Concrete_Pack_01/SM_Ind_Rubble_Debris_Concrete_Pack_01_D"),
			TEXT("DerelictCorridor/Assets/Fab/Megascans/3D/Ind_Rubble_Debris_Concrete_Pack_01/SM_Ind_Rubble_Debris_Concrete_Pack_01_E"),
			TEXT("DerelictCorridor/Assets/Fab/Megascans/3D/Ind_Rubble_Pile_Debris_Concrete_M_01/SM_Ind_Rubble_Pile_Debris_Concrete_M_01") };
		static const TCHAR* Rock[] = {
			TEXT("Scene_OldMine/Assets/Megascans/3D_Assets/For_Tro_Rock_S_03/SM_For_Tro_Rock_S_03"),
			TEXT("Scene_OldMine/Assets/Megascans/3D_Assets/Des_Wes_Rock_Sand_Weathered_25/SM_Des_Wes_Rock_Sand_Weathered_25") };
		return bMine ? Kit(Rock[FMath::RandRange(0, 9) < 7 ? 0 : 1]) : Kit(House[FMath::RandRange(0, UE_ARRAY_COUNT(House) - 1)]);
	}

	static void Chunks(UWorld* World, const FVector& At, float Spread, float Height, int32 Num, float MinCm, float MaxCm, const FVector& Push, float FloorZ)
	{
		const bool bMine = IsMine(World);
		for (int32 i = 0; i < Num; ++i)
		{
			UStaticMesh* M = Chunk(bMine);
			if (!M) return;
			const float S = FMath::FRandRange(MinCm, MaxCm) / FMath::Max(1.f, static_cast<float>(M->GetBoundingBox().GetSize().GetMax()));
			const FVector Off(FMath::FRandRange(-Spread, Spread), FMath::FRandRange(-Spread, Spread), FMath::FRandRange(-0.4f, 0.4f) * Height);
			const FRotator Rot(FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f));
			Throw(Add(World, M, FTransform(Rot, At + Off, FVector(S))), Push * FMath::FRandRange(0.4f, 1.2f) + FVector(Off.X, Off.Y, 0.f) * FMath::FRandRange(0.2f, 1.f), FloorZ);
		}
	}

	void Blast(UWorld* World, const FVector& At, float Radius)
	{
		if (!World || CVarCollapse.GetValueOnGameThread() == 0 || !CBData::IsIndoor(World) || !GetHolder(World)) return;
		for (const FHit& H : Queue) if (FVector::Dist2D(H.At, At) < 220.f) return;
		if (Queue.Num() < 24) Queue.Add({ At, Radius });
	}

	void Rumble(UWorld* World, float Seconds)
	{
		if (World && CBData::IsIndoor(World) && GetHolder(World)) RumbleUntil = FMath::Max(RumbleUntil, World->GetTimeSeconds() + Seconds);
	}

	/** daylight through a hole in the roof slab */
	static void Hole(UWorld* World, const FVector& Floor)
	{
		if (Holes.Num() >= 36) return;
		for (const FVector& H : Holes) if (FVector::Dist2D(H, Floor) < 420.f) return;
		FHitResult Up;
		if (!World->LineTraceSingleByObjectType(Up, Floor + FVector(0.f, 0.f, 150.f), Floor + FVector(0.f, 0.f, 900.f), FCollisionObjectQueryParams(ECC_WorldStatic)) || Up.bStartPenetrating) return;
		Holes.Add(Floor);
		const FVector Top = Up.ImpactPoint;
		// the sky: three overlapping bright cards, the edge hidden by broken concrete
		UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
		UMaterialInterface* Sky = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/DerelictCorridor/Materials/MaterialInstances/Emissive/MI_Emissive_07.MI_Emissive_07"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		const float Yaw = FMath::FRandRange(0.f, 90.f);
		for (int32 i = 0; i < 3 && Sky; ++i)
			if (UStaticMeshComponent* C = Add(World, Plane, FTransform(FRotator(0.f, Yaw + i * 34.f, 180.f), Top - FVector(0.f, 0.f, 3.f + i), FVector(2.5f - i * 0.25f, 1.7f + i * 0.2f, 1.f))))
			{
				C->SetMaterial(0, Sky);
				C->SetCastShadow(false);
			}
		for (int32 i = 0; i < 15; ++i)
		{
			UStaticMesh* M = Chunk(false);
			if (!M) break;
			const float A = i * 24.f + FMath::FRandRange(-8.f, 8.f);
			const float S = FMath::FRandRange(60.f, 105.f) / FMath::Max(1.f, static_cast<float>(M->GetBoundingBox().GetSize().GetMax()));
			Add(World, M, FTransform(FRotator(FMath::FRandRange(0.f, 360.f), A, FMath::FRandRange(0.f, 360.f)), Top + FRotator(0.f, A, 0.f).Vector() * FMath::FRandRange(112.f, 150.f) - FVector(0.f, 0.f, 6.f), FVector(S)));
		}
		if (UStaticMesh* Bar = Kit(TEXT("DerelictCorridor/Assets/Fab/Megascans/3D/Ind_Con_Supplies_Beam_Metal_Rusty_02/SM_Ind_Con_Supplies_Beam_Metal_Rusty_02_A")))
			for (int32 i = 0; i < 4; ++i)
			{
				const float A = Yaw + i * 90.f + FMath::FRandRange(-25.f, 25.f);
				Add(World, Bar, FTransform(FRotator(FMath::FRandRange(-62.f, -30.f), A + 180.f, 0.f), Top + FRotator(0.f, A, 0.f).Vector() * 105.f - FVector(0.f, 0.f, 45.f), FVector(0.75f, 0.45f, 0.45f)));
			}
		if (AActor* A = GetHolder(World))
		{
			USpotLightComponent* L = NewObject<USpotLightComponent>(A);
			L->SetMobility(EComponentMobility::Movable);
			L->SetupAttachment(A->GetRootComponent());
			L->SetWorldLocationAndRotation(Top - FVector(0.f, 0.f, 12.f), FRotator(-83.f, Yaw, 0.f));
			L->SetIntensityUnits(ELightUnits::Candelas);
			L->SetIntensity(1500.f);
			L->SetLightColor(FLinearColor(0.66f, 0.82f, 1.f));
			L->SetAttenuationRadius(1300.f);
			L->SetInnerConeAngle(16.f);
			L->SetOuterConeAngle(44.f);
			L->SetSourceRadius(60.f);
			L->SetVolumetricScatteringIntensity(3.f);
			L->SetCastShadows(true);
			L->RegisterComponent();
			Shafts.Add(L);
			for (int32 i = 0; i < Shafts.Num() - 3; ++i) if (USpotLightComponent* Old = Shafts[i].Get()) Old->SetCastShadows(false);
		}
		ACBVfx::Emitter(GetHolder(World), Top - FVector(0.f, 0.f, 60.f), ECBVfxKind::Dust, 130.f, 5.f);
	}

	static void Break(UWorld* World, const FVector& Where, float Radius)
	{
		const bool bMine = IsMine(World);
		const FVector Floor = Ground(World, Where);
		const float R = FMath::Clamp(Radius * 0.72f, 230.f, 360.f);
		UCBAudio::Play(GetHolder(World), TEXT("support/explosion"), Floor + FVector(0.f, 0.f, 250.f), 0.9f, 0.55f);
		if (bMine)
		{
			// solid rock above: it does not open, it drops
			FHitResult Up;
			const bool bRoof = World->LineTraceSingleByObjectType(Up, Floor + FVector(0.f, 0.f, 150.f), Floor + FVector(0.f, 0.f, 1400.f), FCollisionObjectQueryParams(ECC_WorldStatic));
			const FVector Top = bRoof && !Up.bStartPenetrating ? Up.ImpactPoint : Floor + FVector(0.f, 0.f, 260.f);
			Chunks(World, Top - FVector(0.f, 0.f, 40.f), R * 0.75f, 60.f, 16, 22.f, 95.f, FVector(0.f, 0.f, -60.f), Floor.Z);
			ACBVfx::Burst(GetHolder(World), Top - FVector(0.f, 0.f, 60.f), ECBVfxKind::Dust, R, 26);
			ACBVfx::Emitter(GetHolder(World), Top - FVector(0.f, 0.f, 80.f), ECBVfxKind::Dust, R * 0.6f, 4.f);
			return;
		}

		const double T0 = FPlatformTime::Seconds();
		TArray<UInstancedStaticMeshComponent*> Comps;
		const FVector Mid = Floor + FVector(0.f, 0.f, 220.f);
		for (TObjectIterator<UInstancedStaticMeshComponent> It; It; ++It)
			if (It->GetWorld() == World && It->IsRegistered() && It->GetStaticMesh() && It->Bounds.GetBox().ExpandBy(R + 300.f).IsInside(Mid)) Comps.Add(*It);

		// A41: the sample's own rooms stand as single pieces, not as instances
		TArray<UStaticMeshComponent*> Loose;
		const FBox Reach = FBox::BuildAABB(Mid, FVector(R + 300.f));
		for (TObjectIterator<UStaticMeshComponent> It; It; ++It)
			if (It->GetWorld() == World && It->IsRegistered() && It->IsVisible() && It->GetStaticMesh() && !It->IsA<UInstancedStaticMeshComponent>() && It->GetOwner() != Holder.Get()
				&& It->Bounds.GetBox().Intersect(Reach) && It->GetStaticMesh()->GetPathName().Contains(TEXT("DerelictCorridor"))) Loose.Add(*It);
		auto Drop = [](UStaticMeshComponent* C) { C->SetVisibility(false); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); };
		const double T1 = FPlatformTime::Seconds();
		// 1. inner walls: there must be walkable floor on both sides, the outer walls stay
		struct FWall { FTransform T; TArray<UMaterialInterface*> Mats; };
		TArray<FWall> Walls;
		UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
		auto IsWall = [](const FString& N) { return N.StartsWith(TEXT("SM_Wall_Center")) || N.StartsWith(TEXT("SM_Door_Center")) || N.StartsWith(TEXT("SM_DoubleDoor_Center")); };
		auto TakesWall = [&](const FTransform& T)
		{
			if (Walls.Num() >= 3) return false;
			const FVector L = T.InverseTransformPosition(FVector(Floor.X, Floor.Y, T.GetLocation().Z));
			if (FMath::Abs(L.X) > 256.f || FMath::Abs(L.Y) > R * 0.8f) return false;
			for (const float Sd : { -1.f, 1.f })
			{
				FNavLocation NL;
				if (!Nav || !Nav->ProjectPointToNavigation(T.TransformPosition(FVector(0.f, Sd * 170.f, 20.f)), NL, FVector(150.f, 150.f, 120.f))) return false;
			}
			return true;
		};
		for (UInstancedStaticMeshComponent* C : Comps)
		{
			if (!IsWall(C->GetStaticMesh()->GetName())) continue;
			TArray<int32> Gone;
			for (int32 i : C->GetInstancesOverlappingSphere(Mid, R + 60.f, true))
			{
				FTransform T;
				if (!C->GetInstanceTransform(i, T, true) || !TakesWall(T)) continue;
				Walls.Add({ T, C->GetMaterials() });
				Gone.Add(i);
			}
			if (Gone.Num() > 0) C->RemoveInstances(Gone);
		}
		for (UStaticMeshComponent* C : Loose)
		{
			if (!IsWall(C->GetStaticMesh()->GetName()) || !TakesWall(C->GetComponentTransform())) continue;
			Walls.Add({ C->GetComponentTransform(), C->GetMaterials() });
			Drop(C);
		}

		const double T2 = FPlatformTime::Seconds();
		FVector HoleAt = Floor;
		// 2. what hangs under the ceiling or on a broken wall
		struct FFall { UStaticMesh* M; FTransform T; TArray<UMaterialInterface*> Mats; };
		TArray<FFall> Falls;
		int32 NumGone = 0;
		auto Stays = [](const FString& N)
		{
			return N == TEXT("Cube") || N.Contains(TEXT("Floor")) || N.Contains(TEXT("TileGroup")) || N.Contains(TEXT("Pillar")) || N.StartsWith(TEXT("SM_Wall_")) || N.StartsWith(TEXT("SM_Window")) || N.Contains(TEXT("Rock_Set"))
				|| N.StartsWith(TEXT("SM_Door_Center")) || N.StartsWith(TEXT("SM_DoubleDoor_Center"));
		};
		auto Beside = [&HoleAt, &Floor](const FVector& Pillar)
		{
			if (FVector::Dist2D(Pillar, HoleAt) > 270.f) return; // the hole opens beside a pillar, not round it
			FVector Aside = (HoleAt - Pillar).GetSafeNormal2D();
			if (Aside.IsNearlyZero()) Aside = FVector::ForwardVector;
			HoleAt = FVector(Pillar.X, Pillar.Y, Floor.Z) + Aside * 280.f;
		};
		// a piece goes when its middle hangs over the blast or when it was fixed to a broken wall
		auto Goes = [&](UStaticMesh* M, const FTransform& T, const TArray<UMaterialInterface*>& Mats)
		{
			const FBox MB = M->GetBoundingBox();
			const FVector Ce = T.TransformPosition(MB.GetCenter());
			bool bOut = Ce.Z > Floor.Z + 285.f && FVector::Dist2D(Ce, Floor) < R + FMath::FRandRange(-45.f, 45.f);
			for (const FWall& W : Walls)
			{
				const FVector L = W.T.InverseTransformPosition(Ce);
				bOut = bOut || (FMath::Abs(L.X) < 256.f && FMath::Abs(L.Y) < 85.f && L.Z > 25.f);
			}
			if (!bOut) return false;
			++NumGone;
			const float Size = static_cast<float>((MB.GetSize() * T.GetScale3D().GetAbs()).GetMax());
			if (Size > 30.f && Size < 330.f && FMath::FRand() < 0.55f) Falls.Add({ M, T, Mats });
			return true;
		};
		for (UInstancedStaticMeshComponent* C : Comps)
		{
			UStaticMesh* M = C->GetStaticMesh();
			const FString N = M->GetName();
			if (N.Contains(TEXT("Pillar")))
				for (int32 i : C->GetInstancesOverlappingSphere(Mid, 330.f, true))
				{
					FTransform T;
					if (C->GetInstanceTransform(i, T, true)) Beside(T.GetLocation());
				}
			if (Stays(N)) continue;
			TArray<int32> Gone;
			for (int32 i : C->GetInstancesOverlappingSphere(Mid, R + 260.f, true))
			{
				FTransform T;
				if (C->GetInstanceTransform(i, T, true) && Goes(M, T, C->GetMaterials())) Gone.Add(i);
			}
			if (Gone.Num() > 0) C->RemoveInstances(Gone);
		}
		for (UStaticMeshComponent* C : Loose)
		{
			const FString N = C->GetStaticMesh()->GetName();
			if (N.Contains(TEXT("Pillar"))) Beside(C->GetComponentLocation());
			if (!Stays(N) && C->IsVisible() && Goes(C->GetStaticMesh(), C->GetComponentTransform(), C->GetMaterials())) Drop(C);
		}
		const double T3 = FPlatformTime::Seconds();
		while (Falls.Num() > 22) Falls.RemoveAtSwap(FMath::RandRange(0, Falls.Num() - 1));
		for (const FFall& F : Falls)
			if (UStaticMeshComponent* C = Add(World, F.M, F.T))
			{
				for (int32 i = 0; i < F.Mats.Num(); ++i) C->SetMaterial(i, F.Mats[i]);
				Throw(C, (F.T.GetLocation() - Floor).GetSafeNormal2D() * FMath::FRandRange(20.f, 160.f) + FVector(0.f, 0.f, FMath::FRandRange(-160.f, 40.f)), Floor.Z);
			}

		// 3. broken walls: a heap at the foot, a stump at one end, pieces flying away from the blast
		static const TCHAR* Heaps[] = { TEXT("DerelictCorridor/Assets/Fab/Megascans/3D/Ind_Rubble_Pile_Concrete_M_01/SM_Ind_Rubble_Pile_Concrete_M_01"), TEXT("DerelictCorridor/Assets/Fab/Megascans/3D/Ind_Rubble_Pile_Concrete_M_02/SM_Ind_Rubble_Pile_Concrete_M_02") };
		for (const FWall& W : Walls)
		{
			Breaches.Add(W.T.GetLocation());
			const float Yaw = W.T.Rotator().Yaw;
			for (const float X : { -150.f, 20.f, 165.f })
				Add(World, Kit(Heaps[FMath::RandRange(0, 1)]), FTransform(FRotator(0.f, Yaw + FMath::RandRange(0, 1) * 180.f + FMath::FRandRange(-15.f, 15.f), 0.f), W.T.TransformPosition(FVector(X, FMath::FRandRange(-20.f, 20.f), -4.f)), FVector(0.62f, 0.55f, X == 20.f ? 0.22f : 0.6f)));
			const float End = FMath::RandBool() ? 0.f : 180.f; // the quarter wall runs from -256 to -128
			if (UStaticMeshComponent* Q = Add(World, Kit(TEXT("DerelictCorridor/Assets/Custom/Modules/Walls/SM_Wall_Quarter_01")), FTransform(FRotator(0.f, End, 0.f), FVector::ZeroVector, FVector(1.f, 0.66f, 1.f)) * W.T, true))
				if (W.Mats.Num() > 0) Q->SetMaterial(0, W.Mats[0]);
			FVector Away = (W.T.GetLocation() - Floor).GetSafeNormal2D();
			if (Away.IsNearlyZero()) Away = W.T.GetUnitAxis(EAxis::Y);
			Chunks(World, W.T.GetLocation() + FVector(0.f, 0.f, 190.f), 150.f, 260.f, 14, 28.f, 105.f, Away * 330.f + FVector(0.f, 0.f, 120.f), Floor.Z);
			ACBVfx::Burst(GetHolder(World), W.T.GetLocation() + FVector(0.f, 0.f, 160.f), ECBVfxKind::Dust, 300.f, 30);
		}

		const double T4 = FPlatformTime::Seconds();
		// 4. ceiling: concrete, dust, the hole; lamps in reach go out
		Chunks(World, Floor + FVector(0.f, 0.f, 400.f), R * 0.6f, 40.f, 10, 25.f, 90.f, FVector(0.f, 0.f, -80.f), Floor.Z);
		Add(World, Kit(Heaps[0]), FTransform(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Floor - FVector(0.f, 0.f, 4.f), FVector(0.7f, 0.7f, 0.35f)));
		Hole(World, HoleAt);
		ACBVfx::Burst(GetHolder(World), Floor + FVector(0.f, 0.f, 330.f), ECBVfxKind::Dust, R * 1.2f, 34);
		int32 Dead = 0;
		for (TActorIterator<ALight> It(World); It; ++It)
			if (ULightComponent* L = It->GetLightComponent())
				if (Cast<ULocalLightComponent>(L) && L->IsVisible() && FVector::Dist2D(L->GetComponentLocation(), Floor) < R + 90.f && L->GetComponentLocation().Z > Floor.Z + 200.f) { L->SetVisibility(false); ++Dead; }
		UE_LOG(LogTemp, Log, TEXT("COOMBIE: collapse at %.0f %.0f: %d pieces, %d walls, %d lamps, %d falling; ms find %.1f walls %.1f hang %.1f heaps %.1f top %.1f, %d groups, %d loose"), Floor.X, Floor.Y, NumGone, Walls.Num(), Dead, Falls.Num(),
			(T1 - T0) * 1000.0, (T2 - T1) * 1000.0, (T3 - T2) * 1000.0, (T4 - T3) * 1000.0, (FPlatformTime::Seconds() - T4) * 1000.0, Comps.Num(), Loose.Num());
	}

	void Tick(UWorld* World, const APawn* Player, float Dt)
	{
		if (!World || HolderWorld.Get() != World || !Holder.IsValid()) return;
		const float Now = World->GetTimeSeconds();
		if (Queue.Num() > 0 && Now >= NextBreak)
		{
			NextBreak = Now + 0.12f; // one room section at a time, never two in one frame
			const FHit H = Queue[0];
			Queue.RemoveAt(0);
			Break(World, H.At, H.Radius);
		}
		if (Player && Now < RumbleUntil && Now >= NextDust)
		{
			NextDust = Now + FMath::FRandRange(0.12f, 0.3f);
			const FVector P = Player->GetActorLocation() + FVector(FMath::FRandRange(-900.f, 900.f), FMath::FRandRange(-900.f, 900.f), 0.f);
			FHitResult Up;
			if (World->LineTraceSingleByObjectType(Up, P, P + FVector(0.f, 0.f, 1300.f), FCollisionObjectQueryParams(ECC_WorldStatic)) && !Up.bStartPenetrating && Up.Distance > 90.f)
			{
				ACBVfx::Burst(GetHolder(World), Up.ImpactPoint - FVector(0.f, 0.f, 25.f), ECBVfxKind::Dust, 90.f, 7);
				Chunks(World, Up.ImpactPoint - FVector(0.f, 0.f, 20.f), 40.f, 10.f, 2, 4.f, 14.f, FVector::ZeroVector, Ground(World, P).Z);
			}
		}
		for (FPiece& P : Pieces)
		{
			UStaticMeshComponent* C = P.C.Get();
			if (P.bRest || !C) continue;
			P.V.Z -= 980.f * Dt;
			FVector L = C->GetComponentLocation() + P.V * Dt;
			C->AddWorldRotation(P.Spin * Dt);
			if (L.Z <= P.Floor + P.Rest)
			{
				L.Z = P.Floor + P.Rest;
				if (P.V.Z < -260.f) { P.V.Z *= -0.22f; P.V.X *= 0.5f; P.V.Y *= 0.5f; P.Spin *= 0.4f; }
				else P.bRest = true;
			}
			C->SetWorldLocation(L);
		}
	}

	/** tests: "cb.test.Blast 600" = a heavy blast 600 cm in front of the player; "cb.test.Support 0..7 [cm]" = air support of that kind */
	static FAutoConsoleCommandWithWorldAndArgs GTestBlast(TEXT("cb.test.Blast"), TEXT("heavy blast so many cm in front of the player"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const APawn* P = World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
		if (!P) return;
		const FVector At = Ground(World, P->GetActorLocation() + P->GetActorForwardVector().GetSafeNormal2D() * (Args.Num() > 0 ? FCString::Atof(*Args[0]) : 600.f));
		ACBVfx::Explosion(P, At, 480.f);
		Blast(World, At, 480.f);
	}));
	static FAutoConsoleCommandWithWorldAndArgs GTestSupport(TEXT("cb.test.Support"), TEXT("air support: kind 0-7, cm in front of the player"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ACBCharacter* P = World ? Cast<ACBCharacter>(UGameplayStatics::GetPlayerPawn(World, 0)) : nullptr;
		if (P && Args.Num() > 0) ACBSupport::Call(P, static_cast<ECBSupportKind>(FMath::Clamp(FCString::Atoi(*Args[0]), 0, 7)), P->GetActorLocation() + P->GetActorForwardVector().GetSafeNormal2D() * (Args.Num() > 1 ? FCString::Atof(*Args[1]) : 900.f));
	}));
}

// ------------------------------------------------------------------ A41: nobody leaves the map
namespace CBBounds
{
	static TAutoConsoleVariable<int32> CVarBounds(TEXT("cb.world.Bounds"), 1, TEXT("1 = players stay on the part of the map that can be walked to from the start (A41)"));

	struct FArea
	{
		TWeakObjectPtr<UWorld> World;
		TSet<uint64> Seen;            // polygons already looked at in this pass
		TArray<uint64> Open;
		TSet<FIntPoint> Cells;        // 1 m cells with walkable ground
		TArray<uint8> Mask;           // 0 outside, 1 margin or closed-in ground, 2 walkable
		FIntPoint Min = FIntPoint::ZeroValue, Size = FIntPoint::ZeroValue;
		float LowZ = 1.0e9f;
		float NextPass = 0.f, NextHint = 0.f;
		int32 Passes = 0;
		bool bRunning = false;
		FVector Home = FVector::ZeroVector;
		FVector LastFrom = FVector::ZeroVector;
		TMap<TWeakObjectPtr<AActor>, FVector> Good;
	};
	static FArea* GArea = nullptr; // made by hand: a guarded static stays unconstructed in a patched editor

	static uint8 At(const FArea& A, const FVector& P)
	{
		const FIntPoint C(FMath::FloorToInt32(P.X / 100.0) - A.Min.X, FMath::FloorToInt32(P.Y / 100.0) - A.Min.Y);
		return C.X >= 0 && C.Y >= 0 && C.X < A.Size.X && C.Y < A.Size.Y ? A.Mask[C.Y * A.Size.X + C.X] : 0;
	}

	static void Stamp(FArea& A, const TArray<FVector>& V)
	{
		FBox2D B(ForceInit);
		for (const FVector& P : V) { B += FVector2D(P.X, P.Y); A.LowZ = FMath::Min(A.LowZ, static_cast<float>(P.Z)); }
		// thin polygons: walk the edges; wide ones: test the cell middles
		for (int32 i = 0; i < V.Num(); ++i)
		{
			const FVector P = V[i], Q = V[(i + 1) % V.Num()];
			const int32 N = FMath::CeilToInt32(FVector::Dist2D(P, Q) / 60.0);
			for (int32 k = 0; k <= N; ++k)
			{
				const FVector X = FMath::Lerp(P, Q, N > 0 ? double(k) / N : 0.0);
				A.Cells.Add(FIntPoint(FMath::FloorToInt32(X.X / 100.0), FMath::FloorToInt32(X.Y / 100.0)));
			}
		}
		for (int32 Y = FMath::FloorToInt32(B.Min.Y / 100.0); Y <= FMath::FloorToInt32(B.Max.Y / 100.0); ++Y)
			for (int32 X = FMath::FloorToInt32(B.Min.X / 100.0); X <= FMath::FloorToInt32(B.Max.X / 100.0); ++X)
			{
				const FVector2D M(X * 100.0 + 50.0, Y * 100.0 + 50.0);
				int32 Sign = 0;
				bool bIn = true;
				for (int32 i = 0; i < V.Num() && bIn; ++i)
				{
					const FVector P = V[i], Q = V[(i + 1) % V.Num()];
					const double C = (Q.X - P.X) * (M.Y - P.Y) - (Q.Y - P.Y) * (M.X - P.X);
					const int32 Sg = C > 0.0 ? 1 : C < 0.0 ? -1 : 0;
					if (Sg != 0 && Sign != 0 && Sg != Sign) bIn = false;
					if (Sg != 0) Sign = Sg;
				}
				if (bIn) A.Cells.Add(FIntPoint(X, Y));
			}
	}

	/** steps from the nearest cell that Is() (3-4 chamfer, result in cells * 3) */
	static void Distance(const FIntPoint& S, TArray<int32>& D)
	{
		auto Take = [&S, &D](int32 X, int32 Y, int32 DX, int32 DY, int32 Cost)
		{
			const int32 U = X + DX, W = Y + DY;
			if (U < 0 || W < 0 || U >= S.X || W >= S.Y) return;
			D[Y * S.X + X] = FMath::Min(D[Y * S.X + X], D[W * S.X + U] + Cost);
		};
		for (int32 Y = 0; Y < S.Y; ++Y) for (int32 X = 0; X < S.X; ++X) { Take(X, Y, -1, 0, 3); Take(X, Y, 0, -1, 3); Take(X, Y, -1, -1, 4); Take(X, Y, 1, -1, 4); }
		for (int32 Y = S.Y - 1; Y >= 0; --Y) for (int32 X = S.X - 1; X >= 0; --X) { Take(X, Y, 1, 0, 3); Take(X, Y, 0, 1, 3); Take(X, Y, 1, 1, 4); Take(X, Y, -1, 1, 4); }
	}

	static void Finish(FArea& A)
	{
		if (A.Cells.Num() < 150) return;
		const int32 Pad = 9, Grow = 5 * 3, Shrink = CBData::IsIndoor(A.World.Get()) ? 4 * 3 : 3 * 3;
		FIntPoint Lo(MAX_int32, MAX_int32), Hi(MIN_int32, MIN_int32);
		for (const FIntPoint& C : A.Cells) { Lo = Lo.ComponentMin(C); Hi = Hi.ComponentMax(C); }
		A.Min = Lo - FIntPoint(Pad, Pad);
		A.Size = Hi - Lo + FIntPoint(2 * Pad + 1, 2 * Pad + 1);
		const int32 N = A.Size.X * A.Size.Y;
		if (N > 6000000) return;
		TArray<int32> D;
		D.Init(100000, N);
		for (const FIntPoint& C : A.Cells) D[(C.Y - A.Min.Y) * A.Size.X + C.X - A.Min.X] = 0;
		Distance(A.Size, D);
		// everything that can be reached from the rim without crossing the grown area is outside; roofs, lakes and rocks inside stay in
		TArray<uint8> Out;
		Out.SetNumZeroed(N);
		TArray<int32> Stack;
		Stack.Add(0);
		Out[0] = 1;
		while (Stack.Num() > 0)
		{
			const int32 I = Stack.Pop(EAllowShrinking::No), X = I % A.Size.X, Y = I / A.Size.X;
			const int32 Next[4] = { X > 0 ? I - 1 : -1, X < A.Size.X - 1 ? I + 1 : -1, Y > 0 ? I - A.Size.X : -1, Y < A.Size.Y - 1 ? I + A.Size.X : -1 };
			for (const int32 J : Next) if (J >= 0 && !Out[J] && D[J] > Grow) { Out[J] = 1; Stack.Add(J); }
		}
		TArray<int32> E;
		E.Init(100000, N);
		for (int32 I = 0; I < N; ++I) if (Out[I]) E[I] = 0;
		Distance(A.Size, E);
		A.Mask.SetNumZeroed(N);
		int32 In = 0;
		for (int32 I = 0; I < N; ++I) { A.Mask[I] = D[I] == 0 ? 2 : E[I] > Shrink ? 1 : 0; In += A.Mask[I] ? 1 : 0; }
		UE_LOG(LogTemp, Log, TEXT("COOMBIE: map area %s: %d m2 walkable, %d m2 inside, %d x %d m, pass %d"), *A.World->GetMapName(), A.Cells.Num(), In, A.Size.X, A.Size.Y, A.Passes);
	}

	/** the village sample keeps its walker on one road with invisible walls and brings a scarecrow scene of its own: both go, CBBounds holds the edge */
	static void OpenVillage(UWorld* World)
	{
		int32 Walls = 0;
		for (TActorIterator<ABlockingVolume> It(World); It; ++It)
			if (It->GetActorEnableCollision())
			{
				if (UBrushComponent* B = It->GetBrushComponent()) { B->SetCollisionEnabled(ECollisionEnabled::NoCollision); B->SetCanEverAffectNavigation(false); }
				It->SetActorEnableCollision(false);
				++Walls;
			}
		TArray<AActor*> Gone;
		for (TActorIterator<AActor> It(World); It; ++It) if (It->GetClass()->GetName().Contains(TEXT("Scarecrow"))) Gone.Add(*It);
		for (AActor* X : Gone) X->Destroy();
		if (Walls + Gone.Num() > 0) UE_LOG(LogTemp, Log, TEXT("COOMBIE: village opened, %d invisible walls and %d scarecrow actors removed"), Walls, Gone.Num());
	}

	bool Tick(UWorld* World)
	{
		if (!World || CVarBounds.GetValueOnGameThread() == 0) return false;
		if (!GArea) GArea = new FArea();
		if (GArea->World.Get() != World)
		{
			*GArea = FArea();
			GArea->World = World;
			const bool bVillage = World->GetMapName().Contains(TEXT("MedievalVillage"));
			if (bVillage) OpenVillage(World);
			GArea->NextPass = World->GetTimeSeconds() + (bVillage ? 6.f : 1.5f); // there the ground is built anew first
		}
		FArea& A = *GArea;
		const float Now = World->GetTimeSeconds();
		const APawn* Pawn = UGameplayStatics::GetPlayerPawn(World, 0);
		if (!Pawn) return false;
		if (A.Home.IsZero()) A.Home = Pawn->GetActorLocation();

		// 1. which ground can be walked to: spread over frames, repeated while the nav mesh is still growing
		UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
		const ARecastNavMesh* Mesh = Nav ? Cast<ARecastNavMesh>(Nav->GetDefaultNavDataInstance(FNavigationSystem::DontCreate)) : nullptr;
		// open maps build the nav mesh only round the player (invokers), so the area grows along with him
		const FVector Here = Pawn->GetActorLocation();
		const bool bMoved = A.Passes > 0 && FVector::Dist2D(Here, A.LastFrom) > 1200.0 && At(A, Here) == 2;
		if (Mesh && !A.bRunning && Now >= A.NextPass && (A.Passes < 4 || bMoved))
		{
			if (UNavigationSystemV1::IsNavigationBeingBuilt(World) && A.Passes == 0 && Now < 25.f) A.NextPass = Now + 1.f;
			else
			{
				A.Seen.Reset();
				A.Open.Reset();
				// the first time from the start point, later from known walkable ground only: a player on the rim could stand next to ground outside
				const bool bFirst = A.Mask.Num() == 0;
				const FVector From = bFirst ? A.Home : Here;
				NavNodeRef First = INVALID_NAVNODEREF;
				if (bFirst || At(A, Here) == 2) First = Mesh->FindNearestPoly(From, FVector(bFirst ? 120.f : 50.f, bFirst ? 120.f : 50.f, 250.f));
				if (bFirst && First == INVALID_NAVNODEREF) First = Mesh->FindNearestPoly(From, FVector(400.f, 400.f, 400.f));
				if (First != INVALID_NAVNODEREF) { A.Seen.Add(First); A.Open.Add(First); A.LastFrom = From; }
				++A.Passes;
				A.bRunning = A.Open.Num() > 0;
				A.NextPass = Now + (A.Passes < 4 ? 5.f : 1.5f);
			}
		}
		if (Mesh && A.bRunning)
		{
			const double Until = FPlatformTime::Seconds() + 0.0015;
			TArray<NavNodeRef> Near;
			TArray<FVector> V;
			while (A.Open.Num() > 0 && FPlatformTime::Seconds() < Until)
			{
				const uint64 Poly = A.Open.Pop(EAllowShrinking::No);
				V.Reset();
				if (Mesh->GetPolyVerts(Poly, V) && V.Num() >= 3) Stamp(A, V);
				Near.Reset();
				Mesh->GetPolyNeighbors(Poly, Near);
				for (const NavNodeRef Q : Near) if (Q != INVALID_NAVNODEREF && !A.Seen.Contains(Q)) { A.Seen.Add(Q); A.Open.Add(Q); }
			}
			if (A.Open.Num() == 0) { A.bRunning = false; Finish(A); }
		}

		// 2. whoever steps out is put back on the last good spot, sliding along the edge
		if (A.Mask.Num() == 0) return false;
		bool bHint = false;
		for (TActorIterator<ACBCharacter> It(World); It; ++It)
		{
			ACBCharacter* C = *It;
			const FVector P = C->GetActorLocation();
			FVector* G = A.Good.Find(C);
			if (At(A, P) && P.Z > A.LowZ - 700.f) { A.Good.Add(C, P); continue; }
			if (!G) continue; // never been inside: leave it alone
			FVector To = *G;
			if (P.Z > A.LowZ - 700.f && FVector::Dist2D(P, *G) < 400.f)
			{
				const FVector SlideX(P.X, G->Y, P.Z), SlideY(G->X, P.Y, P.Z);
				To = At(A, SlideX) ? SlideX : At(A, SlideY) ? SlideY : FVector(G->X, G->Y, P.Z);
			}
			else To.Z += 20.f;
			C->SetActorLocation(To, false, nullptr, ETeleportType::TeleportPhysics);
			if (UCharacterMovementComponent* Mv = C->GetCharacterMovement()) { Mv->Velocity.X *= 0.2f; Mv->Velocity.Y *= 0.2f; }
			if (Now >= A.NextHint)
			{
				A.NextHint = Now + 6.f;
				bHint = true;
			}
		}
		return bHint;
	}

	/** Saved/cb_bounds_<map>.pgm: white = walkable, grey = inside, black = outside; one pixel per metre */
	static FAutoConsoleCommandWithWorldAndArgs GDump(TEXT("cb.test.Bounds"), TEXT("writes the map area to Saved/cb_bounds_<map>.pgm"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
	{
		if (!GArea || GArea->World.Get() != World || GArea->Mask.Num() == 0) { UE_LOG(LogTemp, Log, TEXT("COOMBIE: no map area yet")); return; }
		const FArea& A = *GArea;
		TArray<uint8> Bytes;
		const FTCHARToUTF8 Head(*FString::Printf(TEXT("P5\n# min %d %d home %.0f %.0f\n%d %d\n255\n"), A.Min.X, A.Min.Y, A.Home.X, A.Home.Y, A.Size.X, A.Size.Y));
		Bytes.Append(reinterpret_cast<const uint8*>(Head.Get()), Head.Length());
		TArray<uint8> Px;
		for (const uint8 M : A.Mask) Px.Add(M == 2 ? 255 : M == 1 ? 110 : 0);
		UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
		if (const ARecastNavMesh* Mesh = Nav ? Cast<ARecastNavMesh>(Nav->GetDefaultNavDataInstance(FNavigationSystem::DontCreate)) : nullptr)
		{
			FArea All;
			for (int32 T = 0; T < Mesh->GetNavMeshTilesCount(); ++T)
			{
				TArray<FNavPoly> Polys;
				if (!Mesh->GetPolysInTile(T, Polys)) continue;
				for (const FNavPoly& Q : Polys) { TArray<FVector> V; if (Mesh->GetPolyVerts(Q.Ref, V) && V.Num() >= 3) Stamp(All, V); }
			}
			FString Rest;
			for (const FIntPoint& C : All.Cells)
			{
				const int32 X = C.X - A.Min.X, Y = C.Y - A.Min.Y;
				if (X >= 0 && Y >= 0 && X < A.Size.X && Y < A.Size.Y) { uint8& P = Px[Y * A.Size.X + X]; if (P != 255) P = P == 110 ? 180 : 60; }
				if (!A.Cells.Contains(C)) Rest += FString::Printf(TEXT("%d %d\n"), C.X, C.Y);
			}
			FString Nm = World->GetMapName();
			Nm.RemoveFromStart(World->StreamingLevelsPrefix);
			FFileHelper::SaveStringToFile(Rest, *(FPaths::ProjectSavedDir() / FString::Printf(TEXT("cb_bounds_%s_rest.txt"), *Nm)));
		}
		Bytes.Append(Px);
		FString Name = World->GetMapName();
		Name.RemoveFromStart(World->StreamingLevelsPrefix);
		FFileHelper::SaveArrayToFile(Bytes, *(FPaths::ProjectSavedDir() / FString::Printf(TEXT("cb_bounds_%s.pgm"), *Name)));
	}));
}
