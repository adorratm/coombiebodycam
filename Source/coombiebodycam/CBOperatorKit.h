// COOMBIE BODYCAM - the web operators (Rocketbox models + the web animation library, baked by
// SourceArt/Operators/bake.js and imported to /Game/CB/Operators/op_<id>)
#pragma once

#include "CoreMinimal.h"

class USkeletalMesh;
class UAnimSequence;
class USkeletalMeshComponent;

struct COOMBIEBODYCAM_API FCBOperatorKit
{
	USkeletalMesh* Mesh = nullptr;
	/** clip id (lower case: idle, walk, run, reload, fire, castthrow ...) -> sequence */
	TMap<FString, UAnimSequence*> Anims;

	UAnimSequence* Find(const TCHAR* ClipId) const;
	bool IsValid() const { return Mesh != nullptr; }
};

namespace CBOperatorKit
{
	/** Loads (once) and keeps the operator's mesh + clips alive. Empty kit when not imported yet. */
	COOMBIEBODYCAM_API const FCBOperatorKit& Get(const FString& OperatorId);

	/** Turns the mesh so the model faces the actor's +X and puts its feet on the capsule bottom. */
	COOMBIEBODYCAM_API void Align(USkeletalMeshComponent* Comp, float CapsuleHalfHeight);
	/** Masked skin (hair cards / lashes / eye rings use the atlas alpha): MI_op_<id> built by cb_build_world.py,
	 *  or a runtime MID of M_CB_Operator fed with the atlas textures. */
	COOMBIEBODYCAM_API void ApplySkin(USkeletalMeshComponent* Comp);
}

/** A27: the realistic soldier (Quantum sample, UE5 skeleton) worn over an existing animated mesh. The old mesh keeps doing all
 *  the animation, IK and hand work ("puppeteer") but is drawn invisible; the soldier copies its pose every frame. */
namespace CBSoldier
{
	/** Body = the whole man (lobby); Arms = only the bare arms (first person, also over the M4 kit's hands);
	 *  Legs = trousers, boots and holster under the bodycam (the torso round the lens stays hidden) */
	enum class EPart : uint8 { Body, Arms, Legs };
	/** Call after the driver's pose is final for this frame. Creates the soldier on first use. False = pack missing / switched off. */
	COOMBIEBODYCAM_API bool Wear(USkeletalMeshComponent* Driver, EPart Part, const FString& OperatorId, bool bWanted = true);
	/** A32: moves the soldier's left hand by this much (world, cm) after the pose is copied, the arm follows (two-bone IK) */
	COOMBIEBODYCAM_API void NudgeLeftHand(const USkeletalMeshComponent* Driver, const FVector& WorldDelta);
	/** A35: finger closing (index, other three, thumb) of the worn first-person hands; 1 = as in the clip, 0 = open */
	void CloseHands(const USkeletalMeshComponent* Driver, const FVector& Right, const FVector& Left);
}
