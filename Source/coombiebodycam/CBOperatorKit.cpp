#include "CBOperatorKit.h"
#include "Engine/Texture.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

#include "AnimationRuntime.h"
#include "Animation/AnimSequence.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Modules/ModuleManager.h"

UAnimSequence* FCBOperatorKit::Find(const TCHAR* ClipId) const
{
	if (UAnimSequence* const* A = Anims.Find(FString(ClipId).ToLower())) return *A;
	return nullptr;
}

namespace CBOperatorKit
{
	static const TCHAR* Clips[] = {
		TEXT("idle"), TEXT("walk"), TEXT("walkBack"), TEXT("strafeLeft"), TEXT("strafeRight"), TEXT("run"), TEXT("runBack"),
		TEXT("runStrafeLeft"), TEXT("runStrafeRight"), TEXT("fire"), TEXT("reload"), TEXT("castThrow"), TEXT("castShout"),
		TEXT("castRoll"), TEXT("castMelee"), TEXT("castKick"), TEXT("castShove"), TEXT("ability"), TEXT("jump"), TEXT("deathA"),
		TEXT("deathC"), TEXT("hit"), TEXT("kneelDown"), TEXT("kneelUp"), TEXT("radioCall"), TEXT("pointFwd"), TEXT("pocket"),
		TEXT("turnLeft"), TEXT("turnRight"), TEXT("knockdown"), TEXT("impactBig"), TEXT("electrocuted"), TEXT("deathD"), TEXT("deathE"),
		// Lyra (Epic) weapon clips retargeted onto every operator by SourceArt/cb_retarget_lyra.py
		TEXT("lyra_rifle_idle"), TEXT("lyra_rifle_scan"), TEXT("lyra_rifle_fidget"), TEXT("lyra_rifle_ads"), TEXT("lyra_rifle_reload"),
		TEXT("lyra_rifle_equip"), TEXT("lyra_pistol_idle"), TEXT("lyra_pistol_scan"), TEXT("lyra_pistol_reload"), TEXT("lyra_pistol_equip"),
		// Mixamo clips retargeted onto every operator by SourceArt/cb_mixamo_myretarget.py
		TEXT("mx_elbow"), TEXT("mx_stab"), TEXT("mx_slash"), TEXT("mx_power_slash"), TEXT("mx_down_slash"), TEXT("mx_bat_swing"),
		TEXT("mx_throw"), TEXT("mx_reload_rifle"), TEXT("mx_kneel"), TEXT("mx_rifle_idle"), TEXT("mx_pistol_idle"), TEXT("mx_dying") };

	const FCBOperatorKit& Get(const FString& OperatorId)
	{
		static TMap<FString, FCBOperatorKit> Cache;
		const FString Key = OperatorId.ToLower();
		// rebuild kits that were cached with empty clips OR a wrong body mesh (clip-named skeletal assets)
		if (const FCBOperatorKit* K = Cache.Find(Key))
		{
			const FString Exact = FString::Printf(TEXT("op_%s"), *Key);
			const bool bMeshOk = K->Mesh && K->Mesh->GetName().Equals(Exact, ESearchCase::IgnoreCase);
			if (bMeshOk && K->Anims.Num() > 0) return *K;
			Cache.Remove(Key);
		}

		FCBOperatorKit Kit;
		IAssetRegistry& AR = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		TArray<FAssetData> Assets;
		AR.GetAssetsByPath(FName(*FString::Printf(TEXT("/Game/CB/Operators/op_%s"), *Key)), Assets, true);

		TArray<UAnimSequence*> Seqs;
		TArray<USkeletalMesh*> Meshes;
		const FString Exact = FString::Printf(TEXT("op_%s"), *Key);
		for (const FAssetData& D : Assets)
		{
			UObject* O = D.GetAsset();
			if (USkeletalMesh* M = Cast<USkeletalMesh>(O))
			{
				const FString N = M->GetName().ToLower();
				// Interchange dumps PhysicsAsset next to clips \u2014 only keep the body mesh.
				if (N.Contains(TEXT("physics")) || N.Contains(TEXT("skeleton"))) continue;
				bool bLooksLikeClip = false;
				for (const TCHAR* Clip : Clips)
				{
					const FString C = FString(Clip).ToLower();
					if (N == Exact + C || N.EndsWith(C)) { bLooksLikeClip = true; break; }
				}
				if (bLooksLikeClip) continue;
				Meshes.Add(M);
			}
			else if (UAnimSequence* S = Cast<UAnimSequence>(O))
			{
				Seqs.Add(S);
			}
		}
		for (USkeletalMesh* M : Meshes)
		{
			if (M->GetName().Equals(Exact, ESearchCase::IgnoreCase)) { Kit.Mesh = M; break; }
		}
		if (!Kit.Mesh && Meshes.Num() > 0) Kit.Mesh = Meshes[0];
		// importer names vary: "idle", "op_reis_idle", "op_breakeridle", "Anim_idle"
		// Interchange concatenates without underscore (op_<id><clip>); prefer shortest match so
		// "strafeLeft" wins over "runStrafeLeft".
		for (const TCHAR* Clip : Clips)
		{
			const FString Want = FString(Clip).ToLower();
			const FString WantUs = TEXT("_") + Want;
			const FString WantGlued = Key + Want;
			UAnimSequence* Best = nullptr;
			for (UAnimSequence* S : Seqs)
			{
				const FString N = S->GetName().ToLower();
				const bool Match = N == Want || N == WantGlued || N.EndsWith(WantUs) || N.EndsWith(Want);
				if (!Match) continue;
				if (!Best || N.Len() < Best->GetName().Len()) Best = S;
			}
			if (Best) Kit.Anims.Add(Want, Best);
		}
		if (Kit.Mesh) Kit.Mesh->AddToRoot();
		for (auto& P : Kit.Anims) P.Value->AddToRoot();
		if (Kit.Mesh) UE_LOG(LogTemp, Log, TEXT("COOMBIE: operator %s -> %s, %d clips"), *Key, *Kit.Mesh->GetName(), Kit.Anims.Num());
		return Cache.Add(Key, Kit);
	}

