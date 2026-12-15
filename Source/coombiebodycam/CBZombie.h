// COOMBIE BODYCAM - zombie
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "CBTypes.h"
#include "CBZombie.generated.h"

class ACBCharacter;
class UStaticMeshComponent;
class USoundBase;
class UAnimMontage;
class UAnimSequenceBase;
class USkeletalMesh;

UENUM()
enum class ECBZombieState : uint8
{
	Chase,
	Windup,
	Recover,
	Dead
};

UCLASS(Config = Game)
class COOMBIEBODYCAM_API ACBZombie : public ACharacter
{
	GENERATED_BODY()

public:
	ACBZombie();

	/** Call right after spawning (deferred spawn) */
	void InitZombie(ECBZombieKind InKind, int32 InWave);
	/** Web director scaling: hp/damage/speed multipliers already include difficulty, wave and late-game. */
	void InitZombieScaled(ECBZombieKind InKind, int32 InWave, float HpMul, float DmgMul, float SpeedMul);
	ECBZombieKind GetKind() const { return Kind; }
	/** interrupt the attack (player shove / big hits) */
	void Stagger(float Seconds);
	int32 GetXp() const { return Stats.Xp; }
	bool IsBoss() const { return Kind == ECBZombieKind::Boss; }
	float GetHealthFraction() const { return Stats.Health > 0.f ? Health / Stats.Health : 0.f; }
	/** spawned by a hive: no xp, doesn't count for the wave */
	bool bMinion = false;

	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	bool IsHeadshot(const FHitResult& Hit) const;
	/** Called by the shooter right before the point damage: headshot rules + which limb took the round. */
	void NoteHit(const FHitResult& Hit, bool bHead, const FVector& Dir, bool bPowerful);
	bool IsHeavy() const;
	void DebugSever(int32 Limb) { Sever(Limb, GetActorForwardVector() * -1.f); }

	/** Burn / toxin damage over time, chill slows. Power ~1..3.5 like the web game. */
	void ApplyStatus(ECBStatus Status, float Power, float Duration);
	void ApplyKnock(const FVector& Velocity);
	/** Continuous pull (vortex): horizontal velocity towards a point this frame. */
	void ApplyPull(const FVector& Velocity);
	bool IsDead() const { return State == ECBZombieState::Dead; }
	/** A23.4: Alfa's howl - temporary speed multiplier */
	void ApplySpeedBuff(float Mult, float Duration);
	/** A23.4: Şaman's heal */
	void HealBy(float Amount);

	// Optional realistic content. Make a Blueprint child, assign a skeletal zombie mesh + AnimBP, and these hook in.
	UPROPERTY(EditDefaultsOnly, Category = "COOMBIE|Zombie") TObjectPtr<UAnimMontage> AttackMontage;
	UPROPERTY(EditDefaultsOnly, Category = "COOMBIE|Zombie") TObjectPtr<UAnimMontage> SpecialMontage;
	UPROPERTY(EditDefaultsOnly, Category = "COOMBIE|Zombie") TObjectPtr<USoundBase> GrowlSound;
	UPROPERTY(EditDefaultsOnly, Category = "COOMBIE|Zombie") TObjectPtr<USoundBase> AttackSound;
	UPROPERTY(EditDefaultsOnly, Category = "COOMBIE|Zombie") TObjectPtr<USoundBase> DeathSound;

	// Config-driven realistic zombie (DefaultGame.ini, filled by the import script). Used when the mesh component has no asset.
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Zombie") TArray<TSoftObjectPtr<USkeletalMesh>> ZombieMeshes;
	/** Used for the Behemoth instead of a random ZombieMeshes entry. */
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Zombie") TSoftObjectPtr<USkeletalMesh> BossMesh;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Zombie|Anim") TSoftObjectPtr<UAnimSequenceBase> AnimIdle;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Zombie|Anim") TSoftObjectPtr<UAnimSequenceBase> AnimWalk;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Zombie|Anim") TSoftObjectPtr<UAnimSequenceBase> AnimRun;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Zombie|Anim") TSoftObjectPtr<UAnimSequenceBase> AnimAttack;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Zombie|Anim") TSoftObjectPtr<UAnimSequenceBase> AnimScream;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Zombie|Anim") TSoftObjectPtr<UAnimSequenceBase> AnimHit;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Zombie|Anim") TSoftObjectPtr<UAnimSequenceBase> AnimDeath;
	/** cm/s the walk / run clips were authored at; playback rate follows real speed. */
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Zombie|Anim") float WalkAnimSpeed = 120.f;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Zombie|Anim") float RunAnimSpeed = 450.f;

	UPROPERTY(VisibleAnywhere, Category = "COOMBIE|Zombie") TObjectPtr<UStaticMeshComponent> PlaceholderBody;
	UPROPERTY(VisibleAnywhere, Category = "COOMBIE|Zombie") TObjectPtr<UStaticMeshComponent> PlaceholderHead;
	UPROPERTY(VisibleAnywhere, Category = "COOMBIE|Zombie") TObjectPtr<UStaticMeshComponent> PlaceholderArmL;
	UPROPERTY(VisibleAnywhere, Category = "COOMBIE|Zombie") TObjectPtr<UStaticMeshComponent> PlaceholderArmR;

