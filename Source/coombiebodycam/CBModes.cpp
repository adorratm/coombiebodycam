// COOMBIE BODYCAM - the 20 web game modes (gameModes.ts / extraModes.ts / modeRules.ts) on top of the director
#include "CBGameMode.h"

#include "CBAtmosphere.h"
#include "CBAudio.h"
#include "CBCharacter.h"
#include "CBFx.h"
#include "CBOperatorKit.h"
#include "CBPropActor.h"
#include "CBZombie.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Animation/AnimSequence.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"

namespace
{
	// modeRules.ts (metres -> cm)
	constexpr float ZoneRadius = 600.f;
	constexpr float ZoneHold = 35.f;
	constexpr float ZoneDecay = 0.5f;
	constexpr int32 HuntTargets = 6;
	constexpr float HuntRespite = 8.f;
	constexpr float HuntHpMul = 2.6f;
	constexpr float BlitzSeconds = 7.f * 60.f;
	constexpr float ConvoySpeed = 125.f * 100.f / 115.f; // 1.25 m/s web
	constexpr float ConvoyCheckpointSeconds = 30.f;
	constexpr float ConvoyAmbushSeconds = 16.f;
	constexpr float ConvoyRepair = 1.2f;
	constexpr float KingRadius = 600.f;
	constexpr float KingTarget = 150.f;
	constexpr float KingMove = 75.f;
	constexpr float NestPlant = 6.f;
	constexpr float MutationEvery = 90.f;
	constexpr float InfectionDrain = 0.012f;
	constexpr float InfectionHeal = 0.05f;

	const FLinearColor ColHold(0.3f, 0.85f, 1.f);
	const FLinearColor ColPick(1.f, 0.8f, 0.25f);
	const FLinearColor ColDefend(0.35f, 1.f, 0.45f);
	const FLinearColor ColDanger(1.f, 0.3f, 0.2f);
}

AStaticMeshActor* ACBGameMode::SpawnProp(const FVector& At, const FVector& SizeCm, const FLinearColor& Color, bool bCollide)
{
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>(At + FVector(0.f, 0.f, SizeCm.Z * 0.5f), FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), P);
	if (!A) return nullptr;
	UStaticMeshComponent* C = A->GetStaticMeshComponent();
	C->SetMobility(EComponentMobility::Movable);
	C->SetStaticMesh(Cube);
	C->SetCollisionEnabled(bCollide ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	A->SetActorScale3D(SizeCm / 100.f);
	A->Tags.Add(TEXT("cb_objective"));
	if (Mat)
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Mat, A);
		MID->SetVectorParameterValue(TEXT("Color"), Color);
		C->SetMaterial(0, MID);
	}
	return A;
}

/** objective points come from the navmesh, a few cm below raised plazas and kerbs: use the visible surface */
static FVector CBObjectiveGround(AActor* A, const FVector& P)
{
	if (!A || !A->GetWorld()) return P;
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CBObjGround), true, A);
	FCollisionObjectQueryParams Obj(ECC_WorldStatic);
	if (A->GetWorld()->LineTraceSingleByObjectType(Hit, P + FVector(0.f, 0.f, 90.f), P - FVector(0.f, 0.f, 200.f), Obj, Q)) return Hit.ImpactPoint + FVector(0.f, 0.f, 2.f); // road slabs (no collision) lie 1-3 cm above the ground
	return P;
}

/** A26: objective props were plain coloured cubes - put a real model on the actor, base on the ground, LongCm = longest side */
static AStaticMeshActor* CBDressObjective(AStaticMeshActor* A, const TCHAR* Name, const FVector& At, float LongCm)
{
	const FVector Ground = CBObjectiveGround(A, At);
	if (!A || CBProps::LoadAll(Name).Num() == 0) return A; // model missing: keep the cube
	const FBox B = CBProps::Bounds(Name);
	if (!B.IsValid) return A;
	UStaticMeshComponent* C = A->GetStaticMeshComponent();
	C->EmptyOverrideMaterials();
	C->SetStaticMesh(CBProps::LoadAll(Name)[0]);
	const float S = LongCm / FMath::Max(1.f, static_cast<float>(B.GetSize().GetMax()));
	A->SetActorScale3D(FVector(S));
	A->SetActorLocation(Ground - FVector(0.f, 0.f, B.Min.Z * S));
	CBProps::AddParts(C, Name);
	return A;
}

/** one more real prop on an objective actor; Off = offset of its base from Ground */
static void CBObjectiveExtra(AStaticMeshActor* A, const TCHAR* Name, const FVector& Ground, const FVector& Off, const FRotator& Rot, float LongCm)
{
	const FBox B = A ? CBProps::Bounds(Name) : FBox(ForceInit);
	if (!B.IsValid) return;
	for (UStaticMesh* M : CBProps::LoadAll(Name))
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(A);
		C->SetMobility(EComponentMobility::Movable);
		C->SetStaticMesh(M);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetupAttachment(A->GetRootComponent());
		C->RegisterComponent();
		const float S = LongCm / FMath::Max(1.f, static_cast<float>(B.GetSize().GetMax()));
		C->SetWorldTransform(FTransform(Rot, Ground + Off - FVector(0.f, 0.f, B.Min.Z * S), FVector(S)));
	}
}

/** the convoy truck: model base on the road, nose along the driving direction */
static void CBPlaceTruck(AActor* A, const FVector& Ground, float Yaw, const TCHAR* Key = TEXT("sf_mrap"))
{
	if (!A) return;
	const FBox B = CBProps::Bounds(Key);
	if (!B.IsValid) { A->SetActorLocationAndRotation(Ground + FVector(0.f, 0.f, 130.f), FRotator(0.f, Yaw, 0.f)); return; }
	A->SetActorLocationAndRotation(Ground - FVector(0.f, 0.f, B.Min.Z * A->GetActorScale3D().Z), FRotator(0.f, Yaw + CBProps::NoseYaw(Key), 0.f));
	// no wheel roll: this model's wheel parts hold several wheels each, so turning them threw the tyres off the axle
}

/** A39: a lorry does not fit through a corridor: closed maps push a loaded cart along the walkable way */
static const TCHAR* CBConvoyKey(const UWorld* W) { return CBData::IsIndoor(W) ? TEXT("industrial_storage_cart") : TEXT("sf_mrap"); }

