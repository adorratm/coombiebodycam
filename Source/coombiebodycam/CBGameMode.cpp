#include "CBGameMode.h"
#include "CBGraphics.h"
#include "CBPropActor.h"
#include "CBSupport.h"
#include "CBInteractable.h"

#include "CBAtmosphere.h"
#include "CBAudio.h"
#include "CBCharacter.h"
#include "CBAbilityComponent.h"
#include "CBFx.h"
#include "CBHUD.h"
#include "CBPlayerController.h"
#include "CBProfile.h"
#include "CBPickup.h"
#include "CBWeather.h"
#include "CBLobbyStage.h"
#include "CBZombie.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/LocalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PointLight.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UObject/UObjectIterator.h"
#include "Engine/Blueprint.h"
#include "GameFramework/PlayerStart.h"
#include "HAL/IConsoleManager.h"
#include "NavigationSystem.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"

ACBGameMode::ACBGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	DefaultPawnClass = ACBCharacter::StaticClass();
	HUDClass = ACBHUD::StaticClass();
	PlayerControllerClass = ACBPlayerController::StaticClass();
	ZombieClass = ACBZombie::StaticClass();
}

void ACBGameMode::InitGame(const FString& InMapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(InMapName, Options, ErrorMessage);

	Profile = UCBProfile::Load();
	bMenu = !UGameplayStatics::HasOption(Options, TEXT("play"));

	FString ModeOpt = UGameplayStatics::ParseOption(Options, TEXT("mode"));
	if (ModeOpt.IsEmpty() && Profile) ModeOpt = Profile->ModeId;
	Mode = CBData::ModeFromId(ModeOpt);
	ModeDef = CBData::GetMode(Mode);

	const FString DiffOpt = UGameplayStatics::ParseOption(Options, TEXT("diff"));
	int32 DiffIndex = Profile ? Profile->Difficulty : 1;
	if (!DiffOpt.IsEmpty()) DiffIndex = FCString::Atoi(*DiffOpt);
	Difficulty = static_cast<ECBDifficulty>(FMath::Clamp(DiffIndex, 0, static_cast<int32>(ECBDifficulty::Count) - 1));
	Diff = CBData::GetDifficulty(Difficulty);
	RevivesLeft = Mode == ECBMode::OneLife ? 0 : Diff.Revives;

	FString LevelId = InMapName;
	int32 Slash = INDEX_NONE;
	if (LevelId.FindLastChar(TEXT('/'), Slash)) LevelId = LevelId.Mid(Slash + 1);
	LevelId.RemoveFromStart(TEXT("UEDPIE_0_"));
	LevelId.RemoveFromStart(TEXT("L_"));
	MapName = LevelId;
	for (const FCBMapInfo& M : CBData::Maps())
	{
		if (M.Id.Equals(LevelId, ESearchCase::IgnoreCase)) MapName = M.Name;
	}

	if (bBuildTestArena)
	{
		bool bHasStart = false;
		for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
		{
			// The editor adds a temporary "PlayerStartPIE" at the viewport camera; that is not a real level start.
			if (It->GetClass()->GetName().Contains(TEXT("PlayerStartPIE"))) continue;
			bHasStart = true;
			break;
		}
		if (!bHasStart) BuildTestArena();
	}
}

AActor* ACBGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	if (bArenaBuilt && ArenaStart) return ArenaStart;
	// skip the editor's PlayerStartPIE so every run starts at the map's spawn
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		if (!It->GetClass()->GetName().Contains(TEXT("PlayerStartPIE"))) return *It;
	}
	return Super::ChoosePlayerStart_Implementation(Player);
}

APawn* ACBGameMode::SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform)
{
	FActorSpawnParameters P;
	P.Instigator = GetInstigator();
	P.ObjectFlags |= RF_Transient;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	UClass* PawnClass = GetDefaultPawnClassForController(NewPlayer);
	APawn* Pawn = PawnClass ? GetWorld()->SpawnActor<APawn>(PawnClass, SpawnTransform, P) : nullptr;
	if (!Pawn) UE_LOG(LogTemp, Error, TEXT("COOMBIE: player pawn could not be spawned at %s"), *SpawnTransform.GetLocation().ToString());
	return Pawn;
}

void ACBGameMode::RestartPlayer(AController* NewPlayer)
{
	Super::RestartPlayer(NewPlayer);
	ACBCharacter* C = NewPlayer ? Cast<ACBCharacter>(NewPlayer->GetPawn()) : nullptr;
	if (!C || !Profile) return;
	const ECBOperator Op = CBData::OperatorFromId(Profile->OperatorId);
	const FString OpId = CBData::OperatorId(Op);
	TArray<FString> Loadout = { Profile->GetPrimary(OpId), Profile->Secondary, Profile->Melee };
	const int32 Levels[3] = { Profile->GetAbilityLevel(OpId, 0), Profile->GetAbilityLevel(OpId, 1), Profile->GetAbilityLevel(OpId, 2) };
	C->MouseSensitivity = Profile->MouseSensitivity;
	C->ApplyLoadout(Op, Loadout, Levels);
	ACBPlayerController::ApplyCostume(C, Profile);
	HomeLocation = C->GetActorLocation();
}

void CBPreloadZombieBodies(); // CBZombie.cpp

#if WITH_EDITOR
/** A34: the village pack's crows load the pack's own menu game mode, which misses its sounds. Its compile error must not stop the next Play
 *  ("Blueprint Asset Compilation Errors"); errors in our own /Game/CB blueprints still show. */
static void CBQuietPackErrors()
{
	int32 Num = 0;
	for (TObjectIterator<UBlueprint> It; It; ++It)
	{
		if (It->Status != BS_Error || !It->bDisplayCompilePIEWarning || It->GetPathName().StartsWith(TEXT("/Game/CB/"))) continue;
		It->bDisplayCompilePIEWarning = false;
		++Num;
	}
	if (Num > 0) UE_LOG(LogTemp, Log, TEXT("COOMBIE: %d broken pack blueprints will not stop Play"), Num);
}
static FAutoConsoleCommand GCBQuietPack(TEXT("cb.fix.PackErrors"), TEXT("broken blueprints of bought packs no longer stop Play"), FConsoleCommandDelegate::CreateStatic(&CBQuietPackErrors));
#endif

/** A30: the scanned corridor has 30+ shadow lights. All of them drew their shadow maps in the first frame: the graphics card needed
*  more than two seconds for it and Windows reset the driver. They now start without shadows and get them one by one, nearest first. */
namespace CBLampShadows
{
	static TArray<TWeakObjectPtr<ULocalLightComponent>> Lamps;
	static TWeakObjectPtr<UWorld> LampWorld;
	static float NextPass = 0.f;

	static void Set(ULocalLightComponent* C, bool bOn)
	{
		if (!C || C->CastShadows == bOn) return;
		C->CastShadows = bOn;
		C->MarkRenderStateDirty();
	}

	static void Start(UWorld* World)
	{
		Lamps.Reset();
		LampWorld = World;
		NextPass = World->GetTimeSeconds() + 0.6f;
		for (TActorIterator<ALight> It(World); It; ++It)
		{
			ULocalLightComponent* C = Cast<ULocalLightComponent>(It->GetLightComponent());
			if (!C || !C->CastShadows) continue;
			Lamps.Add(C);
			Set(C, false);
		}
		UE_LOG(LogTemp, Log, TEXT("COOMBIE: %d shadow lamps, switched on one by one"), Lamps.Num());
	}

	static void Tick(UWorld* World, const APawn* Player)
	{
		if (LampWorld.Get() != World || Lamps.Num() == 0 || !Player || World->GetTimeSeconds() < NextPass) return;
		NextPass = World->GetTimeSeconds() + 0.12f;
		static const int32 Most[] = { 4, 6, 10, 14, 18 };
		const int32 Budget = Most[FMath::Clamp(CBGraphics::Current(), 0, 4)];
		const FVector At = Player->GetActorLocation();
		struct FRow { ULocalLightComponent* C; float D; };
		TArray<FRow, TInlineAllocator<64>> Rows;
		for (const TWeakObjectPtr<ULocalLightComponent>& L : Lamps)
			if (ULocalLightComponent* C = L.Get()) Rows.Add({ C, static_cast<float>(FVector::Dist(C->GetComponentLocation(), At)) * (C->CastShadows ? 0.85f : 1.f) }); // a lamp that is on stays on a little longer
		Rows.Sort([](const FRow& A, const FRow& B) { return A.D < B.D; });
		for (int32 i = Rows.Num() - 1; i >= Budget; --i) Set(Rows[i].C, false);
		for (int32 i = 0; i < FMath::Min(Budget, Rows.Num()); ++i)
			if (!Rows[i].C->CastShadows) { Set(Rows[i].C, true); break; } // one per pass
	}
}

