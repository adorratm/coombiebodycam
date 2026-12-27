#include "CBZombie.h"

#include "CBCharacter.h"
#include "CBDoor.h"
#include "CBGameMode.h"
#include "CBAudio.h"
#include "CBFx.h"
#include "CBVfx.h"

#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Animation/AnimSequenceBase.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "Animation/Skeleton.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "DrawDebugHelpers.h"

static TAutoConsoleVariable<int32> CVarZombieFeetDebug(TEXT("cb.zombie.FeetDebug"), 0, TEXT("draw zombie feet / floor and log the grounding offset"));

// A23.4 phase 2: per-kind body. DefaultGame.ini [/Script/coombiebodycam.CBZombie] +KindMeshes=Leaper=/Game/...
// (enum name = path). Kinds without a row keep the random common bodies. Read once.
static const TMap<FString, FSoftObjectPath>& CBKindMeshTable()
{
	static TMap<FString, FSoftObjectPath> Table;
	static bool bRead = false;
	if (!bRead && GConfig)
	{
		bRead = true;
		TArray<FString> Rows;
		GConfig->GetArray(TEXT("/Script/coombiebodycam.CBZombie"), TEXT("KindMeshes"), Rows, GGameIni);
		for (const FString& Row : Rows)
		{
			FString Name, Path;
			if (Row.Split(TEXT("="), &Name, &Path)) Table.Add(Name.TrimStartAndEnd(), FSoftObjectPath(Path.TrimStartAndEnd()));
		}
	}
	return Table;
}

static USkeletalMesh* CBLoadKindMesh(ECBZombieKind InKind)
{
	const FString Name = StaticEnum<ECBZombieKind>()->GetNameStringByValue(static_cast<int64>(InKind));
	const FSoftObjectPath* P = CBKindMeshTable().Find(Name);
	return P ? Cast<USkeletalMesh>(P->TryLoad()) : nullptr;
}

/** A30: bodies of our own generator (SourceArt/ZombieGen): real heights, ground at zero, clothes that can be recoloured. */
static bool CBIsOwnBody(const USkeletalMesh* M) { return M && M->GetPathName().Contains(TEXT("/Zombies/Zed/")); }

/** A30: loads every zombie body in the background when a run starts; the first zombie of a kind used to stop the game for a moment. */
void CBPreloadZombieBodies()
{
	static TSharedPtr<FStreamableHandle> Hold;
	if (Hold.IsValid()) return;
	TArray<FSoftObjectPath> Paths;
	const ACBZombie* Def = GetDefault<ACBZombie>();
	for (const TSoftObjectPtr<USkeletalMesh>& M : Def->ZombieMeshes) Paths.AddUnique(M.ToSoftObjectPath());
	if (!Def->BossMesh.IsNull()) Paths.AddUnique(Def->BossMesh.ToSoftObjectPath());
	for (const TPair<FString, FSoftObjectPath>& Row : CBKindMeshTable()) Paths.AddUnique(Row.Value);
	if (Paths.Num() > 0) Hold = UAssetManager::GetStreamableManager().RequestAsyncLoad(Paths, FStreamableDelegate(), FStreamableManager::DefaultAsyncLoadPriority);
}

/** A34: tests: cb.zombie.Put Crawler 1200 [side] = one zombie of that kind this many cm in front of the player */
static FAutoConsoleCommandWithWorldAndArgs GCBZombiePut(TEXT("cb.zombie.Put"), TEXT("cb.zombie.Put <kind> [cm in front] [cm to the right]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
{
	const APawn* Pawn = World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
	if (!Pawn || Args.Num() < 1) return;
	const int64 K = StaticEnum<ECBZombieKind>()->GetValueByNameString(Args[0]);
	if (K == INDEX_NONE) return;
	const FRotator View(0.f, Pawn->GetViewRotation().Yaw, 0.f);
	const FVector At = Pawn->GetActorLocation() + View.Vector() * (Args.Num() > 1 ? FCString::Atof(*Args[1]) : 800.f) + FRotationMatrix(View).GetUnitAxis(EAxis::Y) * (Args.Num() > 2 ? FCString::Atof(*Args[2]) : 0.f) + FVector(0.f, 0.f, 20.f);
	const FTransform Xf(FRotator(0.f, View.Yaw + 180.f, 0.f), At);
	ACBZombie* Z = World->SpawnActorDeferred<ACBZombie>(ACBZombie::StaticClass(), Xf, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Z) return;
	Z->InitZombieScaled(static_cast<ECBZombieKind>(K), 3, 1.f, 0.f, 1.f);
	Z->bMinion = true;
	UGameplayStatics::FinishSpawningActor(Z, Xf);
}));

#if WITH_EDITOR
/** A32: "The Skeleton is missing bones that SkeletalMesh needs": writes the missing bones into the skeleton asset (save it afterwards) */
static FAutoConsoleCommand GCBMergeBones(TEXT("cb.fix.Bones"), TEXT("cb.fix.Bones /Game/path/Mesh.Mesh ..."), FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
{
	for (const FString& Path : Args)
	{
		USkeletalMesh* M = LoadObject<USkeletalMesh>(nullptr, *Path);
		USkeleton* Sk = M ? M->GetSkeleton() : nullptr;
		bool bOk = Sk && Sk->MergeAllBonesToBoneTree(M);
		if (Sk && !bOk)
		{
			// another bone order: a skeleton of its own that may play the clips of the old one
			const FString Name = M->GetName() + TEXT("_OwnSkeleton");
			UPackage* Pack = CreatePackage(*(FPackageName::GetLongPackagePath(M->GetOutermost()->GetName()) / Name));
			USkeleton* Own = FindObject<USkeleton>(Pack, *Name);
			if (!Own) Own = NewObject<USkeleton>(Pack, *Name, RF_Public | RF_Standalone);
			bOk = Own->MergeAllBonesToBoneTree(M);
			if (bOk)
			{
				Own->AddCompatibleSkeleton(Sk);
				M->SetSkeleton(Own);
				M->MarkPackageDirty();
				Own->MarkPackageDirty();
				Sk = Own;
			}
		}
		if (bOk) Sk->MarkPackageDirty();
		UE_LOG(LogTemp, Log, TEXT("COOMBIE: bones of %s -> %s: %s"), *Path, *GetNameSafe(Sk), bOk ? TEXT("ok") : TEXT("FAILED"));
	}
}));
#endif

/** the crowd: every body once, in random order, before one comes back */
static int32 CBNextCrowdBody(int32 Num)
{
	static TArray<int32> Bag;
	if (Bag.Num() == 0 || Bag.Last() >= Num)
	{
		Bag.Reset();
		for (int32 i = 0; i < Num; ++i) Bag.Add(i);
		for (int32 i = Num - 1; i > 0; --i) Bag.Swap(i, FMath::RandRange(0, i));
	}
	return Bag.Pop();
}

#if WITH_EDITOR
// The Mixamo clips are authored on one body and played on four zombie meshes (compatible skeletons).
// With the default "Animation" translation mode every bone takes the clip's absolute offsets, so meshes
// with shorter legs than the clip's body walk knee-deep in the ground. Standard fix: hips scaled by the
// ref-pose ratio, every other bone keeps its own skeleton length.
static FAutoConsoleCommand GZombieFixRetarget(TEXT("cb.zombie.FixRetarget"),
	TEXT("Set bone translation retargeting on every zombie skeleton (Hips = AnimationScaled, rest = Skeleton); save afterwards."),
	FConsoleCommandDelegate::CreateLambda([]()
	{
		const ACBZombie* Def = GetDefault<ACBZombie>();
		TArray<TSoftObjectPtr<USkeletalMesh>> All = Def->ZombieMeshes;
		All.Add(Def->BossMesh);
		for (const TPair<FString, FSoftObjectPath>& KM : CBKindMeshTable()) All.Add(TSoftObjectPtr<USkeletalMesh>(KM.Value));
		TSet<USkeleton*> Done;
		for (const TSoftObjectPtr<USkeletalMesh>& P : All)
		{
			USkeletalMesh* M = P.LoadSynchronous();
			USkeleton* Sk = M ? M->GetSkeleton() : nullptr;
			if (!Sk || Done.Contains(Sk)) continue;
			Done.Add(Sk);
			Sk->Modify();
			const FReferenceSkeleton& Ref = Sk->GetReferenceSkeleton();
			for (int32 i = 0; i < Ref.GetNum(); ++i)
			{
				const bool bHips = Ref.GetBoneName(i) == FName(TEXT("Hips")) || i == 0;
				Sk->SetBoneTranslationRetargetingMode(i, bHips ? EBoneTranslationRetargetingMode::AnimationScaled : EBoneTranslationRetargetingMode::Skeleton, false);
			}
			Sk->MarkPackageDirty();
			UE_LOG(LogTemp, Log, TEXT("COOMBIE: retarget modes set on %s (%d bones)"), *Sk->GetPathName(), Ref.GetNum());
		}
	}));
#endif

// A23.4: live Koruyucu (guardian) zombies - their aura cuts damage to the zombies around them
static TArray<TWeakObjectPtr<ACBZombie>> GGuardians;

static TAutoConsoleVariable<float> CVarZombieHeight(TEXT("cb.zombie.Height"), 170.f, TEXT("standing height every zombie mesh is fitted to (before the kind scale)"));

ACBZombie::ACBZombie()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.f;

	GetCapsuleComponent()->InitCapsuleSize(34.f, 88.f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	// Standard Fab/Mixamo-style skeletal mesh orientation
	GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -88.f));
	GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));

	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 420.f, 0.f);
	Move->bUseRVOAvoidance = true;
	Move->AvoidanceConsiderationRadius = 180.f;
	Move->MaxAcceleration = 900.f;
	Move->BrakingDecelerationWalking = 900.f;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	auto MakePart = [this](const TCHAR* Name)
	{
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(GetCapsuleComponent());
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetGenerateOverlapEvents(false);
		return C;
	};

	PlaceholderBody = MakePart(TEXT("PlaceholderBody"));
	PlaceholderHead = MakePart(TEXT("PlaceholderHead"));
	PlaceholderArmL = MakePart(TEXT("PlaceholderArmL"));
	PlaceholderArmR = MakePart(TEXT("PlaceholderArmR"));

	if (CylMesh.Succeeded())
	{
		PlaceholderBody->SetStaticMesh(CylMesh.Object);
		PlaceholderBody->SetRelativeScale3D(FVector(0.46f, 0.36f, 1.5f));
		PlaceholderBody->SetRelativeLocation(FVector(0.f, 0.f, -12.f));
		PlaceholderBody->SetRelativeRotation(FRotator(6.f, 0.f, 0.f)); // hunched forward

		for (UStaticMeshComponent* Arm : { PlaceholderArmL.Get(), PlaceholderArmR.Get() })
		{
			Arm->SetStaticMesh(CylMesh.Object);
			Arm->SetRelativeScale3D(FVector(0.1f, 0.1f, 0.62f));
			Arm->SetRelativeRotation(FRotator(-78.f, 0.f, 0.f));
		}
		PlaceholderArmL->SetRelativeLocation(FVector(30.f, -22.f, 42.f));
		PlaceholderArmR->SetRelativeLocation(FVector(30.f, 22.f, 38.f));
	}
	if (SphereMesh.Succeeded())
	{
		PlaceholderHead->SetStaticMesh(SphereMesh.Object);
		PlaceholderHead->SetRelativeScale3D(FVector(0.27f));
		PlaceholderHead->SetRelativeLocation(FVector(10.f, 0.f, 72.f));
	}
}