/** length of the walkable way From -> To and a point on it a little ahead; < 0 = no way found */
static float CBConvoyWay(UWorld* W, const FVector& From, const FVector& To, FVector& Ahead)
{
	const UNavigationPath* Way = UNavigationSystemV1::FindPathToLocationSynchronously(W, From, To);
	if (!Way || !Way->IsValid() || Way->PathPoints.Num() < 2) return -1.f;
	float Len = 0.f;
	bool bGot = false;
	for (int32 i = 1; i < Way->PathPoints.Num(); ++i)
	{
		const FVector A = Way->PathPoints[i - 1], B = Way->PathPoints[i];
		const float D = FVector::Dist(A, B);
		if (!bGot && Len + D >= 60.f) { Ahead = FMath::Lerp(A, B, (60.f - Len) / FMath::Max(D, 1.f)); bGot = true; }
		Len += D;
	}
	if (!bGot) Ahead = Way->PathPoints.Last();
	return Len;
}
static float CBConvoyMoved = 0.f, CBConvoyLeft = 0.f, CBConvoyNext = 0.f;
static FVector CBConvoyAhead = FVector::ZeroVector;

/** A27: the realistic soldier (Quantum sample, UE5 skeleton) with a rifle; Lyra clip. False = pack not imported on this machine */
static bool CBQuantumSoldier(AActor* A, float HalfHeight, const TCHAR* Clip, const FLinearColor& Cloth)
{
	USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/CB/Quantum/SKM_Character.SKM_Character"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!A || !Mesh) return false;
	USkeletalMeshComponent* Body = NewObject<USkeletalMeshComponent>(A);
	Body->SetupAttachment(A->GetRootComponent());
	Body->SetSkeletalMeshAsset(Mesh);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->RegisterComponent();
	Body->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -HalfHeight), FRotator(0.f, -90.f, 0.f)); // the model looks along +Y
	const TArray<FName> Slots = Body->GetMaterialSlotNames();
	for (int32 i = 0; i < Slots.Num(); ++i)
	{
		const FString N = Slots[i].ToString();
		if (!(N.Contains(TEXT("Shirt")) || N.Contains(TEXT("Jeans")) || N.Contains(TEXT("Cap")))) continue;
		if (UMaterialInstanceDynamic* M = Body->CreateDynamicMaterialInstance(i)) M->SetVectorParameterValue(TEXT("ClothTint"), Cloth);
	}
	if (UAnimSequence* Seq = LoadObject<UAnimSequence>(nullptr, Clip, nullptr, LOAD_NoWarn | LOAD_Quiet)) Body->PlayAnimation(Seq, true);
	if (UStaticMesh* Rifle = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/CB/Quantum/SM_Rifle.SM_Rifle"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		UStaticMeshComponent* Gun = NewObject<UStaticMeshComponent>(A);
		Gun->SetMobility(EComponentMobility::Movable);
		Gun->SetStaticMesh(Rifle);
		Gun->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Gun->SetupAttachment(Body, TEXT("hand_r"));
		Gun->RegisterComponent();
		// Lyra's weapon_r in hand_r space (cb_quantum_grip.py); this rifle's barrel is +Y, the weapon bone's is +X
		Gun->SetRelativeTransform(FTransform(FRotator(0.f, -90.f, 0.f)) * FTransform(FRotator(-12.98f, -176.f, 6.2f), FVector(-6.6f, 3.3f, -0.2f)));
	}
	return true;
}

/** a real person instead of the blue post */
static AStaticMeshActor* CBDressSurvivor(AStaticMeshActor* A, const FVector& At, int32 Index)
{
	const FVector Ground = CBObjectiveGround(A, At);
	static const TCHAR* Ids[] = { TEXT("spark"), TEXT("reis"), TEXT("valkyrie") } /* no white coat: it burns out in the flashlight */;
	const FCBOperatorKit& Kit = CBOperatorKit::Get(Ids[Index % UE_ARRAY_COUNT(Ids)]);
	if (!A) return A;
	A->SetActorScale3D(FVector::OneVector);
	A->SetActorLocation(Ground + FVector(0.f, 0.f, 95.f));
	A->GetStaticMeshComponent()->SetVisibility(false);
	// invisible, but the flashlight's distance ray must see a person here (it dims the lamp on near surfaces)
	A->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	A->GetStaticMeshComponent()->SetCollisionResponseToAllChannels(ECR_Ignore);
	A->GetStaticMeshComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	static const FLinearColor Cloths[] = { FLinearColor(0.62f, 0.68f, 0.5f), FLinearColor(0.5f, 0.5f, 0.55f), FLinearColor(0.85f, 0.72f, 0.55f) };
	if (CBQuantumSoldier(A, 95.f, TEXT("/Game/Characters/Heroes/Mannequin/Animations/Locomotion/Rifle/MM_Rifle_Crouch_Idle.MM_Rifle_Crouch_Idle"), Cloths[Index % 3])) return A;
	if (!Kit.IsValid()) return A;
	USkeletalMeshComponent* Body = NewObject<USkeletalMeshComponent>(A);
	Body->SetupAttachment(A->GetRootComponent());
	Body->SetSkeletalMeshAsset(Kit.Mesh);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->RegisterComponent();
	CBOperatorKit::ApplySkin(Body);
	CBOperatorKit::Align(Body, 90.f);
	if (UAnimSequence* Idle = Kit.Find(TEXT("idle"))) Body->PlayAnimation(Idle, true);
	return A;
}

/** nest: a rotten stump buried in bags and dead wood with a sick red glow inside */
static AStaticMeshActor* CBDressNest(AStaticMeshActor* A, const FVector& At)
{
	if (!A) return A;
	const FVector P = CBObjectiveGround(A, At);
	CBDressObjective(A, TEXT("tree_stump_01"), At, 300.f);
	for (int32 i = 0; i < 11; ++i)
	{
		const float Ang = i * 32.7f + 17.f;
		const FVector Off = FRotator(0.f, Ang, 0.f).Vector() * (95.f + (i % 3) * 22.f);
		CBObjectiveExtra(A, TEXT("trashbag"), P, Off, FRotator((i % 4) * 9.f, Ang * 1.7f, 0.f), 72.f + (i * 7) % 40);
	}
	CBObjectiveExtra(A, TEXT("dead_tree_trunk_02"), P, FVector(30.f, 70.f, 25.f), FRotator(16.f, 25.f, 0.f), 330.f);
	CBObjectiveExtra(A, TEXT("dead_tree_trunk"), P, FVector(-40.f, -60.f, 25.f), FRotator(-14.f, 130.f, 0.f), 300.f);
	UPointLightComponent* Glow = NewObject<UPointLightComponent>(A);
	Glow->SetMobility(EComponentMobility::Movable);
	Glow->SetupAttachment(A->GetRootComponent());
	Glow->RegisterComponent();
	Glow->SetWorldLocation(P + FVector(0.f, 0.f, 170.f));
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(12.f);
	Glow->SetAttenuationRadius(700.f);
	Glow->SetLightColor(FLinearColor(1.f, 0.16f, 0.08f));
	Glow->SetVolumetricScatteringIntensity(0.3f);
	Glow->SetCastShadows(false);
	return A;
}

