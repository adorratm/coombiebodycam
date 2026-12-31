#include "CBInteractable.h"
#include "CBPropActor.h"

#include "CBAudio.h"
#include "CBCharacter.h"
#include "CBGameMode.h"
#include "CBPickup.h"
#include "CBTypes.h"
#include "CBVfx.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

static UStaticMesh* IShape(const TCHAR* N)
{
	return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), N, N));
}

ACBInteractable::ACBInteractable()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
}

ACBInteractable* ACBInteractable::SpawnAt(UWorld* World, ECBInteractKind InKind, const FVector& Ground, float Yaw)
{
	if (!World) return nullptr;
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACBInteractable* A = World->SpawnActor<ACBInteractable>(ACBInteractable::StaticClass(), FTransform(FRotator(0.f, Yaw, 0.f), Ground), P);
	if (A)
	{
		A->Kind = InKind;
		A->Build();
	}
	return A;
}

UStaticMeshComponent* ACBInteractable::Part(UStaticMesh* M, const FVector& Loc, const FRotator& Rot, const FVector& ScaleM, const FLinearColor& Color, bool bCollide)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(M);
	C->SetupAttachment(Root);
	C->SetRelativeLocation(Loc);
	C->SetRelativeRotation(Rot);
	C->SetRelativeScale3D(ScaleM);
	C->SetCollisionEnabled(bCollide ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	C->SetCollisionResponseToAllChannels(ECR_Block);
	C->SetCanEverAffectNavigation(false);
	static TWeakObjectPtr<UMaterialInterface> Base;
	if (!Base.IsValid())
	{
		Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/CB/Materials/M_CB_Color.M_CB_Color"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Base.IsValid()) Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	}
	if (Base.IsValid())
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base.Get(), C);
		MID->SetVectorParameterValue(TEXT("Color"), Color);
		MID->SetScalarParameterValue(TEXT("Roughness"), 0.7f);
		C->SetMaterial(0, MID);
	}
	C->RegisterComponent();
	return C;
}

