// COOMBIE BODYCAM - first-person bodycam operator
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "CBTypes.h"
#include "CBAbilityData.h"
#include "CBGunHold.h"
#include "CBCharacter.generated.h"

class UCameraComponent;
class USpotLightComponent;
class UPointLightComponent;
class UStaticMeshComponent;
class UInputAction;
class UInputMappingContext;
class UNiagaraSystem;
class UMaterialInterface;
class UNavigationInvokerComponent;
class UCBAbilityComponent;
class UCBAnimInstance;
class UAnimSequence;
class USkeletalMesh;
class UMaterialInstanceDynamic;
class ACBZombie;
struct FInputActionValue;

/** procedural first-person hand actions (CoD-style viewmodel) */
enum class ECBHandAct : uint8 { None, Reload, Jam, Pump, Bolt, Radio, Throw, Cast, Shout, Melee, Elbow };

UCLASS(Config = Game)
class COOMBIEBODYCAM_API ACBCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	/** last bullet impacts (cb.debug.Shots), drawn by the HUD on top of the view */
	TArray<FVector> DebugImpacts;
	FVector BurstMuzzleLocation() const;

	ACBCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void NotifyControllerChanged() override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	virtual void Landed(const FHitResult& Hit) override;

	// ---------- Operator / loadout ----------
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "COOMBIE|Operator") ECBOperator Operator = ECBOperator::Reis;
	/** Weapon variants (web armory ids): 0 primary, 1 secondary, 2 melee */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "COOMBIE|Operator") TArray<FString> Loadout;

	/** Console: CBOperator 0..11 */
	UFUNCTION(Exec) void CBOperator(int32 Index);
	/** Console: CBWeapon <variant>, e.g. CBWeapon ak_ravager */
	UFUNCTION(Exec) void CBWeapon(const FString& Variant);

	void ApplyLoadout(ECBOperator InOperator, const TArray<FString>& InLoadout, const int32 InAbilityLevels[3]);
	void Revive();

	// ---------- Bodycam feel ----------
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Bodycam") float BaseFOV = 98.f;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Bodycam") float AimFOV = 72.f;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Bodycam") float CameraLagSpeed = 13.f;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Bodycam") float AimLagSpeed = 24.f;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Bodycam") float LeanDistance = 32.f;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Bodycam") float LeanRoll = 11.f;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Bodycam") float MouseSensitivity = 0.45f;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Bodycam") float GamepadLookRate = 150.f;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Bodycam") FVector RigBaseOffset = FVector(6.f, 4.f, 66.f);
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Bodycam") FVector WeaponHipOffset = FVector(34.f, 13.f, -15.f);
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Bodycam") FVector WeaponAimOffset = FVector(27.f, 0.f, -8.f);

	// ---------- Full body (Mixamo operator, see DefaultGame.ini) ----------
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Body") TSoftObjectPtr<USkeletalMesh> BodyMesh;
	/** Chest bone the bodycam is clipped to */
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Body") FName CameraBone = TEXT("mixamorig:Spine2");
	/** body mode: camera = chest bone + this offset in actor space (X forward, Z up) */
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Body") FVector CameraBoneOffset = FVector(30.f, 0.f, 15.f); // upper chest / collar: eye line closer to a standing adult
	/** body mode: fine aim-space nudge after seating the grip in the palm (X along barrel) */
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Body") FVector HandGripOffset = FVector(3.f, 0.f, 1.f);
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Body") FName HandBone = TEXT("mixamorig:RightHand");
	/** melee / hand-local seat: offset & rotation relative to rightHand bone */
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Body") FVector HandWeaponOffset = FVector(4.f, 1.5f, 0.5f);
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Body") FRotator HandWeaponRotation = FRotator(8.f, 85.f, 95.f);
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Body") FName UpperBodyBone = TEXT("mixamorig:Spine");
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Body") FName HeadBone = TEXT("mixamorig:Head");
	/** +1 / -1: flips the spine bend if looking up bends the body down */
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Body") float AimPitchSign = -1.f;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Body") float WalkAnimSpeed = 150.f;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Body") float RunAnimSpeed = 420.f;

	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Body|Anim") TSoftObjectPtr<UAnimSequence> AnimIdle;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Body|Anim") TSoftObjectPtr<UAnimSequence> AnimWalk;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Body|Anim") TSoftObjectPtr<UAnimSequence> AnimWalkBack;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Body|Anim") TSoftObjectPtr<UAnimSequence> AnimStrafeLeft;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Body|Anim") TSoftObjectPtr<UAnimSequence> AnimStrafeRight;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Body|Anim") TSoftObjectPtr<UAnimSequence> AnimRun;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Body|Anim") TSoftObjectPtr<UAnimSequence> AnimCrouchIdle;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Body|Anim") TSoftObjectPtr<UAnimSequence> AnimCrouchWalk;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Body|Anim") TSoftObjectPtr<UAnimSequence> AnimFire;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Body|Anim") TSoftObjectPtr<UAnimSequence> AnimReload;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Body|Anim") TSoftObjectPtr<UAnimSequence> AnimThrow;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Body|Anim") TSoftObjectPtr<UAnimSequence> AnimCast;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Body|Anim") TSoftObjectPtr<UAnimSequence> AnimShout;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Body|Anim") TSoftObjectPtr<UAnimSequence> AnimDash;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Body|Anim") TSoftObjectPtr<UAnimSequence> AnimMelee;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Body|Anim") TSoftObjectPtr<UAnimSequence> AnimJump;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Body|Anim") TSoftObjectPtr<UAnimSequence> AnimDeath;

	// ---------- Components ----------
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "COOMBIE") TObjectPtr<USceneComponent> BodycamRig;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "COOMBIE") TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "COOMBIE") TObjectPtr<USceneComponent> WeaponRoot;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "COOMBIE") TObjectPtr<UStaticMeshComponent> WeaponMesh;
	/** first-person arms: the operator mesh again, collapsed to shoulders/arms/hands and IK'd onto the gun */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "COOMBIE") TObjectPtr<USkeletalMeshComponent> FPArms;
	/** authored first-person arms+gun rig (Fab "M4 FPS Weapon Animations"), used for rifles when present */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "COOMBIE") TObjectPtr<USkeletalMeshComponent> FPKit;
	/** soft fill that only lights the viewmodel (lighting channel 1) so the gun reads at night */
	UPROPERTY() TObjectPtr<class UPointLightComponent> ViewLight;
	/** mag / radio / grenade held in the left hand during hand actions */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "COOMBIE") TObjectPtr<UStaticMeshComponent> FPProp;
	/** magazine split off the web gun model (SourceArt/Weapons/Parts): leaves the gun on reload */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "COOMBIE") TObjectPtr<UStaticMeshComponent> MagMesh;
	/** ability gear held in view for a while (riot shield, flamethrower, chainsaw, taser, gas mask) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "COOMBIE") TObjectPtr<UStaticMeshComponent> HeldGear;
	/** Mode 0: held forward instead of the gun, 1: shield on the left arm (gun stays), 2: mask raised to the face */
	void ShowHeldGear(const TCHAR* Prop, float Duration, int32 Mode, float SizeCm);
	/** camera-space point the shoulder line sits at (cm) */
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Weapon") FVector FPShoulderOffset = FVector(-2.f, 0.f, -32.f);
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Weapon") float FPArmsScale = 1.24f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "COOMBIE") TObjectPtr<UStaticMeshComponent> PlaceholderBody;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "COOMBIE") TObjectPtr<UStaticMeshComponent> PlaceholderBarrel;
	/** separate rotating barrel for minigun (loaded from sfw_minigun_barrel part) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "COOMBIE") TObjectPtr<UStaticMeshComponent> BarrelMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "COOMBIE") TObjectPtr<USceneComponent> Muzzle;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "COOMBIE") TObjectPtr<UPointLightComponent> MuzzleFlash;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "COOMBIE") TObjectPtr<USpotLightComponent> Flashlight;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "COOMBIE") TObjectPtr<UNavigationInvokerComponent> NavInvoker;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "COOMBIE") TObjectPtr<UCBAbilityComponent> Abilities;

	// ---------- Real weapon meshes (DefaultGame.ini, filled by the import script) ----------
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Weapon") TSoftObjectPtr<UStaticMesh> LongGunMesh;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Weapon") TSoftObjectPtr<UStaticMesh> PistolMesh;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Weapon") TSoftObjectPtr<UStaticMesh> MeleeMesh;
	/** roll of the real melee models around their length (edge direction), tune in PIE */
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Weapon") float MeleeRoll = 90.f;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Weapon") FRotator WeaponMeshRotation = FRotator::ZeroRotator;
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Weapon") FVector WeaponMeshOffset = FVector(14.f, 0.f, -2.f);
	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Weapon") float WeaponMeshScale = 1.f;

	UPROPERTY(EditDefaultsOnly, Category = "COOMBIE|FX") TObjectPtr<UNiagaraSystem> ImpactFX;
	UPROPERTY(EditDefaultsOnly, Category = "COOMBIE|FX") TObjectPtr<UNiagaraSystem> BloodFX;
	UPROPERTY(EditDefaultsOnly, Category = "COOMBIE|FX") TObjectPtr<UMaterialInterface> BulletHoleDecal;

	// ---------- State (HUD) ----------
	UFUNCTION(BlueprintPure, Category = "COOMBIE") float GetHealth() const { return Health; }
	/** 0..1 current / max (A20 limp / vitals). */
	UFUNCTION(BlueprintPure, Category = "COOMBIE") float GetHealthFraction() const { return MaxHealth > 0.f ? Health / MaxHealth : 0.f; }
	UFUNCTION(BlueprintPure, Category = "COOMBIE") float GetStamina() const { return Stamina; }
	/** 0..1 while a heavy melee attack is being charged */
	float GetMeleeCharge() const;
	UFUNCTION(BlueprintPure, Category = "COOMBIE") float GetMaxHealth() const { return MaxHealth; }
	UFUNCTION(BlueprintPure, Category = "COOMBIE") int32 GetAmmoInMag() const { return Ammo.IsValidIndex(Slot) ? Ammo[Slot] : 0; }
	UFUNCTION(BlueprintPure, Category = "COOMBIE") int32 GetReserveAmmo() const { return Reserve.IsValidIndex(Slot) ? Reserve[Slot] : 0; }
	UFUNCTION(BlueprintPure, Category = "COOMBIE") bool IsReloading() const { return bReloading; }
	UFUNCTION(BlueprintPure, Category = "COOMBIE") bool IsDead() const { return bDead; }
	UFUNCTION(BlueprintPure, Category = "COOMBIE") bool IsGrabbed() const { return bGrabbed; }
	float GetGrabEscape() const { return GrabEscape; }
	/** A19.4: a zombie latches on; mash Space/F to break free. */
	bool BeginGrab(class ACBZombie* Z);
	void TickGrab(float Dt);
	void MashGrabEscape();
	UFUNCTION(BlueprintPure, Category = "COOMBIE") bool IsAiming() const { return bAiming; }
	UFUNCTION(BlueprintPure, Category = "COOMBIE") float GetAimAlpha() const { return AimAlpha; }
	UFUNCTION(BlueprintPure, Category = "COOMBIE") float GetDamageFlash() const { return DamageFlash; }
	const FCBOperatorDef& GetOperatorDef() const { return OperatorDef; }
	ECBOperator GetOperator() const { return Operator; }
	/** silent health loss (infection mode); dies at zero */
	void Drain(float Amount);
	/** ammo crate pickup: adds a share of every gun's reserve */
	void AddAmmoFraction(float Fraction);
	/** V: elbow / rifle-butt shove */
	void Shove();
	/** V hit frame: damage lands when the elbow / buttstock reaches full extension, not on the key press */
	void ShoveHit();
	/** A18.1 local hit-stop (ms). */
	void BeginHitStop(float Milliseconds);
	FTimerHandle ShoveTimer;
	/** camo colours from the lobby (web costumeLook palette) */
	void SetCostume(const FLinearColor& Primary, const FLinearColor& Secondary);
	FLinearColor CostumePrimary = FLinearColor(0.23f, 0.25f, 0.2f);
	FLinearColor CostumeSecondary = FLinearColor(0.14f, 0.15f, 0.12f);
	const FCBWeaponStats& GetWeapon() const { return Weapon; }
	int32 GetWeaponSlot() const { return Slot; }
	const TArray<FCBWeaponStats>& GetWeapons() const { return Weapons; }
	bool IsWeaponWheelOpen() const { return bWeaponWheel; }
	int32 GetWeaponWheelHover() const { return WheelHover; }
	float GetWeaponWheelAlpha() const { return WheelAlpha; }
	FVector2D GetWeaponWheelCursor() const { return WheelCursor; }
	int32 GetSlotAmmo(int32 i) const { return Ammo.IsValidIndex(i) ? Ammo[i] : 0; }
	int32 GetSlotReserve(int32 i) const { return Reserve.IsValidIndex(i) ? Reserve[i] : 0; }
	bool HasBody() const;

	const TArray<FVector>& GetTrail() const { return Trail; }

	void HealFraction(float Fraction);
	void AddCameraShake(float Amount) { HitShake = FMath::Max(HitShake, Amount); }
	/** A14.1 dash: FOV kick + roll lean */
	void AddDashCameraKick(float FovDeg, float RollDeg)
	{
		DashFovPunch = FMath::Max(DashFovPunch, FovDeg);
		DashRollPunch = RollDeg;
	}
	void PlayAbilityAnim(ECBAbilityAnim Anim);
	/** support radio: left hand keys the radio, gun drops to low-ready */
	void StartRadioCall(float Duration);
	void SetRadioSubtitle(const FString& Speaker, const FString& Text, float Duration);
	const FString& GetRadioSpeaker() const { return RadioSpeaker; }
	const FString& GetRadioText() const { return RadioText; }
	float GetRadioSubtitleAlpha() const;
	bool IsJammed() const { return bJammed; }
	/** -1 none, 0 hit, 1 headshot, 2 kill; age in seconds */
	int32 GetHitMarker(float& OutAge) const { OutAge = GetWorld() ? GetWorld()->GetTimeSeconds() - HitMarkerTime : 99.f; return HitMarkerKind; }
	float HitMarkerTime = -100.f;
	int32 HitMarkerKind = -1;
	float GetSupportCooldownLeft() const;
	float GetSupportCooldownTotal() const { return SupportCooldownTotal; }
	FString GetSupportName() const;
	/** swap a weapon slot (weapon crates); refills it */
	void GiveWeapon(int32 SlotIdx, const FCBWeaponStats& W);
	void ResetSupportCooldown() { NextSupportTime = 0.f; }
	/** F-hold interaction state for the HUD */
	FString GetInteractPrompt() const;
	float GetInteractProgress() const { return InteractHold; }
	/** B: call this hero's fire support (web support.ts) */
	void CallSupport();
	void ApplySlow(float Multiplier, float Duration);
	/** A23.4: Karartıcı aura - 0..1 darkening of the view for a short time (refreshed while near) */
	void ApplyDarkness(float Amount, float Duration);
	float GetLastFireTime() const { return LastFireTime; }
	void Resupply(float HealFraction);
	/** Run-time stat modifiers from level-up cards / power-ups */
	float BonusDamage = 1.f;
	float BonusFireRate = 1.f;
	/** Lobby: hide FP body/gun and ignore combat input while the stage camera is active. */
	void SetLobbyDormant(bool bDormant);
	bool IsLobbyDormant() const { return bLobbyDormant; }
	float BonusMove = 1.f;
	float BonusMaxHealth = 0.f;
	float BonusReload = 1.f;
	float BonusArmor = 0.f;
	void RefreshMaxHealth();