FCBObjective& ACBGameMode::AddObjective(uint8 Kind, const FVector& At, float Radius, const FString& Label, const FLinearColor& Color, float Need)
{
	FCBObjective& O = Objectives.AddDefaulted_GetRef();
	O.Kind = Kind;
	O.Location = At;
	O.Radius = Radius;
	O.Label = Label;
	O.Color = Color;
	O.Need = Need;
	ShowObjective(O);
	return O;
}

void ACBGameMode::ShowObjective(FCBObjective& O)
{
	if (ACBFx* F = O.Ring.Get()) F->Destroy();
	if (ACBFx* F = O.Beacon.Get()) F->Destroy();
	// pick-ups are marked by the beam only; the disc showed as a coloured wall on plaza steps
	if (O.Kind != CBObj::Pickup) O.Ring = ACBFx::Spawn(GetWorld(), ECBFxShape::Disc, O.Location + FVector(0.f, 0.f, 8.f), O.Radius, O.Radius, 3.f, O.Color * 0.01f, 99999.f);
	if (O.Kind != CBObj::Sample)
	{
		O.Beacon = ACBFx::Spawn(GetWorld(), ECBFxShape::Pillar, O.Location + FVector(0.f, 0.f, 1500.f), 4.f, 4.f, 3000.f, O.Color * 0.012f, 99999.f, 40.f);
	}
}

void ACBGameMode::ClearObjective(FCBObjective& O)
{
	O.bActive = false;
	if (ACBFx* F = O.Ring.Get()) F->Destroy();
	if (ACBFx* F = O.Beacon.Get()) F->Destroy();
	O.Ring.Reset();
	O.Beacon.Reset();
	if (O.Prop && O.Kind != CBObj::Defend) { O.Prop->Destroy(); O.Prop = nullptr; }
}

bool ACBGameMode::AnyPlayerWithin(const FVector& P, float R) const
{
	for (TActorIterator<ACBCharacter> It(GetWorld()); It; ++It)
	{
		if (!It->IsDead() && FVector::Dist2D(It->GetActorLocation(), P) <= R && FMath::Abs(It->GetActorLocation().Z - P.Z) < 400.f) return true;
	}
	return false;
}

void ACBGameMode::DamageObjectivesFromZombies(float Dt)
{
	if (bGameOver) return;
	for (FCBObjective& O : Objectives)
	{
		if (!O.bActive || O.MaxHp <= 0.f || O.Hp <= 0.f) continue;
		int32 Near = 0;
		float Dps = 0.f;
		for (TActorIterator<ACBZombie> It(GetWorld()); It; ++It)
		{
			if (It->IsDead()) continue;
			if (FVector::Dist2D(It->GetActorLocation(), O.Location) < 320.f * FMath::Max(1.f, It->GetActorScale3D().X))
			{
				++Near;
				Dps += It->Stats.Damage * 0.3f;
			}
		}
		if (Near > 0)
		{
			O.Hp = FMath::Max(0.f, O.Hp - Dps * Dt);
			if (O.Hp <= 0.f)
			{
				ACBFx::Spawn(GetWorld(), ECBFxShape::Sphere, O.Location + FVector(0.f, 0.f, 100.f), 50.f, 500.f, 0.f, ColDanger, 0.6f, 600.f);
				UCBAudio::Play(this, TEXT("support/explosion"), O.Location, 1.f);
				Announce(FString::Printf(TEXT("%s YOK ED\u0130LD\u0130"), *CBData::Upper(O.Label)), 3.f);
				ClearObjective(O);
			}
		}
		else if (Mode == ECBMode::Convoy)
		{
			O.Hp = FMath::Min(O.MaxHp, O.Hp + ConvoyRepair * Dt);
		}
	}
}