void ACBZombie::BeginPlay()
{
	Super::BeginPlay();
	if (!bInitialized)
	{
		InitZombie(Kind, Wave); // placed in level by hand
	}
	// A28: doors in the scanned building are 2.1 m: the giants (up to 3.3 m) stood jammed in every opening
	if (CBData::IsIndoor(GetWorld()) && Stats.Scale > 1.f) Stats.Scale = 1.f + (Stats.Scale - 1.f) * 0.17f;
	SetActorScale3D(FVector(Stats.Scale)); // after FinishSpawning so the spawn transform can't reset it
	ApplyConfiguredMesh();
	SetupCollisionForMesh();
	if (Kind == ECBZombieKind::Guardian) GGuardians.AddUnique(this);
	// A23.4: a Larva never comes alone - the spawned one brings two more (minions: no xp, don't count)
	if (Kind == ECBZombieKind::Larva && !bMinion)
	{
		if (ACBGameMode* GM = GetWorld()->GetAuthGameMode<ACBGameMode>()) GM->SpawnKindMinions(ECBZombieKind::Larva, GetActorLocation(), 2, Wave, 1.f);
	}
}

void ACBZombie::ApplyConfiguredMesh()
{
	if (!HasRealMesh())
	{
		if (USkeletalMesh* KindBody = CBLoadKindMesh(Kind)) GetMesh()->SetSkeletalMeshAsset(KindBody);
	}
	if (!HasRealMesh() && Kind == ECBZombieKind::Boss && !BossMesh.IsNull())
	{
		if (USkeletalMesh* ZMesh = BossMesh.LoadSynchronous())
		{
			GetMesh()->SetSkeletalMeshAsset(ZMesh);
		}
	}
	for (int32 Pull = 0; Pull < 12 && !HasRealMesh() && ZombieMeshes.Num() > 0; ++Pull) // a body that is not imported yet: take the next
	{
		const TSoftObjectPtr<USkeletalMesh>& Pick = ZombieMeshes[CBNextCrowdBody(ZombieMeshes.Num())];
		if (USkeletalMesh* ZMesh = Pick.LoadSynchronous())
		{
			GetMesh()->SetSkeletalMeshAsset(ZMesh);
		}
	}
	if (!HasRealMesh()) return;

	// The zombie packs were authored at different sizes / pivots: some stood a head taller than the
	// operators, some had their feet below the pivot and waded through the ground. Fit every mesh to the
	// same standing height with its soles on the bottom of the capsule.
	if (USkeletalMesh* SM = GetMesh()->GetSkeletalMeshAsset())
	{
		const FBoxSphereBounds B = SM->GetImportedBounds();
		const float H = B.BoxExtent.Z * 2.f;
		if (H > 40.f && H < 600.f)
		{
			const float FitHeight = CVarZombieHeight.GetValueOnGameThread();
			const bool bOwn = CBIsOwnBody(SM); // a legless or a giant body must not be stretched to the common height
			const float Top = B.Origin.Z + B.BoxExtent.Z;
			const bool bNatural = bOwn && Stats.Scale <= 1.13f; // the crowd keeps its own heights (up to ~1.95 m); the giants are sized by their kind
			const float K = bNatural ? FMath::Min(FitHeight / 180.f, 195.f / FMath::Max(Top, 60.f)) : FMath::Clamp(FitHeight / (bOwn ? Top : H), 0.4f, 2.5f);
			GetMesh()->SetRelativeScale3D(FVector(K));
			const float MinZ = bOwn ? 0.f : B.Origin.Z - B.BoxExtent.Z;
			MeshBaseZ = -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() - MinZ * K;
			GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, MeshBaseZ));
		}
	}

	LoadedIdle = AnimIdle.LoadSynchronous();
	LoadedWalk = AnimWalk.LoadSynchronous();
	LoadedRun = AnimRun.LoadSynchronous();
	LoadedAttack = AnimAttack.LoadSynchronous();
	LoadedScream = AnimScream.LoadSynchronous();
	LoadedHit = AnimHit.LoadSynchronous();
	LoadedDeath = AnimDeath.LoadSynchronous();
	if ((Kind == ECBZombieKind::Crawler || Kind == ECBZombieKind::Larva) && CBIsOwnBody(GetMesh()->GetSkeletalMeshAsset()))
	{
		// A30: no legs, so everything it does happens on the ground
		static const FSoftObjectPath CrawlPath(TEXT("/Game/CB/Zombies/Animations/Set/A_Zombie_Crawl.A_Zombie_Crawl"));
		if (UAnimSequenceBase* Crawl = Cast<UAnimSequenceBase>(CrawlPath.TryLoad()))
		{
			LoadedIdle = LoadedWalk = LoadedRun = Crawl;
			LoadedAttack = LoadedScream = LoadedHit = nullptr;
		}
	}
	// A30: clothes and skin differ a little on every one (custom primitive data 0-3, see M_Zed: zero = as painted)
	{
		static const FLinearColor Dyes[] = { FLinearColor(0.f, 0.f, 0.f), FLinearColor(-.35f, -.35f, -.32f), FLinearColor(.12f, -.18f, -.28f), FLinearColor(-.25f, -.08f, -.22f),
			FLinearColor(-.28f, -.18f, .02f), FLinearColor(.10f, .05f, -.15f), FLinearColor(.18f, .16f, .10f), FLinearColor(-.05f, -.25f, -.12f) };
		const FLinearColor D = Dyes[FMath::RandRange(0, UE_ARRAY_COUNT(Dyes) - 1)];
		GetMesh()->SetCustomPrimitiveDataVector4(0, FVector4(D.R, D.G, D.B, FMath::FRandRange(-.18f, .12f)));
	}

	// If a Blueprint child supplies an AnimBP we leave it alone; otherwise drive clips directly.
	if (!GetMesh()->GetAnimClass())
	{
		GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		PlayAnim(LoadedIdle, true);
	}
}

void ACBZombie::PlayAnim(UAnimSequenceBase* Anim, bool bLoop, float Rate)
{
	if (!Anim || GetMesh()->GetAnimClass()) return;
	if (Anim != CurrentAnim)
	{
		CurrentAnim = Anim;
		GetMesh()->PlayAnimation(Anim, bLoop);
	}
	GetMesh()->SetPlayRate(Rate);
}

void ACBZombie::UpdateAnimation()
{
	if (!HasRealMesh() || State == ECBZombieState::Dead) return;
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now < OneShotEndTime) return; // let attack / scream / hit finish

	const float Speed = GetVelocity().Size2D();
	const bool bRunner = Kind == ECBZombieKind::Runner || Stats.MoveSpeed > 330.f;
	if (LoadedIdle && LoadedIdle == LoadedWalk)
	{
		PlayAnim(LoadedWalk, true, Speed < 20.f ? 0.25f : FMath::Clamp(Speed / 110.f, 0.7f, 3.4f)); // crawling
	}
	else if (Speed < 20.f)
	{
		PlayAnim(LoadedIdle, true);
	}
	else if (bRunner && LoadedRun)
	{
		PlayAnim(LoadedRun, true, FMath::Clamp(Speed / RunAnimSpeed, 0.6f, 1.6f));
	}
	else
	{
		PlayAnim(LoadedWalk ? LoadedWalk.Get() : LoadedRun.Get(), true, FMath::Clamp(Speed / WalkAnimSpeed, 0.6f, 2.2f));
	}
}

bool ACBZombie::HasRealMesh() const
{
	return GetMesh() && GetMesh()->GetSkeletalMeshAsset() != nullptr;
}

void ACBZombie::SetupCollisionForMesh()
{
	const bool bReal = HasRealMesh();
	PlaceholderBody->SetVisibility(!bReal);
	PlaceholderHead->SetVisibility(!bReal);
	PlaceholderArmL->SetVisibility(!bReal);
	PlaceholderArmR->SetVisibility(!bReal);

	if (bReal)
	{
		// Bullets hit the physics asset bodies -> per-bone headshots.
		GetMesh()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		GetMesh()->SetCollisionResponseToAllChannels(ECR_Ignore);
		GetMesh()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	}
	else
	{
		// tint placeholders per zombie type
		if (UMaterialInterface* BaseMat = PlaceholderBody->GetMaterial(0))
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMat, this);
			MID->SetVectorParameterValue(TEXT("Color"), Stats.Tint);
			PlaceholderBody->SetMaterial(0, MID);
			PlaceholderArmL->SetMaterial(0, MID);
			PlaceholderArmR->SetMaterial(0, MID);
			UMaterialInstanceDynamic* HeadMID = UMaterialInstanceDynamic::Create(BaseMat, this);
			HeadMID->SetVectorParameterValue(TEXT("Color"), Stats.Tint * 1.3f);
			PlaceholderHead->SetMaterial(0, HeadMID);
		}
	}
}

void ACBZombie::InitZombie(ECBZombieKind InKind, int32 InWave)
{
	Kind = InKind;
	Wave = FMath::Max(1, InWave);
	Stats = CBData::GetZombieStats(Kind);
	Stats.Health *= CBData::HealthScale(Wave);
	Stats.Damage *= CBData::DamageScale(Wave);
	Stats.MoveSpeed *= CBData::SpeedScale(Wave) * FMath::FRandRange(0.9f, 1.1f);
	Health = Stats.Health;

	GetCharacterMovement()->MaxWalkSpeed = Stats.MoveSpeed;

	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	NextSpecialTime = Now + Stats.SpecialCooldown * FMath::FRandRange(0.4f, 1.f);
	NextGrowlTime = Now + FMath::FRandRange(2.f, 6.f);
	bInitialized = true;
}

void ACBZombie::ApplySpeedBuff(float Mult, float Duration)
{
	if (State == ECBZombieState::Dead) return;
	const float Now = GetWorld()->GetTimeSeconds();
	SpeedBuffMult = FMath::Max(Now < SpeedBuffEnd ? SpeedBuffMult : 1.f, Mult);
	SpeedBuffEnd = FMath::Max(SpeedBuffEnd, Now + Duration);
}

void ACBZombie::HealBy(float Amount)
{
	if (State == ECBZombieState::Dead || Amount <= 0.f) return;
	Health = FMath::Min(Stats.Health, Health + Amount);
}

void ACBZombie::InitZombieScaled(ECBZombieKind InKind, int32 InWave, float HpMul, float DmgMul, float SpeedMul)
{
	Kind = InKind;
	Wave = FMath::Max(1, InWave);
	Stats = CBData::GetZombieStats(Kind);
	Stats.Health *= HpMul;
	Stats.Damage *= DmgMul;
	Stats.MoveSpeed *= SpeedMul * FMath::FRandRange(0.92f, 1.08f);
	Health = Stats.Health;
	GetCharacterMovement()->MaxWalkSpeed = Stats.MoveSpeed;
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	NextSpecialTime = Now + Stats.SpecialCooldown * FMath::FRandRange(0.4f, 1.f);
	NextGrowlTime = Now + FMath::FRandRange(2.f, 6.f);
	bInitialized = true;
}

FString ACBZombie::SfxPrefix() const
{
	switch (Kind)
	{
	case ECBZombieKind::Acid: case ECBZombieKind::Bloater: case ECBZombieKind::Hive:
	case ECBZombieKind::Toxtrail: case ECBZombieKind::Sticky: case ECBZombieKind::Radioactive: case ECBZombieKind::Splitter: return TEXT("zombie/acid_");
	case ECBZombieKind::Boss: case ECBZombieKind::Tank: case ECBZombieKind::Riot:
	case ECBZombieKind::Giant: case ECBZombieKind::Charger: case ECBZombieKind::Alpha: case ECBZombieKind::Armored: return TEXT("zombie/boss_");
	default: return TEXT("zombie/grunt_");
	}
}