protected:
	virtual void BeginPlay() override;

private:
	// input
	void EnsureInputAssets();
	void OnMoveForward(const FInputActionValue& Value);
	void OnMoveRight(const FInputActionValue& Value);
	void OnMoveStop(const FInputActionValue& Value);
	void OnStrafeStop(const FInputActionValue& Value);
	void OnLook(const FInputActionValue& Value);
	void OnLookPad(const FInputActionValue& Value);
	void OnFirePressed(const FInputActionValue& Value);
	void OnFireReleased(const FInputActionValue& Value);
	void OnAimPressed(const FInputActionValue& Value);
	void OnAimReleased(const FInputActionValue& Value);
	void OnSprintPressed(const FInputActionValue& Value);
	void OnSprintReleased(const FInputActionValue& Value);
	void OnJumpPressed(const FInputActionValue& Value);
	void OnJumpReleased(const FInputActionValue& Value);
	void OnCrouchToggle(const FInputActionValue& Value);
	void OnReload(const FInputActionValue& Value);
	void OnLeanLeftPressed(const FInputActionValue& Value);
	void OnLeanLeftReleased(const FInputActionValue& Value);
	void OnLeanRightPressed(const FInputActionValue& Value);
	void OnLeanRightReleased(const FInputActionValue& Value);
	void OnFlashlight(const FInputActionValue& Value);
	void OnRestart(const FInputActionValue& Value);
	void OnAbility1Pressed(const FInputActionValue& Value);
	void OnAbility2Pressed(const FInputActionValue& Value);
	void OnAbility3Pressed(const FInputActionValue& Value);
	void OnAbility1Released(const FInputActionValue& Value);
	void OnAbility2Released(const FInputActionValue& Value);
	void OnAbility3Released(const FInputActionValue& Value);
	void OnShout(const FInputActionValue& Value);
	void OnSwitchWeapon(const FInputActionValue& Value);
	void OnWeaponWheelPressed(const FInputActionValue& Value);
	void OnWeaponWheelReleased(const FInputActionValue& Value);
	void UpdateWeaponWheelHover();
	void CloseWeaponWheel(bool bEquip);
	void OnMelee(const FInputActionValue& Value);
	void OnPause(const FInputActionValue& Value);

	// gameplay
	void ApplyOperator();
	void ApplyWeaponMesh();
	void SetupBody();
	void ApplyMapExposure();
	/** Camera-space hip/ADS hold for the current weapon archetype (realistic viewmodel framing). */
	void GetViewHold(FVector& OutHipLoc, FRotator& OutHipRot, FVector& OutAdsLoc, FRotator& OutAdsRot, float& OutWeight) const;
	void EquipSlot(int32 NewSlot);
	bool CanFire() const;
	void FireOnce();
	void HitScan(const FVector& Start, const FVector& Dir, float Range, float Damage, int32 PierceLeft, TArray<AActor*>& Ignore);
	void ApplyImpact(const FHitResult& Hit, const FVector& Dir, float Damage, bool bHead);
	void MeleeAttack(const FCBWeaponStats& W, bool bHeavy = false);
	void StartReload();
	void FinishReload();
	/** Tube-fed pump: cancel mid-load; optional fire/pump after (A13). */
	void InterruptTubeReload(bool bWantFire);
	void TickTubeReload(float Now);
	bool IsTubeFedShotgun() const { return Grips.bPump; }
	/** A15.6: Space near low cover → short vault instead of jump. */
	bool TryVault();
	void Die();
	bool IsSprinting() const;
	void UpdateMovementSpeed();
	void UpdateBodycam(float Dt);
	void UpdateBodyAnimation(float Dt);
	void UpdateFootsteps(float Dt);
	/** A20.5: gender hurt pitch, low-HP breath + heartbeat, death moan. */
	void UpdateVitalAudio(float Dt);
	float PlayerVoicePitch(float Lo, float Hi) const;
	void ApplyBodycamPostProcess();
	void UpdateTrail();

	UPROPERTY() TObjectPtr<UInputMappingContext> MappingContext;
	UPROPERTY() TObjectPtr<UInputAction> IA_MoveForward;
	UPROPERTY() TObjectPtr<UInputAction> IA_MoveRight;
	UPROPERTY() TObjectPtr<UInputAction> IA_Look;
	UPROPERTY() TObjectPtr<UInputAction> IA_LookPad;
	UPROPERTY() TObjectPtr<UInputAction> IA_Fire;
	UPROPERTY() TObjectPtr<UInputAction> IA_Aim;
	UPROPERTY() TObjectPtr<UInputAction> IA_Sprint;
	UPROPERTY() TObjectPtr<UInputAction> IA_Jump;
	UPROPERTY() TObjectPtr<UInputAction> IA_Crouch;
	UPROPERTY() TObjectPtr<UInputAction> IA_Reload;
	UPROPERTY() TObjectPtr<UInputAction> IA_LeanLeft;
	UPROPERTY() TObjectPtr<UInputAction> IA_LeanRight;
	UPROPERTY() TObjectPtr<UInputAction> IA_Flashlight;
	UPROPERTY() TObjectPtr<UInputAction> IA_Restart;
	UPROPERTY() TObjectPtr<UInputAction> IA_Ability1;
	UPROPERTY() TObjectPtr<UInputAction> IA_Ability2;
	UPROPERTY() TObjectPtr<UInputAction> IA_Ability3;
	UPROPERTY() TObjectPtr<UInputAction> IA_Shout;
	UPROPERTY() TObjectPtr<UInputAction> IA_Switch;
	UPROPERTY() TObjectPtr<UInputAction> IA_WeaponWheel;
	UPROPERTY() TObjectPtr<UInputAction> IA_Melee;
	UPROPERTY() TObjectPtr<UInputAction> IA_Pause;
	UPROPERTY() TObjectPtr<UInputAction> IA_GrabMash; // Space/F hold for grab escape

	UPROPERTY() TObjectPtr<UCBAnimInstance> BodyAnim;
	bool bKitBody = false;
	UPROPERTY() TObjectPtr<UAnimSequence> ShoveAnim;
	/** full-body melee clips by MeleeStyle (stab, slash, bat, chop) + heavy, Mixamo when retargeted */
	UPROPERTY() TObjectPtr<UAnimSequence> MeleeStyleAnims[5];
	UPROPERTY() TObjectPtr<UCBAnimInstance> FPAnim;
	UPROPERTY() TObjectPtr<UInputAction> IA_Support;
	UPROPERTY() TObjectPtr<UInputAction> IA_Interact;
	TWeakObjectPtr<class ACBInteractable> FocusInteract;
	TWeakObjectPtr<class ACBDoor> FocusDoor;
	bool bInteractHeld = false;
	float InteractHold = 0.f;
	void OnInteractPressed(const FInputActionValue& Value);
	void OnInteractReleased(const FInputActionValue& Value);
	void UpdateInteract(float Dt);
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> FPPropMID;
	UPROPERTY() TObjectPtr<UStaticMesh> PropCube;
	bool bHasMagPart = false;
	bool bPropIsMag = false;
	bool bMagDropped = false;
	bool bTacReload = false;
	void SetPropMesh(bool bMag);
	void OnSupport(const FInputActionValue& Value);
	void SetupFPArms(USkeletalMesh* Asset);
	void UpdateMinigunBarrel(float Dt, float Now);
	void UpdateFPArms(float Dt);
	/** Reload / pump / bolt / jam SFX timeline — runs even when the M4 kit hides FPArms (A11.1). */
	void UpdateHandActionAudio();
	void StartHandAction(ECBHandAct Act, float Duration);
	FCBGunGrips Grips;