void ACBGameMode::SetupMode()
{
	Objectives.Reset();
	Stage = 0;
	StageTimer = 0.f;
	ModeDuration = 0.f;
	NextBossAt = 0.f;
	bDirectorPaused = false;
	LastSampleTime = 0.f;

	switch (Mode)
	{
	case ECBMode::Survival:  ModeDuration = 20.f * 60.f; NextBossAt = 300.f; break;
	case ECBMode::Endless:   NextBossAt = 300.f; break;
	case ECBMode::Horde:     bDirectorPaused = true; HordeWaveNo = 0; StageTimer = 5.f; break;
	case ECBMode::Defense:
	case ECBMode::Siege:
	{
		ModeDuration = Mode == ECBMode::Defense ? 15.f * 60.f : 12.f * 60.f;
		const int32 N = Mode == ECBMode::Defense ? 1 : 3;
		for (int32 i = 0; i < N; ++i)
		{
			FVector P;
			// A42: three generators stand apart, not side by side
			for (int32 Try = 0; Try < 14; ++Try)
			{
				FindObjectivePoint(P, N == 1 ? 500.f : 900.f, N == 1 ? 1200.f : 2600.f);
				bool bApart = true;
				for (const FCBObjective& Other : Objectives) bApart = bApart && FVector::Dist2D(Other.Location, P) > 1100.f - Try * 40.f;
				if (bApart) break;
			}
			FCBObjective& O = AddObjective(CBObj::Defend, P, 320.f, TEXT("Jenerat\u00F6r"), ColDefend);
			O.MaxHp = O.Hp = Mode == ECBMode::Defense ? 900.f : 600.f;
			O.Prop = CBDressObjective(SpawnProp(P, FVector(170.f, 130.f, 160.f), FLinearColor(0.15f, 0.25f, 0.12f), true), TEXT("portable_generator"), P, 190.f);
		}
		break;
	}
	case ECBMode::Rescue:
		StageCount = 3;
		break;
	case ECBMode::Evac:
		for (int32 i = 0; i < 4; ++i)
		{
			FVector P;
			FindObjectivePoint(P, 1500.f, 5000.f);
			FCBObjective& O = AddObjective(CBObj::Pickup, P, 200.f, TEXT("Yak\u0131t bidonu"), ColPick);
			O.Prop = CBDressObjective(SpawnProp(P, FVector(45.f, 30.f, 65.f), FLinearColor(0.6f, 0.08f, 0.05f), false), TEXT("metal_jerrycan"), P, 55.f);
		}
		break;
	case ECBMode::Boss:      NextBossAt = 30.f; StageCount = 3; break;
	case ECBMode::Zones:     StageCount = 4; break;
	case ECBMode::Hunt:      StageCount = HuntTargets; StageTimer = 6.f; break;
	case ECBMode::Blitz:     ModeDuration = BlitzSeconds; KillQuota = FMath::RoundToInt(260.f * Diff.Count / 10.f) * 10; NextBossAt = 90.f; break;
	case ECBMode::Convoy:
	{
		FVector End;
		FindObjectivePoint(End, 6000.f, 9000.f);
		const bool bCart = CBData::IsIndoor(GetWorld());
		FVector From = HomeLocation + FVector(300.f, 0.f, -90.f);
		if (bCart)
		{
			FNavLocation NL;
			UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
			if (Nav && Nav->ProjectPointToNavigation(HomeLocation + FVector(180.f, 0.f, -90.f), NL, FVector(300.f, 300.f, 200.f))) From = NL.Location;
		}
		CBConvoyMoved = CBConvoyLeft = CBConvoyNext = 0.f;
		CBConvoyAhead = From;
		FCBObjective& Truck = AddObjective(CBObj::Escort, From, 800.f, bCart ? TEXT("Malzeme arabas\u0131") : TEXT("Z\u0131rhl\u0131 kamyon"), ColDefend);
		Truck.MaxHp = Truck.Hp = 100.f;
		Truck.Prop = CBDressObjective(SpawnProp(Truck.Location, bCart ? FVector(130.f, 70.f, 110.f) : FVector(520.f, 230.f, 260.f), FLinearColor(0.12f, 0.14f, 0.1f), true), CBConvoyKey(GetWorld()), Truck.Location, bCart ? 150.f : 640.f);
		if (bCart && Truck.Prop)
		{
			TArray<UPrimitiveComponent*> Prims;
			Truck.Prop->GetComponents(Prims);
			for (UPrimitiveComponent* Prim : Prims) Prim->SetCanEverAffectNavigation(false); // it would cut its own way out of the nav mesh
		}
		CBPlaceTruck(Truck.Prop, Truck.Location, (End - Truck.Location).Rotation().Yaw, CBConvoyKey(GetWorld()));
		AddObjective(CBObj::Drop, End, 600.f, TEXT("Tahliye noktas\u0131"), ColHold);
		StageCount = 3;
		StageTimer = ConvoyAmbushSeconds;
		break;
	}
	case ECBMode::Supply:
		ModeDuration = 10.f * 60.f;
		for (int32 i = 0; i < 8; ++i)
		{
			FVector P;
			FindObjectivePoint(P, 1200.f, 6500.f);
			FCBObjective& O = AddObjective(CBObj::Pickup, P, 200.f, TEXT("\u0130kmal sand\u0131\u011F\u0131"), ColPick);
			O.Prop = CBDressObjective(SpawnProp(P, FVector(90.f, 60.f, 50.f), FLinearColor(0.25f, 0.28f, 0.16f), false), TEXT("wooden_military_crate"), P, 115.f);
		}
		break;
	case ECBMode::King:      StageTimer = 0.f; break;
	case ECBMode::Nests:
		for (int32 i = 0; i < 5; ++i)
		{
			FVector P;
			FindObjectivePoint(P, 2000.f, 6500.f);
			FCBObjective& O = AddObjective(CBObj::Plant, P, 260.f, TEXT("Zombi yuvas\u0131"), ColDanger, NestPlant);
			O.Prop = CBDressNest(SpawnProp(P, FVector(260.f, 260.f, 150.f), FLinearColor(0.2f, 0.12f, 0.08f), true), P);
			O.Timer = FMath::FRandRange(4.f, 10.f);
		}
		break;
	case ECBMode::Darkness:  ModeDuration = 12.f * 60.f; break;
	case ECBMode::Mutation:  ModeDuration = 15.f * 60.f; break;
	case ECBMode::OneLife:   ModeDuration = 12.f * 60.f; RevivesLeft = 0; break;
	case ECBMode::Delivery:  StageCount = 4; break;
	case ECBMode::Infection: ModeDuration = 12.f * 60.f; break;
	default: break;
	}
}