/** A28: feet you can hear coming: bare soles, now and then one that drags; the big ones are heavy. One step per stride. */
static void CBZombieFeet(ACBZombie* Z, float Scale, bool bHeavy, float Dt)
{
	if (!Z->GetCharacterMovement()->IsMovingOnGround()) return;
	const float Speed = Z->GetVelocity().Size2D();
	const APawn* Listener = UGameplayStatics::GetPlayerPawn(Z, 0);
	if (Speed < 25.f || !Listener || FVector::DistSquared(Listener->GetActorLocation(), Z->GetActorLocation()) > FMath::Square(2200.f)) return;
	struct FGait { float Walked = 0.f; int32 Step = 0; };
	static TMap<TWeakObjectPtr<ACBZombie>, FGait> Gaits;
	if (Gaits.Num() > 256) for (auto It = Gaits.CreateIterator(); It; ++It) if (!It->Key.IsValid()) It.RemoveCurrent();
	FGait& G = Gaits.FindOrAdd(Z);
	G.Walked += Speed * Dt;
	const float Stride = FMath::Clamp(45.f + Speed * 0.28f, 55.f, 165.f) * Scale;
	if (G.Walked < Stride) return;
	G.Walked = 0.f;
	++G.Step;
	const bool bLimps = Z->GetUniqueID() % 3 == 0; // a third of them pull one foot
	const TCHAR* What = bHeavy ? TEXT("heavy") : ((bLimps && (G.Step & 1) && Speed < 260.f) ? TEXT("drag") : TEXT("foot"));
	const float Volume = (bHeavy ? 0.9f : 0.55f) * FMath::GetMappedRangeValueClamped(FVector2D(60.f, 450.f), FVector2D(0.7f, 1.f), Speed);
	UCBAudio::Play(Z, FString::Printf(TEXT("zombie/%s_%d"), What, FMath::RandRange(1, 8)), Z->GetActorLocation() - FVector(0.f, 0.f, 45.f * Scale), Volume, 1.f);
}

void ACBZombie::PlaySfx(const TCHAR* What, float Volume)
{
	// A28: every body keeps its own voice (0.86-1.14); recordings are already low, so size bends it less than before
	const float Voice = 0.86f + 0.28f * FMath::Frac(GetUniqueID() * 0.61803f);
	const float Pitch = FMath::Clamp(1.f / FMath::Pow(FMath::Max(0.6f, Stats.Scale), 0.35f), 0.75f, 1.2f) * Voice;
	const FString Name(What);
	FString Sound = SfxPrefix() + Name;
	if (Kind == ECBZombieKind::Screamer && (Name == TEXT("attack") || Name == TEXT("roar"))) Sound = TEXT("zombie/scream");
	else if (Name == TEXT("roar") || Name == TEXT("growl")) Sound = TEXT("zombie/boss_") + Name; // only the big voice has them
	UCBAudio::Play(this, UCBAudio::Variant(this, Sound, 8), GetActorLocation() + FVector(0.f, 0.f, 60.f * Stats.Scale), Volume, Pitch);
}

void ACBZombie::BloaterBurst()
{
	const FVector L = GetActorLocation();
	const float R = 380.f;
	ACBVfx::Burst(this, L, ECBVfxKind::Acid, R * 0.6f, 30);
	ACBVfx::Burst(this, L, ECBVfxKind::Blood, R * 0.4f, 14);
	ACBVfx::Ring(this, L - FVector(0.f, 0.f, 70.f), R, ECBVfxKind::Toxic);
	ACBVfx::Emitter(this, L, ECBVfxKind::Toxic, R * 0.7f, 4.f);
	ACBVfx::Flash(this, L, FLinearColor(0.5f, 1.f, 0.2f), 1500.f, R * 3.f, 0.4f);
	UCBAudio::Play(this, TEXT("support/explosion"), L, 0.6f, 1.4f);
	for (TActorIterator<ACBCharacter> It(GetWorld()); It; ++It)
	{
		if (!It->IsDead() && FVector::Dist(It->GetActorLocation(), L) < R)
		{
			UGameplayStatics::ApplyDamage(*It, Stats.Damage * 2.f, GetController(), this, UDamageType::StaticClass());
			It->ApplySlow(0.6f, 2.5f);
		}
	}
}

void ACBZombie::KamikazeBurst()
{
	const FVector L = GetActorLocation();
	const float R = 340.f;
	ACBVfx::Explosion(this, L, R, FLinearColor(1.f, 0.45f, 0.15f), true, true);
	UCBAudio::Play(this, TEXT("support/explosion"), L, 1.f, 1.1f);
	for (TActorIterator<ACBCharacter> It(GetWorld()); It; ++It)
	{
		const float D = FVector::Dist(It->GetActorLocation(), L);
		if (It->IsDead() || D > R) continue;
		UGameplayStatics::ApplyDamage(*It, Stats.Damage * 4.f * (1.f - 0.5f * D / R), GetController(), this, UDamageType::StaticClass());
		It->LaunchCharacter((It->GetActorLocation() - L).GetSafeNormal2D() * 600.f + FVector(0.f, 0.f, 250.f), true, true);
		It->AddCameraShake(1.f);
	}
	for (TActorIterator<ACBZombie> It(GetWorld()); It; ++It)
	{
		if (*It != this && !It->IsDead() && FVector::Dist(It->GetActorLocation(), L) < R)
			UGameplayStatics::ApplyDamage(*It, 140.f, nullptr, this, UDamageType::StaticClass());
	}
}

void ACBZombie::GrenadeDrop()
{
	// Asker: the pin comes out as he drops - a grenade rolls off him and goes 1.3 s later
	const FVector From = GetActorLocation();
	FVector Land = From + FVector(FMath::FRandRange(-90.f, 90.f), FMath::FRandRange(-90.f, 90.f), 0.f);
	FHitResult G;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CBGrenade), false, this);
	if (GetWorld()->LineTraceSingleByChannel(G, Land + FVector(0.f, 0.f, 50.f), Land - FVector(0.f, 0.f, 400.f), ECC_Visibility, Q)) Land = G.ImpactPoint;
	UCBAudio::Play(this, TEXT("weapons/empty"), From, 0.8f, 2.6f);
	TWeakObjectPtr<UWorld> W(GetWorld());
	const float Dmg = Stats.Damage * 3.f;
	ACBVfx::Projectile(this, From, Land, 1.3f, 40.f, ECBProjKind::Grenade, [W, Land, Dmg]()
	{
		UWorld* World = W.Get();
		if (!World) return;
		const float R = 300.f;
		ACBVfx::Explosion(World, Land, R, FLinearColor(1.f, 0.5f, 0.2f), true, true);
		UCBAudio::Play(World, TEXT("support/explosion"), Land, 0.9f, 1.15f);
		for (TActorIterator<ACBCharacter> It(World); It; ++It)
		{
			const float D = FVector::Dist(It->GetActorLocation(), Land);
			if (It->IsDead() || D > R) continue;
			UGameplayStatics::ApplyDamage(*It, Dmg * (1.f - 0.5f * D / R), nullptr, nullptr, UDamageType::StaticClass());
			It->AddCameraShake(0.8f);
		}
		for (TActorIterator<ACBZombie> It(World); It; ++It)
		{
			if (!It->IsDead() && FVector::Dist(It->GetActorLocation(), Land) < R)
				UGameplayStatics::ApplyDamage(*It, 150.f, nullptr, nullptr, UDamageType::StaticClass());
		}
	});
}

void ACBZombie::Emerge()
{
	// Kazıcı surfaces right next to its target
	GetMesh()->SetVisibility(true, true);
	if (!Target || Target->IsDead()) return;
	FVector P = Target->GetActorLocation() + FMath::VRand().GetSafeNormal2D() * FMath::FRandRange(170.f, 250.f);
	FHitResult G;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CBEmerge), false, this);
	Q.AddIgnoredActor(Target);
	if (GetWorld()->LineTraceSingleByChannel(G, P + FVector(0.f, 0.f, 300.f), P - FVector(0.f, 0.f, 600.f), ECC_Visibility, Q))
		P = G.ImpactPoint + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.f);
	SetActorLocation(P, false, nullptr, ETeleportType::TeleportPhysics);
	SetActorRotation((Target->GetActorLocation() - P).GetSafeNormal2D().Rotation());
	ACBVfx::Burst(this, P, ECBVfxKind::Dust, 160.f, 18);
	ACBVfx::Ring(this, P - FVector(0.f, 0.f, 80.f), 260.f, ECBVfxKind::Dust);
	UCBAudio::Play(this, TEXT("support/explosion"), P, 0.45f, 0.6f);
	PlaySfx(TEXT("attack"), 1.f);
	if (FVector::Dist2D(Target->GetActorLocation(), P) < 190.f)
	{
		UGameplayStatics::ApplyDamage(Target, Stats.Damage * 1.2f, GetController(), this, UDamageType::StaticClass());
		Target->LaunchCharacter(FVector(0.f, 0.f, 320.f), false, true);
		Target->AddCameraShake(0.8f);
	}
}

void ACBZombie::OnDeathKind()
{
	const FVector L = GetActorLocation();
	switch (Kind)
	{
	case ECBZombieKind::Kamikaze: KamikazeBurst(); break;
	case ECBZombieKind::Soldier: GrenadeDrop(); break;
	case ECBZombieKind::Splitter:
		ACBVfx::Burst(this, L, ECBVfxKind::Blood, 120.f, 16);
		if (!bMinion)
		{
			if (ACBGameMode* GM = GetWorld()->GetAuthGameMode<ACBGameMode>()) GM->SpawnKindMinions(ECBZombieKind::Larva, L, 2, Wave, 1.4f);
		}
		break;
	case ECBZombieKind::Toxtrail: ACBVfx::Emitter(this, L - FVector(0.f, 0.f, 70.f), ECBVfxKind::Toxic, 180.f, 6.f); break;
	case ECBZombieKind::Radioactive:
		ACBVfx::Emitter(this, L - FVector(0.f, 0.f, 70.f), ECBVfxKind::Toxic, 220.f, 7.f);
		ACBVfx::Flash(this, L, FLinearColor(0.4f, 1.f, 0.2f), 2500.f, 900.f, 0.6f);
		break;
	case ECBZombieKind::Burrower: GetMesh()->SetVisibility(true, true); bBurrowed = false; break;
	case ECBZombieKind::Guardian: GGuardians.Remove(this); break;
	default: break;
	}
	bCharging = false;
	Puddles.Reset();
}