/** A29: a level saved with an empty nav mesh counts as "built": no zombie ever came. Look until the start can reach something. */
static void CBEnsureNav(ACBGameMode* GM, int32 Try)
{
	FTimerHandle H;
	GM->GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(GM, [GM, Try]()
	{
		UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GM->GetWorld());
		const APawn* P = UGameplayStatics::GetPlayerPawn(GM, 0);
		if (!Nav || !P) { if (Try < 8) CBEnsureNav(GM, Try + 1); return; }
		FNavLocation L;
		const bool bOk = Nav->GetRandomReachablePointInRadius(P->GetActorLocation(), 3000.f, L);
		const bool bBusy = Nav->IsNavigationBuildInProgress();
		UE_LOG(LogTemp, Log, TEXT("COOMBIE: nav check %d: reach %d busy %d data %d"), Try, bOk, bBusy, Nav->NavDataSet.Num());
		if (bOk) return;
		if (!bBusy) Nav->Build();
		if (Try < 12) CBEnsureNav(GM, Try + 1);
	}), Try == 0 ? 1.f : 4.f, false);
}

void ACBGameMode::StartPlay()
{
	Super::StartPlay();
#if WITH_EDITOR
	static bool bQuietBound = false;
	if (!bQuietBound)
	{
		bQuietBound = true;
		FWorldDelegates::OnWorldCleanup.AddLambda([](UWorld*, bool, bool) { CBQuietPackErrors(); });
	}
#endif
	CBPreloadZombieBodies(); // already in the lobby: the first wave made the game wait for the disk
	ApplyRenderBudget();
	if (ACBCharacter* C = GetPlayer()) HomeLocation = C->GetActorLocation();
	if (bMenu)
	{
		// Live Coding can skip/remap PC BeginPlay \u2014 force the lobby open from GameMode too.
		UE_LOG(LogTemp, Log, TEXT("COOMBIE: menu level \u2014 forcing ShowMainMenu"));
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				if (ACBPlayerController* PC = Cast<ACBPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					PC->ShowMainMenu();
				}
			}));
		}
		return;
	}
	if (CBData::IsAuthored(GetWorld())) CBLampShadows::Start(GetWorld());
	EnsureAtmosphere();
	SetupMode();
	if (CBData::IsAuthored(GetWorld()))
	{
		CBEnsureNav(this, 0);
		// A29: crates and ammo should lie all over the place, not only where the start can see: wait for the nav mesh
		FTimerHandle Later;
		GetWorldTimerManager().SetTimer(Later, FTimerDelegate::CreateWeakLambda(this, [this]() { SpawnInteractables(); }), 6.f, false);
	}
	else SpawnInteractables();
	Announce(FString::Printf(TEXT("BODYCAM AKT\u0130F  //  %s  //  %s"), *CBData::Upper(ModeDef.Name), *CBData::Upper(Diff.Name)), 4.5f);
}

void ACBGameMode::EnsureAtmosphere()
{
	UWorld* World = GetWorld();
	if (!World || Atmosphere) return;
	for (TActorIterator<ACBAtmosphere> It(World); It; ++It)
	{
		Atmosphere = *It;
		break;
	}

	const FString Pref = InferMapWeather();
	ECBWeatherState StartWeather = CBData::IsIndoor(World) ? ECBWeatherState::Clear : ECBWeatherState::Cloudy;
	if (Pref == TEXT("snow")) StartWeather = ECBWeatherState::Snow;
	else if (Pref == TEXT("dust")) StartWeather = ECBWeatherState::Dust;
	else if (Pref == TEXT("ash")) StartWeather = ECBWeatherState::Ash;
	else if (Pref == TEXT("rain")) StartWeather = ECBWeatherState::Rain;

	if (!Atmosphere)
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Atmosphere = World->SpawnActorDeferred<ACBAtmosphere>(ACBAtmosphere::StaticClass(), FTransform::Identity, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Atmosphere)
		{
			Atmosphere->PreferredWeather = Pref;
			Atmosphere->Weather = StartWeather;
			Atmosphere->TimeOfDay = 9.5f; // A27: a run starts in the morning
			Atmosphere->DayLengthSeconds = 840.f; // 10.5 min of day, 3.5 min of night (CBAtmosphere)
			Atmosphere->bAdvanceTime = true;
			UGameplayStatics::FinishSpawningActor(Atmosphere, FTransform::Identity);
		}
	}
	if (!Atmosphere) return;

	Atmosphere->SetPreferredWeather(Pref);
	Atmosphere->TimeOfDay = World->GetMapName().Contains(TEXT("WildVolcano")) ? 17.3f : 9.5f; // A27: a run starts in the morning; A43: the lava map towards evening
	Atmosphere->DayLengthSeconds = 840.f; // 10.5 min of day, 3.5 min of night (CBAtmosphere)
	Atmosphere->bAdvanceTime = true;
	Atmosphere->SetWeather(StartWeather, true);
}

FString ACBGameMode::InferMapWeather() const
{
	if (CBData::IsIndoor(GetWorld())) return TEXT("none");
	for (TActorIterator<ACBWeather> It(GetWorld()); It; ++It)
	{
		if (!It->Kind.IsEmpty() && It->Kind.ToLower() != TEXT("none")) return It->Kind.ToLower();
	}
	FString Id = Profile ? Profile->MapId.ToLower() : FString();
	if (Id.IsEmpty())
	{
		Id = UGameplayStatics::GetCurrentLevelName(this, true).ToLower();
		Id.RemoveFromStart(TEXT("l_"));
	}
	if (Id.Contains(TEXT("snow"))) return TEXT("snow");
	if (Id.Contains(TEXT("desert")) || Id.Contains(TEXT("village")) || Id.Contains(TEXT("highway")) || Id.Contains(TEXT("canyon"))) return TEXT("dust");
	if (Id.Contains(TEXT("volcano")) || Id.Contains(TEXT("industrial")) || Id.Contains(TEXT("military"))) return TEXT("ash");
	if (Id.Contains(TEXT("hospital")) || Id.Contains(TEXT("harbor")) || Id.Contains(TEXT("river")) || Id.Contains(TEXT("city"))) return TEXT("rain");
	return TEXT("none");
}

float ACBGameMode::GetTimeOfDay() const
{
	return Atmosphere ? Atmosphere->GetTimeOfDay() : 12.f;
}

FString ACBGameMode::GetWeatherLabel() const
{
	return Atmosphere ? Atmosphere->GetWeatherLabel() : TEXT("ACIK");
}

void ACBGameMode::AddXpPublic(int32 Amount)
{
	AddXp(Amount);
	if (Mode == ECBMode::Infection)
	{
		LastSampleTime = SimTime;
		if (ACBCharacter* C = GetAnyLivingPlayer()) C->HealFraction(0.05f);
	}
}

void ACBGameMode::NotePickup(const FString& Name, const FString& Desc)
{
	PickupNote = Name + TEXT("  \u00B7  ") + Desc;
	PickupNoteTime = GetWorld()->GetTimeSeconds();
}

float ACBGameMode::GetPickupNoteAge() const
{
	return GetWorld()->GetTimeSeconds() - PickupNoteTime;
}

ACBCharacter* ACBGameMode::GetAnyLivingPlayer() const
{
	for (TActorIterator<ACBCharacter> It(GetWorld()); It; ++It)
	{
		if (!It->IsDead()) return *It;
	}
	return nullptr;
}

ACBCharacter* ACBGameMode::GetPlayer() const
{
	for (TActorIterator<ACBCharacter> It(GetWorld()); It; ++It) return *It;
	return nullptr;
}

void ACBGameMode::Announce(const FString& Text, float Duration)
{
	Announcement = Text;
	AnnouncementStart = GetWorld()->GetTimeSeconds();
	AnnouncementDuration = Duration;
}

float ACBGameMode::GetAnnouncementAlpha() const
{
	const float T = GetWorld()->GetTimeSeconds() - AnnouncementStart;
	if (T < 0.f || T > AnnouncementDuration) return 0.f;
	const float FadeIn = FMath::Clamp(T / 0.25f, 0.f, 1.f);
	const float FadeOut = FMath::Clamp((AnnouncementDuration - T) / 0.8f, 0.f, 1.f);
	return FMath::Min(FadeIn, FadeOut);
}

float ACBGameMode::GetXpFraction() const
{
	return FMath::Clamp(float(Xp) / FMath::Max(1, CBData::XpForLevel(Level)), 0.f, 1.f);
}

float ACBGameMode::GetReviveLeft() const
{
	return ReviveAt > 0.f ? FMath::Max(0.f, ReviveAt - GetWorld()->GetTimeSeconds()) : -1.f;
}

FString ACBGameMode::Clock(float Seconds) const
{
	const int32 S = FMath::Max(0, FMath::CeilToInt(Seconds));
	return FString::Printf(TEXT("%02d:%02d"), S / 60, S % 60);
}

