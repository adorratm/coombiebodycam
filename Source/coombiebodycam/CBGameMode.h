// COOMBIE BODYCAM - game mode: web spawn director, 20 modes, difficulty, XP / level-up cards, revives
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "CBTypes.h"
#include "CBGameMode.generated.h"

class ACBZombie;
class ACBCharacter;
class ACBFx;
class ACBAtmosphere;
class AStaticMeshActor;
class UCBProfile;

/** One thing on the map the mode cares about (zone, generator, crate, nest, survivor, truck ...). */
USTRUCT()
struct FCBObjective
{
	GENERATED_BODY()

	uint8 Kind = 0;
	FVector Location = FVector::ZeroVector;
	float Radius = 600.f;
	float Progress = 0.f;
	float Need = 1.f;
	float Hp = 0.f;
	float MaxHp = 0.f;
	float Timer = 0.f;
	bool bActive = true;
	bool bDone = false;
	FString Label;
	FLinearColor Color = FLinearColor(0.3f, 0.8f, 1.f);
	UPROPERTY() TObjectPtr<AActor> Prop;
	TWeakObjectPtr<ACBFx> Ring;
	TWeakObjectPtr<ACBFx> Beacon;
};

namespace CBObj
{
	enum : uint8 { Hold, Pickup, Drop, Defend, Plant, Escort, Sample };
}

/** A level-up card (web: ability run bonus or a stat perk). */
struct FCBCard
{
	int32 Type = 0;     // 0..2 ability slot, 10+ stat perks
	FString Title;
	FString Desc;
	FLinearColor Color = FLinearColor::White;
};