void ACBZombie::TickKind(float Now, float Dt, float Dist)
{
	switch (Kind)
	{
	case ECBZombieKind::Stalker:
	{
		// cloaked until close; uncloaks to strike
		const bool bWant = Dist > 450.f && Now >= CloakUntil;
		if (bWant != bCloaked)
		{
			bCloaked = bWant;
			GetMesh()->SetVisibility(!bCloaked, true);
			GetMesh()->SetRenderCustomDepth(bCloaked);
			if (!bCloaked) PlaySfx(TEXT("attack"), 0.8f);
		}
		if (bCloaked) GetMesh()->SetVisibility(FMath::Fmod(Now * 7.f, 1.f) < 0.12f, true); // shimmer
		break;
	}
	case ECBZombieKind::Burner:
		if (Now >= NextTrailFire && GetVelocity().Size2D() > 50.f)
		{
			NextTrailFire = Now + 0.45f;
			const FVector L = GetActorLocation() - FVector(0.f, 0.f, 85.f * Stats.Scale);
			ACBVfx::Emitter(this, L, ECBVfxKind::Fire, 45.f, 2.5f);
			for (TActorIterator<ACBCharacter> It(GetWorld()); It; ++It)
			{
				if (!It->IsDead() && FVector::Dist2D(It->GetActorLocation(), L) < 90.f)
					UGameplayStatics::ApplyDamage(*It, Stats.Damage * 0.35f, GetController(), this, UDamageType::StaticClass());
			}
		}
		break;
	case ECBZombieKind::Volt:
		if (Now >= NextShock && Dist < 520.f && Target && HasLineOfSight(Target))
		{
			NextShock = Now + 2.2f;
			ACBVfx::Lightning(this, GetActorLocation() + FVector(0.f, 0.f, 50.f), Target->GetActorLocation(), FLinearColor(0.4f, 0.7f, 1.f), 3.f);
			UCBAudio::Play(this, TEXT("combat/hit_crit"), GetActorLocation(), 0.5f, 1.6f);
			UGameplayStatics::ApplyDamage(Target, Stats.Damage * 0.6f, GetController(), this, UDamageType::StaticClass());
			Target->ApplySlow(0.7f, 1.f);
		}
		break;
	// ---------------- A23.4 kinds ----------------
	case ECBZombieKind::Kamikaze:
		if (Dist < 750.f && Now >= NextBeep)
		{
			NextBeep = Now + FMath::GetMappedRangeValueClamped(FVector2D(150.f, 750.f), FVector2D(0.12f, 0.6f), Dist);
			UCBAudio::Play(this, TEXT("weapons/empty"), GetActorLocation(), 0.9f, 2.4f);
			ACBVfx::Flash(this, GetActorLocation() + FVector(0.f, 0.f, 60.f * Stats.Scale), FLinearColor(1.f, 0.1f, 0.05f), 400.f, 260.f, 0.08f);
		}
		if (Dist < 170.f)
		{
			UGameplayStatics::ApplyDamage(this, Health + 1.f, nullptr, nullptr, UDamageType::StaticClass());
			return;
		}
		break;
	case ECBZombieKind::Regen:
		if (Health < Stats.Health && Now - LastDamageTime > 2.5f && BurnDps <= 0.f)
		{
			Health = FMath::Min(Stats.Health, Health + Stats.Health * 0.07f * Dt);
			if (Now >= NextKindFx)
			{
				NextKindFx = Now + 1.2f;
				ACBVfx::Burst(this, GetActorLocation(), ECBVfxKind::Heal, 60.f * Stats.Scale, 5);
			}
		}
		break;
	case ECBZombieKind::Toxtrail:
	case ECBZombieKind::Sticky:
	{
		const bool bSticky = Kind == ECBZombieKind::Sticky;
		if (Now >= NextPuddle && GetVelocity().Size2D() > 40.f)
		{
			NextPuddle = Now + (bSticky ? 2.4f : 0.7f);
			const FVector Gp = GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 4.f);
			Puddles.Add(FVector4(Gp.X, Gp.Y, Gp.Z, Now + (bSticky ? 8.f : 5.f)));
			ACBVfx::Emitter(this, Gp, bSticky ? ECBVfxKind::Acid : ECBVfxKind::Toxic, bSticky ? 75.f : 60.f, bSticky ? 8.f : 5.f);
			if (bSticky) ACBVfx::Burst(this, Gp, ECBVfxKind::Acid, 60.f, 8);
		}
		Puddles.RemoveAll([Now](const FVector4& Pd) { return Pd.W < Now; });
		if (Now >= NextPuddleHit && Puddles.Num() > 0)
		{
			NextPuddleHit = Now + 0.5f;
			for (TActorIterator<ACBCharacter> It(GetWorld()); It; ++It)
			{
				if (It->IsDead()) continue;
				const FVector Pl = It->GetActorLocation();
				for (const FVector4& Pd : Puddles)
				{
					if (FVector::Dist2D(Pl, FVector(Pd.X, Pd.Y, Pd.Z)) > 85.f || FMath::Abs(Pl.Z - Pd.Z) > 200.f) continue;
					if (bSticky) It->ApplySlow(0.2f, 1.4f);
					else UGameplayStatics::ApplyDamage(*It, Stats.Damage * 0.35f, GetController(), this, UDamageType::StaticClass());
					break;
				}
			}
		}
		break;
	}
	case ECBZombieKind::Frost:
		if (Now >= NextKindFx)
		{
			NextKindFx = Now + 1.5f;
			ACBVfx::Emitter(this, GetActorLocation(), ECBVfxKind::Cryo, 50.f * Stats.Scale, 1.6f, this);
		}
		break;
	case ECBZombieKind::Guardian:
		if (Now >= NextAuraTick)
		{
			NextAuraTick = Now + 1.4f;
			int32 Links = 0;
			for (TActorIterator<ACBZombie> It(GetWorld()); It && Links < 3; ++It)
			{
				if (*It == this || It->IsDead() || FVector::Dist(It->GetActorLocation(), GetActorLocation()) > 600.f) continue;
				ACBVfx::Lightning(this, GetActorLocation() + FVector(0.f, 0.f, 60.f * Stats.Scale), It->GetActorLocation() + FVector(0.f, 0.f, 40.f), FLinearColor(0.5f, 0.75f, 1.f), 1.5f);
				++Links;
			}
		}
		break;
	case ECBZombieKind::Radioactive:
		if (Now >= NextAuraTick)
		{
			NextAuraTick = Now + 0.5f;
			ACBVfx::Flash(this, GetActorLocation() + FVector(0.f, 0.f, 50.f), FLinearColor(0.4f, 1.f, 0.15f), 450.f, 500.f, 0.35f);
			for (TActorIterator<ACBCharacter> It(GetWorld()); It; ++It)
			{
				if (!It->IsDead() && FVector::Dist(It->GetActorLocation(), GetActorLocation()) < 420.f)
					UGameplayStatics::ApplyDamage(*It, Stats.Damage * 0.25f, GetController(), this, UDamageType::StaticClass());
			}
		}
		break;
	case ECBZombieKind::Darkener:
		if (Now >= NextAuraTick)
		{
			NextAuraTick = Now + 0.25f;
			for (TActorIterator<ACBCharacter> It(GetWorld()); It; ++It)
			{
				const float D = FVector::Dist(It->GetActorLocation(), GetActorLocation());
				if (!It->IsDead() && D < 1000.f) It->ApplyDarkness(FMath::GetMappedRangeValueClamped(FVector2D(250.f, 1000.f), FVector2D(1.f, 0.3f), D), 0.5f);
			}
		}
		if (Now >= NextKindFx)
		{
			NextKindFx = Now + 1.5f;
			ACBVfx::Emitter(this, GetActorLocation(), ECBVfxKind::Smoke, 70.f * Stats.Scale, 1.6f, this);
		}
		break;
	case ECBZombieKind::Burrower:
		if (bBurrowed && Now >= BurrowEnd)
		{
			bBurrowed = false;
			Emerge();
		}
		break;
	case ECBZombieKind::Charger:
		if (bCharging)
		{
			UCharacterMovementComponent* Move = GetCharacterMovement();
			if (Now < ChargeStart)
			{
				Move->Velocity = FVector(0.f, 0.f, Move->Velocity.Z);
				SetActorRotation(ChargeDir.Rotation());
				if (!bChargeRoared) { bChargeRoared = true; PlaySfx(TEXT("roar"), 1.f); ACBVfx::Burst(this, GetActorLocation(), ECBVfxKind::Dust, 90.f, 8); }
			}
			else if (Now < ChargeEnd)
			{
				Move->Velocity.X = ChargeDir.X * 1350.f;
				Move->Velocity.Y = ChargeDir.Y * 1350.f;
				SetActorRotation(ChargeDir.Rotation());
				if (Target && !Target->IsDead() && FVector::Dist2D(Target->GetActorLocation(), GetActorLocation()) < 150.f * Stats.Scale)
				{
					bCharging = false;
					UGameplayStatics::ApplyDamage(Target, Stats.Damage * 1.6f, GetController(), this, UDamageType::StaticClass());
					Target->LaunchCharacter(ChargeDir * 950.f + FVector(0.f, 0.f, 380.f), true, true);
					Target->AddCameraShake(1.f);
					PlaySfx(TEXT("attack"), 1.f);
				}
				else if (Now > ChargeStart + 0.25f && GetVelocity().Size2D() < 300.f)
				{
					// ran into a wall: dazed
					bCharging = false;
					ACBVfx::Burst(this, GetActorLocation() + ChargeDir * 60.f, ECBVfxKind::Dust, 120.f, 14);
					UCBAudio::Play(this, TEXT("combat/hit_melee"), GetActorLocation(), 1.f, 0.5f);
					Stagger(1.6f);
				}
			}
			else bCharging = false;
		}
		break;
	case ECBZombieKind::Hooker:
		if (bHookPulling && Target)
		{
			if (Now >= HookEnd || Dist < 180.f) { bHookPulling = false; break; }
			const FVector Pull = (GetActorLocation() - Target->GetActorLocation()).GetSafeNormal2D() * 520.f;
			Target->GetCharacterMovement()->Velocity.X = Pull.X;
			Target->GetCharacterMovement()->Velocity.Y = Pull.Y;
			if (ACBFx* F = KindFx.Get()) F->Destroy();
			KindFx = ACBFx::SpawnBeam(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 40.f), Target->GetActorLocation(), 1.5f, FLinearColor(0.5f, 0.1f, 0.08f), 0.06f);
		}
		break;
	default:
		break;
	}
	if (bPouncing && (Now >= PounceEnd || GetCharacterMovement()->IsMovingOnGround()) && Now > PounceEnd - 0.5f)
	{
		bPouncing = false;
		if (Target && Dist < 160.f)
		{
			UGameplayStatics::ApplyDamage(Target, Stats.Damage * 1.4f, GetController(), this, UDamageType::StaticClass());
			Target->ApplySlow(0.5f, 1.2f);
			if (Kind == ECBZombieKind::Leaper)
			{
				// knocked flat: nearly rooted for a moment, heavy shake
				Target->ApplySlow(0.2f, 1.6f);
				Target->AddCameraShake(1.f);
			}
		}
	}
}

void ACBZombie::Stagger(float Seconds)
{
	if (State == ECBZombieState::Dead) return;
	const float Now = GetWorld()->GetTimeSeconds();
	State = ECBZombieState::Recover;
	StateEndTime = Now + Seconds;
	bPouncing = false;
	bHookPulling = false;
	if (LoadedHit)
	{
		PlayAnim(LoadedHit, false, 1.1f);
		OneShotEndTime = Now + FMath::Min(Seconds, LoadedHit->GetPlayLength());
	}
}

bool ACBZombie::IsHeadshot(const FHitResult& Hit) const
{
	if (Hit.BoneName != NAME_None)
	{
		const FString Bone = Hit.BoneName.ToString().ToLower();
		return Bone.Contains(TEXT("head")) || Bone.Contains(TEXT("neck"));
	}
	const float Top = GetActorLocation().Z + GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	return Hit.ImpactPoint.Z >= Top - 26.f * Stats.Scale;
}

void ACBZombie::ApplyStatus(ECBStatus Status, float Power, float Duration)
{
	if (State == ECBZombieState::Dead) return;
	const float Now = GetWorld()->GetTimeSeconds();
	switch (Status)
	{
	case ECBStatus::Burn:  BurnDps = FMath::Max(BurnDps, 18.f * Power); BurnEnd = FMath::Max(BurnEnd, Now + Duration); break;
	case ECBStatus::Toxin: ToxinDps = FMath::Max(ToxinDps, 14.f * Power); ToxinEnd = FMath::Max(ToxinEnd, Now + Duration); break;
	case ECBStatus::Chill: if (Kind == ECBZombieKind::Frost) break; ChillMult = FMath::Min(ChillMult, FMath::Clamp(1.f - 0.2f * Power, 0.12f, 1.f)); ChillEnd = FMath::Max(ChillEnd, Now + Duration); break;
	default: break;
	}
}

void ACBZombie::ApplyKnock(const FVector& Velocity)
{
	if (State == ECBZombieState::Dead) return;
	LaunchCharacter(Velocity / FMath::Max(1.f, Stats.Scale * Stats.Scale), true, true);
}

void ACBZombie::ApplyPull(const FVector& Velocity)
{
	if (State == ECBZombieState::Dead) return;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->Velocity.X = Velocity.X;
	Move->Velocity.Y = Velocity.Y;
}

void ACBZombie::TickStatus(float Now)
{
	if (Now >= ChillEnd) ChillMult = 1.f;
	if (Now >= BurnEnd) BurnDps = 0.f;
	if (Now >= ToxinEnd) ToxinDps = 0.f;
	float Extra = Now < SpeedBuffEnd ? SpeedBuffMult : 1.f;
	if (Kind == ECBZombieKind::Blind)
	{
		// A23.4: Kör hunts by sound - gunfire (3 s), a hit (4 s) or being close wakes it; otherwise it shuffles
		const bool bAlert = Target && (Now - Target->GetLastFireTime() < 3.f || Now - LastDamageTime < 4.f
			|| FVector::Dist(Target->GetActorLocation(), GetActorLocation()) < 550.f);
		Extra *= bAlert ? 1.45f : 0.3f;
	}
	GetCharacterMovement()->MaxWalkSpeed = Stats.MoveSpeed * ChillMult * Extra;

	if (Now >= NextDotTick && (BurnDps > 0.f || ToxinDps > 0.f))
	{
		NextDotTick = Now + 0.5f;
		UGameplayStatics::ApplyDamage(this, (BurnDps + ToxinDps) * 0.5f, nullptr, nullptr, UDamageType::StaticClass());
	}
}