TArray<ACBZombie*> ACBGameMode::GetMarkedZombies() const
{
	TArray<ACBZombie*> R;
	for (const TWeakObjectPtr<ACBZombie>& Z : Marked)
	{
		if (Z.IsValid() && !Z->IsDead()) R.Add(Z.Get());
	}
	if (FinalBoss.IsValid() && !FinalBoss->IsDead()) R.AddUnique(FinalBoss.Get());
	return R;
}

// ------------------------------------------------------------------ scaling

float ACBGameMode::HpMul() const
{
	return Diff.Hp * CBData::ZombieHpMul(Wave) * CBData::LateHpMul(SimTime / 60.f) * MutHp;
}

float ACBGameMode::DmgMul() const
{
	// A24.2: early waves hit softer (70 % at wave 1-2 rising to full at wave 8), solo a little softer still
	const float WaveSoft = FMath::GetMappedRangeValueClamped(FVector2D(2.f, 8.f), FVector2D(0.7f, 1.f), static_cast<float>(Wave));
	const float Solo = GetWorld()->GetNumPlayerControllers() <= 1 ? 0.9f : 1.f;
	return Diff.Dmg * CBData::EarlyDamageMul(SimTime) * CBData::LateDamageMul(SimTime / 60.f) * MutDmg * WaveSoft * Solo;
}

float ACBGameMode::SpeedMul() const
{
	return Diff.Speed * CBData::LateSpeedMul(SimTime / 60.f) * MutSpeed * (bHorde ? CBData::HordeSpeedMul(Wave) : 1.f);
}

float ACBGameMode::CountModeMul() const
{
	switch (Mode)
	{
	case ECBMode::Blitz:   return 1.5f;
	case ECBMode::Boss:    return 0.6f;
	case ECBMode::Hunt:    return 0.75f;
	case ECBMode::Siege:   return 1.2f;
	case ECBMode::Defense: return 1.1f;
	default:               return 1.f;
	}
}

// ------------------------------------------------------------------ tick

void ACBGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bMenu || bGameOver) return;

	const float Now = GetWorld()->GetTimeSeconds();
	if (ReviveAt > 0.f && Now >= ReviveAt)
	{
		ReviveAt = -1.f;
		if (ACBCharacter* C = GetPlayer())
		{
			C->Revive();
			Announce(FString::Printf(TEXT("AYA\u011EA KALKTIN  //  %d D\u0130R\u0130LME KALDI"), RevivesLeft), 3.f);
		}
	}

	CBLampShadows::Tick(GetWorld(), UGameplayStatics::GetPlayerPawn(this, 0));
	if (CBBounds::Tick(GetWorld())) Announce(TEXT("HAR\u0130TA SINIRI"), 1.6f);
	CBCollapse::Tick(GetWorld(), UGameplayStatics::GetPlayerPawn(this, 0), DeltaSeconds);
	SimTime += DeltaSeconds;
	TickDirector(DeltaSeconds);
	TickMode(DeltaSeconds);
	DamageObjectivesFromZombies(DeltaSeconds);
	if (Mode == ECBMode::Darkness) ApplyDarkness(DeltaSeconds);
}

void ACBGameMode::TickDirector(float Dt)
{
	if (bDirectorPaused) return;

	const int32 NewWave = FMath::FloorToInt(SimTime / CBData::WaveSeconds) + 1;
	const float IntoWave = FMath::Fmod(SimTime, CBData::WaveSeconds);
	if (!bHordeWarned && CBData::IsHordeWave(NewWave + 1) && IntoWave > CBData::WaveSeconds - CBData::HordeWarnSeconds)
	{
		bHordeWarned = true;
		Announce(TEXT("S\u00DCR\u00DC YAKLA\u015EIYOR"), 3.f);
	}
	if (NewWave != Wave)
	{
		Wave = NewWave;
		bHordeWarned = false;
		bHorde = CBData::IsHordeWave(Wave);
		if (bHorde)
		{
			HordeBudgetLeft = FMath::RoundToInt(CBData::WaveBudget(Wave) * Diff.Count * MutCount);
			Announce(FString::Printf(TEXT("DALGA %d  //  S\u00DCR\u00DC SALDIRISI"), Wave), 4.f);
			UCBAudio::Play2D(this, TEXT("zombie/boss_roar"), 0.6f, 0.8f);
		}
		else
		{
			HordeBudgetLeft = 0;
			Announce(FString::Printf(TEXT("DALGA %d"), Wave), 2.5f);
		}
	}

	const int32 Target = CBData::AliveTarget(SimTime, Wave, Diff.Count * MutCount * (GetWorld()->GetNumPlayerControllers() <= 1 ? 0.85f : 1.f), CountModeMul()); // A24.2: solo crowd -15 %
	const int32 Cap = FMath::Min(HardAliveCap, Target + (bHorde ? CBData::AliveSlack(Wave, true) : 0));
	if (Alive >= Cap) return;

	SpawnAccum += CBData::SpawnRate(SimTime, Wave, bHorde) * Dt * (Mode == ECBMode::Blitz ? 1.4f : 1.f);
	int32 Guard = 4;
	while (SpawnAccum >= 1.f && Alive < Cap && Guard-- > 0)
	{
		SpawnAccum -= 1.f;
		if (bHorde && HordeBudgetLeft > 0) --HordeBudgetLeft;
		TrySpawnZombie(CBData::RollZombieKind(Wave, bHorde));
	}
}

// ------------------------------------------------------------------ spawning

/** A28: inside a closed building the "must see the sky" rule finds nothing: take reachable nav mesh points instead.
 *  bHidden = the point must not be in the player's direct view. */
static bool CBIndoorPoint(UWorld* World, const FVector& Origin, float MinD, float MaxD, const AActor* HideFrom, FVector& Out)
{
	UNavigationSystemV1* Nav = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
	if (!Nav) return false;
	FVector Best = FVector::ZeroVector;
	float BestD = -1.f;
	for (int32 Try = 0; Try < 24; ++Try)
	{
		FNavLocation L;
		if (!Nav->GetRandomReachablePointInRadius(Origin, MaxD, L)) continue;
		const float D = FVector::Dist2D(L.Location, Origin);
		bool bSeen = false;
		if (HideFrom)
		{
			FHitResult Hit;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(CBIndoorSee), false, HideFrom);
			bSeen = !World->LineTraceSingleByChannel(Hit, HideFrom->GetActorLocation() + FVector(0.f, 0.f, 60.f), L.Location + FVector(0.f, 0.f, 90.f), ECC_Visibility, Q);
		}
		if (D >= MinD && !bSeen) { Out = L.Location; return true; }
		const float Score = D - (bSeen ? 1500.f : 0.f); // nothing perfect in a short corridor: the farthest hidden one
		if (Score > BestD && D > 350.f) { BestD = Score; Best = L.Location; }
	}
	if (Best.IsZero()) return false;
	Out = Best;
	return true;
}

bool ACBGameMode::FindSpawnPoint(FVector& OutLocation, const FVector* Near) const
{
	const ACBCharacter* Player = GetAnyLivingPlayer();
	if (!Player && !Near) return false;

	const FVector Origin = Near ? *Near : Player->GetActorLocation();
	if (CBData::IsAuthored(GetWorld()))
	{
		if (!CBIndoorPoint(GetWorld(), Origin, Near ? 300.f : 1200.f, Near ? 1400.f : 6000.f, Player, OutLocation)) return false;
		OutLocation.Z += 100.f;
		return true;
	}
	const FVector Facing = Player ? Player->GetActorForwardVector().GetSafeNormal2D() : FVector::ForwardVector;
	const float MinD = Near ? 500.f : MinSpawnDistance;
	const float MaxD = Near ? 1400.f : MaxSpawnDistance;
	const float RefZ = Player ? Player->GetActorLocation().Z : Origin.Z;

	for (int32 Attempt = 0; Attempt < 14; ++Attempt)
	{
		const float Angle = FMath::FRandRange(0.f, 2.f * PI);
		const FVector Dir(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
		// prefer spawning outside the camera's view
		if (!Near && Attempt < 9 && FVector::DotProduct(Dir, Facing) > 0.35f) continue;

		FVector Candidate = Origin + Dir * FMath::FRandRange(MinD, MaxD);
		if (bArenaBuilt)
		{
			const float Lim = ArenaHalfExtent - 300.f;
			Candidate.X = FMath::Clamp(Candidate.X, -Lim, Lim);
			Candidate.Y = FMath::Clamp(Candidate.Y, -Lim, Lim);
		}

		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(CBSpawn), false);
		const FVector Top = Candidate + FVector(0.f, 0.f, 1500.f);
		const FVector Bottom = Candidate - FVector(0.f, 0.f, 4000.f);
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Top, Bottom, ECC_Visibility, Params)) continue;
		if (Hit.ImpactNormal.Z < 0.7f) continue;
		if (Cast<APawn>(Hit.GetActor())) continue;
		if (Hit.ImpactPoint.Z > RefZ + 250.f) continue; // roof / container top
		if (Hit.ImpactPoint.Z < RefZ - 1200.f) continue; // pit / water below the map
		// not inside a closed building: the point must see the sky
		FHitResult Up;
		if (GetWorld()->LineTraceSingleByChannel(Up, Hit.ImpactPoint + FVector(0.f, 0.f, 60.f), Hit.ImpactPoint + FVector(0.f, 0.f, 3000.f), ECC_Visibility, Params)) continue;

		OutLocation = Hit.ImpactPoint + FVector(0.f, 0.f, 100.f);
		return true;
	}
	return false;
}