void ACBGameMode::TickMode(float Dt)
{
	const float T = SimTime;
	ObjectiveBar = -1.f;
	ObjectiveSub.Reset();

	// timed boss drops (survival / endless / blitz / boss hunt)
	if (NextBossAt > 0.f && T >= NextBossAt && !bFinalBoss)
	{
		switch (Mode)
		{
		case ECBMode::Survival: case ECBMode::Endless:
			SpawnBossNow(TEXT("MUTANT YAKLA\u015EIYOR"));
			NextBossAt += 300.f;
			break;
		case ECBMode::Blitz:
			SpawnBossNow(TEXT("BOSS: +25 SN \u0130\u00C7\u0130N \u0130ND\u0130R"));
			NextBossAt += 90.f;
			break;
		case ECBMode::Boss:
			if (ACBZombie* B = SpawnBossNow(FString::Printf(TEXT("DEV MUTANT %d / 3"), Stage + 1)))
			{
				B->Stats.Health *= 1.f + Stage * 0.5f;
				B->Health = B->Stats.Health;
				FinalBoss = B;
				NextBossAt = -1.f;
			}
			else NextBossAt = T + 2.f;
			break;
		default: NextBossAt = -1.f; break;
		}
	}

	// timed "survive then final boss" modes
	auto SurviveThenBoss = [this, T](const TCHAR* Title)
	{
		if (!bFinalBoss)
		{
			ObjectiveText = FString::Printf(TEXT("%s  %s"), Title, *Clock(ModeDuration - T));
			ObjectiveBar = T / ModeDuration;
			if (T >= ModeDuration)
			{
				if (ACBZombie* B = SpawnBossNow(TEXT("SON BOSS GELD\u0130")))
				{
					B->Stats.Health *= 2.f;
					B->Health = B->Stats.Health;
					FinalBoss = B;
					bFinalBoss = true;
				}
			}
		}
		else ObjectiveText = TEXT("SON BOSS'U \u0130ND\u0130R");
	};

	switch (Mode)
	{
	case ECBMode::Survival: SurviveThenBoss(TEXT("HAYATTA KAL")); break;
	case ECBMode::OneLife:  SurviveThenBoss(TEXT("TEK CAN")); break;
	case ECBMode::Darkness:
		SurviveThenBoss(TEXT("KARANLIK"));
		Darkness = FMath::Clamp(T / ModeDuration, 0.f, 1.f) * 0.88f;
		break;

	case ECBMode::Endless:
		ObjectiveText = FString::Printf(TEXT("SONSUZ  %s"), *Clock(T));
		ObjectiveSub = FString::Printf(TEXT("dalga %d"), Wave);
		break;

	case ECBMode::Mutation:
	{
		ObjectiveText = FString::Printf(TEXT("MUTASYON  %s"), *Clock(ModeDuration - T));
		ObjectiveBar = T / ModeDuration;
		static const TCHAR* Names[] = { TEXT("\u00C7evik"), TEXT("Kal\u0131n Deri"), TEXT("S\u00FCr\u00FC Bilinci"), TEXT("Vah\u015Fi"), TEXT("Dev H\u00FCcre") };
		const int32 Want = FMath::Min(10, FMath::FloorToInt(T / MutationEvery));
		while (Mutations < Want)
		{
			const int32 Id = Mutations % 5;
			switch (Id)
			{
			case 0: MutSpeed *= 1.18f; break;
			case 1: MutHp *= 1.35f; break;
			case 2: MutCount *= 1.25f; break;
			case 3: MutDmg *= 1.3f; break;
			case 4: MutScale *= 1.12f; MutHp *= 1.15f; break;
			}
			++Mutations;
			Announce(FString::Printf(TEXT("MUTASYON: %s"), Names[Id]), 3.5f);
			UCBAudio::Play2D(this, TEXT("zombie/boss_growl"), 0.8f, 0.7f);
		}
		ObjectiveSub = FString::Printf(TEXT("%d mutasyon aktif"), Mutations);
		if (T >= ModeDuration) Win(TEXT("S\u00DCR\u00DC DURDURULDU"));
		break;
	}

	case ECBMode::Infection:
	{
		ObjectiveText = FString::Printf(TEXT("SALGIN  %s"), *Clock(ModeDuration - T));
		ObjectiveBar = T / ModeDuration;
		ACBCharacter* C = GetAnyLivingPlayer();
		if (C && T - LastSampleTime > 2.f) C->Drain(C->GetMaxHealth() * InfectionDrain * Dt);
		for (FCBObjective& O : Objectives)
		{
			if (!O.bActive || O.Kind != CBObj::Sample) continue;
			O.Timer -= Dt;
			if (C && FVector::Dist2D(C->GetActorLocation(), O.Location) < O.Radius + 80.f)
			{
				C->HealFraction(InfectionHeal);
				LastSampleTime = T;
				UCBAudio::Play2D(this, TEXT("ui/gem"), 0.7f);
				ClearObjective(O);
			}
			else if (O.Timer <= 0.f) ClearObjective(O);
		}
		Objectives.RemoveAll([](const FCBObjective& O) { return !O.bActive && O.Kind == CBObj::Sample; });
		ObjectiveSub = T - LastSampleTime > 2.f ? FString(TEXT("enfeksiyon ilerliyor: numune topla")) : FString(TEXT("numune etkisi s\u00FCr\u00FCyor"));
		if (T >= ModeDuration) Win(TEXT("A\u015EI HAZIR"));
		break;
	}

	case ECBMode::Horde:
	{
		Wave = FMath::Max(1, HordeWaveNo);
		bHorde = true;
		if (HordeLeftToSpawn > 0)
		{
			SpawnAccum += CBData::SpawnRate(SimTime, Wave, true) * Dt * 1.4f;
			while (SpawnAccum >= 1.f && HordeLeftToSpawn > 0 && Alive < HardAliveCap)
			{
				SpawnAccum -= 1.f;
				if (TrySpawnZombie(CBData::RollZombieKind(Wave, true))) --HordeLeftToSpawn;
			}
		}
		else if (Alive <= 0)
		{
			if (HordeWaveNo >= 20) { Win(TEXT("20 S\u00DCR\u00DC P\u00DCSK\u00DCRT\u00DCLD\u00DC")); break; }
			StageTimer -= Dt;
			ObjectiveSub = FString::Printf(TEXT("sonraki s\u00FCr\u00FC %d sn"), FMath::CeilToInt(StageTimer));
			if (StageTimer <= 0.f)
			{
				++HordeWaveNo;
				Wave = HordeWaveNo;
				HordeLeftToSpawn = FMath::RoundToInt(CBData::WaveBudget(HordeWaveNo) * Diff.Count);
				StageTimer = 8.f;
				Announce(FString::Printf(TEXT("S\u00DCR\u00DC %d / 20"), HordeWaveNo), 3.f);
				if (HordeWaveNo == 10 || HordeWaveNo == 20) SpawnBossNow(TEXT("S\u00DCR\u00DCN\u00DCN BA\u015EINDA B\u0130R MUTANT VAR"));
				for (TActorIterator<ACBCharacter> It(GetWorld()); It; ++It) It->Resupply(0.15f);
			}
		}
		ObjectiveText = FString::Printf(TEXT("S\u00DCR\u00DC %d / 20"), HordeWaveNo);
		if (ObjectiveSub.IsEmpty()) ObjectiveSub = FString::Printf(TEXT("kalan %d"), HordeLeftToSpawn + Alive);
		break;
	}

	case ECBMode::Defense:
	case ECBMode::Siege:
	{
		int32 Up = 0;
		float Lowest = 1.f;
		for (const FCBObjective& O : Objectives)
		{
			if (O.Kind == CBObj::Defend && O.bActive && O.Hp > 0.f) { ++Up; Lowest = FMath::Min(Lowest, O.Hp / O.MaxHp); }
		}
		ObjectiveText = FString::Printf(TEXT("JENERAT\u00D6R\u00DC KORU  %s"), *Clock(ModeDuration - T));
		ObjectiveSub = Mode == ECBMode::Siege ? FString::Printf(TEXT("%d / 3 jenerat\u00F6r ayakta"), Up) : FString::Printf(TEXT("jenerat\u00F6r %%%d"), FMath::RoundToInt(Lowest * 100.f));
		ObjectiveBar = T / ModeDuration;
		if (Up == 0) Lose(TEXT("JENERAT\u00D6R D\u00DC\u015ET\u00DC"));
		else if (T >= ModeDuration) Win(TEXT("HAT SAVUNULDU"));
		break;
	}

	case ECBMode::Rescue:
	{
		if (Stage < 3)
		{
			if (Objectives.Num() <= Stage)
			{
				FVector P;
				FindObjectivePoint(P, 1800.f + Stage * 900.f, 3500.f + Stage * 1200.f);
				FCBObjective& N = AddObjective(CBObj::Hold, P, 300.f, FString::Printf(TEXT("Hayatta kalan %d"), Stage + 1), ColPick, 5.f);
				N.Prop = CBDressSurvivor(SpawnProp(P, FVector(50.f, 50.f, 175.f), FLinearColor(0.1f, 0.2f, 0.5f), false), P, Stage);
			}
			FCBObjective& O = Objectives[Stage];
			if (AnyPlayerWithin(O.Location, O.Radius)) O.Progress += Dt;
			else O.Progress = FMath::Max(0.f, O.Progress - Dt);
			ObjectiveText = FString::Printf(TEXT("HAYATTA KALANI KURTAR  %d / 3"), Stage);
			ObjectiveSub = TEXT("yan\u0131nda dur");
			ObjectiveBar = O.Progress / O.Need;
			if (O.Progress >= O.Need)
			{
				Announce(TEXT("HAYATTA KALAN KURTARILDI"), 2.5f);
				ClearObjective(O);
				O.bDone = true;
				++Stage;
				if (Stage == 3)
				{
					FVector P;
					FindObjectivePoint(P, 800.f, 2500.f);
					AddObjective(CBObj::Hold, P, 700.f, TEXT("Tahliye"), ColHold, 30.f);
				}
			}
		}
		else
		{
			FCBObjective& O = Objectives.Last();
			O.Progress = AnyPlayerWithin(O.Location, O.Radius) ? O.Progress + Dt : FMath::Max(0.f, O.Progress - Dt * ZoneDecay);
			ObjectiveText = TEXT("TAHL\u0130YE NOKTASINI TUT");
			ObjectiveBar = O.Progress / O.Need;
			if (O.Progress >= O.Need) Win(TEXT("HERKES TAHL\u0130YE ED\u0130LD\u0130"));
		}
		break;
	}

	case ECBMode::Evac:
	{
		int32 Got = 0;
		for (FCBObjective& O : Objectives)
		{
			if (O.Kind != CBObj::Pickup) continue;
			if (O.bActive && AnyPlayerWithin(O.Location, O.Radius))
			{
				ClearObjective(O);
				O.bDone = true;
				UCBAudio::Play2D(this, TEXT("ui/gem"), 0.8f);
			}
			if (O.bDone) ++Got;
		}
		if (Got < 4)
		{
			ObjectiveText = FString::Printf(TEXT("YAKIT TOPLA  %d / 4"), Got);
			ObjectiveBar = Got / 4.f;
		}
		else
		{
			if (Stage == 0)
			{
				Stage = 1;
				FVector P;
				FindObjectivePoint(P, 800.f, 3000.f);
				AddObjective(CBObj::Hold, P, 800.f, TEXT("Helikopter"), ColHold, 60.f);
				Announce(TEXT("HEL\u0130KOPTER YOLDA  //  \u0130N\u0130\u015E ALANINI TUT"), 4.f);
				UCBAudio::Play2D(this, TEXT("voice/heli_call"), 1.f);
			}
			FCBObjective& O = Objectives.Last();
			O.Progress = AnyPlayerWithin(O.Location, O.Radius) ? O.Progress + Dt : FMath::Max(0.f, O.Progress - Dt * ZoneDecay);
			ObjectiveText = TEXT("\u0130N\u0130\u015E ALANINI TUT");
			ObjectiveSub = FString::Printf(TEXT("helikopter %d sn"), FMath::CeilToInt(O.Need - O.Progress));
			ObjectiveBar = O.Progress / O.Need;
			if (O.Progress >= O.Need)
			{
				UCBAudio::Play2D(this, TEXT("support/heli"), 1.f);
				Win(TEXT("TAHL\u0130YE ED\u0130LD\u0130N"));
			}
		}
		break;
	}

	case ECBMode::Boss:
		ObjectiveText = FString::Printf(TEXT("BOSS AVI  %d / 3"), BossKills);
		if (NextBossAt < 0.f && !FinalBoss.IsValid())
		{
			++Stage;
			if (Stage >= 3) Win(TEXT("\u00DC\u00C7 DEV D\u00DC\u015ET\u00DC"));
			else NextBossAt = T + 20.f;
		}
		else if (NextBossAt > 0.f) ObjectiveSub = FString::Printf(TEXT("sonraki %d sn"), FMath::CeilToInt(NextBossAt - T));
		break;

	case ECBMode::Zones:
	{
		FCBObjective* Z = Objectives.Num() > 0 && Objectives.Last().bActive ? &Objectives.Last() : nullptr;
		if (!Z && Stage < 4)
		{
			FVector From = GetAnyLivingPlayer() ? GetAnyLivingPlayer()->GetActorLocation() : HomeLocation;
			FVector P;
			FindObjectivePoint(P, 2500.f, 5500.f, &From);
			Z = &AddObjective(CBObj::Hold, P, ZoneRadius, FString::Printf(TEXT("B\u00F6lge %d"), Stage + 1), ColHold, ZoneHold);
			Announce(FString::Printf(TEXT("B\u00D6LGE %d \u0130\u015EARETLEND\u0130"), Stage + 1), 2.5f);
		}
		if (Z)
		{
			const bool bHeld = AnyPlayerWithin(Z->Location, Z->Radius);
			Z->Progress = bHeld ? Z->Progress + Dt : FMath::Max(0.f, Z->Progress - Dt * ZoneDecay);
			ObjectiveText = FString::Printf(TEXT("B\u00D6LGEY\u0130 ELE GE\u00C7\u0130R  %d / 4"), Stage);
			ObjectiveSub = bHeld ? FString(TEXT("ele ge\u00E7iriliyor")) : FString(TEXT("halkan\u0131n i\u00E7ine gir"));
			ObjectiveBar = Z->Progress / Z->Need;
			if (Z->Progress >= Z->Need)
			{
				ClearObjective(*Z);
				++Stage;
				for (TActorIterator<ACBCharacter> It(GetWorld()); It; ++It) It->Resupply(0.2f);
				if (Stage >= 4) Win(TEXT("T\u00DCM B\u00D6LGELER B\u0130ZDE"));
			}
		}
		break;
	}

	case ECBMode::Hunt:
	{
		ObjectiveText = FString::Printf(TEXT("\u0130NFAZ L\u0130STES\u0130  %d / %d"), Stage, HuntTargets);
		const bool bHunting = Marked.ContainsByPredicate([](const TWeakObjectPtr<ACBZombie>& Z) { return Z.IsValid() && !Z->IsDead(); });
		if (!bHunting)
		{
			if (bCarrying)
			{
				// the marked target just died
				bCarrying = false;
				Marked.Reset();
				++Stage;
				if (Stage >= HuntTargets) { Win(TEXT("L\u0130STE TEM\u0130ZLEND\u0130")); break; }
				StageTimer = HuntRespite;
				Announce(TEXT("HEDEF \u0130ND\u0130R\u0130LD\u0130"), 2.f);
			}
			StageTimer -= Dt;
			ObjectiveSub = FString::Printf(TEXT("sonraki hedef %d sn"), FMath::Max(0, FMath::CeilToInt(StageTimer)));
			if (StageTimer <= 0.f && Marked.Num() == 0)
			{
				static const ECBZombieKind Kinds[] = { ECBZombieKind::Tank, ECBZombieKind::Riot, ECBZombieKind::Hooker };
				const ECBZombieKind K = Stage >= HuntTargets - 1 ? ECBZombieKind::Boss : Kinds[Stage % 3];
				if (ACBZombie* Z = TrySpawnZombie(K, nullptr, HuntHpMul))
				{
					Marked.Add(Z);
					bCarrying = true;
					Announce(FString::Printf(TEXT("HEDEF %d \u0130\u015EARETLEND\u0130"), Stage + 1), 2.5f);
				}
			}
		}
		else ObjectiveSub = TEXT("i\u015Faretli hedefi avla");
		break;
	}

	case ECBMode::Blitz:
		ObjectiveText = FString::Printf(TEXT("KATL\u0130AM  %d / %d"), Kills, KillQuota);
		ObjectiveSub = Clock(ModeDuration - T);
		ObjectiveBar = float(Kills) / FMath::Max(1, KillQuota);
		if (Kills >= KillQuota) Win(TEXT("KOTA DOLDU"));
		else if (T >= ModeDuration) Lose(TEXT("S\u00DCRE B\u0130TT\u0130"));
		break;

	case ECBMode::Convoy:
	{
		FCBObjective& Truck = Objectives[0];
		FCBObjective& Goal = Objectives[1];
		if (Truck.Hp <= 0.f) { Lose(CBData::IsIndoor(GetWorld()) ? TEXT("ARABA YOK OLDU") : TEXT("KAMYON YOK OLDU")); break; }
		const FVector ToGoal = (Goal.Location - Truck.Location) * FVector(1.f, 1.f, 0.f);
		const float Total = FMath::Max(1.f, FVector::Dist2D(Goal.Location, HomeLocation));
		const bool bCart = CBData::IsIndoor(GetWorld());
		if (bCart && GetWorld()->GetTimeSeconds() >= CBConvoyNext)
		{
			CBConvoyNext = GetWorld()->GetTimeSeconds() + 0.35f;
			const float Len = CBConvoyWay(GetWorld(), Truck.Location, Goal.Location, CBConvoyAhead);
			if (Len > 0.f) CBConvoyLeft = Len;
		}
		const float Done = bCart ? CBConvoyMoved / FMath::Max(1.f, CBConvoyMoved + CBConvoyLeft) : 1.f - FMath::Clamp(ToGoal.Size() / Total, 0.f, 1.f);
		const bool bEscort = AnyPlayerWithin(Truck.Location, Truck.Radius);
		const float NextCheck = float(Stage + 1) / float(StageCount + 1);
		if (StageTimer < 0.f)
		{
			// holding a checkpoint
			StageTimer += Dt;
			ObjectiveText = bCart ? TEXT("KONTROL NOKTASI: ARABAYI KORU") : TEXT("KONTROL NOKTASI: KAMYONU KORU");
			ObjectiveSub = FString::Printf(TEXT("%d sn"), FMath::CeilToInt(-StageTimer));
			if (StageTimer >= 0.f) { ++Stage; StageTimer = ConvoyAmbushSeconds; Announce(TEXT("KONVOY DEVAM ED\u0130YOR"), 2.f); }
		}
		else
		{
			if (bEscort && ToGoal.Size() > 200.f)
			{
				const FVector Way = bCart ? (CBConvoyAhead - Truck.Location) * FVector(1.f, 1.f, 0.f) : ToGoal;
				const FVector Step = Way.GetClampedToMaxSize(1.f) * ConvoySpeed * Dt;
				FVector NewLoc = Truck.Location + Step;
				FHitResult Hit;
				FCollisionQueryParams Params(SCENE_QUERY_STAT(CBConvoy), false, Truck.Prop.Get());
				if (GetWorld()->LineTraceSingleByChannel(Hit, NewLoc + FVector(0.f, 0.f, bCart ? 60.f : 600.f), NewLoc - FVector(0.f, 0.f, 1500.f), ECC_Visibility, Params)) NewLoc.Z = Hit.ImpactPoint.Z;
				CBConvoyMoved += static_cast<float>(FVector::Dist2D(Truck.Location, NewLoc));
				Truck.Location = NewLoc;
				if (Truck.Prop)
				{
					CBPlaceTruck(Truck.Prop, NewLoc, bCart ? FMath::RInterpTo(FRotator(0.f, Truck.Prop->GetActorRotation().Yaw - CBProps::NoseYaw(CBConvoyKey(GetWorld())), 0.f), Way.IsNearlyZero(5.f) ? FRotator(0.f, Truck.Prop->GetActorRotation().Yaw - CBProps::NoseYaw(CBConvoyKey(GetWorld())), 0.f) : Way.Rotation(), Dt, 3.f).Yaw : ToGoal.Rotation().Yaw, CBConvoyKey(GetWorld()));
				}
				if (ACBFx* F = Truck.Ring.Get()) F->SetActorLocation(NewLoc + FVector(0.f, 0.f, 8.f));
				if (ACBFx* F = Truck.Beacon.Get()) F->SetActorLocation(NewLoc + FVector(0.f, 0.f, 1500.f));
				StageTimer -= Dt;
				if (StageTimer <= 0.f)
				{
					StageTimer = ConvoyAmbushSeconds;
					for (int32 i = 0; i < 5; ++i) TrySpawnZombie(CBData::RollZombieKind(Wave, false), &Truck.Location);
				}
			}
			if (Stage < StageCount && Done >= NextCheck)
			{
				StageTimer = -ConvoyCheckpointSeconds;
				Announce(FString::Printf(TEXT("KONTROL NOKTASI %d"), Stage + 1), 2.5f);
				for (int32 i = 0; i < 8; ++i) TrySpawnZombie(CBData::RollZombieKind(Wave, true), &Truck.Location);
			}
			ObjectiveText = TEXT("KONVOYA E\u015EL\u0130K ET");
			ObjectiveSub = bEscort ? FString::Printf(TEXT("%s %%%d"), bCart ? TEXT("araba") : TEXT("kamyon"), FMath::RoundToInt(Truck.Hp)) : FString(bCart ? TEXT("araba sadece yan\u0131nda biri varken ilerler") : TEXT("kamyon sadece yan\u0131nda biri varken ilerler"));
		}
		ObjectiveBar = Done;
		if (ToGoal.Size() <= 250.f) Win(TEXT("KONVOY ULA\u015ETI"));
		break;
	}

	case ECBMode::Supply:
	{
		int32 Got = 0;
		for (FCBObjective& O : Objectives)
		{
			if (O.bActive && AnyPlayerWithin(O.Location, O.Radius))
			{
				ClearObjective(O);
				O.bDone = true;
				UCBAudio::Play2D(this, TEXT("ui/gem"), 0.8f);
				for (TActorIterator<ACBCharacter> It(GetWorld()); It; ++It) It->Resupply(0.1f);
			}
			if (O.bDone) ++Got;
		}
		ObjectiveText = FString::Printf(TEXT("\u0130KMAL  %d / 8"), Got);
		ObjectiveSub = Clock(ModeDuration - T);
		ObjectiveBar = Got / 8.f;
		if (Got >= 8) Win(TEXT("T\u00DCM SANDIKLAR TOPLANDI"));
		else if (T >= ModeDuration) Lose(TEXT("S\u00DCRE B\u0130TT\u0130"));
		break;
	}

	case ECBMode::King:
	{
		StageTimer -= Dt;
		FCBObjective* Z = Objectives.Num() > 0 && Objectives.Last().bActive ? &Objectives.Last() : nullptr;
		if (!Z || StageTimer <= 0.f)
		{
			const float Carry = Z ? Z->Progress : 0.f;
			if (Z) ClearObjective(*Z);
			FVector P;
			FindObjectivePoint(P, 1500.f, 5000.f);
			Z = &AddObjective(CBObj::Hold, P, KingRadius, TEXT("Tepe"), ColHold, KingTarget);
			Z->Progress = Carry;
			StageTimer = KingMove;
			if (Carry > 0.f) Announce(TEXT("B\u00D6LGE YER DE\u011E\u0130\u015ET\u0130RD\u0130"), 2.5f);
		}
		if (AnyPlayerWithin(Z->Location, Z->Radius)) Z->Progress += Dt;
		ObjectiveText = FString::Printf(TEXT("TEPEN\u0130N KRALI  %s / %s"), *Clock(Z->Progress), *Clock(KingTarget));
		ObjectiveSub = FString::Printf(TEXT("b\u00F6lge %d sn sonra ta\u015F\u0131n\u0131r"), FMath::CeilToInt(StageTimer));
		ObjectiveBar = Z->Progress / KingTarget;
		if (Z->Progress >= KingTarget) Win(TEXT("TEPE B\u0130Z\u0130M"));
		break;
	}

	case ECBMode::Nests:
	{
		int32 Left = 0;
		for (FCBObjective& O : Objectives)
		{
			if (!O.bActive) continue;
			++Left;
			if (O.bDone)
			{
				O.Timer -= Dt;
				if (O.Timer <= 0.f)
				{
					ACBFx::Spawn(GetWorld(), ECBFxShape::Sphere, O.Location + FVector(0.f, 0.f, 80.f), 60.f, 600.f, 0.f, FLinearColor(1.f, 0.5f, 0.15f), 0.7f, 900.f);
					UCBAudio::Play(this, TEXT("support/explosion"), O.Location, 1.2f);
					for (TActorIterator<ACBZombie> It(GetWorld()); It; ++It)
					{
						if (FVector::Dist(It->GetActorLocation(), O.Location) < 600.f) UGameplayStatics::ApplyDamage(*It, 99999.f, nullptr, nullptr, UDamageType::StaticClass());
					}
					Announce(TEXT("YUVA YOK ED\u0130LD\u0130"), 2.5f);
					ClearObjective(O);
					--Left;
				}
				continue;
			}
			O.Timer -= Dt;
			if (O.Timer <= 0.f)
			{
				O.Timer = 11.f;
				for (int32 i = 0; i < 2; ++i) TrySpawnZombie(CBData::RollZombieKind(Wave, false), &O.Location);
			}
			if (AnyPlayerWithin(O.Location, O.Radius + 120.f)) O.Progress += Dt;
			else O.Progress = 0.f;
			if (O.Progress >= O.Need)
			{
				O.bDone = true;
				O.Timer = 3.f;
				Announce(TEXT("PATLAYICI KURULDU  //  UZAKLA\u015E"), 2.5f);
				UCBAudio::Play(this, TEXT("support/whistle"), O.Location, 0.8f, 1.5f);
			}
			if (O.Progress > 0.f) ObjectiveBar = O.Progress / O.Need;
		}
		ObjectiveText = FString::Printf(TEXT("YUVA AVI  %d / 5"), 5 - Left);
		ObjectiveSub = TEXT("yuvaya patlay\u0131c\u0131 kur (yan\u0131nda 6 sn dur)");
		if (Left == 0) Win(TEXT("T\u00DCM YUVALAR YOK ED\u0130LD\u0130"));
		break;
	}

	case ECBMode::Delivery:
	{
		FCBObjective* Cur = Objectives.Num() > 0 && Objectives.Last().bActive ? &Objectives.Last() : nullptr;
		if (!Cur && Stage < StageCount)
		{
			FVector P;
			if (!bCarrying)
			{
				FindObjectivePoint(P, 2000.f, 5500.f);
				Cur = &AddObjective(CBObj::Pickup, P, 220.f, TEXT("Paket"), ColPick);
				Cur->Prop = CBDressObjective(SpawnProp(P, FVector(60.f, 60.f, 45.f), FLinearColor(0.45f, 0.32f, 0.15f), false), TEXT("cardboard_box_01"), P, 60.f);
			}
			else
			{
				const FVector From = GetAnyLivingPlayer() ? GetAnyLivingPlayer()->GetActorLocation() : HomeLocation;
				FindObjectivePoint(P, 3000.f, 6500.f, &From);
				Cur = &AddObjective(CBObj::Drop, P, 400.f, TEXT("Teslim noktas\u0131"), ColHold);
			}
		}
		if (Cur && AnyPlayerWithin(Cur->Location, Cur->Radius))
		{
			ClearObjective(*Cur);
			UCBAudio::Play2D(this, TEXT("ui/gem"), 0.8f);
			if (bCarrying) { ++Stage; Announce(FString::Printf(TEXT("TESL\u0130M ED\u0130LD\u0130  %d / 4"), Stage), 2.5f); }
			bCarrying = !bCarrying;
		}
		ObjectiveText = FString::Printf(TEXT("KURYE  %d / 4"), Stage);
		ObjectiveSub = bCarrying ? FString(TEXT("paketi teslim noktas\u0131na g\u00F6t\u00FCr")) : FString(TEXT("paketi al"));
		ObjectiveBar = Stage / 4.f;
		if (Stage >= StageCount) Win(TEXT("T\u00DCM PAKETLER TESL\u0130M ED\u0130LD\u0130"));
		Objectives.RemoveAll([](const FCBObjective& O) { return !O.bActive; });
		break;
	}

	default:
		break;
	}

	if (ObjectiveText.IsEmpty()) ObjectiveText = CBData::Upper(ModeDef.Name);
}

void ACBGameMode::ApplyDarkness(float Dt)
{
	// Atmosphere owns sun/sky when present (reads Darkness as NightBias).
	if (Atmosphere)
	{
		Atmosphere->NightBias = Darkness;
		DarkApplied = Darkness;
		return;
	}
	if (FMath::Abs(DarkApplied - Darkness) < 0.01f) return;
	DarkApplied = Darkness;
	for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
	{
		if (UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(It->GetLightComponent()))
		{
			if (L->Mobility != EComponentMobility::Movable) L->SetMobility(EComponentMobility::Movable);
			float& B = DarkBase.FindOrAdd(L, L->Intensity);
			L->SetIntensity(B * (1.f - Darkness));
		}
	}
	for (TActorIterator<ASkyLight> It(GetWorld()); It; ++It)
	{
		if (USkyLightComponent* S = It->GetLightComponent())
		{
			if (S->Mobility != EComponentMobility::Movable) S->SetMobility(EComponentMobility::Movable);
			float& B = DarkBase.FindOrAdd(S, S->Intensity);
			S->SetIntensity(B * (1.f - Darkness * 0.95f));
		}
	}
}