bool ACBZombie::HasLineOfSight(const AActor* Other) const
{
	if (!Other) return false;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(CBZombieLOS), false, this);
	const FVector From = GetActorLocation() + FVector(0.f, 0.f, 60.f * Stats.Scale);
	const FVector To = Other->GetActorLocation() + FVector(0.f, 0.f, 50.f);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Params))
	{
		return true;
	}
	return Hit.GetActor() == Other;
}

void ACBZombie::RefreshTarget()
{
	ACBCharacter* Best = nullptr;
	float BestDist = TNumericLimits<float>::Max();
	for (TActorIterator<ACBCharacter> It(GetWorld()); It; ++It)
	{
		ACBCharacter* C = *It;
		if (!C || C->IsDead()) continue;
		const float D = FVector::DistSquared(C->GetActorLocation(), GetActorLocation());
		if (D < BestDist)
		{
			BestDist = D;
			Best = C;
		}
	}
	Target = Best;
}

void ACBZombie::GroundFeet(float Dt)
{
	// Mixamo clips were authored on a different body: their hip height does not match every zombie mesh,
	// so the run/walk cycles sank the legs into the street. Keep the lowest foot on the capsule floor.
	if (!HasRealMesh() || GetMesh()->IsSimulatingPhysics()) return;
	static const FName Feet[] = { TEXT("LeftToeBase"), TEXT("RightToeBase"), TEXT("LeftFoot"), TEXT("RightFoot") };
	float Low = TNumericLimits<float>::Max();
	for (const FName& B : Feet)
	{
		if (GetMesh()->GetBoneIndex(B) != INDEX_NONE) Low = FMath::Min(Low, GetMesh()->GetBoneLocation(B, EBoneSpaces::WorldSpace).Z);
	}
	if (Low == TNumericLimits<float>::Max()) return;
	const float Floor = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float Scale = GetActorScale3D().Z;
	// toe / ankle joints sit a few cm above the sole
	const float Err = (Floor + 4.f * Scale) - Low;
	// only lift (never push a stride's airborne foot down), relax slowly back to the fitted pose
	const float Want = FMath::Clamp(MeshGroundOffset + Err / FMath::Max(0.01f, Scale), 0.f, 60.f);
	MeshGroundOffset = Want > MeshGroundOffset ? FMath::FInterpTo(MeshGroundOffset, Want, Dt, 25.f) : FMath::FInterpTo(MeshGroundOffset, Want, Dt, 3.f);
	GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, MeshBaseZ + MeshGroundOffset));
	if (CVarZombieFeetDebug.GetValueOnGameThread() != 0)
	{
		const FVector A = GetActorLocation();
		DrawDebugLine(GetWorld(), FVector(A.X - 40.f, A.Y, Floor), FVector(A.X + 40.f, A.Y, Floor), FColor::Green, false, 0.f, 0, 2.f);
		DrawDebugSphere(GetWorld(), FVector(A.X, A.Y, Low), 6.f, 8, FColor::Red, false, 0.f);
		if (GFrameCounter % 60 == 0)
			UE_LOG(LogTemp, Log, TEXT("COOMBIE feet %s: floor=%.1f low=%.1f err=%.1f offset=%.1f base=%.1f scale=%.2f meshScale=%.2f"),
				*GetName(), Floor, Low, Err, MeshGroundOffset, MeshBaseZ, Scale, GetMesh()->GetRelativeScale3D().Z);
	}
}

void ACBZombie::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (State == ECBZombieState::Dead) return;

	// Distance LOD: far zombies tick less often \u2014 big win in horde waves.
	if (APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		const float DistSq = FVector::DistSquared(Pawn->GetActorLocation(), GetActorLocation());
		float Want = 0.f;
		if (DistSq > FMath::Square(4500.f)) Want = 0.12f;
		else if (DistSq > FMath::Square(2500.f)) Want = 0.06f;
		else if (DistSq > FMath::Square(1400.f)) Want = 0.03f;
		if (!FMath::IsNearlyEqual(PrimaryActorTick.TickInterval, Want, 0.005f))
		{
			PrimaryActorTick.TickInterval = Want;
		}
	}

	GroundFeet(DeltaSeconds);
	if (!bCloaked && !bBurrowed) CBZombieFeet(this, Stats.Scale, SfxPrefix() == TEXT("zombie/boss_"), DeltaSeconds);

	const float Now = GetWorld()->GetTimeSeconds();

	if (Now >= NextTargetRefresh || !Target || Target->IsDead())
	{
		RefreshTarget();
		NextTargetRefresh = Now + 1.f;
	}

	if (bSpitPending && Now >= SpitLandTime)
	{
		bSpitPending = false;
		if (Target && !Target->IsDead() && FVector::Dist2D(Target->GetActorLocation(), SpitTargetLocation) < 170.f)
		{
			UGameplayStatics::ApplyDamage(Target, Stats.Damage * 1.2f, GetController(), this, UDamageType::StaticClass());
		}
	}

	if (Now >= NextGrowlTime)
	{
		if (GrowlSound) UGameplayStatics::PlaySoundAtLocation(this, GrowlSound, GetActorLocation());
		else if (!bCloaked) PlaySfx(Kind == ECBZombieKind::Boss && FMath::FRand() < 0.4f ? TEXT("growl") : TEXT("idle"), 0.7f);
		NextGrowlTime = Now + FMath::FRandRange(4.f, 10.f);
	}

	if (!Target)
	{
		if (AAIController* AI = Cast<AAIController>(GetController())) AI->StopMovement();
		return;
	}

	const float Dist = FVector::Dist(Target->GetActorLocation(), GetActorLocation());
	const float Reach = Stats.AttackRange * FMath::Max(1.f, Stats.Scale * 0.8f);

	TickStatus(Now);
	if (State == ECBZombieState::Dead) return;
	TickKind(Now, DeltaSeconds, Dist);
	if (State == ECBZombieState::Dead) return; // A23.4: a kind can kill itself (Kamikaze)
	UpdateAnimation();

	switch (State)
	{
	case ECBZombieState::Chase:
		if (bCharging || bBurrowed) break; // A23.4: the charge / the dig drive movement themselves
		if (Target && Target->IsGrabbed()) break; // stand off while someone is biting
		if (Dist <= Reach)
		{
			State = ECBZombieState::Windup;
			StateEndTime = Now + Stats.AttackWindup;
			if (AAIController* AI = Cast<AAIController>(GetController())) AI->StopMovement();
			if (AttackMontage) PlayAnimMontage(AttackMontage);
			if (LoadedAttack)
			{
				PlayAnim(LoadedAttack, false, LoadedAttack->GetPlayLength() / FMath::Max(0.2f, Stats.AttackWindup + Stats.AttackRecover));
				OneShotEndTime = Now + Stats.AttackWindup + Stats.AttackRecover;
			}
			if (AttackSound) UGameplayStatics::PlaySoundAtLocation(this, AttackSound, GetActorLocation());
			else PlaySfx(TEXT("attack"), 0.9f);
			if (Kind == ECBZombieKind::Stalker) CloakUntil = Now + 2.5f;
		}
		else
		{
			TryStartSpecial(Dist);
			UpdateChase(DeltaSeconds, Dist);
		}
		break;

	case ECBZombieState::Windup:
	{
		FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
		ToTarget.Z = 0.f;
		if (!ToTarget.IsNearlyZero())
		{
			SetActorRotation(FMath::RInterpTo(GetActorRotation(), ToTarget.Rotation(), DeltaSeconds, 10.f));
		}
		if (Now >= StateEndTime)
		{
			ResolveAttack();
			State = ECBZombieState::Recover;
			StateEndTime = Now + Stats.AttackRecover;
		}
		break;
	}

	case ECBZombieState::Recover:
		if (Now >= StateEndTime) State = ECBZombieState::Chase;
		break;

	default:
		break;
	}
}

void ACBZombie::UpdateChase(float Dt, float Dist)
{
	const float Now = GetWorld()->GetTimeSeconds();
	AAIController* AI = Cast<AAIController>(GetController());

	// Stuck detection: barely moved while chasing -> drop to direct steering, side-step, try to climb.
	if (Now >= NextStuckCheck)
	{
		const float Moved = FVector::Dist2D(GetActorLocation(), StuckCheckLocation);
		if (Moved < 60.f && GetCharacterMovement()->IsMovingOnGround() && NextStuckCheck > 0.f)
		{
			if (!bDirectChase && AI) AI->StopMovement();
			bDirectChase = true;
			NextNavRetryTime = Now + 4.f;
			SideStepSign = FMath::RandBool() ? 1.f : -1.f;
			SideStepUntil = Now + 1.2f;
			const FVector Fwd = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
			TryClimb(Fwd);
		}
		StuckCheckLocation = GetActorLocation();
		NextStuckCheck = Now + 1.f;
	}

	// A15.4: Break doors blocking path to player (not just when stuck)
	if (Now >= NextDoorBashCheck && Target)
	{
		NextDoorBashCheck = Now + 0.5f; // Check twice per second
		const FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
		const float DistToTarget = ToTarget.Size();
		const FVector DirToTarget = ToTarget.GetSafeNormal2D();

		// Look for doors in a cone toward the target
		for (TActorIterator<ACBDoor> It(GetWorld()); It; ++It)
		{
			ACBDoor* Door = *It;
			if (!Door->BlocksPassage()) continue;

			const FVector ToDoor = Door->GetActorLocation() - GetActorLocation();
			const float DoorDist = ToDoor.Size2D();
			if (DoorDist > 250.f) continue; // Only nearby doors

			const FVector DirToDoor = ToDoor.GetSafeNormal2D();
			const float Dot = FVector::DotProduct(DirToTarget, DirToDoor);

			// Door is roughly in the direction of the target
			if (Dot > 0.7f && DoorDist < DistToTarget + 100.f)
			{
				UGameplayStatics::ApplyDamage(Door, Stats.Damage * 2.0f, GetController(), this, UDamageType::StaticClass());
				break; // One door bash per check
			}
		}
	}

	// Prefer the nav mesh when one exists; otherwise steer directly.
	if (AI && Now >= NextRepathTime && (!bDirectChase || Now >= NextNavRetryTime))
	{
		NextRepathTime = Now + 0.35f;
		const EPathFollowingRequestResult::Type Result = AI->MoveToActor(Target, Stats.AttackRange * 0.6f, true, true, false);
		bDirectChase = (Result == EPathFollowingRequestResult::Failed);
		if (bDirectChase) NextNavRetryTime = Now + 3.f;
	}

	if (bDirectChase)
	{
		const FVector Goal = ChooseDirectGoal();
		FVector Desired = Goal - GetActorLocation();
		Desired.Z = 0.f;
		const FVector Dir = Steer(Desired.GetSafeNormal());
		AddMovementInput(Dir, 1.f);
	}
}

bool ACBZombie::SweepClear(const FVector& From, const FVector& To, float Radius) const
{
	FCollisionObjectQueryParams Obj;
	Obj.AddObjectTypesToQuery(ECC_WorldStatic);
	Obj.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(CBZombieSweep), false, this);
	FHitResult Hit;
	return !GetWorld()->SweepSingleByObjectType(Hit, From, To, FQuat::Identity, Obj, FCollisionShape::MakeSphere(Radius), Params);
}