/** A42: tall foliage (trees) whose trunk stands within Radius of P */
static int32 CBTreesAt(UWorld* World, const FVector& P, float Radius)
{
	int32 N = 0;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (!It->GetClass()->GetName().Contains(TEXT("InstancedFoliageActor"))) continue; // by name: no module dependency
		TInlineComponentArray<UInstancedStaticMeshComponent*> Comps(*It);
		for (const UInstancedStaticMeshComponent* C : Comps)
		{
			const UStaticMesh* M = C->GetStaticMesh();
			if (!M || M->GetBoundingBox().GetSize().Z < 300.0 || !C->Bounds.GetBox().ExpandBy(Radius).IsInsideXY(P)) continue;
			for (const int32 i : C->GetInstancesOverlappingSphere(P, Radius, true))
			{
				FTransform T;
				if (C->GetInstanceTransform(i, T, true) && FVector::Dist2D(T.GetLocation(), P) < Radius) ++N;
			}
		}
	}
	return N;
}

bool ACBGameMode::FindObjectivePoint(FVector& Out, float MinDist, float MaxDist, const FVector* From) const
{
	const FVector Origin = From ? *From : HomeLocation;
	if (CBData::IsAuthored(GetWorld()))
	{
		// A42: not in a thicket (the opened village is half forest)
		const bool bWoods = GetWorld()->GetMapName().Contains(TEXT("MedievalVillage"));
		int32 Fewest = MAX_int32;
		FVector Clear = FVector::ZeroVector;
		for (int32 Try = 0; Try < (bWoods ? 24 : 1); ++Try)
		{
			if (!CBIndoorPoint(GetWorld(), Origin, MinDist * 0.75f, FMath::Max(1500.f, MaxDist) * (Try > 10 ? 1.6f : 1.f), nullptr, Out)) continue;
			if (!bWoods) return true;
			const int32 Trees = CBTreesAt(GetWorld(), Out, 480.f);
			if (Trees < Fewest) { Fewest = Trees; Clear = Out; }
			if (Fewest == 0) break;
		}
		if (Fewest < MAX_int32) { Out = Clear; return true; }
		// A29: the nav mesh is still being built when a run starts; "Out = Origin" put the generator on top of the player.
		// Free ground in plain view of the origin instead.
		FCollisionQueryParams Q(SCENE_QUERY_STAT(CBObjView), false);
		if (const ACBCharacter* P = GetAnyLivingPlayer()) Q.AddIgnoredActor(P);
		float BestD = 0.f;
		const float Turn = FMath::FRandRange(0.f, 360.f);
		for (int32 k = 0; k < 32; ++k)
		{
			const FVector Dir = FRotator(0.f, Turn + k * 360.f / 32.f, 0.f).Vector();
			for (const float Eye : { 30.f, 160.f })
			{
				const FVector EyeAt = Origin + FVector(0.f, 0.f, Eye);
				const float Want = FMath::FRandRange(MinDist, FMath::Max(MinDist + 50.f, FMath::Min(MaxDist, 3000.f)));
				FHitResult Side, Down;
				const bool bHit = GetWorld()->SweepSingleByChannel(Side, EyeAt, EyeAt + Dir * (Want + 120.f), FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(35.f), Q);
				const float D = bHit ? Side.Distance - 160.f : Want;
				if (D < 280.f || D <= BestD) continue;
				if (!GetWorld()->LineTraceSingleByChannel(Down, EyeAt + Dir * D, EyeAt + Dir * D - FVector(0.f, 0.f, 900.f), ECC_Visibility, Q) || Down.ImpactNormal.Z < 0.8f) continue;
				BestD = D;
				Out = Down.ImpactPoint;
			}
			if (BestD >= MinDist) break;
		}
		if (BestD > 0.f) return true;
		Out = Origin + FVector(450.f, 0.f, 0.f);
		return false;
	}
	for (int32 Attempt = 0; Attempt < 60; ++Attempt)
	{
		const float Angle = FMath::FRandRange(0.f, 2.f * PI);
		FVector C = Origin + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * FMath::FRandRange(MinDist, MaxDist);
		if (bArenaBuilt)
		{
			const float Lim = ArenaHalfExtent - 500.f;
			C.X = FMath::Clamp(C.X, -Lim, Lim);
			C.Y = FMath::Clamp(C.Y, -Lim, Lim);
		}
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(CBObjPoint), false);
		if (!GetWorld()->LineTraceSingleByChannel(Hit, C + FVector(0.f, 0.f, 1500.f), C - FVector(0.f, 0.f, 4000.f), ECC_Visibility, Params)) continue;
		if (Hit.ImpactNormal.Z < 0.85f || Cast<APawn>(Hit.GetActor())) continue;
		if (FMath::Abs(Hit.ImpactPoint.Z - HomeLocation.Z) > 400.f) continue;
		// open sky and some free room around it
		FHitResult Up;
		if (GetWorld()->LineTraceSingleByChannel(Up, Hit.ImpactPoint + FVector(0.f, 0.f, 60.f), Hit.ImpactPoint + FVector(0.f, 0.f, 2500.f), ECC_Visibility, Params)) continue;
		bool bTight = false;
		for (int32 k = 0; k < 4 && !bTight; ++k)
		{
			const FVector D = FVector(FMath::Cos(k * HALF_PI), FMath::Sin(k * HALF_PI), 0.f) * 260.f;
			FHitResult Side;
			bTight = GetWorld()->LineTraceSingleByChannel(Side, Hit.ImpactPoint + FVector(0.f, 0.f, 80.f), Hit.ImpactPoint + D + FVector(0.f, 0.f, 80.f), ECC_Visibility, Params);
		}
		if (bTight && Attempt < 45) continue;
		Out = Hit.ImpactPoint;
		return true;
	}
	Out = Origin + FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 0.f).GetSafeNormal() * MinDist;
	return false;
}

ACBZombie* ACBGameMode::TrySpawnZombie(ECBZombieKind Kind, const FVector* Near, float HpExtra)
{
	FVector Loc;
	if (!FindSpawnPoint(Loc, Near)) return nullptr;

	const ACBCharacter* Player = GetAnyLivingPlayer();
	const FRotator Rot = Player ? (Player->GetActorLocation() - Loc).GetSafeNormal2D().Rotation() : FRotator::ZeroRotator;
	const FTransform Xf(Rot, Loc + FVector(0.f, 0.f, (Kind == ECBZombieKind::Boss ? 60.f : 0.f)));

	UClass* Cls = ZombieClass ? ZombieClass.Get() : ACBZombie::StaticClass();
	ACBZombie* Z = GetWorld()->SpawnActorDeferred<ACBZombie>(Cls, Xf, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding);
	if (!Z) return nullptr;
	Z->InitZombieScaled(Kind, Wave, HpMul() * HpExtra, DmgMul(), SpeedMul());
	UGameplayStatics::FinishSpawningActor(Z, Xf);
	if (!IsValid(Z)) return nullptr;
	if (MutScale > 1.01f) Z->SetActorScale3D(Z->GetActorScale3D() * MutScale);
	++Alive;
	return Z;
}

void ACBGameMode::SpawnKindMinions(ECBZombieKind K, const FVector& At, int32 Count, int32 InWave, float HpScale)
{
	// A23.4: splitter / larva brood: minions of a given kind (no xp, don't count for the wave)
	for (int32 i = 0; i < Count && Alive < HardAliveCap; ++i)
	{
		const FVector P = At + FVector(FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(-120.f, 120.f), 40.f);
		const FTransform Xf(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), P);
		ACBZombie* Z = GetWorld()->SpawnActorDeferred<ACBZombie>(ZombieClass ? ZombieClass.Get() : ACBZombie::StaticClass(), Xf, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding);
		if (!Z) continue;
		Z->InitZombieScaled(K, InWave, HpMul() * HpScale, DmgMul(), SpeedMul());
		Z->bMinion = true;
		UGameplayStatics::FinishSpawningActor(Z, Xf);
		if (IsValid(Z)) ++Alive;
	}
}