UCLASS()
class COOMBIEBODYCAM_API ACBGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ACBGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	virtual void RestartPlayer(AController* NewPlayer) override;
	/** never leave the player bodiless when the start point overlaps level geometry: nudge out instead */
	virtual APawn* SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform) override;

	void NotifyZombieKilled(ACBZombie* Zombie);
	void NotifyPlayerDied(ACBCharacter* Player);
	void SpawnMinions(const FVector& At, int32 Count, int32 InWave);
	void SpawnKindMinions(ECBZombieKind K, const FVector& At, int32 Count, int32 InWave, float HpScale);
	/** XP sample collected (also the infection mode's cure samples) */
	void AddXpPublic(int32 Amount);
	void AddCredits(int32 Amount) { CreditsEarned += Amount; }
	void NotePickup(const FString& Name, const FString& Desc);
	const FString& GetPickupNote() const { return PickupNote; }
	float GetPickupNoteAge() const;

	/** Console: CBMap city | hospital | ... (keeps the current mode / difficulty) */
	UFUNCTION(Exec) void CBMap(const FString& MapId);
	/** Console: CBMode survival | horde | ... */
	UFUNCTION(Exec) void CBMode(const FString& ModeId);

	void RestartRun();
	void BackToMenu();
	void TogglePause();
	void StartFromMenu();
	void RefreshRenderBudget() { ApplyRenderBudget(); }
	bool IsMenuLevel() const { return bMenu; }
	bool IsRunOver() const { return bGameOver; }
	bool IsVictory() const { return bVictory; }
	UCBProfile* GetProfile() const { return Profile; }
	void SetProfile(UCBProfile* InProfile) { Profile = InProfile; }

	// level-up cards
	bool HasPendingCards() const { return Cards.Num() > 0; }
	const TArray<FCBCard>& GetCards() const { return Cards; }
	void PickCard(int32 Index);

	/** Swap for a Blueprint child that has a realistic skeletal zombie mesh. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "COOMBIE|Waves") TSubclassOf<ACBZombie> ZombieClass;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "COOMBIE|Arena") bool bBuildTestArena = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "COOMBIE|Waves") float MinSpawnDistance = 2200.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "COOMBIE|Waves") float MaxSpawnDistance = 4600.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "COOMBIE|Waves") int32 HardAliveCap = 48;

	// ---- HUD state ----
	int32 GetWave() const { return Wave; }
	int32 GetKills() const { return Kills; }
	int32 GetAlive() const { return Alive; }
	bool IsHordeNow() const { return bHorde; }
	float GetSimTime() const { return SimTime; }
	int32 GetLevel() const { return Level; }
	float GetXpFraction() const;
	int32 GetRevivesLeft() const { return RevivesLeft; }
	float GetReviveLeft() const;
	ECBMode GetModeId() const { return Mode; }
	const FCBModeDef& GetModeDef() const { return ModeDef; }
	const FCBDifficultyDef& GetDifficultyDef() const { return Diff; }
	const FString& GetObjectiveText() const { return ObjectiveText; }
	const FString& GetObjectiveSub() const { return ObjectiveSub; }
	float GetObjectiveBar() const { return ObjectiveBar; }
	const TArray<FCBObjective>& GetObjectives() const { return Objectives; }
	const FString& GetAnnouncement() const { return Announcement; }
	float GetAnnouncementAlpha() const;
	int32 GetCreditsEarned() const { return CreditsEarned; }
	const FString& GetMapName() const { return MapName; }
	TArray<ACBZombie*> GetMarkedZombies() const;
	float GetDarkness() const { return Darkness; }
	ACBAtmosphere* GetAtmosphere() const { return Atmosphere; }
	float GetTimeOfDay() const;
	FString GetWeatherLabel() const;

	// legacy getters for older HUD code
	bool IsIntermission() const { return false; }
	float GetIntermissionLeft() const { return 0.f; }
	int32 GetRemaining() const { return Alive; }

private:
	void EnsureAtmosphere();
	// director
	void TickDirector(float Dt);
	ACBZombie* TrySpawnZombie(ECBZombieKind Kind, const FVector* Near = nullptr, float HpExtra = 1.f);
	bool FindSpawnPoint(FVector& OutLocation, const FVector* Near = nullptr) const;
	bool FindObjectivePoint(FVector& Out, float MinDist, float MaxDist, const FVector* From = nullptr) const;
	ACBCharacter* GetAnyLivingPlayer() const;
	ACBCharacter* GetPlayer() const;
	void Announce(const FString& Text, float Duration = 4.f);
	void SpawnInteractables();
	void BuildTestArena();
	float HpMul() const;
	float DmgMul() const;
	float SpeedMul() const;
	float CountModeMul() const;

	// modes
	void SetupMode();
	void TickMode(float Dt);
	FCBObjective& AddObjective(uint8 Kind, const FVector& At, float Radius, const FString& Label, const FLinearColor& Color, float Need = 1.f);
	void ClearObjective(FCBObjective& O);
	void ShowObjective(FCBObjective& O);
	AStaticMeshActor* SpawnProp(const FVector& At, const FVector& SizeCm, const FLinearColor& Color, bool bCollide);
	bool AnyPlayerWithin(const FVector& P, float R) const;
	void DamageObjectivesFromZombies(float Dt);
	ACBZombie* SpawnBossNow(const FString& Why);
	void Win(const FString& Why);
	void Lose(const FString& Why);
	void EndRun();
	void ApplyDarkness(float Dt);
	void ApplyRenderBudget();
	FString Clock(float Seconds) const;
	FString InferMapWeather() const;

	// xp
	void AddXp(int32 Amount);
	void RollCards();
	void ApplyRunLevels();

	// ---- state ----
	bool bMenu = false;
	bool bGameOver = false;
	bool bVictory = false;
	UPROPERTY() TObjectPtr<UCBProfile> Profile;
	ECBMode Mode = ECBMode::Survival;
	FCBModeDef ModeDef;
	ECBDifficulty Difficulty = ECBDifficulty::Normal;
	FCBDifficultyDef Diff;
	FString MapName;

	float SimTime = 0.f;
	int32 Wave = 1;
	bool bHorde = false;
	int32 HordeBudgetLeft = 0;
	bool bHordeWarned = false;
	float SpawnAccum = 0.f;
	int32 Alive = 0;
	int32 Kills = 0;
	int32 BossKills = 0;
	float NextBossAt = 0.f;
	int32 Level = 1;
	int32 Xp = 0;
	int32 RevivesLeft = 3;
	float ReviveAt = -1.f;
	int32 CreditsEarned = 0;
	int32 RunBonus[3] = { 0, 0, 0 };
	TArray<FCBCard> Cards;
	int32 PendingLevelUps = 0;

	// mode state
	UPROPERTY() TArray<FCBObjective> Objectives;
	int32 Stage = 0;
	int32 StageCount = 0;
	float StageTimer = 0.f;
	float ModeDuration = 0.f;
	int32 HordeWaveNo = 0;
	int32 HordeLeftToSpawn = 0;
	int32 KillQuota = 0;
	bool bCarrying = false;
	float LastSampleTime = 0.f;
	int32 Mutations = 0;
	float MutHp = 1.f, MutDmg = 1.f, MutSpeed = 1.f, MutCount = 1.f, MutScale = 1.f;
	bool bFinalBoss = false;
	bool bDirectorPaused = false;
	float Darkness = 0.f;
	float DarkApplied = -1.f;
	TMap<TWeakObjectPtr<UObject>, float> DarkBase;
	TWeakObjectPtr<ACBZombie> FinalBoss;
	TArray<TWeakObjectPtr<ACBZombie>> Marked;
	FString ObjectiveText;
	FString ObjectiveSub;
	float ObjectiveBar = -1.f;

	FString PickupNote;
	float PickupNoteTime = -100.f;
	FString Announcement;
	float AnnouncementStart = -100.f;
	float AnnouncementDuration = 4.f;

	bool bArenaBuilt = false;
	UPROPERTY() TObjectPtr<AActor> ArenaStart;
	UPROPERTY() TObjectPtr<ACBAtmosphere> Atmosphere;
	float ArenaHalfExtent = 5200.f;
	FVector HomeLocation = FVector::ZeroVector;
};
