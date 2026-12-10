// COOMBIE BODYCAM - lobby: the selected operator on a lit stage in front of a camera (web lobby 3D preview)
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CBGunHold.h"
#include "CBLobbyStage.generated.h"

class USkeletalMeshComponent;
class USpotLightComponent;
class UPointLightComponent;
class UCameraComponent;
class UStaticMeshComponent;

UCLASS()
class COOMBIEBODYCAM_API ACBLobbyStage : public AActor
{
	GENERATED_BODY()

public:
	ACBLobbyStage();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	void SetOperator(const FString& OperatorId, const FLinearColor& Accent, const FLinearColor& CostumeA, const FLinearColor& CostumeB);
	/** Put the equipped primary into the right hand so idle rifle poses aren't empty-handed. */
	void SetPreviewWeapon(const FString& Variant);
	/** one-shot gesture (cast / shout / reload) when something is picked */
	void PlayGesture(const TCHAR* ClipId);
	/** mouse drag in the stage area turns the model */
	void AddSpin(float Degrees) { SpinVel += Degrees; MarkUserInput(); }
	/** mouse drag (pixels): turns 1:1 while held, keeps the fling speed on release */
	void DragSpin(float DeltaPx);
	/** mouse wheel: closer / wider framing */
	void AddZoom(float Steps);
	void MarkUserInput();
	void FrameCamera();
	/** Runtime studio walls \u2014 survives Live Coding (no new UPROPERTY layout). */
	void EnsureStudioBooth();

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Turntable;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkeletalMeshComponent> Model;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Floor;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Backdrop;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> PreviewGun;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USpotLightComponent> Key;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> Rim;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> Fill;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Camera;

private:
	FString Current;
	FString CurrentGun;
	float Yaw = 0.f;
	float SpinVel = 0.f;
	float LastUserInput = -100.f;
	float AutoSpin = 0.f;
	float ZoomFov = 40.f;
	float GestureEnd = 0.f;
	int32 ReframeLeft = 0;
	bool bFaceLocked = false;
	bool bLobbyGunFollowHand = false;
	bool bLobbyGunMelee = false;
	float LobbyGunScale = 1.f;
	float LobbyGunGripZ = 0.f;
	FRotator LobbyGunAlign = FRotator::ZeroRotator;
	FVector LobbyGunGripShift = FVector::ZeroVector;
	TWeakObjectPtr<class UAnimSequence> Idle;
	// hands on the preview gun via IK (same solver as the first-person arms)
	FCBGunGrips LobbyGrips;
	float LobbyLeftW = 1.f;
	FVector LobbyRWristTarget = FVector::ZeroVector;
	/** authored (Lyra) weapon idle drives both arms; the gun is fitted into the right palm */
	bool bLyraHold = false;
	float LobbyStanceYaw = 0.f;
	bool LobbyLyraGunRoot(FTransform& OutGunRoot) const;
	bool bLobbyRWristValid = false;
	void SnapLobbyGunToHand();
	float GestureStart = 0.f;
	bool bLobbyReloadGesture = false;
	/** A20.2: next idle fidget (scan / check weapon / look) */
	float NextLobbyFidget = 0.f;
	/** A20.1: operator personality idle key (lyra_rifle_idle / mx_rifle_idle / scan…) */
	FString LobbyIdleKey;

	const TCHAR* PickLobbyIdleKey(bool bPistol) const;
	void ApplyLobbyRifleHold();
};