void ACBGameMode::SpawnMinions(const FVector& At, int32 Count, int32 InWave)
{
	for (int32 i = 0; i < Count && Alive < HardAliveCap; ++i)
	{
		FVector P = At + FVector(FMath::FRandRange(-150.f, 150.f), FMath::FRandRange(-150.f, 150.f), 40.f);
		const FTransform Xf(FRotator::ZeroRotator, P);
		ACBZombie* Z = GetWorld()->SpawnActorDeferred<ACBZombie>(ZombieClass ? ZombieClass.Get() : ACBZombie::StaticClass(), Xf, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding);
		if (!Z) continue;
		Z->InitZombieScaled(ECBZombieKind::Crawler, InWave, HpMul() * 0.6f, DmgMul(), SpeedMul());
		Z->bMinion = true;
		UGameplayStatics::FinishSpawningActor(Z, Xf);
		if (IsValid(Z)) ++Alive;
	}
}

ACBZombie* ACBGameMode::SpawnBossNow(const FString& Why)
{
	ACBZombie* B = nullptr;
	for (int32 i = 0; i < 6 && !B; ++i) B = TrySpawnZombie(ECBZombieKind::Boss, nullptr, 1.f);
	if (B)
	{
		Marked.Add(B);
		Announce(Why, 4.f);
		UCBAudio::Play2D(this, TEXT("zombie/boss_roar"), 0.9f);
	}
	return B;
}

// ------------------------------------------------------------------ kills / xp

void ACBGameMode::NotifyZombieKilled(ACBZombie* Zombie)
{
	Alive = FMath::Max(0, Alive - 1);
	if (!Zombie) return;
	UCBAudio::Play2D(this, TEXT("combat/kill"), 0.35f);
	if (bGameOver || bMenu) return;
	if (Zombie->bMinion)
	{
		ACBPickup::Drop(GetWorld(), Zombie->GetActorLocation() - FVector(0.f, 0.f, 40.f), ECBPickupKind::Xp, 1);
		return;
	}
	++Kills;
	CreditsEarned += FMath::RoundToInt(Zombie->GetXp() * Diff.Reward);
	// web arena.ts: every kill drops a sample (XP) + rollItemDrop loot
	{
		const FVector At = Zombie->GetActorLocation() - FVector(0.f, 0.f, 40.f);
		ACBPickup::Drop(GetWorld(), At, ECBPickupKind::Xp, Zombie->GetXp());
		const float R = FMath::FRand();
		const ECBZombieKind K = Zombie->GetKind();
		ECBPickupKind Item = ECBPickupKind::Xp;
		bool bItem = false;
		if (K == ECBZombieKind::Boss || K == ECBZombieKind::Giant)      { bItem = true; Item = R < 0.35f ? ECBPickupKind::Armor : (R < 0.7f ? ECBPickupKind::Medkit : ECBPickupKind::Ammo); }
		else if (K == ECBZombieKind::Tank || K == ECBZombieKind::Riot || K == ECBZombieKind::Charger || K == ECBZombieKind::Armored || K == ECBZombieKind::Alpha) { bItem = R < 0.65f; Item = R < 0.22f ? ECBPickupKind::Armor : (R < 0.45f ? ECBPickupKind::Ammo : ECBPickupKind::Scrap); }
		else if (K == ECBZombieKind::Acid || K == ECBZombieKind::Bloater) { bItem = R < 0.55f; Item = R < 0.25f ? ECBPickupKind::Medkit : (R < 0.4f ? ECBPickupKind::Ammo : ECBPickupKind::Scrap); }
		else { bItem = R < 0.26f; Item = R < 0.13f ? ECBPickupKind::Ammo : (R < 0.17f ? ECBPickupKind::Medkit : ECBPickupKind::Scrap); }
		if (bItem) ACBPickup::Drop(GetWorld(), At, Item, Item == ECBPickupKind::Scrap ? FMath::RandRange(4, 12) : 1);
	}

	if (Zombie->IsBoss())
	{
		++BossKills;
		if (Mode == ECBMode::Blitz)
		{
			ModeDuration += 25.f;
			Announce(TEXT("BOSS \u0130ND\u0130  //  +25 SN"), 2.5f);
		}
	}
	if (FinalBoss.IsValid() && FinalBoss.Get() == Zombie)
	{
		FinalBoss.Reset();
		if (bFinalBoss) Win(TEXT("SON BOSS \u0130ND\u0130R\u0130LD\u0130"));
	}
	Marked.RemoveAll([Zombie](const TWeakObjectPtr<ACBZombie>& Z) { return !Z.IsValid() || Z.Get() == Zombie; });


}

void ACBGameMode::AddXp(int32 Amount)
{
	Xp += Amount;
	while (Xp >= CBData::XpForLevel(Level))
	{
		Xp -= CBData::XpForLevel(Level);
		++Level;
		++PendingLevelUps;
		UCBAudio::Play2D(this, TEXT("ui/levelup"), 0.8f);
	}
	if (PendingLevelUps > 0 && Cards.Num() == 0)
	{
		RollCards();
		if (ACBPlayerController* PC = Cast<ACBPlayerController>(GetWorld()->GetFirstPlayerController())) PC->ShowLevelUp();
	}
}

void ACBGameMode::RollCards()
{
	Cards.Reset();
	ACBCharacter* C = GetPlayer();
	TArray<FCBCard> Pool;
	if (C && C->Abilities)
	{
		for (int32 s = 0; s < 3; ++s)
		{
			if (RunBonus[s] >= 3) continue;
			const FCBAbilityDef& D = C->Abilities->GetDef(s);
			FCBCard K;
			K.Type = s;
			K.Title = FString::Printf(TEXT("%s  Sv.%d"), *D.Name, C->Abilities->GetLevel(s) + 1);
			K.Desc = TEXT("+%16 g\u00FC\u00E7, +%8 alan/s\u00FCre, -%6 bekleme");
			K.Color = D.Color;
			Pool.Add(K);
			Pool.Add(K); // abilities are twice as likely, like the web deck
		}
	}
	auto Perk = [&Pool](int32 Type, const TCHAR* Title, const TCHAR* Desc, const FLinearColor& Col)
	{
		FCBCard K; K.Type = Type; K.Title = Title; K.Desc = Desc; K.Color = Col; Pool.Add(K);
	};
	Perk(10, TEXT("A\u011F\u0131r Mermi"), TEXT("Silah hasar\u0131 +%12"), FLinearColor(1.f, 0.35f, 0.25f));
	Perk(11, TEXT("Tetik Disiplini"), TEXT("At\u0131\u015F h\u0131z\u0131 +%10"), FLinearColor(1.f, 0.65f, 0.2f));
	Perk(12, TEXT("Sa\u011Flam B\u00FCnye"), TEXT("Maksimum can +20"), FLinearColor(0.4f, 1.f, 0.5f));
	Perk(13, TEXT("Hafif Te\u00E7hizat"), TEXT("Hareket h\u0131z\u0131 +%6"), FLinearColor(0.4f, 0.8f, 1.f));
	Perk(14, TEXT("H\u0131zl\u0131 Eller"), TEXT("\u015Earj\u00F6r de\u011Fi\u015Ftirme -%12 s\u00FCre"), FLinearColor(0.9f, 0.9f, 0.5f));
	Perk(15, TEXT("Kevlar"), TEXT("Z\u0131rh +15"), FLinearColor(0.6f, 0.7f, 0.8f));
	Perk(16, TEXT("Taktik E\u011Fitim"), TEXT("Yetenek g\u00FCc\u00FC +%10"), FLinearColor(0.8f, 0.5f, 1.f));
	Perk(17, TEXT("So\u011Fukkanl\u0131l\u0131k"), TEXT("Yetenek bekleme -%8"), FLinearColor(0.5f, 0.9f, 0.9f));
	Perk(18, TEXT("Sahra \u0130lk Yard\u0131m"), TEXT("Can\u0131n tamamen dolar"), FLinearColor(0.95f, 0.95f, 0.95f));

	while (Cards.Num() < 3 && Pool.Num() > 0)
	{
		const int32 i = FMath::RandRange(0, Pool.Num() - 1);
		const FCBCard K = Pool[i];
		Cards.Add(K);
		Pool.RemoveAll([&K](const FCBCard& P) { return P.Type == K.Type; });
	}
}

void ACBGameMode::PickCard(int32 Index)
{
	if (!Cards.IsValidIndex(Index)) return;
	const FCBCard K = Cards[Index];
	Cards.Reset();
	PendingLevelUps = FMath::Max(0, PendingLevelUps - 1);

	if (ACBCharacter* C = GetPlayer())
	{
		switch (K.Type)
		{
		case 0: case 1: case 2: RunBonus[K.Type] = FMath::Min(3, RunBonus[K.Type] + 1); ApplyRunLevels(); break;
		case 10: C->BonusDamage *= 1.12f; break;
		case 11: C->BonusFireRate *= 1.1f; break;
		case 12: C->BonusMaxHealth += 20.f; C->RefreshMaxHealth(); break;
		case 13: C->BonusMove *= 1.06f; break;
		case 14: C->BonusReload *= 0.88f; break;
		case 15: C->BonusArmor += 15.f; break;
		case 16: if (C->Abilities) C->Abilities->PowerBonus *= 1.1f; break;
		case 17: if (C->Abilities) C->Abilities->CooldownBonus *= 0.92f; break;
		case 18: C->HealFraction(1.f); break;
		default: break;
		}
	}
	if (PendingLevelUps > 0) RollCards();
}