public:
	/** Live grip table for cb.hand.Dump / cb.hand.Save. */
	const FCBGunGrips& GetGripsForHandTune() const { return Grips; }
private:
	ECBHandAct HandAct = ECBHandAct::None;
	float HandActStart = 0.f;
	float HandActDur = 1.f;
	int32 HandSoundStage = 0;
	bool bJammed = false;
	FVector HandGunOffset = FVector::ZeroVector;
	FRotator HandGunRot = FRotator::ZeroRotator;
	FString RadioSpeaker;
	FString RadioText;
	float RadioSubtitleStart = -100.f;
	float RadioSubtitleDur = 0.f;
	float NextSupportTime = 0.f;
	float SupportCooldownTotal = 1.f;
	/** A16.2 passive vehicle assist cadence */
	float NextPassiveAssist = 12.f;
	/** A17 Tab weapon wheel */
	bool bWeaponWheel = false;
	int32 WheelHover = 0;
	FVector2D WheelCursor = FVector2D::ZeroVector;
	float WheelAlpha = 0.f;
	float SavedTimeDilation = 1.f;
	float NextShoveTime = 0.f;
	ECBOperator BodyOperator = ECBOperator::Count;
	UPROPERTY() TArray<TObjectPtr<UAnimSequence>> LoadedAnims;

	FCBOperatorDef OperatorDef;
	FCBWeaponStats Weapon;
	TArray<FCBWeaponStats> Weapons;
	TArray<int32> Ammo;
	TArray<int32> Reserve;
	int32 Slot = 0;
	int32 AbilityLevels[3] = { 1, 1, 1 };

	float Health = 100.f;
	float MaxHealth = 100.f;
	float Armor = 0.f;
	float WalkSpeed = 260.f;

	bool bDead = false;
	bool bGrabbed = false;
	TWeakObjectPtr<class ACBZombie> Grabber;
	float GrabEscape = 0.f;
	float GrabNextHurt = 0.f;
	bool bLobbyDormant = false;
	bool bAiming = false;
	bool bSprintHeld = false;
	bool bTriggerHeld = false;
	bool bReloading = false;
	/** Tube-fed pump reload (shell-by-shell); box-mag shotguns stay on FinishReload. */
	bool bTubeReload = false;
	int32 TubeReloadNeed = 0;
	int32 TubeReloadDone = 0;
	float TubeShellPeriod = 0.4f;
	bool bFireAfterPump = false;
	float ReloadEndTime = 0.f;
	float LastFireTime = -100.f;
	float DarknessAmt = 0.f, DarknessEnd = 0.f;
	float MuzzleFlashEndTime = 0.f;
	float DeathTime = 0.f;
	float ForwardInput = 0.f;
	float RightInput = 0.f;
	float SlowMultiplier = 1.f;
	float SlowEndTime = 0.f;
	float FootstepDistance = 0.f;
	float NextMeleeTime = 0.f;
	float SwitchEndTime = 0.f;
	/** A20.4 limp strength 0..1 when HP < 35% */
	float LimpAlpha = 0.f;
	float NextHurtBreath = 0.f;
	float NextHeartbeat = 0.f;
	int32 HeartbeatPhase = 0;

	TArray<FVector> Trail;

	// bodycam procedural state
	bool bBodycamInit = false;
	FRotator SmoothedView = FRotator::ZeroRotator;
	FRotator RecoilKick = FRotator::ZeroRotator;
	float BobPhase = 0.f;
	float BobAmount = 0.f;
	float LeanTarget = 0.f;
	float LeanAlpha = 0.f;
	float LandDip = 0.f;
	float HitShake = 0.f;
	float DamageFlash = 0.f;
	float AimAlpha = 0.f;
	float SprintAlpha = 0.f;
	float WallAlpha = 0.f;
	float HeldGearStart = -10.f;
	float HeldGearEnd = -10.f;
	int32 HeldGearMode = 0;
	FTransform HeldGearRest;
	/** Bone the gear follows (rightHand / leftLowerArm); NAME_None = camera-relative (mask). */
	FName HeldGearBone;
	FString HeldGearKey;
	float HeldGearNextLoop = -1.f;
	void UpdateHeldGear(float Now);
	float ReloadAlpha = 0.f;
	float WeaponKick = 0.f;
	bool bKitActive = false;
	/** kit arms carry our own gun model (SMG / shotgun / LMG / sniper): the M4 is hidden, the gun rides the kit weapon bone */
	bool bKitOwnGun = false;
	FTransform KitGunOffset = FTransform::Identity;
	float KitAnimUntil = 0.f;
	bool bKitIdle = false;
	FVector ViewDeltaLoc = FVector::ZeroVector;
	FRotator ViewDeltaRot = FRotator::ZeroRotator;
	void RefreshKit();
	void UpdateKit(float Dt);
	void KitPlay(const TCHAR* Anim, float Rate, bool bLoop);
	/** per-shot muzzle flip (pistol slide snap / long-gun buck), fast decay; camera-space degrees */
	float ShotFlip = 0.f;
	float ShotPunch = 0.f;
	float DashFovPunch = 0.f;
	float DashRollPunch = 0.f;
	float HitStopUntil = -1.f;
	int32 ShotCount = 0;
	/** melee viewmodel swing */
	float MeleeSwingStart = -10.f;
	float MeleeSwingDur = 0.45f;
	int32 MeleeSwingKind = 0;
	/** 0 stab (knife), 1 slash (machete / katana / cleaver), 2 two-hand swing (bat), 3 overhead chop (axe / sledge) */
	int32 MeleeStyle = 1;
	bool bMeleeHeavy = false;
	int32 MeleeCombo = 0;
	float LastMeleeTime = -10.f;
	/** trigger held on a blade: < 0.3 s light attack on release, longer = charged heavy attack */
	float MeleeHoldStart = -1.f;
	float Stamina = 100.f;
	float StaminaRegenAt = 0.f;
	FTimerHandle MeleeTimer;
	FCBWeaponStats PendingMelee;
	void MeleeHit();
	bool SpendStamina(float Cost);
	/** top of the sights above the weapon root (cm), from the mesh bounds */
	float AdsSightHeight = 0.f;
	float SwitchAlpha = 0.f;

	// A16/A21: Minigun spin-up state
	bool bMinigunSpinUp = false;
	float MinigunSpinAlpha = 0.f;
	float MinigunSpinStartTime = 0.f;

	// A19: grab escape auto-mash (Space/F hold)
	bool bGrabMashHeld = false;
	void TickGrabAutoMash(float Dt);
	void OnGrabMashPressed(const FInputActionValue& Value);
	void OnGrabMashReleased(const FInputActionValue& Value);
};