FVector ACBZombie::ChooseDirectGoal() const
{
	const FVector Me = GetActorLocation();
	const FVector Chest(0.f, 0.f, 30.f);
	if (SweepClear(Me + Chest, Target->GetActorLocation() + Chest))
	{
		return Target->GetActorLocation();
	}
	// follow the player's breadcrumb trail: newest point we can reach in a straight line
	const TArray<FVector>& Trail = Target->GetTrail();
	for (int32 i = Trail.Num() - 1; i >= 0; --i)
	{
		if (FVector::DistSquared2D(Trail[i], Me) < 80.f * 80.f) break;
		if (SweepClear(Me + Chest, Trail[i] + Chest))
		{
			return Trail[i];
		}
	}
	return Target->GetActorLocation();
}

FVector ACBZombie::Steer(const FVector& Desired)
{
	if (Desired.IsNearlyZero()) return Desired;
	const float Now = GetWorld()->GetTimeSeconds();
	const FVector Knee = GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 45.f);
	const float Probe = 170.f;

	if (Now < SideStepUntil)
	{
		const FVector Side = Desired.RotateAngleAxis(70.f * SideStepSign, FVector::UpVector);
		if (SweepClear(Knee, Knee + Side * Probe)) return Side;
	}
	if (SweepClear(Knee, Knee + Desired * Probe)) return Desired;

	// low obstacle straight ahead? vault / climb it
	if (TryClimb(Desired)) return Desired;

	for (const float Angle : { 35.f, 70.f, 110.f })
	{
		const FVector L = Desired.RotateAngleAxis(-Angle, FVector::UpVector);
		const FVector R = Desired.RotateAngleAxis(Angle, FVector::UpVector);
		const bool bL = SweepClear(Knee, Knee + L * Probe);
		const bool bR = SweepClear(Knee, Knee + R * Probe);
		if (bL && bR)
		{
			// keep turning the way we already chose so we don't oscillate at corners
			SideStepSign = SideStepSign >= 0.f ? 1.f : -1.f;
			return SideStepSign > 0.f ? R : L;
		}
		if (bL) { SideStepSign = -1.f; SideStepUntil = Now + 0.6f; return L; }
		if (bR) { SideStepSign = 1.f; SideStepUntil = Now + 0.6f; return R; }
	}
	return Desired.RotateAngleAxis(150.f * SideStepSign, FVector::UpVector);
}

bool ACBZombie::TryClimb(const FVector& Dir)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now < NextClimbTime || !GetCharacterMovement()->IsMovingOnGround() || Dir.IsNearlyZero()) return false;

	const float Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, Half);
	const FVector Ahead = Feet + Dir.GetSafeNormal2D() * 110.f;

	// find the top of whatever is in front (barrier, car, sandbags, container up to ~3.4 m)
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(CBZombieClimb), false, this);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Ahead + FVector(0.f, 0.f, 360.f), Ahead + FVector(0.f, 0.f, 5.f), ECC_Visibility, Params)) return false;
	if (Cast<APawn>(Hit.GetActor())) return false;
	const float TopHeight = Hit.ImpactPoint.Z - Feet.Z;
	if (TopHeight < 35.f || TopHeight > 340.f || Hit.ImpactNormal.Z < 0.6f) return false;

	// headroom above the top
	if (!SweepClear(Hit.ImpactPoint + FVector(0.f, 0.f, 40.f), Hit.ImpactPoint + FVector(0.f, 0.f, 40.f + Half * 1.6f), 25.f)) return false;

	const float Gravity = FMath::Abs(GetWorld()->GetGravityZ()) * GetCharacterMovement()->GravityScale;
	const float Up = FMath::Sqrt(2.f * Gravity * (TopHeight + 45.f));
	LaunchCharacter(Dir.GetSafeNormal2D() * 280.f + FVector(0.f, 0.f, Up), true, true);
	NextClimbTime = Now + 1.4f;
	return true;
}

void ACBZombie::TryStartSpecial(float Dist)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (Stats.SpecialCooldown <= 0.f || Now < NextSpecialTime || !Target) return;

	bool bUsed = false;
	switch (Kind)
	{
	case ECBZombieKind::Runner:
		if (Dist > 300.f && Dist < 750.f && GetCharacterMovement()->IsMovingOnGround())
		{
			const FVector Dir = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
			LaunchCharacter(Dir * 950.f + FVector(0.f, 0.f, 260.f), true, true);
			bUsed = true;
		}
		break;

	case ECBZombieKind::Acid:
		if (Dist > 450.f && Dist < 1800.f && HasLineOfSight(Target))
		{
			bSpitPending = true;
			SpitLandTime = Now + 0.4f + Dist / 1800.f; // flight time -> sidestep to dodge
			SpitTargetLocation = Target->GetActorLocation() - FVector(0.f, 0.f, 70.f);
			{
				const FVector Mouth = GetActorLocation() + GetActorForwardVector() * 30.f * Stats.Scale + FVector(0.f, 0.f, 60.f * Stats.Scale);
				const FVector Land = SpitTargetLocation;
				TWeakObjectPtr<ACBZombie> Me(this);
				ACBVfx::Projectile(this, Mouth, Land, SpitLandTime - Now, FMath::Max(120.f, Dist * 0.18f), ECBProjKind::AcidGlob, [Me, Land]()
				{
					if (!Me.IsValid()) return;
					ACBVfx::Burst(Me.Get(), Land, ECBVfxKind::Acid, 140.f, 14);
					ACBVfx::Emitter(Me.Get(), Land, ECBVfxKind::Toxic, 120.f, 2.5f);
					UCBAudio::Play(Me.Get(), TEXT("zombie/acid_attack"), Land, 0.6f, 1.3f);
				});
			}
			bUsed = true;
		}
		break;

	case ECBZombieKind::Screamer:
		if (Dist < 1500.f && HasLineOfSight(Target))
		{
			Target->ApplySlow(0.55f, 3.5f);
			Target->AddCameraShake(0.7f);
			UGameplayStatics::ApplyDamage(Target, Stats.Damage * 0.5f, GetController(), this, UDamageType::StaticClass());
			ACBVfx::Ring(this, GetActorLocation() - FVector(0.f, 0.f, 70.f), 900.f, ECBVfxKind::Dust);
			ACBVfx::Flash(this, GetActorLocation() + FVector(0.f, 0.f, 60.f), FLinearColor(0.85f, 0.3f, 1.f), 900.f, 1200.f, 0.5f);
			PlaySfx(TEXT("attack"), 1.f);
			bUsed = true;
		}
		break;

	case ECBZombieKind::Boss:
	case ECBZombieKind::Tank:
		if (Dist < 900.f && Dist > 400.f && GetCharacterMovement()->IsMovingOnGround())
		{
			// charge
			const FVector Dir = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
			LaunchCharacter(Dir * 700.f + FVector(0.f, 0.f, 120.f), true, true);
			ACBVfx::Burst(this, GetActorLocation(), ECBVfxKind::Dust, 120.f * Stats.Scale, 12);
			if (Kind == ECBZombieKind::Boss) PlaySfx(TEXT("roar"), 1.f);
			bUsed = true;
		}
		break;

	case ECBZombieKind::Crawler:
	case ECBZombieKind::Stalker:
		// pounce
		if (Dist > 250.f && Dist < 650.f && GetCharacterMovement()->IsMovingOnGround() && HasLineOfSight(Target))
		{
			const FVector Dir = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
			LaunchCharacter(Dir * (Dist * 1.6f) + FVector(0.f, 0.f, 320.f), true, true);
			ACBVfx::Burst(this, GetActorLocation(), ECBVfxKind::Dust, 70.f, 6);
			bPouncing = true;
			PounceEnd = Now + 1.1f;
			CloakUntil = Now + 3.f;
			PlaySfx(TEXT("attack"), 0.9f);
			bUsed = true;
		}
		break;

	case ECBZombieKind::Bloater:
		// waddles in and bursts when close
		if (Dist < 200.f)
		{
			UGameplayStatics::ApplyDamage(this, Health + 1.f, nullptr, nullptr, UDamageType::StaticClass());
			return;
		}
		break;

	case ECBZombieKind::Hive:
		if (Dist < 2200.f)
		{
			if (ACBGameMode* GM = GetWorld()->GetAuthGameMode<ACBGameMode>())
			{
				GM->SpawnMinions(GetActorLocation(), 3, Wave);
				PlaySfx(TEXT("hurt"), 1.f);
				ACBVfx::Burst(this, GetActorLocation(), ECBVfxKind::Blood, 120.f, 12);
				ACBVfx::Burst(this, GetActorLocation(), ECBVfxKind::Dust, 140.f, 8);
				bUsed = true;
			}
		}
		break;

	// ---------------- A23.4 kinds ----------------
	case ECBZombieKind::Leaper:
		if (Dist > 300.f && Dist < 900.f && GetCharacterMovement()->IsMovingOnGround() && HasLineOfSight(Target))
		{
			const FVector Dir = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
			LaunchCharacter(Dir * (Dist * 1.45f) + FVector(0.f, 0.f, 520.f), true, true);
			ACBVfx::Burst(this, GetActorLocation(), ECBVfxKind::Dust, 80.f, 8);
			bPouncing = true;
			PounceEnd = Now + 1.4f;
			PlaySfx(TEXT("attack"), 1.f);
			bUsed = true;
		}
		break;

	case ECBZombieKind::Shaman:
		if (Dist < 2500.f)
		{
			int32 Beams = 0;
			for (TActorIterator<ACBZombie> It(GetWorld()); It; ++It)
			{
				if (It->IsDead() || FVector::Dist(It->GetActorLocation(), GetActorLocation()) > 750.f) continue;
				if (It->GetHealthFraction() >= 0.999f) continue;
				It->HealBy(It->Stats.Health * 0.12f);
				ACBVfx::Burst(this, It->GetActorLocation(), ECBVfxKind::Heal, 60.f, 6);
				if (*It != this && Beams < 6)
				{
					ACBVfx::Lightning(this, GetActorLocation() + FVector(0.f, 0.f, 70.f), It->GetActorLocation() + FVector(0.f, 0.f, 40.f), FLinearColor(0.4f, 1.f, 0.4f), 2.f);
					++Beams;
				}
			}
			ACBVfx::Emitter(this, GetActorLocation(), ECBVfxKind::Heal, 120.f, 1.2f);
			bUsed = true;
		}
		break;

	case ECBZombieKind::Burrower:
		if (!bBurrowed && Dist > 700.f && Dist < 2400.f && GetCharacterMovement()->IsMovingOnGround())
		{
			bBurrowed = true;
			BurrowEnd = Now + 1.6f;
			if (AAIController* AI = Cast<AAIController>(GetController())) AI->StopMovement();
			GetCharacterMovement()->StopMovementImmediately();
			ACBVfx::Burst(this, GetActorLocation(), ECBVfxKind::Dust, 120.f, 14);
			ACBVfx::Ring(this, GetActorLocation() - FVector(0.f, 0.f, 80.f), 160.f, ECBVfxKind::Dust);
			UCBAudio::Play(this, TEXT("support/explosion"), GetActorLocation(), 0.35f, 0.55f);
			GetMesh()->SetVisibility(false, true);
			bUsed = true;
		}
		break;

	case ECBZombieKind::Alpha:
		if (Dist < 1600.f)
		{
			for (TActorIterator<ACBZombie> It(GetWorld()); It; ++It)
			{
				if (!It->IsDead() && FVector::Dist(It->GetActorLocation(), GetActorLocation()) < 1200.f) It->ApplySpeedBuff(1.35f, 6.f);
			}
			ACBVfx::Ring(this, GetActorLocation() - FVector(0.f, 0.f, 80.f), 1200.f, ECBVfxKind::Dust);
			ACBVfx::Flash(this, GetActorLocation() + FVector(0.f, 0.f, 80.f), FLinearColor(1.f, 0.25f, 0.15f), 1200.f, 1500.f, 0.5f);
			PlaySfx(TEXT("roar"), 1.f);
			if (Dist < 1200.f) Target->AddCameraShake(0.35f);
			bUsed = true;
		}
		break;

	case ECBZombieKind::Blinker:
		if (Dist > 400.f && Dist < 1700.f && HasLineOfSight(Target))
		{
			const FVector Here = GetActorLocation();
			const FVector Dir = (Target->GetActorLocation() - Here).GetSafeNormal2D();
			const FVector Side(-Dir.Y, Dir.X, 0.f);
			FVector P = Here + Dir * FMath::Min(450.f, Dist - 220.f) + Side * FMath::FRandRange(-160.f, 160.f);
			FHitResult G;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(CBBlink), false, this);
			if (GetWorld()->LineTraceSingleByChannel(G, P + FVector(0.f, 0.f, 200.f), P - FVector(0.f, 0.f, 600.f), ECC_Visibility, Q))
				P = G.ImpactPoint + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.f);
			const FLinearColor Violet(0.7f, 0.3f, 1.f);
			ACBVfx::Flash(this, Here, Violet, 900.f, 400.f, 0.2f);
			ACBVfx::Burst(this, Here, ECBVfxKind::Shock, 70.f, 10);
			SetActorLocation(P, false, nullptr, ETeleportType::TeleportPhysics);
			ACBVfx::Flash(this, P, Violet, 900.f, 400.f, 0.2f);
			ACBVfx::Burst(this, P, ECBVfxKind::Shock, 70.f, 10);
			UCBAudio::Play(this, TEXT("combat/hit_crit"), P, 0.5f, 2.f);
			bUsed = true;
		}
		break;

	case ECBZombieKind::Charger:
		if (!bCharging && Dist > 500.f && Dist < 1500.f && GetCharacterMovement()->IsMovingOnGround() && HasLineOfSight(Target))
		{
			bCharging = true;
			bChargeRoared = false;
			ChargeStart = Now + 0.6f;
			ChargeEnd = ChargeStart + 1.3f;
			ChargeDir = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
			if (AAIController* AI = Cast<AAIController>(GetController())) AI->StopMovement();
			bUsed = true;
		}
		break;

	case ECBZombieKind::Giant:
		if (Dist < 480.f && GetCharacterMovement()->IsMovingOnGround())
		{
			// ground slam
			const FVector L = GetActorLocation() - FVector(0.f, 0.f, 80.f * Stats.Scale);
			ACBVfx::Ring(this, L, 520.f, ECBVfxKind::Dust);
			ACBVfx::Burst(this, L, ECBVfxKind::Dust, 220.f, 22);
			ACBVfx::Flash(this, L + FVector(0.f, 0.f, 40.f), FLinearColor(1.f, 0.75f, 0.5f), 900.f, 900.f, 0.2f);
			UCBAudio::Play(this, TEXT("support/explosion"), L, 0.9f, 0.55f);
			PlaySfx(TEXT("roar"), 1.f);
			for (TActorIterator<ACBCharacter> It(GetWorld()); It; ++It)
			{
				const float D = FVector::Dist2D(It->GetActorLocation(), L);
				if (It->IsDead() || D > 900.f) continue;
				It->AddCameraShake(FMath::Clamp(1.f - D / 900.f, 0.2f, 1.f));
				if (D > 480.f) continue;
				UGameplayStatics::ApplyDamage(*It, Stats.Damage * 1.3f * (1.f - 0.5f * D / 480.f), GetController(), this, UDamageType::StaticClass());
				It->LaunchCharacter((It->GetActorLocation() - L).GetSafeNormal2D() * 500.f + FVector(0.f, 0.f, 300.f), true, true);
				It->ApplySlow(0.5f, 1.5f);
			}
			bUsed = true;
		}
		break;

	case ECBZombieKind::Hooker:
		if (Dist > 400.f && Dist < 1400.f && HasLineOfSight(Target))
		{
			bHookPulling = true;
			HookEnd = Now + 0.9f;
			UGameplayStatics::ApplyDamage(Target, Stats.Damage * 0.5f, GetController(), this, UDamageType::StaticClass());
			UCBAudio::Play(this, TEXT("combat/hit_melee"), Target->GetActorLocation(), 0.8f, 0.7f);
			bUsed = true;
		}
		break;

	default:
		break;
	}

	if (bUsed)
	{
		NextSpecialTime = Now + Stats.SpecialCooldown;
		if (SpecialMontage) PlayAnimMontage(SpecialMontage);
		if (Kind == ECBZombieKind::Screamer || Kind == ECBZombieKind::Boss || Kind == ECBZombieKind::Acid)
		{
			if (LoadedScream)
			{
				PlayAnim(LoadedScream, false);
				OneShotEndTime = Now + FMath::Min(1.5f, LoadedScream->GetPlayLength());
			}
		}
	}
}