void ACBGameMode::ApplyRunLevels()
{
	ACBCharacter* C = GetPlayer();
	if (!C || !C->Abilities || !Profile) return;
	const FString OpId = CBData::OperatorId(C->GetOperator());
	for (int32 s = 0; s < 3; ++s)
	{
		C->Abilities->SetLevel(s, Profile->GetAbilityLevel(OpId, s) + RunBonus[s]);
	}
}

// ------------------------------------------------------------------ death / end

void ACBGameMode::NotifyPlayerDied(ACBCharacter* Player)
{
	if (bGameOver || bMenu) return;
	if (RevivesLeft > 0)
	{
		--RevivesLeft;
		ReviveAt = GetWorld()->GetTimeSeconds() + 4.f;
		Announce(TEXT("A\u011EIR YARALI  //  AYA\u011EA KALKIYORSUN"), 3.5f);
		return;
	}
	if (!GetAnyLivingPlayer()) Lose(TEXT("S\u0130NYAL KAYBOLDU"));
}

void ACBGameMode::Win(const FString& Why)
{
	if (bGameOver) return;
	bVictory = true;
	CreditsEarned += FMath::RoundToInt(250.f * Diff.Reward);
	Announce(FString::Printf(TEXT("G\u00D6REV TAMAMLANDI  //  %s"), *Why), 9999.f);
	UCBAudio::Play2D(this, TEXT("ui/levelup"), 1.f, 0.8f);
	EndRun();
}

void ACBGameMode::Lose(const FString& Why)
{
	if (bGameOver) return;
	bVictory = false;
	Announce(FString::Printf(TEXT("%s  //  DALGA %d  //  %d \u00D6L\u00DC"), *Why, Wave, Kills), 9999.f);
	EndRun();
}

void ACBGameMode::EndRun()
{
	bGameOver = true;
	if (Profile)
	{
		Profile->Credits += CreditsEarned;
		Profile->TotalKills += Kills;
		Profile->BestWave = FMath::Max(Profile->BestWave, Wave);
		Profile->Save();
	}
	if (ACBPlayerController* PC = Cast<ACBPlayerController>(GetWorld()->GetFirstPlayerController())) PC->ShowEndScreen();
}

void ACBGameMode::RestartRun()
{
	const FString LevelName = UGameplayStatics::GetCurrentLevelName(this, true);
	UGameplayStatics::OpenLevel(this, FName(*LevelName), true, FString::Printf(TEXT("play=1?mode=%s?diff=%d"), *ModeDef.Id, static_cast<int32>(Difficulty)));
}

void ACBGameMode::BackToMenu()
{
	if (!bGameOver && Profile)
	{
		// leaving mid-run still banks what was earned
		Profile->Credits += CreditsEarned;
		Profile->TotalKills += Kills;
		Profile->Save();
	}
	const FString LevelName = UGameplayStatics::GetCurrentLevelName(this, true);
	UGameplayStatics::OpenLevel(this, FName(*LevelName), true, TEXT(""));
}

void ACBGameMode::StartFromMenu()
{
	// Prefer the local PC's profile (lobby writes MapId/ModeId there).
	if (ACBPlayerController* PC = Cast<ACBPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		if (UCBProfile* P = PC->GetProfile()) Profile = P;
	}
	if (!Profile) Profile = UCBProfile::Load();
	Profile->Save();
	const FString LevelPath = CBData::MapPath(Profile->MapId);
	UE_LOG(LogTemp, Log, TEXT("COOMBIE: StartFromMenu -> %s (mode=%s diff=%d)"), *LevelPath, *Profile->ModeId, Profile->Difficulty);
	UGameplayStatics::OpenLevel(this, FName(*LevelPath), true,
		FString::Printf(TEXT("play=1?mode=%s?diff=%d"), *Profile->ModeId, Profile->Difficulty));
}

// A26: the window frames / sills / parapets were hidden in every run (old floating-board bug); rebuilt maps have them right
static TAutoConsoleVariable<int32> CVarShowFacade(TEXT("cb.world.Facade"), 1, TEXT("1 = show merged window frames and parapets, 0 = hide them (old behaviour)"));
static TAutoConsoleVariable<int32> CVarWorldShadows(TEXT("cb.world.Shadows"), 1, TEXT("1 = world geometry casts shadows, 0 = none (old behaviour)"));

