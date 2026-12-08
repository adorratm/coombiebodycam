// COOMBIE BODYCAM - hands on the gun (web gunHold.ts): grip / support / magwell / charging-handle points per model,
// and the two-bone IK targets for a skinned operator (first-person arms or the lobby preview).
#pragma once

#include "CoreMinimal.h"
#include "CBTypes.h"

struct FCBGunModel;
class USkeletalMeshComponent;
class UCBAnimInstance;

/** Points in weapon-root space (cm): X along the barrel, Y right, Z up. Origin = pistol grip. */
struct FCBGunGrips
{
	FVector Grip = FVector::ZeroVector;
	FVector Support = FVector(25.f, 0.f, 2.f);
	FVector Magwell = FVector(7.f, 0.f, -5.f);
	FVector Charge = FVector(-3.f, -2.f, 9.f);
	bool bPistol = false;
	bool bMelee = false;
	bool bShotgun = false;
	bool bPump = false;
	bool bBolt = false;
};

/** Override for the left hand (reload, radio, throw ...). World space. */
struct FCBHandPose
{
	FVector Wrist = FVector::ZeroVector;
	FVector Finger = FVector::ForwardVector;
	FVector Thumb = FVector::UpVector;
	float Weight = 0.f; // 0 = stay on the gun, 1 = fully on this pose
};

namespace CBGunHold
{
	COOMBIEBODYCAM_API FCBGunGrips Make(const FCBGunModel* Model, const FCBWeaponStats& W, float MeshScale);
	/** Left hand resting on the gun (support / cup) in world space. */
	COOMBIEBODYCAM_API FCBHandPose LeftOnGun(const FTransform& GunWorld, const FCBGunGrips& G);
	/** Right wrist on the grip in world space. */
	COOMBIEBODYCAM_API FCBHandPose RightOnGun(const FTransform& GunWorld, const FCBGunGrips& G);
	/** Push both hand targets into the anim instance (component space). Down/Side orient the elbows. */
	COOMBIEBODYCAM_API void Apply(USkeletalMeshComponent* Mesh, UCBAnimInstance* Anim, const FCBHandPose& Right, const FCBHandPose& Left,
		float RightWeight, float LeftWeight, const FVector& DownWorld, const FVector& RightWorld, const FVector& LeftPoleBias = FVector::ZeroVector, const FVector& RightPoleBias = FVector::ZeroVector);
	/** smooth blend between two hand poses */
	COOMBIEBODYCAM_API FCBHandPose Lerp(const FCBHandPose& A, const FCBHandPose& B, float T);
}