void ACBZombie::ResolveAttack()
{
	if (!Target || Target->IsDead()) return;
	if (Target->IsGrabbed()) return; // A19.4: only the grabber may hold; others wait
	const float Dist = FVector::Dist(Target->GetActorLocation(), GetActorLocation());
	const float Reach = Stats.AttackRange * FMath::Max(1.f, Stats.Scale * 0.8f) * 1.3f;

	if (Dist <= Reach)
	{
		// rare latch: not tanks/bosses; chance scales down if player is healthy
		const float GrabChance = (Kind == ECBZombieKind::Tank || Kind == ECBZombieKind::Boss || Kind == ECBZombieKind::Crawler) ? 0.f
			: (0.03f + (Kind == ECBZombieKind::Runner ? 0.02f : 0.f));
		if (GrabChance > 0.f && FMath::FRand() < GrabChance && Target->BeginGrab(this))
		{
			PlaySfx(TEXT("attack"), 1.f);
			return;
		}
		UGameplayStatics::ApplyDamage(Target, Stats.Damage, GetController(), this, UDamageType::StaticClass());
		if (Kind == ECBZombieKind::Frost) Target->ApplySlow(0.45f, 2.5f);
		if (Kind == ECBZombieKind::Tank || Kind == ECBZombieKind::Boss || Kind == ECBZombieKind::Giant || Kind == ECBZombieKind::Charger)
		{
			const FVector Push = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
			Target->LaunchCharacter(Push * 500.f + FVector(0.f, 0.f, 220.f), true, true);
		}
	}
}

float ACBZombie::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (State == ECBZombieState::Dead) return 0.f;
	if (bBurrowed) return 0.f; // A23.4: Kazıcı is underground
	const float Raw = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	float Final = Raw * (100.f / (100.f + Stats.Armor));
	LastDamageTime = GetWorld()->GetTimeSeconds();
	// A23.4: Zırhlı - front plates take 70 % off body hits (head and back are bare)
	if (Kind == ECBZombieKind::Armored && DamageCauser && !bPendingHead)
	{
		const FVector ToCauser = (DamageCauser->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		if (FVector::DotProduct(ToCauser, GetActorForwardVector()) > 0.3f)
		{
			Final *= 0.3f;
			if (FMath::FRand() < 0.4f) UCBAudio::Play(this, TEXT("weapons/empty"), GetActorLocation(), 0.5f, 0.8f);
		}
	}
	// A23.4: Koruyucu aura - zombies within 6 m of a living guardian take 40 % less
	if (Kind != ECBZombieKind::Guardian)
	{
		for (int32 i = GGuardians.Num() - 1; i >= 0; --i)
		{
			const ACBZombie* Gd = GGuardians[i].Get();
			if (!Gd || Gd->IsDead()) { GGuardians.RemoveAt(i); continue; }
			if (FVector::Dist(Gd->GetActorLocation(), GetActorLocation()) < 600.f) { Final *= 0.6f; break; }
		}
	}
	if (Kind == ECBZombieKind::Riot && DamageCauser)
	{
		const FVector ToCauser = (DamageCauser->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		if (FVector::DotProduct(ToCauser, GetActorForwardVector()) > 0.55f)
		{
			Final *= 0.2f; // shield
			UCBAudio::Play(this, TEXT("weapons/empty"), GetActorLocation(), 0.6f, 0.6f);
		}
	}
	if (Kind == ECBZombieKind::Stalker && bCloaked) CloakUntil = GetWorld()->GetTimeSeconds() + 1.5f;
	if (Final > 0.f && FMath::FRand() < 0.35f) PlaySfx(TEXT("hurt"), 0.7f);
	// headshots: anything that isn't a boss / tank drops instantly; heavies lose a third of their
	// health per head hit (three clean headshots), rate-limited so one shotgun blast is one chunk
	const bool bHeadHit = bPendingHead;
	const int32 Limb = PendingLimb;
	const bool bPower = bPendingPower;
	bPendingHead = false;
	PendingLimb = -1;
	bPendingPower = false;
	if (bHeadHit && Kind == ECBZombieKind::Soldier && bHelmet)
	{
		// A23.4: Asker's helmet eats the first head round and flies off
		bHelmet = false;
		Final = FMath::Min(Final, Stats.Health * 0.15f);
		ACBVfx::Impact(this, GetActorLocation() + FVector(0.f, 0.f, 75.f * Stats.Scale), -LastHitDir, false);
		UCBAudio::Play(this, TEXT("combat/hit_crit"), GetActorLocation(), 0.8f, 1.8f);
	}
	else if (bHeadHit)
	{
		const float Now = GetWorld()->GetTimeSeconds();
		if (!IsHeavy()) Final = FMath::Max(Final, Health + 1.f);
		else if (Now >= NextHeadChunk)
		{
			Final = FMath::Max(Final, Stats.Health / 3.f + 1.f);
			NextHeadChunk = Now + 0.15f;
		}
	}
	Health -= Final;
	if (Limb >= 1 && Limb <= 4 && !bSevered[Limb] && HasRealMesh())
	{
		LimbDamage[Limb] += Final;
		// arms come off on a heavy round or after soaking a chunk of damage; legs only on the killing blow
		const bool bArm = Limb <= 2;
		const bool bKillShot = Health <= 0.f;
		if (!IsHeavy() && ((bArm && (LimbDamage[Limb] > Stats.Health * 0.35f || (bPower && FMath::FRand() < 0.5f)))
			|| (bKillShot && (bPower || FMath::FRand() < 0.35f))))
		{
			Sever(Limb, PendingDir);
		}
	}
	if (bHeadHit && Health <= 0.f && HasRealMesh() && !bSevered[0] && (bPower || FMath::FRand() < 0.55f))
	{
		Sever(0, PendingDir);
	}

	if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		const FPointDamageEvent& PDE = static_cast<const FPointDamageEvent&>(DamageEvent);
		LastHitDir = PDE.ShotDirection.GetSafeNormal();
	}

	// get aggro on whoever shot us
	if (ACBCharacter* Shooter = Cast<ACBCharacter>(DamageCauser))
	{
		Target = Shooter;
	}

	// small stagger for weak zombies
	// every non-heavy zombie flinches; heavies only twitch
	const bool bHeavy = IsHeavy();
	if (!bHeavy)
	{
		LaunchCharacter(LastHitDir * (Kind == ECBZombieKind::Grunt || Kind == ECBZombieKind::Runner ? 90.f : 50.f), false, false);
		const float Now = GetWorld()->GetTimeSeconds();
		if (LoadedHit && Health > 0.f && State == ECBZombieState::Chase && Now >= OneShotEndTime)
		{
			PlayAnim(LoadedHit, false, 1.3f);
			OneShotEndTime = Now + 0.35f;
		}
	}

	if (Health <= 0.f)
	{
		Die(LastHitDir);
	}
	return Final;
}

