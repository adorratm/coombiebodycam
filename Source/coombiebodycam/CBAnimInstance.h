// COOMBIE BODYCAM - code-only animation instance (no AnimBP needed)
// Cross-fades looping locomotion clips, layers one-shot actions (full body or upper body only)
// and bends the spine to the aim pitch. Used by the bodycam operator and by zombies.
#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "CBAnimInstance.generated.h"

class UAnimSequence;

struct FCBAnimLayer
{
	TObjectPtr<UAnimSequence> Seq = nullptr;
	float Time = 0.f;
	float Rate = 1.f;
	bool bLoop = true;
};

struct FCBAnimState
{
	FCBAnimLayer Base;          // current loop
	FCBAnimLayer PrevBase;      // loop we're fading out of
	float BaseBlend = 1.f;      // 0 -> 1 weight of Base vs PrevBase
	float BaseBlendTime = 0.2f;

	FCBAnimLayer Action;        // one-shot
	float ActionWeight = 0.f;
	float ActionBlendIn = 0.12f;
	float ActionBlendOut = 0.2f;
	bool bActionUpperBody = false;
	bool bActionActive = false;

	float AimPitch = 0.f;           // degrees, + = up
	FVector AimAxisCS = FVector::ZeroVector; // component-space bend axis
	FName UpperRoot = NAME_None;    // first bone of the upper-body layer

	// two-bone hand IK (0 = right, 1 = left), component space: wrist target, desired finger / thumb directions, elbow pole
	FVector IKTarget[2] = { FVector::ZeroVector, FVector::ZeroVector };
	FVector IKFinger[2] = { FVector::ForwardVector, FVector::ForwardVector };
	FVector IKThumb[2] = { FVector::UpVector, FVector::UpVector };
	FVector IKPole[2] = { FVector::ZeroVector, FVector::ZeroVector };
	float IKWeight[2] = { 0.f, 0.f };
	/** first-person viewmodel: everything but the arms collapses to nothing */
	bool bFPArmsOnly = false;
};

struct FCBAnimProxy : public FAnimInstanceProxy
{
	FCBAnimProxy() {}
	explicit FCBAnimProxy(UAnimInstance* InInstance) : FAnimInstanceProxy(InInstance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual void Update(float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	FCBAnimState State;
	bool bSanitizeFace = false;

private:
	static void Advance(FCBAnimLayer& L, float Dt);
	static bool Sample(const FCBAnimLayer& L, FPoseContext& Out);
	void SanitizeFaceBones(FPoseContext& Output) const;
	void ApplyHandIK(FPoseContext& Output) const;
	TArray<float> UpperWeights;
	int32 CachedUpperBones = -1;
	FName CachedUpperRoot = NAME_None;
};

UCLASS(Transient, NotBlueprintable)
class COOMBIEBODYCAM_API UCBAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** Switch the looping clip (cross-fades). Same clip only updates the play rate. */
	void SetLoop(UAnimSequence* Seq, float Rate = 1.f, float BlendTime = 0.2f);
	/** Play a one-shot. bUpperBody keeps the legs on the loop (reload while walking). Returns the clip length at Rate. */
	float PlayAction(UAnimSequence* Seq, float Rate = 1.f, bool bUpperBody = false, float BlendIn = 0.12f, float BlendOut = 0.2f);
	void StopAction();
	bool IsActionPlaying() const;
	void SetAim(float PitchDegrees, const FVector& BendAxisComponentSpace);
	void SetUpperBodyRoot(FName Bone) { Pending.UpperRoot = Bone; }
	/** Side 0 = right hand, 1 = left. All vectors in component space. Weight 0 disables. */
	void SetHandIK(int32 Side, const FVector& WristCS, const FVector& FingerDirCS, const FVector& ThumbDirCS, const FVector& PoleCS, float Weight)
	{
		Side = FMath::Clamp(Side, 0, 1);
		Pending.IKTarget[Side] = WristCS; Pending.IKFinger[Side] = FingerDirCS; Pending.IKThumb[Side] = ThumbDirCS;
		Pending.IKPole[Side] = PoleCS; Pending.IKWeight[Side] = FMath::Clamp(Weight, 0.f, 1.f);
	}
	void ClearHandIK() { Pending.IKWeight[0] = Pending.IKWeight[1] = 0.f; }
	void SetFPArmsOnly(bool bOn) { Pending.bFPArmsOnly = bOn; }

	UAnimSequence* GetLoop() const { return Pending.Base.Seq; }

	/** Lobby preview: kill jaw/eye tracks + morph curves that explode Rocketbox faces. */
	void SetLobbyFaceSanitize(bool bEnable);
	bool IsLobbyFaceSanitize() const;

	/** game-thread copy that the proxy reads in PreUpdate */
	FCBAnimState Pending;
	bool bResetBase = false;
	bool bNewAction = false;
	bool bStopAction = false;
	float ActionEndTime = 0.f;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;
};