void ACBGameMode::ApplyRenderBudget()
{
	// Procedural maps are thousands of non-Nanite BasicShapes \u2014 keep them out of VSM marking,
	// drop volumetric fog overdraw, and cap Lumen/RT pressure that washes out walls/windows.
	auto SetCVar = [](const TCHAR* Name, float Value)
	{
		if (IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			CVar->Set(Value, ECVF_SetByCode);
		}
	};
	CBGraphics::SetAuthoredMap(CBData::IsAuthored(GetWorld()));
	SetCVar(TEXT("r.Shadow.Virtual.MarkCoarsePagesLocal"), 0.f);
	SetCVar(TEXT("r.Shadow.Virtual.MaxPhysicalPages"), 8192.f);
	SetCVar(TEXT("r.Shadow.Virtual.AllowScreenOverflowMessages"), 0.f);
	SetCVar(TEXT("r.Shadow.Virtual.Stats.Visible"), 0.f);
	// A12.3: Ultra/Cinematic may enable Lumen HRT; cheaper presets keep software path
	SetCVar(TEXT("r.Lumen.HardwareRayTracing"), CBGraphics::HardwareRayTracing() ? 1.f : 0.f);
	SetCVar(TEXT("r.RayTracing.ForceAllRayTracingEffects"), 0.f);
	SetCVar(TEXT("r.DefaultFeature.MotionBlur"), 0.f);
	if (GEngine) GEngine->bEnableOnScreenDebugMessages = false;
	if (bMenu)
	{
		// Lobby sits inside L_City \u2014 kill GI/shadows so warnings and muddy city stop covering the stage.
		SetCVar(TEXT("r.ShadowQuality"), 0.f);
		SetCVar(TEXT("r.DynamicGlobalIlluminationMethod"), 0.f);
		SetCVar(TEXT("r.ReflectionMethod"), 0.f);
		SetCVar(TEXT("r.Lumen.DiffuseIndirect.Allow"), 0.f);
		SetCVar(TEXT("r.Lumen.Reflections.Allow"), 0.f);
		SetCVar(TEXT("r.SkyLight.RealTimeReflectionCapture"), 0.f);
		SetCVar(TEXT("r.BloomQuality"), 1.f);
		SetCVar(TEXT("r.EyeAdaptationQuality"), 0.f);
	}

	// Generated maps stacked each road patch a little higher than the last; on big maps the asphalt ended up
	// 20-50 cm above the walkable ground and everybody waded through it. Flatten the decorative road layers
	// towards Z=0 (keeps their stacking order, so no z-fighting). The generator is fixed for future builds.
	if (UWorld* W = GetWorld())
	{
		for (TActorIterator<AStaticMeshActor> It(W); It; ++It)
		{
			UStaticMeshComponent* C = It->GetStaticMeshComponent();
			const UStaticMesh* M = C ? C->GetStaticMesh() : nullptr;
			if (!M) continue;
			const FString N = M->GetName();
			if (!N.Contains(TEXT("_patches")) && !N.Contains(TEXT("_dashes"))) continue;
			FBox B = C->Bounds.GetBox();
			if (B.Max.Z < 8.f) continue; // already flat
			C->SetMobility(EComponentMobility::Movable);
			const float K = FMath::Clamp(6.f / FMath::Max(1.f, B.Max.Z), 0.02f, 1.f);
			FTransform T = It->GetActorTransform();
			FVector L = T.GetLocation(); L.Z *= K;
			FVector Sc = T.GetScale3D(); Sc.Z *= K;
			It->SetActorLocation(L);
			It->SetActorScale3D(Sc);
			UE_LOG(LogTemp, Log, TEXT("COOMBIE: flattened %s (top %.1f cm -> %.1f)"), *N, B.Max.Z, B.Max.Z * K);
		}
	}

	// graphics preset on top of the budget (TSR, Lumen in runs, volumetric fog, shadow resolution)
	CBGraphics::SetInMenu(bMenu);
	CBGraphics::Apply(CBGraphics::Current());

	UWorld* World = GetWorld();
	if (!World) return;
	if (!bMenu && CBData::IsIndoor(World)) return; // A28: authored lights, fog, windows and rubble "patches" stay as they are
	for (TActorIterator<AExponentialHeightFog> It(World); It; ++It)
	{
		if (UExponentialHeightFogComponent* FC = It->GetComponent())
		{
			FC->SetFogDensity(FMath::Min(FC->FogDensity, bMenu ? 0.008f : 0.022f));
			FC->SetFogMaxOpacity(FMath::Min(FC->FogMaxOpacity, 0.85f));
			// A26: the presets switched the cvar on but no map's fog was volumetric, so lights never had beams
			FC->SetVolumetricFog(!bMenu && CBGraphics::VolumetricFog());
			FC->SetVolumetricFogExtinctionScale(0.35f);
			if (bMenu) It->SetActorHiddenInGame(true);
		}
	}
	// Keep a single sun; the generator also spawns a rim directional that trips ForwardShadingPriority.
	TArray<ADirectionalLight*> DirLights;
	for (TActorIterator<ADirectionalLight> It(World); It; ++It) DirLights.Add(*It);
	DirLights.Sort([](const ADirectionalLight& A, const ADirectionalLight& B)
	{
		const ULightComponent* LA = A.GetLightComponent();
		const ULightComponent* LB = B.GetLightComponent();
		return (LA ? LA->Intensity : 0.f) > (LB ? LB->Intensity : 0.f);
	}); // TArray<A*> Sort derefs to A& in UE
	for (int32 i = 0; i < DirLights.Num(); ++i)
	{
		UDirectionalLightComponent* C = Cast<UDirectionalLightComponent>(DirLights[i]->GetLightComponent());
		if (!C) continue;
		if (i == 0 && !bMenu)
		{
			if (C->Mobility != EComponentMobility::Movable) C->SetMobility(EComponentMobility::Movable);
			C->SetVisibility(true);
			C->SetCastShadows(true);
			C->SetAtmosphereSunLight(true);
			C->ForwardShadingPriority = 1;
		}
		else
		{
			// Destroy extras \u2014 hiding alone still trips the ForwardShadingPriority viewport warning.
			C->SetVisibility(false);
			C->SetCastShadows(false);
			C->SetAtmosphereSunLight(false);
			C->ForwardShadingPriority = 0;
			C->SetVolumetricScatteringIntensity(0.f);
			DirLights[i]->Destroy();
		}
	}

	const bool bAuthored = !bMenu && CBData::IsAuthored(World); // A29: its windows, parapets and patches are meant to be there
	for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
	{
		if (bAuthored) break;
		// const FString Folder = It->GetFolderPath().ToString();
		const FString Label = It->GetActorNameOrLabel();
		UStaticMeshComponent* SMC = It->GetStaticMeshComponent();
		// A26: the maps used a WALL lantern (street_lamp_02) as the street lamp - it hung in the air without a post
		if (SMC && !bMenu && SMC->GetStaticMesh() && SMC->GetStaticMesh()->GetName().StartsWith(TEXT("street_lamp_02")))
		{
			if (UStaticMesh* Post = CBProps::Load(TEXT("street_lamp_01")))
			{
				SMC->SetMobility(EComponentMobility::Movable);
				SMC->EmptyOverrideMaterials();
				SMC->SetStaticMesh(Post);
				It->SetActorScale3D(FVector(1.35f)); // lantern at 4.5 m, where the map's light sits
				It->SetActorLocation(FVector(It->GetActorLocation().X, It->GetActorLocation().Y, 0.f));
				It->SetActorRotation(FRotator(0.f, It->GetActorRotation().Yaw, 0.f));
				SMC->SetCastShadow(false);     // the light is inside the glass
				continue;
			}
		}
		// A26: every static mesh had its shadow turned off here - nothing in the world was grounded. Only the
		// flat road decals stay shadowless; the Performance preset also skips small props.
		const bool bFlat = Label.Contains(TEXT("patch"), ESearchCase::IgnoreCase) || Label.Contains(TEXT("dashes"), ESearchCase::IgnoreCase);
		if (SMC) SMC->SetCastShadow(!bMenu && !bFlat && CVarWorldShadows.GetValueOnGameThread() != 0
			&& (CBGraphics::Current() > CBGraphics::Performance || SMC->Bounds.SphereRadius > 200.f));
		if (bMenu)
		{
			It->SetActorHiddenInGame(true);
			continue;
		}
		if (CVarShowFacade.GetValueOnGameThread() != 0
			&& (Label.StartsWith(TEXT("Merged_windows")) || Label.StartsWith(TEXT("Merged_parapets")))) continue;
		// Floating black window boards + roof parapet frames are the main "black square / floating junk" bugs.
		if (Label.Contains(TEXT("window"), ESearchCase::IgnoreCase)
			|| Label.Contains(TEXT("Merged_windows"), ESearchCase::IgnoreCase)
			|| Label.Contains(TEXT("parapet"), ESearchCase::IgnoreCase)
			|| Label.Contains(TEXT("Merged_parapets"), ESearchCase::IgnoreCase)
			|| Label.Contains(TEXT("roof_frame"), ESearchCase::IgnoreCase)
			|| Label.Contains(TEXT("awning_frame"), ESearchCase::IgnoreCase))
		{
			It->SetActorHiddenInGame(true);
			continue;
		}
		// A27: these plates have no collision. They used to be LIFTED 16 cm against shimmer, so everybody waded ankle-deep
		// through the asphalt. Their tops belong 1-3 cm above the ground slab (dashes just above the road).
		if (SMC && (Label.Contains(TEXT("Merged_patches"), ESearchCase::IgnoreCase)
			|| Label.Contains(TEXT("Merged_dashes"), ESearchCase::IgnoreCase)
			|| Label.Contains(TEXT("patch"), ESearchCase::IgnoreCase)))
		{
			if (SMC->Mobility != EComponentMobility::Movable) SMC->SetMobility(EComponentMobility::Movable);
			static const FName Seated(TEXT("cb_seated"));
			if (!It->Tags.Contains(Seated))
			{
				It->Tags.Add(Seated);
				const float Drop = Label.Contains(TEXT("dashes"), ESearchCase::IgnoreCase) ? 1.7f : 2.4f;
				It->SetActorLocation(It->GetActorLocation() - FVector(0.f, 0.f, Drop));
			}
			continue;
		}
		// Dark hollow-building interior fills Z-fight with wall faces at grazing angles.
		if (SMC && Label.Contains(TEXT("Building")) && !SMC->GetCollisionEnabled())
		{
			const FVector Ext = It->GetComponentsBoundingBox(true).GetExtent();
			const float Thin = FMath::Min3(Ext.X, Ext.Y, Ext.Z);
			const float Tall = FMath::Max3(Ext.X, Ext.Y, Ext.Z);
			if (Thin > 35.f && Tall > 120.f)
			{
				It->SetActorHiddenInGame(true);
			}
		}
	}

	for (TActorIterator<ASkyLight> It(World); It; ++It)
	{
		if (USkyLightComponent* S = Cast<USkyLightComponent>(It->GetLightComponent()))
		{
			if (bMenu)
			{
				S->SetVisibility(false);
				S->SetIntensity(0.05f);
			}
			else
			{
				S->SetVisibility(true);
				if (S->Intensity < 0.5f) S->SetIntensity(1.2f);
				S->SetCastShadows(CBGraphics::Current() >= CBGraphics::Quality); // A26: sky light no longer leaks into rooms
			}
		}
	}
	for (TActorIterator<ASkyAtmosphere> It(World); It; ++It)
	{
		It->SetActorHiddenInGame(bMenu);
	}
	if (bMenu)
	{
		for (TActorIterator<APointLight> It(World); It; ++It)
		{
			// Lobby stage has its own soft fill \u2014 city sodium lamps wash the operator white.
			It->SetActorHiddenInGame(true);
			if (UPointLightComponent* L = Cast<UPointLightComponent>(It->GetLightComponent())) L->SetVisibility(false);
		}
		for (TActorIterator<ACBWeather> It(World); It; ++It)
		{
			It->SetActorHiddenInGame(true);
			It->SetActorTickEnabled(false);
		}
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			const FString N = It->GetName();
			if (N.Contains(TEXT("HDRI"), ESearchCase::IgnoreCase) || N.Contains(TEXT("SkySphere"), ESearchCase::IgnoreCase))
			{
				It->SetActorHiddenInGame(true);
			}
			// Skip destroying/hiding the lobby stage itself.
			if (It->IsA(ACBLobbyStage::StaticClass())) continue;
		}
	}
}

void ACBGameMode::TogglePause()
{
	if (ACBPlayerController* PC = Cast<ACBPlayerController>(GetWorld()->GetFirstPlayerController())) PC->TogglePauseMenu();
}

void ACBGameMode::CBMap(const FString& MapId)
{
	if (MapId.IsEmpty()) return;
	UGameplayStatics::OpenLevel(this, FName(*CBData::MapPath(MapId)), true,
		FString::Printf(TEXT("play=1?mode=%s?diff=%d"), *ModeDef.Id, static_cast<int32>(Difficulty)));
}