void ACBZombie::Die(const FVector& ImpulseDir)
{
	State = ECBZombieState::Dead;
	bSpitPending = false;

	if (AAIController* AI = Cast<AAIController>(GetController())) AI->StopMovement();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	{
		// pool of blood where the body drops (spread a little after the fall)
		const FVector At = GetActorLocation() + ImpulseDir.GetSafeNormal2D() * 40.f;
		FHitResult G;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(CBPool), false, this);
		if (GetWorld()->LineTraceSingleByChannel(G, At + FVector(0.f, 0.f, 40.f), At - FVector(0.f, 0.f, 300.f), ECC_Visibility, Q))
		{
			TWeakObjectPtr<ACBZombie> Me(this);
			const FVector P = G.ImpactPoint, N = G.ImpactNormal;
			const float Sz = 55.f * FMath::Max(0.8f, Stats.Scale);
			FTimerHandle H;
			GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([Me, P, N, Sz]()
			{
				if (Me.IsValid()) ACBVfx::BloodSplat(Me.Get(), P, N, Sz, 70.f);
			}), 0.6f, false);
		}
	}

	if (HasRealMesh() && !GetMesh()->GetPhysicsAsset() && LoadedDeath)
	{
		PlayAnim(LoadedDeath, false);
	}
	else if (HasRealMesh())
	{
		GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
		GetMesh()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		GetMesh()->SetSimulatePhysics(true);
		GetMesh()->AddImpulse(ImpulseDir * 350.f, NAME_None, true);
	}
	else
	{
		for (UStaticMeshComponent* Part : { PlaceholderBody.Get(), PlaceholderHead.Get(), PlaceholderArmL.Get(), PlaceholderArmR.Get() })
		{
			Part->SetCollisionProfileName(TEXT("PhysicsActor"));
			Part->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
			Part->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
			Part->SetSimulatePhysics(true);
			Part->AddImpulse(ImpulseDir * 300.f + FVector(0.f, 0.f, 80.f), NAME_None, true);
		}
	}

	if (DeathSound) UGameplayStatics::PlaySoundAtLocation(this, DeathSound, GetActorLocation());
	else PlaySfx(TEXT("death"), 1.f);
	ACBVfx::Burst(this, GetActorLocation(), ECBVfxKind::Blood, 60.f * Stats.Scale, 8);
	if (Kind == ECBZombieKind::Bloater) BloaterBurst();
	OnDeathKind();
	if (Kind == ECBZombieKind::Stalker) GetMesh()->SetVisibility(true, true);
	bHookPulling = false;
	if (ACBFx* F = KindFx.Get()) F->Destroy();

	DetachFromControllerPendingDestroy();
	SetLifeSpan(20.f);

	if (ACBGameMode* GM = GetWorld()->GetAuthGameMode<ACBGameMode>())
	{
		GM->NotifyZombieKilled(this);
	}
}

// ------------------------------------------------------------------ headshots & dismemberment

bool ACBZombie::IsHeavy() const
{
	return IsBoss() || Kind == ECBZombieKind::Tank || Kind == ECBZombieKind::Giant || Kind == ECBZombieKind::Charger;
}

FName ACBZombie::LimbBone(int32 Limb) const
{
	USkeletalMesh* M = GetMesh() ? GetMesh()->GetSkeletalMeshAsset() : nullptr;
	if (!M) return NAME_None;
	// Mixamo (LeftForeArm / LeftLeg) and humanoid (leftLowerArm / leftLowerLeg) names
	static const TCHAR* Keys[5][2] = {
		{ TEXT("head"), TEXT("head") },
		{ TEXT("leftforearm"), TEXT("leftlowerarm") },
		{ TEXT("rightforearm"), TEXT("rightlowerarm") },
		{ TEXT("leftleg"), TEXT("leftlowerleg") },
		{ TEXT("rightleg"), TEXT("rightlowerleg") } };
	const FReferenceSkeleton& Ref = M->GetRefSkeleton();
	FName Best = NAME_None;
	for (int32 i = 0; i < Ref.GetNum(); ++i)
	{
		const FString N = Ref.GetBoneName(i).ToString().ToLower().Replace(TEXT("mixamorig:"), TEXT("")).Replace(TEXT("mixamorig_"), TEXT(""));
		if (N.Contains(TEXT("end")) || N.Contains(TEXT("top")) || N.Contains(TEXT("twist"))) continue;
		if (N == Keys[Limb][0] || N == Keys[Limb][1] || N.EndsWith(Keys[Limb][0]) || N.EndsWith(Keys[Limb][1]))
		{
			if (Limb >= 3 && N.Contains(TEXT("up"))) continue; // LeftUpLeg is the thigh
			Best = Ref.GetBoneName(i);
			break;
		}
	}
	return Best;
}

void ACBZombie::NoteHit(const FHitResult& Hit, bool bHead, const FVector& Dir, bool bPowerful)
{
	bPendingHead = bHead;
	bPendingPower = bPowerful;
	PendingDir = Dir.GetSafeNormal();
	PendingLimb = bHead ? 0 : -1;
	if (bHead || !HasRealMesh()) return;
	// which limb took it: the bone the trace named, else the nearest forearm / shin to the impact
	float BestD = 30.f * Stats.Scale;
	for (int32 L = 1; L <= 4; ++L)
	{
		const FName B = LimbBone(L);
		if (B == NAME_None) continue;
		if (Hit.BoneName == B) { PendingLimb = L; return; }
		// the limb segment: from this bone to its child (hand / foot) roughly 25 cm further
		const FVector A = GetMesh()->GetBoneLocation(B);
		const FName Child = GetMesh()->GetBoneName(GetMesh()->GetBoneIndex(B) + 1);
		const FVector C = Child != NAME_None ? GetMesh()->GetBoneLocation(Child) : A;
		const float D = FMath::PointDistToSegment(Hit.ImpactPoint, A, C);
		if (D < BestD) { BestD = D; PendingLimb = L; }
	}
}

void ACBZombie::Sever(int32 Limb, const FVector& Dir)
{
	const FName B = LimbBone(Limb);
	if (B == NAME_None || bSevered[Limb]) return;
	bSevered[Limb] = true;
	// A19.5: missing leg → limp; missing arm → weaker claw
	if (Limb >= 3)
	{
		Stats.MoveSpeed *= 0.52f;
		if (UCharacterMovementComponent* Move = GetCharacterMovement())
			Move->MaxWalkSpeed = Stats.MoveSpeed * ChillMult;
	}
	else if (Limb >= 1 && Limb <= 2)
	{
		Stats.Damage *= 0.65f;
		Stats.AttackRange *= 0.85f;
	}
	const FVector At = GetMesh()->GetBoneLocation(B);
	// the real limb flies off: a copy of the zombie mesh posed like the body this frame, with everything
	// but the severed bone's subtree collapsed to a point (root scaled to 0.001, limb root scaled back up)
	AActor* LimbGib = nullptr;
	if (UWorld* LW = GetWorld())
	{
		FActorSpawnParameters LP;
		LP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		LimbGib = LW->SpawnActor<AActor>(AActor::StaticClass(), FTransform(At), LP);
		if (LimbGib)
		{
			const float S = Stats.Scale;
			USphereComponent* Body = NewObject<USphereComponent>(LimbGib);
			LimbGib->SetRootComponent(Body);
			Body->InitSphereRadius((Limb == 0 ? 10.f : 6.f) * S);
			Body->SetWorldLocation(At);
			Body->SetCollisionProfileName(TEXT("PhysicsActor"));
			Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
			Body->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
			Body->SetHiddenInGame(true);
			Body->RegisterComponent();

			UPoseableMeshComponent* P = NewObject<UPoseableMeshComponent>(LimbGib);
			P->SetSkinnedAssetAndUpdate(GetMesh()->GetSkeletalMeshAsset());
			for (int32 m = 0; m < GetMesh()->GetNumMaterials(); ++m) P->SetMaterial(m, GetMesh()->GetMaterial(m));
			P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			P->SetBoundsScale(4.f);
			P->SetupAttachment(Body);
			P->RegisterComponent();
			P->SetWorldTransform(GetMesh()->GetComponentTransform());
			P->CopyPoseFromSkeletalComponent(GetMesh());
			const int32 BI = P->GetBoneIndex(B);
			if (BI != INDEX_NONE && P->BoneSpaceTransforms.IsValidIndex(BI) && P->BoneSpaceTransforms.Num() > 0)
			{
				P->BoneSpaceTransforms[0].SetScale3D(P->BoneSpaceTransforms[0].GetScale3D() * 0.001f);
				P->BoneSpaceTransforms[BI].SetScale3D(P->BoneSpaceTransforms[BI].GetScale3D() * 1000.f);
				P->MarkRefreshTransformDirty();
				P->RefreshBoneTransforms();
				const FVector Now = P->GetBoneLocation(B);
				P->SetWorldLocation(P->GetComponentLocation() + (At - Now));
			}
			Body->SetSimulatePhysics(true);
			Body->SetMassOverrideInKg(NAME_None, Limb == 0 ? 5.f : 3.f, true);
			Body->AddImpulse(Dir * 380.f + FVector(FMath::FRandRange(-80.f, 80.f), FMath::FRandRange(-80.f, 80.f), 240.f), NAME_None, true);
			Body->AddAngularImpulseInDegrees(FVector(FMath::FRandRange(-600.f, 600.f), FMath::FRandRange(-600.f, 600.f), FMath::FRandRange(-300.f, 300.f)), NAME_None, true);
			LimbGib->SetLifeSpan(20.f);
			// blood trailing from the torn end for a moment
			ACBVfx::Emitter(this, At, ECBVfxKind::Blood, 18.f * S, 1.2f, LimbGib);
		}
	}
	GetMesh()->HideBoneByName(B, EPhysBodyOp::PBO_None);
	ACBVfx::Burst(this, At, ECBVfxKind::Blood, (Limb == 0 ? 55.f : 35.f) * Stats.Scale, Limb == 0 ? 26 : 16);
	UCBAudio::Play(this, TEXT("combat/hit_crit"), At, 0.9f, 0.7f);
	UCBAudio::Play(this, UCBAudio::Variant(this, TEXT("combat/hit_flesh"), 2), At, 1.f, 0.6f);

	// the piece itself: a dark, bloody chunk that tumbles away
	UWorld* W = GetWorld();
	static UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (W && Shape && Cyl && !LimbGib)
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AActor* Gib = W->SpawnActor<AActor>(AActor::StaticClass(), FTransform(At), P);
		if (Gib)
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Gib);
			Gib->SetRootComponent(C);
			C->SetStaticMesh(Limb == 0 ? Shape : Cyl);
			const float S = Stats.Scale;
			C->SetWorldScale3D(Limb == 0 ? FVector(0.22f, 0.2f, 0.26f) * S : FVector(0.09f, 0.09f, 0.3f) * S);
			C->SetWorldLocation(At);
			C->SetCollisionProfileName(TEXT("PhysicsActor"));
			C->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
			C->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
			if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/CB/Materials/M_CB_Color.M_CB_Color"), nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, C);
				MID->SetVectorParameterValue(TEXT("Color"), Limb == 0 ? FLinearColor(0.16f, 0.03f, 0.025f) : FLinearColor(0.2f, 0.12f, 0.09f));
				MID->SetScalarParameterValue(TEXT("Roughness"), 0.35f);
				C->SetMaterial(0, MID);
			}
			C->RegisterComponent();
			C->SetSimulatePhysics(true);
			C->AddImpulse((Dir * 420.f + FVector(FMath::FRandRange(-80.f, 80.f), FMath::FRandRange(-80.f, 80.f), 260.f)), NAME_None, true);
			C->AddAngularImpulseInDegrees(FVector(FMath::FRandRange(-720.f, 720.f), FMath::FRandRange(-720.f, 720.f), 0.f), NAME_None, true);
			Gib->SetLifeSpan(15.f);
		}
	}
}

// Test helper: "cb.gore.Test" tears a limb (or the head) off every zombie near the player.
static FAutoConsoleCommandWithWorldAndArgs GCBGoreTest(
	TEXT("cb.gore.Test"),
	TEXT("Dismember zombies near the player (arg: 0 head, 1-4 limbs, none = random)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		APawn* P = World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
		if (!P) return;
		for (TActorIterator<ACBZombie> It(World); It; ++It)
		{
			if (FVector::Dist(It->GetActorLocation(), P->GetActorLocation()) > 2500.f) continue;
			const int32 L = Args.Num() > 0 ? FMath::Clamp(FCString::Atoi(*Args[0]), 0, 4) : FMath::RandRange(0, 4);
			It->DebugSever(L);
		}
	}));
