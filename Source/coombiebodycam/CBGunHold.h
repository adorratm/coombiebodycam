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
	/** Optional wrist / finger overrides in gun space (from weapon_grips.json). Empty Weight flags unused. */
	FVector RWrist = FVector::ZeroVector;
	FVector RFinger = FVector::ZeroVector;
	FVector RThumb = FVector::ZeroVector;
	FVector LWrist = FVector::ZeroVector;
	FVector LFinger = FVector::ZeroVector;
	FVector LThumb = FVector::ZeroVector;
	bool bRWrist = false;
	bool bRFinger = false;
	bool bRThumb = false;
	bool bLWrist = false;
	bool bLFinger = false;
	bool bLThumb = false;
	bool bPistol = false;
	bool bMelee = false;
	bool bShotgun = false;
	bool bPump = false;
	bool bBolt = false;
	bool bTwoHandMelee = false;
	float MeleeRoll = 90.f;
	float GripFromEnd = 9.f;
	/** Lookup key in weapon_grips.json (mesh file or melee prop id). */
	FString Key;
};

/** Override for the left hand (reload, radio, throw ...). World space. */
struct FCBHandPose
{
	FVector Wrist = FVector::ZeroVector;
	FVector Finger = FVector::ForwardVector;
	FVector Thumb = FVector::UpVector;
	float Weight = 0.f; // 0 = stay on the gun, 1 = fully on this pose
};

/** A32: where the hands go on a real gun model, read off its side outline (SourceArt/cb_gun_shapes.py): cm along the barrel, cm up, from the mesh origin */
struct FCBGunPoints
{
	const TCHAR* File;
	FVector2D Grip; // middle of the pistol grip / the wrist of the stock
	FVector2D Hold; // underside of the handguard, or the middle of the front grip
	bool bFrontGrip;
	bool bStockWrist; // no pistol grip: the hand lies over the stock
};

namespace CBGunHold
{
	/** null = not measured */
	COOMBIEBODYCAM_API const FCBGunPoints* Points(const FString& File);
	COOMBIEBODYCAM_API FCBGunGrips Make(const FCBGunModel* Model, const FCBWeaponStats& W, float MeshScale, const TCHAR* OverrideKey = nullptr);
	/** Left hand resting on the gun (support / cup) in world space. */
	COOMBIEBODYCAM_API FCBHandPose LeftOnGun(const FTransform& GunWorld, const FCBGunGrips& G);
	/** Right wrist on the grip in world space. */
	COOMBIEBODYCAM_API FCBHandPose RightOnGun(const FTransform& GunWorld, const FCBGunGrips& G);
	/** Push both hand targets into the anim instance (component space). Down/Side orient the elbows. */
	COOMBIEBODYCAM_API void Apply(USkeletalMeshComponent* Mesh, UCBAnimInstance* Anim, const FCBHandPose& Right, const FCBHandPose& Left,
		float RightWeight, float LeftWeight, const FVector& DownWorld, const FVector& RightWorld, const FVector& LeftPoleBias = FVector::ZeroVector, const FVector& RightPoleBias = FVector::ZeroVector);
	/** smooth blend between two hand poses */
	COOMBIEBODYCAM_API FCBHandPose Lerp(const FCBHandPose& A, const FCBHandPose& B, float T);

	/** Load / reload SourceArt/Weapons/Parts/weapon_grips.json (also Saved/weapon_grips.json). */
	COOMBIEBODYCAM_API void ReloadTable();
	/** Effective grip key for the equipped mesh / melee prop. */
	COOMBIEBODYCAM_API FString ActiveKey(const FCBGunGrips& G);
	/** Merge live cb.hand.* (and optional Args key) into weapon_grips.json. */
	COOMBIEBODYCAM_API bool SaveActive(const FCBGunGrips& G, const FString& OverrideKey = FString());
	/** Log the effective grip points for the given table. */
	COOMBIEBODYCAM_API void Dump(const FCBGunGrips& G);
	/** cb.hand.Snap: after IK, pull the procedural gun into the actual right palm. */
	COOMBIEBODYCAM_API bool SnapEnabled();
}
