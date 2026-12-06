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