	void Align(USkeletalMeshComponent* Comp, float CapsuleHalfHeight)
	{
		USkeletalMesh* M = Comp ? Comp->GetSkeletalMeshAsset() : nullptr;
		if (!M) return;
		const FReferenceSkeleton& Ref = M->GetRefSkeleton();
		auto Pos = [&Ref](const TCHAR* Bone, FVector& Out)
		{
			const int32 I = Ref.FindBoneIndex(FName(Bone));
			if (I == INDEX_NONE) return false;
			Out = FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, I).GetLocation();
			return true;
		};
		FVector L, R;
		if (!Pos(TEXT("leftUpperArm"), L) || !Pos(TEXT("rightUpperArm"), R)) return;
		// model right (left arm -> right arm) must end up on the actor's +Y
		const FVector Right = (R - L) * FVector(1.f, 1.f, 0.f);
		// Put model-right on actor +Y so the operator faces actor +X (stage camera).
		const float Yaw = 90.f - FMath::RadiansToDegrees(FMath::Atan2(Right.Y, Right.X));

		// Bounds are safer than bone.Z \u2014 Rocketbox/glTF ref poses are often Y-up, so Head.Z\u22480
		// and the old HeightCm/Z path blew the scale up until the camera sat inside the torso.
		const FBoxSphereBounds B = M->GetBounds();
		const float MeshHeight = FMath::Max(1.f, B.BoxExtent.Z * 2.f);
		// Lobby (capsule=0) and gameplay both normalize to ~human height. Skipping near-1.0 scales
		// left oversized Rocketbox imports filling the character-select lens.
		const float TargetCm = (CapsuleHalfHeight > 0.f) ? FMath::Max(140.f, CapsuleHalfHeight * 1.9f) : 170.f;
		float Scale = TargetCm / MeshHeight;
		if (CapsuleHalfHeight > 0.f && Scale > 0.92f && Scale < 1.08f) Scale = 1.f;
		Scale = FMath::Clamp(Scale, 0.01f, 100.f);
		Comp->SetRelativeScale3D(FVector(Scale));

		const float BottomZ = (B.Origin.Z - B.BoxExtent.Z) * Scale;
		Comp->SetRelativeRotation(FRotator(0.f, Yaw, 0.f));
		Comp->SetRelativeLocation(FVector(0.f, 0.f, -CapsuleHalfHeight - BottomZ));
		UE_LOG(LogTemp, Log, TEXT("COOMBIE: Align %s meshH=%.1f scale=%.3f yaw=%.1f bottom=%.1f"), *M->GetName(), MeshHeight, Scale, Yaw, BottomZ);
	}
}

namespace CBOperatorKit
{
	void ApplySkin(USkeletalMeshComponent* Comp)
	{
		USkeletalMesh* M = Comp ? Comp->GetSkeletalMeshAsset() : nullptr;
		if (!M) return;
		const FString Name = M->GetName();
		UMaterialInterface* Skin = LoadObject<UMaterialInterface>(nullptr,
			*FString::Printf(TEXT("/Game/CB/Materials/Operators/MI_%s.MI_%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Skin)
		{
			UE_LOG(LogTemp, Warning, TEXT("COOMBIE: no MI_%s - run cb_build_world.py"), *Name);
			return;
		}
		// feed the atlas textures explicitly (the editor-side MI parameters did not stick)
		{
			FAssetRegistryModule& AR = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
			TArray<FAssetData> Found;
			AR.Get().GetAssetsByPath(FName(*FString::Printf(TEXT("/Game/CB/Operators/%s"), *Name)), Found, true);
			UTexture* ColorTex = nullptr;
			UTexture* NormalTex = nullptr;
			for (const FAssetData& D : Found)
			{
				const FString N = D.AssetName.ToString().ToLower();
				if (!N.Contains(TEXT("color")) && !N.Contains(TEXT("normal"))) continue;
				if (UTexture* T = Cast<UTexture>(D.GetAsset()))
				{
					if (N.Contains(TEXT("normal"))) NormalTex = T;
					else ColorTex = T;
				}
			}
			if (ColorTex)
			{
				UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Skin, Comp);
				MID->SetTextureParameterValue(TEXT("BaseColor"), ColorTex);
				if (NormalTex) MID->SetTextureParameterValue(TEXT("Normal"), NormalTex);
				Skin = MID;
			}
			else UE_LOG(LogTemp, Warning, TEXT("COOMBIE: skin %s has no atlas texture"), *Name);
		}
		for (int32 i = 0; i < Comp->GetNumMaterials(); ++i) Comp->SetMaterial(i, Skin);
		UE_LOG(LogTemp, Log, TEXT("COOMBIE: skin %s -> %s"), *Name, *Skin->GetName());
	}
}