UStaticMeshComponent* ACBInteractable::Real(const TCHAR* Name, const FVector& Loc, float Yaw, float SizeCm, bool bCollide)
{
	UStaticMesh* M = CBProps::Load(Name);
	if (!M) return nullptr;
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(M);
	C->SetupAttachment(Root);
	const FBox B = M->GetBoundingBox();
	const float S = SizeCm / FMath::Max(1.f, B.GetSize().GetMax());
	C->SetRelativeScale3D(FVector(S));
	C->SetRelativeRotation(FRotator(0.f, Yaw, 0.f));
	C->SetRelativeLocation(Loc - FVector(0.f, 0.f, B.Min.Z * S));
	C->SetCollisionEnabled(bCollide ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	C->SetCollisionResponseToAllChannels(ECR_Block);
	C->SetCanEverAffectNavigation(false);
	C->RegisterComponent();
	return C;
}

void ACBInteractable::Build()
{
	// real props first (SourceArt/PolyHaven); the old primitive builds below stay as a fallback when they are not imported
	{
		bool bReal = false;
		FLinearColor RealGlow(1.f, 0.85f, 0.5f);
		switch (Kind)
		{
		case ECBInteractKind::Crate:
			bReal = Real(TEXT("wooden_military_crate"), FVector::ZeroVector, 0.f, 110.f) != nullptr;
			break;
		case ECBInteractKind::Ammo:
			if (UStaticMeshComponent* Box = Real(TEXT("old_military_crate"), FVector::ZeroVector, 0.f, 120.f))
			{
				bReal = true;
				// the crate is OPEN: rest the ammo cans on its inner floor (they used to hover above the rim)
				const FBox CB = Box->Bounds.GetBox();
				const float H = CB.Max.Z - GetActorLocation().Z;
				const float LongX = (CB.Max.X - CB.Min.X) >= (CB.Max.Y - CB.Min.Y) ? 1.f : 0.f;
				for (int32 i = 0; i < 3; ++i)
				{
					const float Along = -28.f + i * 28.f;
					const FVector P = LongX > 0.5f ? FVector(Along, FMath::FRandRange(-3.f, 3.f), H * 0.22f) : FVector(FMath::FRandRange(-3.f, 3.f), Along, H * 0.22f);
					Real(TEXT("ammo_box"), P, (LongX > 0.5f ? 0.f : 90.f) + FMath::FRandRange(-6.f, 6.f), 34.f, false);
				}
			}
			RealGlow = FLinearColor(1.f, 0.7f, 0.25f);
			break;
		case ECBInteractKind::Medic:
			if (UStaticMeshComponent* Box = Real(TEXT("wooden_crate_01"), FVector::ZeroVector, 0.f, 75.f))
			{
				bReal = true;
				const float Top = Box->Bounds.GetBox().Max.Z - GetActorLocation().Z;
				Real(TEXT("medical_box"), FVector(0.f, 0.f, Top), 15.f, 48.f, false);
			}
			RealGlow = FLinearColor(0.6f, 1.f, 0.7f);
			break;
		case ECBInteractKind::Weapon:
			bReal = Real(TEXT("old_military_crate"), FVector::ZeroVector, 90.f, 140.f) != nullptr;
			RealGlow = FLinearColor(0.6f, 0.75f, 1.f);
			break;
		case ECBInteractKind::Generator:
			if (Real(TEXT("portable_generator"), FVector::ZeroVector, 0.f, 120.f))
			{
				bReal = true;
				for (int32 i = 0; i < 3; ++i)
				{
					const float A = i * 2.1f;
					const FVector P(FMath::Cos(A) * 420.f, FMath::Sin(A) * 420.f, 0.f);
					Real(TEXT("flood_lights"), P, FMath::RadiansToDegrees(A) + 180.f, 320.f);
					UPointLightComponent* L = NewObject<UPointLightComponent>(this);
					L->SetupAttachment(Root);
					L->SetRelativeLocation(P + FVector(0, 0, 290));
					L->SetIntensityUnits(ELightUnits::Candelas);
					L->SetIntensity(0.f);
					L->SetAttenuationRadius(1400.f);
					L->SetLightColor(FLinearColor(1.f, 0.9f, 0.75f));
					L->SetCastShadows(false);
					L->RegisterComponent();
					Lamps.Add(L);
				}
			}
			RealGlow = FLinearColor(1.f, 0.6f, 0.15f);
			break;
		case ECBInteractKind::Radio:
			if (Real(TEXT("wooden_military_crate"), FVector::ZeroVector, 0.f, 75.f))
			{
				bReal = true;
				Real(TEXT("vintage_radio_transceiver"), FVector(0.f, 0.f, 44.f), 10.f, 45.f, false);
				Part(IShape(TEXT("Cylinder")), FVector(14, 10, 150), FRotator::ZeroRotator, FVector(0.012f, 0.012f, 1.6f), FLinearColor(0.02f, 0.02f, 0.02f), false);
			}
			RealGlow = FLinearColor(1.f, 0.3f, 0.2f);
			break;
		}
		if (bReal)
		{
			// soft cue light so the object reads as usable in the dark (not a coloured beacon)
			Glow = NewObject<UPointLightComponent>(this);
			Glow->SetupAttachment(Root);
			Glow->SetRelativeLocation(FVector(0, 0, 110));
			Glow->SetIntensityUnits(ELightUnits::Candelas);
			Glow->SetIntensity(7.f);
			Glow->SetAttenuationRadius(220.f);
			Glow->SetLightColor(RealGlow);
			Glow->SetCastShadows(false);
			Glow->RegisterComponent();
			return;
		}
	}

	UStaticMesh* Cube = IShape(TEXT("Cube"));
	UStaticMesh* Cyl = IShape(TEXT("Cylinder"));
	const FLinearColor Olive(0.07f, 0.08f, 0.045f), Dark(0.02f, 0.02f, 0.02f), Steel(0.12f, 0.12f, 0.13f);
	FLinearColor GlowColor(1.f, 0.8f, 0.4f);

	switch (Kind)
	{
	case ECBInteractKind::Crate:
		// wooden-lidded military crate with rope handles and stencil band
		Part(Cube, FVector(0, 0, 30), FRotator::ZeroRotator, FVector(1.1f, 0.65f, 0.6f), Olive);
		Part(Cube, FVector(0, 0, 30), FRotator::ZeroRotator, FVector(1.12f, 0.67f, 0.08f), FLinearColor(0.5f, 0.45f, 0.1f), false);
		Lid = Part(Cube, FVector(0, 0, 62), FRotator::ZeroRotator, FVector(1.12f, 0.67f, 0.05f), Olive * 1.2f, false);
		for (int32 s = -1; s <= 1; s += 2) Part(Cube, FVector(s * 56.f, 0, 40), FRotator::ZeroRotator, FVector(0.04f, 0.2f, 0.06f), Dark, false);
		GlowColor = FLinearColor(1.f, 0.85f, 0.4f);
		break;
	case ECBInteractKind::Ammo:
		// stack of ammo cans on a pallet
		Part(Cube, FVector(0, 0, 6), FRotator::ZeroRotator, FVector(1.2f, 1.0f, 0.12f), FLinearColor(0.18f, 0.12f, 0.06f));
		for (int32 i = 0; i < 6; ++i)
		{
			const FVector P(-35.f + (i % 3) * 35.f, (i < 3 ? -20.f : 20.f), 26.f);
			Part(Cube, P, FRotator(0, FMath::FRandRange(-6.f, 6.f), 0), FVector(0.3f, 0.16f, 0.28f), Olive);
			Part(Cube, P + FVector(0, 0, 16), FRotator::ZeroRotator, FVector(0.08f, 0.04f, 0.03f), Dark, false);
		}
		Part(Cube, FVector(0, 0, 58), FRotator(0, 10, 0), FVector(0.3f, 0.16f, 0.28f), Olive);
		GlowColor = FLinearColor(1.f, 0.7f, 0.2f);
		break;
	case ECBInteractKind::Medic:
		// first-aid cabinet on a post
		Part(Cube, FVector(0, 0, 70), FRotator::ZeroRotator, FVector(0.08f, 0.08f, 1.4f), Steel);
		Part(Cube, FVector(6, 0, 120), FRotator::ZeroRotator, FVector(0.15f, 0.55f, 0.55f), FLinearColor(0.75f, 0.75f, 0.72f));
		Part(Cube, FVector(14, 0, 120), FRotator::ZeroRotator, FVector(0.01f, 0.32f, 0.1f), FLinearColor(0.6f, 0.02f, 0.02f), false);
		Part(Cube, FVector(14, 0, 120), FRotator::ZeroRotator, FVector(0.01f, 0.1f, 0.32f), FLinearColor(0.6f, 0.02f, 0.02f), false);
		GlowColor = FLinearColor(0.4f, 1.f, 0.5f);
		break;
	case ECBInteractKind::Weapon:
		// long weapon case on trestles
		for (int32 s = -1; s <= 1; s += 2) Part(Cube, FVector(s * 45.f, 0, 25), FRotator::ZeroRotator, FVector(0.1f, 0.5f, 0.5f), FLinearColor(0.15f, 0.1f, 0.05f));
		Part(Cube, FVector(0, 0, 58), FRotator::ZeroRotator, FVector(1.3f, 0.42f, 0.16f), Dark);
		Lid = Part(Cube, FVector(0, 0, 68), FRotator::ZeroRotator, FVector(1.3f, 0.42f, 0.04f), Steel, false);
		for (int32 s = -1; s <= 1; s += 2) Part(Cube, FVector(s * 30.f, 22, 60), FRotator::ZeroRotator, FVector(0.08f, 0.02f, 0.06f), FLinearColor(0.5f, 0.5f, 0.5f), false);
		GlowColor = FLinearColor(0.5f, 0.7f, 1.f);
		break;
	case ECBInteractKind::Generator:
		// skid-mounted diesel generator + three work lights around it (off until started)
		Part(Cube, FVector(0, 0, 8), FRotator::ZeroRotator, FVector(1.6f, 0.9f, 0.16f), Dark);
		Part(Cube, FVector(0, 0, 60), FRotator::ZeroRotator, FVector(1.4f, 0.8f, 0.9f), FLinearColor(0.35f, 0.28f, 0.04f));
		Part(Cyl, FVector(-40, 0, 125), FRotator::ZeroRotator, FVector(0.12f, 0.12f, 0.5f), Dark);
		Part(Cube, FVector(71, 0, 70), FRotator::ZeroRotator, FVector(0.02f, 0.5f, 0.3f), Dark, false);
		for (int32 i = 0; i < 3; ++i)
		{
			const float A = i * 2.1f;
			const FVector P(FMath::Cos(A) * 420.f, FMath::Sin(A) * 420.f, 0.f);
			Part(Cyl, P + FVector(0, 0, 150), FRotator::ZeroRotator, FVector(0.06f, 0.06f, 3.f), Steel);
			Part(Cube, P + FVector(0, 0, 300), FRotator::ZeroRotator, FVector(0.3f, 0.3f, 0.2f), Dark);
			UPointLightComponent* L = NewObject<UPointLightComponent>(this);
			L->SetupAttachment(Root);
			L->SetRelativeLocation(P + FVector(0, 0, 285));
			L->SetIntensityUnits(ELightUnits::Candelas);
			L->SetIntensity(0.f);
			L->SetAttenuationRadius(1400.f);
			L->SetLightColor(FLinearColor(1.f, 0.9f, 0.75f));
			L->SetCastShadows(false);
			L->RegisterComponent();
			Lamps.Add(L);
		}
		GlowColor = FLinearColor(1.f, 0.6f, 0.15f);
		break;
	case ECBInteractKind::Radio:
		// field radio on a crate with a whip antenna
		Part(Cube, FVector(0, 0, 25), FRotator::ZeroRotator, FVector(0.6f, 0.5f, 0.5f), Olive);
		Part(Cube, FVector(0, 0, 62), FRotator::ZeroRotator, FVector(0.4f, 0.25f, 0.25f), FLinearColor(0.1f, 0.11f, 0.08f));
		Part(Cyl, FVector(12, 8, 160), FRotator::ZeroRotator, FVector(0.015f, 0.015f, 1.8f), Dark, false);
		GlowColor = FLinearColor(1.f, 0.25f, 0.2f);
		break;
	}
	Glow = NewObject<UPointLightComponent>(this);
	Glow->SetupAttachment(Root);
	Glow->SetRelativeLocation(FVector(0, 0, 90));
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(18.f);
	Glow->SetAttenuationRadius(260.f);
	Glow->SetLightColor(GlowColor);
	Glow->SetCastShadows(false);
	Glow->RegisterComponent();
}

bool ACBInteractable::CanUse(const ACBCharacter* By) const
{
	if (!By || bSpent || !GetWorld()) return false;
	return GetWorld()->GetTimeSeconds() >= ReadyAt;
}

float ACBInteractable::GetHoldTime() const
{
	switch (Kind)
	{
	case ECBInteractKind::Generator: return 3.0f;
	case ECBInteractKind::Radio: return 2.0f;
	case ECBInteractKind::Weapon: return 1.6f;
	case ECBInteractKind::Crate: return 1.2f;
	default: return 0.8f;
	}
}

FString ACBInteractable::GetPrompt() const
{
	const float Left = GetWorld() ? ReadyAt - GetWorld()->GetTimeSeconds() : 0.f;
	if (bSpent) return FString();
	if (Left > 0.f) return FString::Printf(TEXT("Bekle %d sn"), FMath::CeilToInt(Left));
	switch (Kind)
	{
	case ECBInteractKind::Crate: return TEXT("[F] \u0130kmal sand\u0131\u011F\u0131n\u0131 a\u00E7");
	case ECBInteractKind::Ammo: return TEXT("[F] Cephane al");
	case ECBInteractKind::Medic: return TEXT("[F] \u0130lk yard\u0131m");
	case ECBInteractKind::Weapon: return TEXT("[F] Silah sand\u0131\u011F\u0131 (birincil silah\u0131 de\u011Fi\u015Ftir)");
	case ECBInteractKind::Generator: return TEXT("[F] Jenerat\u00F6r\u00FC \u00E7al\u0131\u015Ft\u0131r (dikkat: g\u00FCr\u00FClt\u00FC)");
	case ECBInteractKind::Radio: return TEXT("[F] Telsiz direkle\u015Fmesi: deste\u011Fi yenile");
	}
	return FString();
}

void ACBInteractable::Use(ACBCharacter* By)
{
	UWorld* W = GetWorld();
	if (!CanUse(By) || !W) return;
	const float Now = W->GetTimeSeconds();
	const FVector At = GetActorLocation();
	UE_LOG(LogTemp, Log, TEXT("COOMBIE: interact %d used"), (int32)Kind);
	ACBGameMode* GM = Cast<ACBGameMode>(UGameplayStatics::GetGameMode(this));
	switch (Kind)
	{
	case ECBInteractKind::Crate:
	{
		bSpent = true;
		UCBAudio::Play(this, TEXT("weapons/melee"), At, 0.8f, 0.6f);
		const FVector Fwd = GetActorForwardVector();
		ACBPickup::Drop(W, At + Fwd * 80.f + FVector(0, 0, 40), ECBPickupKind::Ammo, 1);
		if (FMath::FRand() < 0.6f) ACBPickup::Drop(W, At + Fwd * 80.f + GetActorRightVector() * 50.f + FVector(0, 0, 40), ECBPickupKind::Medkit, 1);
		if (FMath::FRand() < 0.4f) ACBPickup::Drop(W, At + Fwd * 80.f - GetActorRightVector() * 50.f + FVector(0, 0, 40), ECBPickupKind::Armor, 1);
		ACBPickup::Drop(W, At + Fwd * 60.f + FVector(0, 0, 40), ECBPickupKind::Scrap, FMath::RandRange(6, 14));
		if (GM) GM->NotePickup(TEXT("\u0130KMAL SANDI\u011EI"), TEXT("cephane / malzeme"));
		break;
	}
	case ECBInteractKind::Ammo:
		By->AddAmmoFraction(0.6f);
		ReadyAt = Now + 45.f;
		UCBAudio::Play2D(this, TEXT("weapons/reload"), 0.7f, 0.9f);
		if (GM) GM->NotePickup(TEXT("CEPHANE"), TEXT("+%60 yedek mermi"));
		break;
	case ECBInteractKind::Medic:
		By->HealFraction(0.5f);
		ReadyAt = Now + 60.f;
		UCBAudio::Play2D(this, TEXT("ui/gem"), 0.7f);
		ACBVfx::Burst(this, By->GetActorLocation(), ECBVfxKind::Heal, 120.f, 16);
		if (GM) GM->NotePickup(TEXT("\u0130LK YARDIM"), TEXT("+%50 can"));
		break;
	case ECBInteractKind::Weapon:
	{
		bSpent = true;
		// a better primary: same slot, higher tier, not hero-locked
		const FCBWeaponStats Cur = By->GetWeapons().IsValidIndex(0) ? By->GetWeapons()[0] : FCBWeaponStats();
		TArray<FCBWeaponStats> Options;
		for (int32 i = 0; i < CBData::NumWeapons(); ++i)
		{
			const FCBWeaponStats S = CBData::GetWeaponByIndex(i);
			if (S.bMelee || S.Archetype == ECBWeaponArchetype::Pistol || S.Archetype == ECBWeaponArchetype::Melee || !S.HeroOnly.IsEmpty()) continue;
			if (S.Variant == Cur.Variant || S.Tier < Cur.Tier) continue;
			Options.Add(S);
		}
		if (Options.Num() > 0)
		{
			const FCBWeaponStats Pick = Options[FMath::RandRange(0, Options.Num() - 1)];
			By->GiveWeapon(0, Pick);
			if (GM) GM->NotePickup(CBData::Upper(Pick.Name), FString::Printf(TEXT("T%d silah"), Pick.Tier));
		}
		UCBAudio::Play2D(this, TEXT("weapons/switch"), 0.9f, 0.8f);
		break;
	}
	case ECBInteractKind::Generator:
		bSpent = true;
		RunUntil = Now + 9999.f;
		UCBAudio::Play(this, TEXT("support/heli"), At, 1.f, 0.35f);
		for (UPointLightComponent* L : Lamps) if (L) L->SetIntensity(260.f);
		ACBVfx::Emitter(this, At + FVector(-40, 0, 160), ECBVfxKind::Smoke, 40.f, 600.f);
		if (GM)
		{
			GM->AddCredits(120);
			GM->NotePickup(TEXT("JENERAT\u00D6R"), TEXT("\u0131\u015F\u0131klar yand\u0131  +120 KR  (g\u00FCr\u00FClt\u00FC s\u00FCr\u00FCy\u00FC \u00E7eker)"));
		}
		break;
	case ECBInteractKind::Radio:
		By->ResetSupportCooldown();
		ReadyAt = Now + 150.f;
		UCBAudio::Play2D(this, TEXT("voice/hover_1"), 0.8f);
		By->SetRadioSubtitle(TEXT("TELS\u0130Z"), TEXT("Hat a\u00E7\u0131k, destek haz\u0131r. [B] ile \u00E7a\u011F\u0131r."), 3.f);
		break;
	}
}

void ACBInteractable::Tick(float Dt)
{
	Super::Tick(Dt);
	UWorld* W = GetWorld();
	if (!W) return;
	const float Now = W->GetTimeSeconds();
	const bool bReady = !bSpent && Now >= ReadyAt;
	if (Glow) Glow->SetIntensity(bReady ? 14.f + 8.f * FMath::Sin(Now * 3.f) : 0.f);
	if (Lid)
	{
		LidAlpha = FMath::FInterpTo(LidAlpha, bSpent ? 1.f : 0.f, Dt, 4.f);
		Lid->SetRelativeRotation(FRotator(0.f, 0.f, LidAlpha * -75.f));
		Lid->SetRelativeLocation(FVector(0.f, -LidAlpha * 30.f, (Kind == ECBInteractKind::Weapon ? 68.f : 62.f) + LidAlpha * 20.f));
	}
	if (Kind == ECBInteractKind::Generator && Now < RunUntil && Now >= NextNoise)
	{
		// running generator is loud: zombies home in on it
		NextNoise = Now + 1.5f;
		MakeNoise(1.f, nullptr, GetActorLocation(), 6000.f);
		if (FMath::FRand() < 0.3f) UCBAudio::Play(this, TEXT("support/heli"), GetActorLocation(), 0.5f, 0.3f);
	}
}

// Test helper: "cb.interact.SpawnHere" lays one of each kind in an arc in front of the player;
// "cb.interact.SpawnHere 3" puts just that kind (0 crate .. 5 radio) right in front.
static FAutoConsoleCommandWithWorldAndArgs GCBInteractSpawnHere(
	TEXT("cb.interact.SpawnHere"),
	TEXT("Spawn map interactables in front of the player"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		APawn* P = World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
		if (!P) return;
		const FVector Base = P->GetActorLocation();
		const float Yaw = P->GetControlRotation().Yaw;
		auto Place = [&](int32 Kind, float YawOff, float Dist)
		{
			const float A = FMath::DegreesToRadians(Yaw + YawOff);
			FVector At = Base + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * Dist;
			FHitResult Hit;
			if (World->LineTraceSingleByChannel(Hit, At + FVector(0, 0, 200), At - FVector(0, 0, 600), ECC_Visibility)) At = Hit.ImpactPoint;
			ACBInteractable::SpawnAt(World, (ECBInteractKind)FMath::Clamp(Kind, 0, 5), At, Yaw + 180.f);
		};
		if (Args.Num() > 0) { Place(FCString::Atoi(*Args[0]), 0.f, 170.f); return; }
		for (int32 i = 0; i < 6; ++i) Place(i, -50.f + i * 20.f, 420.f);
	}));
