// COOMBIE BODYCAM - web weaponAssets.ts VARIANT_MODELS: which CC0 gun model each armory variant uses
// (origin = grip, barrel along the model's long axis, muzzle offset in metres from the web metadata).
#pragma once

#include "CoreMinimal.h"

class UStaticMesh;
class UMeshComponent;

struct FCBGunModel
{
	const TCHAR* Variant;
	const TCHAR* File;
	uint32 Tint;
	bool bTint;
	float Scale;
	uint32 Glow;
	float GripZ;
	FVector Muzzle; // web: x right, y up, z barrel (metres)
	// Barrel axis in the imported mesh: 0=+X, 1=+Y, 2=+Z, negative = flip (e.g. -1 = -Y)
	int8 BarrelAxis = 0; // default +X
};

namespace CBWeaponModels
{
	COOMBIEBODYCAM_API const FCBGunModel* Find(const FString& Variant, bool bMelee, int32 ArchetypeIndex);
	/** eye point of a real model: X = metres forward of the grip origin, Y = metres up (optic / rear-sight centre) */
	COOMBIEBODYCAM_API bool SightFor(const TCHAR* File, FVector2D& Out);
	/** A28: cm the barrel / sight line sits right (+) of the model origin; many models are centred on their charging handle instead */
	COOMBIEBODYCAM_API float CentreLineFor(const TCHAR* File);
	/** /Game/CB/Weapons/<file> imported by cb_build_world.py */
	COOMBIEBODYCAM_API UStaticMesh* LoadMesh(const TCHAR* File);
	/** /Game/CB/Weapons/Parts/<File><Suffix> ("_body" / "_mag" from cb_split_weapon_mags.py), null if not imported. */
	COOMBIEBODYCAM_API UStaticMesh* LoadPart(const TCHAR* File, const TCHAR* Suffix);
	/** Swap chalky Interchange mats for MI_Gun_* + tint/metal response. */
	COOMBIEBODYCAM_API void PolishMesh(UMeshComponent* Mesh, const FCBGunModel* Model, bool bMelee);
}