void ACBGameMode::CBMode(const FString& ModeId)
{
	const FString LevelName = UGameplayStatics::GetCurrentLevelName(this, true);
	UGameplayStatics::OpenLevel(this, FName(*LevelName), true, FString::Printf(TEXT("play=1?mode=%s?diff=%d"), *ModeId, static_cast<int32>(Difficulty)));
}
// ------------------------------------------------------------------ test arena

namespace
{
	AStaticMeshActor* SpawnBlock(UWorld* World, UStaticMesh* Mesh, UMaterialInterface* Mat, const FVector& Center, const FVector& SizeCm, const FLinearColor& Color, float Yaw = 0.f)
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(Center, FRotator(0.f, Yaw, 0.f), P);
		if (!A) return nullptr;
		UStaticMeshComponent* C = A->GetStaticMeshComponent();
		C->SetMobility(EComponentMobility::Movable);
		C->SetStaticMesh(Mesh);
		A->SetActorScale3D(SizeCm / 100.f);
		if (Mat)
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Mat, A);
			MID->SetVectorParameterValue(TEXT("Color"), Color);
			C->SetMaterial(0, MID);
		}
		return A;
	}
}

void ACBGameMode::BuildTestArena()
{
	UWorld* World = GetWorld();
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!World || !Cube) return;

	const float H = ArenaHalfExtent;
	const FLinearColor Asphalt(0.045f, 0.045f, 0.05f);
	const FLinearColor Concrete(0.22f, 0.21f, 0.2f);

	// ground (top at Z=0)
	SpawnBlock(World, Cube, Mat, FVector(0.f, 0.f, -50.f), FVector(H * 2.f, H * 2.f, 100.f), Asphalt);

	// perimeter walls
	const float WallH = 450.f;
	SpawnBlock(World, Cube, Mat, FVector(H, 0.f, WallH * 0.5f), FVector(60.f, H * 2.f, WallH), Concrete);
	SpawnBlock(World, Cube, Mat, FVector(-H, 0.f, WallH * 0.5f), FVector(60.f, H * 2.f, WallH), Concrete);
	SpawnBlock(World, Cube, Mat, FVector(0.f, H, WallH * 0.5f), FVector(H * 2.f, 60.f, WallH), Concrete);
	SpawnBlock(World, Cube, Mat, FVector(0.f, -H, WallH * 0.5f), FVector(H * 2.f, 60.f, WallH), Concrete);

	// shipping containers + jersey barriers (deterministic layout)
	FRandomStream Rng(1337);
	const FLinearColor ContainerColors[] = {
		FLinearColor(0.32f, 0.07f, 0.05f), FLinearColor(0.05f, 0.14f, 0.24f),
		FLinearColor(0.12f, 0.2f, 0.1f), FLinearColor(0.35f, 0.25f, 0.08f) };

	for (int32 i = 0; i < 28; ++i)
	{
		FVector P(Rng.FRandRange(-H + 600.f, H - 600.f), Rng.FRandRange(-H + 600.f, H - 600.f), 0.f);
		if (P.Size2D() < 900.f) continue; // keep spawn area clear
		const bool bStack = Rng.FRand() < 0.25f;
		const float Yaw = Rng.FRand() < 0.5f ? 0.f : 90.f;
		const FLinearColor Col = ContainerColors[Rng.RandRange(0, 3)];
		SpawnBlock(World, Cube, Mat, P + FVector(0.f, 0.f, 130.f), FVector(610.f, 244.f, 260.f), Col, Yaw + Rng.FRandRange(-4.f, 4.f));
		if (bStack)
		{
			SpawnBlock(World, Cube, Mat, P + FVector(0.f, 0.f, 390.f), FVector(610.f, 244.f, 260.f), ContainerColors[Rng.RandRange(0, 3)], Yaw + Rng.FRandRange(-6.f, 6.f));
		}
	}
	for (int32 i = 0; i < 40; ++i)
	{
		FVector P(Rng.FRandRange(-H + 300.f, H - 300.f), Rng.FRandRange(-H + 300.f, H - 300.f), 0.f);
		if (P.Size2D() < 500.f) continue;
		SpawnBlock(World, Cube, Mat, P + FVector(0.f, 0.f, 41.f), FVector(300.f, 60.f, 82.f), Concrete, Rng.FRandRange(0.f, 180.f));
	}

	// sodium street lamps
	for (int32 i = 0; i < 10; ++i)
	{
		const float A = (2.f * PI) * (float(i) / 10.f);
		const FVector Base(FMath::Cos(A) * 2800.f, FMath::Sin(A) * 2800.f, 0.f);
		if (Cyl) SpawnBlock(World, Cyl, Mat, Base + FVector(0.f, 0.f, 350.f), FVector(18.f, 18.f, 700.f), FLinearColor(0.08f, 0.08f, 0.08f));

		FActorSpawnParameters P;
		APointLight* L = World->SpawnActor<APointLight>(Base + FVector(0.f, 0.f, 680.f), FRotator::ZeroRotator, P);
		if (L)
		{
			UPointLightComponent* LC = Cast<UPointLightComponent>(L->GetLightComponent());
			LC->SetMobility(EComponentMobility::Movable);
			LC->SetIntensityUnits(ELightUnits::Candelas);
			LC->SetIntensity(i % 4 == 3 ? 4.f : 60.f); // a few dying lamps
			LC->SetAttenuationRadius(2200.f);
			LC->SetLightColor(FLinearColor(1.f, 0.5f, 0.2f));
		}
	}

	// low dusk sun
	if (ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(FVector(0.f, 0.f, 1000.f), FRotator(-14.f, 35.f, 0.f)))
	{
		UDirectionalLightComponent* DL = Cast<UDirectionalLightComponent>(Sun->GetLightComponent());
		DL->SetMobility(EComponentMobility::Movable);
		DL->SetIntensity(10.f);
		DL->SetLightColor(FLinearColor(1.f, 0.55f, 0.32f));
		DL->SetAtmosphereSunLight(true);
	}

	World->SpawnActor<ASkyAtmosphere>(FVector::ZeroVector, FRotator::ZeroRotator);

	if (ASkyLight* Sky = World->SpawnActor<ASkyLight>(FVector(0.f, 0.f, 500.f), FRotator::ZeroRotator))
	{
		USkyLightComponent* SC = Sky->GetLightComponent();
		SC->SetMobility(EComponentMobility::Movable);
		SC->bRealTimeCapture = true;
		SC->SetIntensity(1.2f);
		SC->RecaptureSky();
	}

	if (AExponentialHeightFog* Fog = World->SpawnActor<AExponentialHeightFog>(FVector::ZeroVector, FRotator::ZeroRotator))
	{
		UExponentialHeightFogComponent* FC = Fog->GetComponent();
		FC->SetFogDensity(0.018f);
		FC->SetFogHeightFalloff(0.25f);
		FC->SetVolumetricFog(true);
		FC->SetFogInscatteringColor(FLinearColor(0.12f, 0.1f, 0.12f));
	}

	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ArenaStart = World->SpawnActor<APlayerStart>(FVector(0.f, 0.f, 120.f), FRotator::ZeroRotator, SP);

	bArenaBuilt = true;
	UE_LOG(LogTemp, Log, TEXT("COOMBIE: test arena built (no PlayerStart found in level)."));
}

void ACBGameMode::SpawnInteractables()
{
	// Map content you can use: loot crates, ammo, med, a weapon crate, one generator, one radio mast.
	struct FSpec { ECBInteractKind Kind; int32 Count; float MinD; float MaxD; };
	const FSpec Specs[] = {
		{ ECBInteractKind::Crate, 7, 500.f, 4800.f },
		{ ECBInteractKind::Ammo, 3, 400.f, 3500.f },
		{ ECBInteractKind::Medic, 2, 600.f, 3500.f },
		{ ECBInteractKind::Weapon, 2, 1500.f, 5000.f },
		{ ECBInteractKind::Generator, 1, 1800.f, 4500.f },
		{ ECBInteractKind::Radio, 1, 1200.f, 4000.f } };
	TArray<FVector> Used;
	int32 N = 0;
	for (const FSpec& S : Specs)
	{
		for (int32 i = 0; i < S.Count; ++i)
		{
			FVector P;
			bool bOk = false;
			for (int32 Try = 0; Try < 8 && !bOk; ++Try)
			{
				if (!FindObjectivePoint(P, S.MinD, S.MaxD)) continue;
				bOk = true;
				for (const FVector& U : Used) if (FVector::Dist2D(U, P) < 700.f) { bOk = false; break; }
			}
			if (!bOk) continue;
			Used.Add(P);
			ACBInteractable::SpawnAt(GetWorld(), S.Kind, P, FMath::FRandRange(0.f, 360.f));
			++N;
		}
	}
	UE_LOG(LogTemp, Log, TEXT("COOMBIE: %d interactables placed"), N);
}