protected:
	virtual void BeginPlay() override;

	/** mesh Z after the height fit; foot grounding works relative to it */
	float MeshBaseZ = -88.f;
	float MeshGroundOffset = 0.f;
	void GroundFeet(float Dt);
private:
	bool HasRealMesh() const;
	void ApplyConfiguredMesh();
	void PlayAnim(UAnimSequenceBase* Anim, bool bLoop, float Rate = 1.f);
	void UpdateAnimation();
	void SetupCollisionForMesh();
	void RefreshTarget();
	void UpdateChase(float Dt, float Dist);
	bool SweepClear(const FVector& From, const FVector& To, float Radius = 28.f) const;
	FVector ChooseDirectGoal() const;
	FVector Steer(const FVector& Desired);
	bool TryClimb(const FVector& Dir);
	void TryStartSpecial(float Dist);
	void ResolveAttack();
	void Die(const FVector& ImpulseDir);
	bool HasLineOfSight(const AActor* Other) const;

	ECBZombieKind Kind = ECBZombieKind::Grunt;
	int32 Wave = 1;
public:
	FCBZombieStats Stats;
	float Health = 100.f;
private:
	// dismemberment: 0 head, 1 left forearm, 2 right forearm, 3 left shin, 4 right shin
	bool bPendingHead = false;
	bool bPendingPower = false;
	int32 PendingLimb = -1;
	FVector PendingDir = FVector::ForwardVector;
	float NextHeadChunk = 0.f;
	float LimbDamage[5] = { 0.f, 0.f, 0.f, 0.f, 0.f };
	bool bSevered[5] = { false, false, false, false, false };
	FName LimbBone(int32 Limb) const;
	void Sever(int32 Limb, const FVector& Dir);
	ECBZombieState State = ECBZombieState::Chase;

	UPROPERTY() TObjectPtr<ACBCharacter> Target;

	float StateEndTime = 0.f;
	float NextRepathTime = 0.f;
	float NextTargetRefresh = 0.f;
	float NextSpecialTime = 0.f;
	float NextGrowlTime = 0.f;
	float NextNavRetryTime = 0.f;
	bool bDirectChase = false;
	float NextStuckCheck = 0.f;
	FVector StuckCheckLocation = FVector::ZeroVector;
	float SideStepUntil = 0.f;
	float SideStepSign = 1.f;
	float NextClimbTime = 0.f;
	float NextDoorBashCheck = 0.f;

	// acid spit (dodgeable)
	bool bSpitPending = false;
	float SpitLandTime = 0.f;
	FVector SpitTargetLocation = FVector::ZeroVector;

	FVector LastHitDir = FVector::ForwardVector;

	// kind behaviours (web zombies.ts specials)
	FString SfxPrefix() const;
	void PlaySfx(const TCHAR* What, float Volume = 1.f);
	void TickKind(float Now, float Dt, float Dist);
	void BloaterBurst();
	bool bPouncing = false;
	float PounceEnd = 0.f;
	bool bCloaked = false;
	float CloakUntil = 0.f;
	float NextTrailFire = 0.f;
	bool bHookPulling = false;
	float HookEnd = 0.f;
	float NextShock = 0.f;
	TWeakObjectPtr<class ACBFx> KindFx;
	// A23.4 new kinds
	void OnDeathKind();
	void KamikazeBurst();
	void GrenadeDrop();
	void Emerge();
	float LastDamageTime = -100.f;
	float SpeedBuffMult = 1.f, SpeedBuffEnd = 0.f;
	bool bBurrowed = false;
	float BurrowEnd = 0.f;
	bool bCharging = false;
	bool bChargeRoared = false;
	float ChargeStart = 0.f, ChargeEnd = 0.f;
	FVector ChargeDir = FVector::ForwardVector;
	bool bHelmet = true;
	float NextAuraTick = 0.f, NextBeep = 0.f, NextPuddle = 0.f, NextPuddleHit = 0.f, NextKindFx = 0.f;
	/** trail puddles: XYZ = ground point, W = expiry time */
	TArray<FVector4> Puddles;
	bool bInitialized = false;

	UPROPERTY() TObjectPtr<UAnimSequenceBase> CurrentAnim;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> LoadedIdle;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> LoadedWalk;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> LoadedRun;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> LoadedAttack;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> LoadedScream;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> LoadedHit;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> LoadedDeath;
	float OneShotEndTime = 0.f;

	float BurnDps = 0.f, BurnEnd = 0.f;
	float ToxinDps = 0.f, ToxinEnd = 0.f;
	float ChillMult = 1.f, ChillEnd = 0.f;
	float NextDotTick = 0.f;
	void TickStatus(float Now);
};
