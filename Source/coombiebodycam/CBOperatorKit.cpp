#include "CBOperatorKit.h"
#include "Engine/Texture.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

#include "AnimationRuntime.h"
#include "Animation/AnimSequence.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "Misc/PackageName.h"
#include "Components/SkeletalMeshComponent.h"
#include "HAL/IConsoleManager.h"
#include "UObject/UObjectIterator.h"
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

// ------------------------------------------------------------------ A27: the soldier over the old rig

static TAutoConsoleVariable<int32> CVarSoldier(TEXT("cb.soldier"), 1, TEXT("1 = realistic soldier body / arms over the old rigs, 0 = old models"));

static TAutoConsoleVariable<int32> CVarMetaHead(TEXT("cb.op.Head"), 1, TEXT("1 = operators with a MetaHuman wear its head and hair, 0 = the soldier's own head"));

static TAutoConsoleVariable<float> CVarChest(TEXT("cb.op.Chest"), 0.82f, TEXT("size of the MetaHuman's own shoulders and chest under the shirt"));
static TAutoConsoleVariable<float> CVarSlim(TEXT("cb.op.Slim"), 1.f, TEXT("women in the soldier's clothes: 1 = narrower shoulders, arms and waist, 0 = the man's body as it is"));
static TAutoConsoleVariable<float> CVarNeck(TEXT("cb.op.Neck"), 0.88f, TEXT("thick necks (Breaker, Havoc): width of the neck inside the collar (A40)"));
static TAutoConsoleVariable<float> CVarChestDrop(TEXT("cb.op.ChestDrop"), 1.5f, TEXT("cm the MetaHuman's own shoulders are lowered under the shirt"));
static TAutoConsoleVariable<int32> CVarOwnBody(TEXT("cb.op.Own"), 0, TEXT("1 = the generated operator bodies of 2026-12-27 (rejected: pale faces, broken shoulders), 0 = soldier / old models"));

namespace CBSoldier
{
	struct FBonePair { const TCHAR* Out; const TCHAR* Rocket; const TCHAR* Kit; const TCHAR* Child; };
	// %s = side. Rocket: "left"/"right" + name; Kit: "Left"/"Right" + name
	static const FBonePair GTorso[] = {
		{ TEXT("pelvis"), TEXT("hips"), nullptr, nullptr }, { TEXT("spine_01"), TEXT("spine"), nullptr, nullptr },
		{ TEXT("spine_03"), TEXT("chest"), nullptr, nullptr }, { TEXT("spine_05"), TEXT("upperChest"), nullptr, nullptr },
		{ TEXT("neck_01"), TEXT("neck"), nullptr, nullptr }, { TEXT("head"), TEXT("head"), nullptr, nullptr } };
	static const FBonePair GSide[] = {
		{ TEXT("clavicle"), TEXT("Shoulder"), nullptr, nullptr },
		{ TEXT("upperarm"), TEXT("UpperArm"), TEXT("Arm"), TEXT("lowerarm") },
		{ TEXT("lowerarm"), TEXT("LowerArm"), TEXT("ForeArm"), TEXT("hand") },
		{ TEXT("hand"), TEXT("Hand"), TEXT("Hand"), TEXT("middle_01") },
		{ TEXT("thumb_01"), TEXT("ThumbMetacarpal"), TEXT("HandThumb1"), TEXT("thumb_02") },
		{ TEXT("thumb_02"), TEXT("ThumbProximal"), TEXT("HandThumb2"), TEXT("thumb_03") },
		{ TEXT("thumb_03"), TEXT("ThumbDistal"), TEXT("HandThumb3"), nullptr },
		{ TEXT("index_01"), TEXT("IndexProximal"), TEXT("HandIndex1"), TEXT("index_02") },
		{ TEXT("index_02"), TEXT("IndexIntermediate"), TEXT("HandIndex2"), TEXT("index_03") },
		{ TEXT("index_03"), TEXT("IndexDistal"), TEXT("HandIndex3"), nullptr },
		{ TEXT("middle_01"), TEXT("MiddleProximal"), TEXT("HandMiddle1"), TEXT("middle_02") },
		{ TEXT("middle_02"), TEXT("MiddleIntermediate"), TEXT("HandMiddle2"), TEXT("middle_03") },
		{ TEXT("middle_03"), TEXT("MiddleDistal"), TEXT("HandMiddle3"), nullptr },
		{ TEXT("ring_01"), TEXT("RingProximal"), TEXT("HandRing1"), TEXT("ring_02") },
		{ TEXT("ring_02"), TEXT("RingIntermediate"), TEXT("HandRing2"), TEXT("ring_03") },
		{ TEXT("ring_03"), TEXT("RingDistal"), TEXT("HandRing3"), nullptr },
		{ TEXT("pinky_01"), TEXT("LittleProximal"), TEXT("HandPinky1"), TEXT("pinky_02") },
		{ TEXT("pinky_02"), TEXT("LittleIntermediate"), TEXT("HandPinky2"), TEXT("pinky_03") },
		{ TEXT("pinky_03"), TEXT("LittleDistal"), TEXT("HandPinky3"), nullptr },
		{ TEXT("thigh"), TEXT("UpperLeg"), nullptr, TEXT("calf") }, { TEXT("calf"), TEXT("LowerLeg"), nullptr, TEXT("foot") },
		{ TEXT("foot"), TEXT("Foot"), nullptr, TEXT("ball") }, { TEXT("ball"), TEXT("Toes"), nullptr, nullptr } };

	struct FRig
	{
		TWeakObjectPtr<const USkeletalMesh> D, O;
		TArray<int32> Drv;            // per soldier bone: driver bone or none
		TArray<FQuat> Pre;            // inv(driver ref) * align * soldier ref
		TArray<bool> CopyPos;         // take the driver's joint position (arm chain: the hands stay on the gun)
		TArray<int32> TwistHand;      // forearm twist bones: the hand they follow
		TArray<float> TwistPart;
		float HipRatio = 1.f;
		int32 Pelvis = INDEX_NONE;
	};

	static const FRig* GetRig(const USkeletalMesh* D, const USkeletalMesh* O)
	{
		static TArray<TUniquePtr<FRig>> Rigs;
		for (const TUniquePtr<FRig>& R : Rigs) if (R->D.Get() == D && R->O.Get() == O) return R.Get();
		const FReferenceSkeleton& DR = D->GetRefSkeleton();
		const FReferenceSkeleton& OR = O->GetRefSkeleton();
		const int32 N = OR.GetNum();
		TUniquePtr<FRig> R = MakeUnique<FRig>();
		R->D = D; R->O = O;
		R->Drv.Init(INDEX_NONE, N); R->Pre.Init(FQuat::Identity, N); R->CopyPos.Init(false, N);
		R->TwistHand.Init(INDEX_NONE, N); R->TwistPart.Init(0.f, N);
		TArray<FTransform> DC, OC;
		FAnimationRuntime::FillUpComponentSpaceTransforms(DR, DR.GetRefBonePose(), DC);
		FAnimationRuntime::FillUpComponentSpaceTransforms(OR, OR.GetRefBonePose(), OC);
		TArray<FQuat> Al; Al.Init(FQuat::Identity, N);
		TArray<int32> ChildO; ChildO.Init(INDEX_NONE, N);
		auto Pair = [&](const FString& OutName, const FString& DrvName, const FString& ChildName, bool bArm)
		{
			const int32 o = OR.FindBoneIndex(FName(*OutName)), d = DR.FindBoneIndex(FName(*DrvName));
			if (o == INDEX_NONE || d == INDEX_NONE) return;
			R->Drv[o] = d;
			R->CopyPos[o] = bArm;
			if (!ChildName.IsEmpty()) ChildO[o] = OR.FindBoneIndex(FName(*ChildName));
		};
		const bool bKit = DR.FindBoneIndex(TEXT("RightForeArm")) != INDEX_NONE && DR.FindBoneIndex(TEXT("rightLowerArm")) == INDEX_NONE;
		if (!bKit) for (const FBonePair& B : GTorso) Pair(B.Out, B.Rocket, FString(), false);
		for (int32 s = 0; s < 2; ++s)
		{
			const TCHAR* Suf = s == 0 ? TEXT("_l") : TEXT("_r");
			for (const FBonePair& B : GSide)
			{
				const TCHAR* Src = bKit ? B.Kit : B.Rocket;
				if (!Src) continue;
				const bool bLeg = FCString::Strcmp(B.Out, TEXT("thigh")) == 0 || FCString::Strcmp(B.Out, TEXT("calf")) == 0
					|| FCString::Strcmp(B.Out, TEXT("foot")) == 0 || FCString::Strcmp(B.Out, TEXT("ball")) == 0;
				Pair(FString(B.Out) + Suf, FString(bKit ? (s == 0 ? TEXT("Left") : TEXT("Right")) : (s == 0 ? TEXT("left") : TEXT("right"))) + Src,
					B.Child ? FString(B.Child) + Suf : FString(), !bLeg);
			}
			// thumb side of the palm: gives the wrist and forearm their roll
			const int32 oI = OR.FindBoneIndex(FName(*(FString(TEXT("index_01")) + Suf))), oP = OR.FindBoneIndex(FName(*(FString(TEXT("pinky_01")) + Suf)));
			const int32 oH = OR.FindBoneIndex(FName(*(FString(TEXT("hand")) + Suf))), oL = OR.FindBoneIndex(FName(*(FString(TEXT("lowerarm")) + Suf)));
			if (oI != INDEX_NONE && oP != INDEX_NONE && R->Drv[oI] != INDEX_NONE && R->Drv[oP] != INDEX_NONE)
			{
				const FVector LatO = OC[oI].GetLocation() - OC[oP].GetLocation(), LatD = DC[R->Drv[oI]].GetLocation() - DC[R->Drv[oP]].GetLocation();
				for (const int32 b : { oL, oH })
				{
					if (b == INDEX_NONE || R->Drv[b] == INDEX_NONE || ChildO[b] == INDEX_NONE || R->Drv[ChildO[b]] == INDEX_NONE) continue;
					const FQuat QO = FRotationMatrix::MakeFromXZ(OC[ChildO[b]].GetLocation() - OC[b].GetLocation(), LatO).ToQuat();
					const FQuat QD = FRotationMatrix::MakeFromXZ(DC[R->Drv[ChildO[b]]].GetLocation() - DC[R->Drv[b]].GetLocation(), LatD).ToQuat();
					Al[b] = QD * QO.Inverse();
					ChildO[b] = -2; // solved
				}
			}
			for (const TCHAR* Tw : { TEXT("lowerarm_twist_01"), TEXT("lowerarm_twist_02") })
			{
				const int32 t = OR.FindBoneIndex(FName(*(FString(Tw) + Suf)));
				if (t == INDEX_NONE || oH == INDEX_NONE) continue;
				R->TwistHand[t] = oH;
				R->TwistPart[t] = FMath::Clamp(OR.GetRefBonePose()[t].GetLocation().Size() / FMath::Max(1.0, OR.GetRefBonePose()[oH].GetLocation().Size()), 0.0, 1.0);
			}
		}
		for (int32 i = 0; i < N; ++i)
		{
			const int32 Par = OR.GetParentIndex(i);
			if (ChildO[i] != -2)
			{
				const FQuat Base = Par != INDEX_NONE ? Al[Par] : FQuat::Identity;
				Al[i] = Base;
				if (ChildO[i] >= 0 && R->Drv[i] != INDEX_NONE && R->Drv[ChildO[i]] != INDEX_NONE)
				{
					const FVector DirO = Base.RotateVector(OC[ChildO[i]].GetLocation() - OC[i].GetLocation()).GetSafeNormal();
					const FVector DirD = (DC[R->Drv[ChildO[i]]].GetLocation() - DC[R->Drv[i]].GetLocation()).GetSafeNormal();
					Al[i] = FQuat::FindBetweenNormals(DirO, DirD) * Base;
				}
			}
			if (R->Drv[i] != INDEX_NONE) R->Pre[i] = DC[R->Drv[i]].GetRotation().Inverse() * Al[i] * OC[i].GetRotation();
		}
		R->Pelvis = OR.FindBoneIndex(TEXT("pelvis"));
		if (R->Pelvis != INDEX_NONE && R->Drv[R->Pelvis] != INDEX_NONE)
			R->HipRatio = OC[R->Pelvis].GetLocation().Z / FMath::Max(1.0, DC[R->Drv[R->Pelvis]].GetLocation().Z);
		int32 Mapped = 0;
		for (int32 d : R->Drv) Mapped += d != INDEX_NONE;
		UE_LOG(LogTemp, Log, TEXT("COOMBIE: soldier rig %s <- %s, %d bones mapped, hip ratio %.2f"), *O->GetName(), *D->GetName(), Mapped, R->HipRatio);
		Rigs.Add(MoveTemp(R));
		return Rigs.Last().Get();
	}

	/** shirt / trousers / vest colours per operator (multiplied with the beige - blue originals) */
	static void Outfit(const FString& Id, FLinearColor& Shirt, FLinearColor& Pants, FLinearColor& Gear)
	{
		struct F { const TCHAR* Id; FLinearColor S, P, G; };
		static const F Rows[] = {
			{ TEXT("warden"),   { 0.16f, 0.2f, 0.32f },  { 0.18f, 0.2f, 0.28f },  { 0.16f, 0.17f, 0.2f } },
			{ TEXT("ghost"),    { 0.1f, 0.1f, 0.11f },   { 0.12f, 0.12f, 0.13f }, { 0.12f, 0.12f, 0.13f } },
			{ TEXT("ironclad"), { 0.35f, 0.35f, 0.36f }, { 0.3f, 0.3f, 0.32f },   { 0.3f, 0.31f, 0.34f } },
			{ TEXT("breaker"),  { 0.55f, 0.42f, 0.26f }, { 0.4f, 0.4f, 0.42f },   { 0.55f, 0.5f, 0.42f } },
			{ TEXT("havoc"),    { 0.5f, 0.2f, 0.13f },   { 0.35f, 0.32f, 0.28f }, { 0.32f, 0.3f, 0.27f } },
			{ TEXT("tox"),      { 0.4f, 0.45f, 0.2f },   { 0.4f, 0.42f, 0.3f },   { 0.42f, 0.44f, 0.32f } },
			{ TEXT("reis"),     { 0.3f, 0.34f, 0.22f },  { 0.4f, 0.42f, 0.32f },  { 0.45f, 0.47f, 0.36f } },
			{ TEXT("sahin"),    { 0.75f, 0.68f, 0.5f },  { 0.85f, 0.8f, 0.68f },  { 0.8f, 0.75f, 0.62f } },
			{ TEXT("valkyrie"), { 0.3f, 0.35f, 0.4f },   { 0.3f, 0.35f, 0.4f },   { 0.26f, 0.3f, 0.35f } },
			{ TEXT("spark"),    { 0.5f, 0.3f, 0.15f },   { 0.4f, 0.3f, 0.2f },    { 0.34f, 0.29f, 0.22f } },
			{ TEXT("cadi"),     { 0.16f, 0.09f, 0.2f },  { 0.13f, 0.12f, 0.15f }, { 0.17f, 0.14f, 0.19f } },
			{ TEXT("kasap"),    { 0.42f, 0.08f, 0.07f }, { 0.22f, 0.22f, 0.25f }, { 0.28f, 0.22f, 0.18f } },
		};
		Shirt = Pants = Gear = FLinearColor(0.5f, 0.5f, 0.45f);
		for (const F& R : Rows) if (Id.Equals(R.Id, ESearchCase::IgnoreCase)) { Shirt = R.S; Pants = R.P; Gear = R.G; return; }
	}

	/** A30: every operator has a body of his / her own (SourceArt/ZombieGen/opbuild.py); null = not imported here */
	static USkeletalMesh* OwnBody(const FString& Id)
	{
		if (CVarOwnBody.GetValueOnGameThread() == 0) return nullptr;
		static TMap<FString, TWeakObjectPtr<USkeletalMesh>> Own;
		if (const TWeakObjectPtr<USkeletalMesh>* Known = Own.Find(Id)) if (Known->IsValid()) return Known->Get();
		static TMap<FString, double> NextTry; // not imported yet: look again now and then, not every frame
		double& Next = NextTry.FindOrAdd(Id);
		if (FPlatformTime::Seconds() < Next) return nullptr;
		Next = FPlatformTime::Seconds() + 5.0;
		const FString N = TEXT("op_") + Id.ToLower();
		USkeletalMesh* M = LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/CB/Operators/New/%s/%s.%s"), *N, *N, *N), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (M)
		{
			M->AddToRoot();
			Own.Add(Id, M);
		}
		return M;
	}

	/** hands (first and third person) in the skin tone of the face */
	static FLinearColor HandTone(const FString& Id)
	{
		if (Id.Equals(TEXT("warden"), ESearchCase::IgnoreCase)) return FLinearColor(0.34f, 0.25f, 0.21f);
		if (Id.Equals(TEXT("reis"), ESearchCase::IgnoreCase)) return FLinearColor(0.90f, 0.80f, 0.72f);
		if (Id.Equals(TEXT("kasap"), ESearchCase::IgnoreCase)) return FLinearColor(0.96f, 0.86f, 0.80f);
		if (Id.Equals(TEXT("spark"), ESearchCase::IgnoreCase)) return FLinearColor(0.62f, 0.48f, 0.40f);
		if (Id.Equals(TEXT("sahin"), ESearchCase::IgnoreCase)) return FLinearColor(0.86f, 0.74f, 0.64f);
		return FLinearColor::White;
	}

	static bool IsWoman(const FString& Id)
	{
		static const TCHAR* Ids[] = { TEXT("valkyrie"), TEXT("tox"), TEXT("ghost"), TEXT("spark"), TEXT("sahin"), TEXT("cadi") };
		for (const TCHAR* W : Ids) if (Id.Equals(W, ESearchCase::IgnoreCase)) return true;
		return false;
	}

	/** A34: there is no free woman's outfit on this skeleton: the man's body is made slimmer bone by bone (x runs along the bone, so lengths and hands stay) */
	static FVector SlimScale(const FName Bone)
	{
		const FString B = Bone.ToString();
		if (B.Contains(TEXT("thumb")) || B.Contains(TEXT("index")) || B.Contains(TEXT("middle")) || B.Contains(TEXT("ring")) || B.Contains(TEXT("pinky"))) return FVector(1.0, 0.86, 0.86);
		if (B.StartsWith(TEXT("hand_"))) return FVector(0.96, 0.88, 0.88);
		if (B.Contains(TEXT("lowerarm")) || B.Contains(TEXT("wrist"))) return FVector(1.0, 0.86, 0.86);
		if (B.Contains(TEXT("upperarm"))) return FVector(1.0, 0.84, 0.84);
		if (B.Contains(TEXT("clavicle"))) return FVector(0.9, 0.9, 0.9);
		if (B.StartsWith(TEXT("spine_04")) || B.StartsWith(TEXT("spine_05"))) return FVector(1.0, 0.95, 0.90);
		if (B.StartsWith(TEXT("spine_01")) || B.StartsWith(TEXT("spine_02")) || B.StartsWith(TEXT("spine_03"))) return FVector(1.0, 0.94, 0.87);
		if (B.StartsWith(TEXT("neck"))) return FVector(1.0, 0.9, 0.9);
		if (B.Contains(TEXT("calf")) || B.StartsWith(TEXT("foot"))) return FVector(1.0, 0.92, 0.92);
		return FVector::OneVector; // hips and thighs stay: that is what makes the shape
	}

	static TMap<TWeakObjectPtr<const USkeletalMeshComponent>, FVector> GNudge;
	void NudgeLeftHand(const USkeletalMeshComponent* Driver, const FVector& WorldDelta) { GNudge.Add(Driver, WorldDelta); }

	/** A35: how far the fingers are closed (index, other three, thumb): 1 = as the clip has them (a fist), 0 = open; right hand / left hand */
	struct FCBFists { FVector R = FVector::OneVector, L = FVector::OneVector; };
	static TMap<TWeakObjectPtr<const USkeletalMeshComponent>, FCBFists> GFists;
	void CloseHands(const USkeletalMeshComponent* Driver, const FVector& Right, const FVector& Left)
	{
		FCBFists& F = GFists.FindOrAdd(Driver);
		F.R = Right;
		F.L = Left;
	}

	/** per bone: 0 = no finger, else 1 + (index 0, others 1, thumb 2) + 3 for the left hand */
	static const TArray<uint8>& FingerCodes(const USkeletalMesh* Mesh)
	{
		static TMap<TWeakObjectPtr<const USkeletalMesh>, TArray<uint8>> Codes;
		TArray<uint8>& C = Codes.FindOrAdd(Mesh);
		const FReferenceSkeleton& Skel = Mesh->GetRefSkeleton();
		if (C.Num() != Skel.GetNum())
		{
			C.SetNumZeroed(Skel.GetNum());
			for (int32 i = 0; i < C.Num(); ++i)
			{
				const FString B = Skel.GetBoneName(i).ToString();
				if (B.Contains(TEXT("metacarpal"))) continue;
				const int32 Kind = B.StartsWith(TEXT("index_0")) ? 1 : B.StartsWith(TEXT("thumb_0")) ? 3
					: B.StartsWith(TEXT("middle_0")) || B.StartsWith(TEXT("ring_0")) || B.StartsWith(TEXT("pinky_0")) ? 2 : 0;
				if (Kind) C[i] = static_cast<uint8>(Kind + (B.EndsWith(TEXT("_l")) ? 3 : 0));
			}
		}
		return C;
	}

	/** left hand moved by Delta (component space), shoulder stays, elbow bends in the plane it already has */
	static void ReachLeft(const FReferenceSkeleton& Skel, TArray<FTransform>& Pose, const FVector& Delta)
	{
		const int32 U = Skel.FindBoneIndex(TEXT("upperarm_l")), L = Skel.FindBoneIndex(TEXT("lowerarm_l")), H = Skel.FindBoneIndex(TEXT("hand_l"));
		if (U == INDEX_NONE || L == INDEX_NONE || H == INDEX_NONE) return;
		const FVector A = Pose[U].GetLocation(), B = Pose[L].GetLocation(), C = Pose[H].GetLocation();
		const double Up = FVector::Dist(A, B), Low = FVector::Dist(B, C);
		FVector Want = C + Delta;
		const double Far = FMath::Clamp(FVector::Dist(A, Want), FMath::Abs(Up - Low) + 1.0, (Up + Low) * 0.995);
		const FVector Dir = (Want - A).GetSafeNormal();
		Want = A + Dir * Far;
		FVector Bend = B - A; // the elbow stays on the side where it is
		Bend = (Bend - Dir * FVector::DotProduct(Bend, Dir)).GetSafeNormal();
		if (Bend.IsNearlyZero()) return;
		const double Along = (Up * Up - Low * Low + Far * Far) / (2.0 * Far);
		const FVector NewB = A + Dir * Along + Bend * FMath::Sqrt(FMath::Max(0.0, Up * Up - Along * Along));
		const FQuat QU = FQuat::FindBetweenNormals((B - A).GetSafeNormal(), (NewB - A).GetSafeNormal());
		const FQuat QL = FQuat::FindBetweenNormals((C - B).GetSafeNormal(), (Want - NewB).GetSafeNormal());
		TArray<uint8> Part;
		Part.Init(0, Pose.Num());
		for (int32 i = 0; i < Pose.Num(); ++i)
		{
			const int32 Up1 = Skel.GetParentIndex(i);
			Part[i] = i == U ? 1 : i == L ? 2 : i == H ? 3 : Up1 != INDEX_NONE ? Part[Up1] : 0;
			if (Part[i] == 0) continue;
			const FVector X = Pose[i].GetLocation();
			if (Part[i] == 1) { Pose[i].SetLocation(A + QU.RotateVector(X - A)); Pose[i].SetRotation((QU * Pose[i].GetRotation()).GetNormalized()); }
			else if (Part[i] == 2) { Pose[i].SetLocation(NewB + QL.RotateVector(X - B)); Pose[i].SetRotation((QL * Pose[i].GetRotation()).GetNormalized()); }
			else Pose[i].SetLocation(X + Want - C); // the hand keeps its own angle on the gun
		}
	}

	/** A31: the operator's MetaHuman (SourceArt/cb_mh_make.py), only its head and hair are used, over the soldier's body. null = not made yet */
	static UBlueprintGeneratedClass* HeadClass(const FString& Id)
	{
		if (CVarMetaHead.GetValueOnGameThread() == 0) return nullptr;
		static TMap<FString, TWeakObjectPtr<UBlueprintGeneratedClass>> Known;
		if (const TWeakObjectPtr<UBlueprintGeneratedClass>* K = Known.Find(Id)) if (K->IsValid()) return K->Get();
		static TMap<FString, double> NextTry;
		double& Next = NextTry.FindOrAdd(Id);
		if (FPlatformTime::Seconds() < Next) return nullptr;
		Next = FPlatformTime::Seconds() + 5.0;
		const FString N = TEXT("MH_") + Id.ToLower();
		const FString Package = FString::Printf(TEXT("/Game/CB/MetaHumans/%s/BP_%s"), *N, *N);
		if (!FPackageName::DoesPackageExist(Package)) return nullptr;
		UBlueprintGeneratedClass* C = LoadObject<UBlueprintGeneratedClass>(nullptr, *FString::Printf(TEXT("%s.BP_%s_C"), *Package, *N), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (C)
		{
			C->AddToRoot();
			Known.Add(Id, C);
		}
		return C;
	}

	static TMap<TWeakObjectPtr<const UPoseableMeshComponent>, TWeakObjectPtr<UPoseableMeshComponent>> GFacePose;

	/** face bones = the soldier's bones of the same name; chest and shoulder bones are shrunk so no skin comes through the shirt */
	static void TuckChest(const UPoseableMeshComponent* Body, const FReferenceSkeleton& BodyRef, const TArray<FTransform>& BodyCS)
	{
		const TWeakObjectPtr<UPoseableMeshComponent>* P = GFacePose.Find(Body);
		UPoseableMeshComponent* Pose = P ? P->Get() : nullptr;
		if (!Pose || !Pose->GetSkinnedAsset()) return;
		const FReferenceSkeleton& R = Pose->GetSkinnedAsset()->GetRefSkeleton();
		const int32 N = R.GetNum();
		if (Pose->BoneSpaceTransforms.Num() != N) return;
		const float Squeeze = CVarChest.GetValueOnGameThread(), Drop = CVarChestDrop.GetValueOnGameThread();
		static TMap<const USkinnedAsset*, TArray<int32>> FaceLinks; // body bone, or -1; +100000 = a chest bone
		TArray<int32>& Map = FaceLinks.FindOrAdd(Pose->GetSkinnedAsset());
		if (Map.Num() != N)
		{
			Map.SetNum(N);
			for (int32 i = 0; i < N; ++i)
			{
				const FString B = R.GetBoneName(i).ToString();
				Map[i] = BodyRef.FindBoneIndex(R.GetBoneName(i));
				if (B.Contains(TEXT("neck")) && !B.Contains(TEXT("clavicle"))) Map[i] += 200000;
				else if (B.Contains(TEXT("clavicle")) || B.Contains(TEXT("upperarm")) || B.Contains(TEXT("latissimus")) || B.StartsWith(TEXT("spine_0"))) Map[i] += 100000;
			}
		}
		const TArray<FTransform>& Ref = R.GetRefBonePose();
		TArray<FTransform> Plain, Final;
		const FString FaceName = Pose->GetSkinnedAsset()->GetName();
		const double NeckK = FaceName.Contains(TEXT("breaker")) || FaceName.Contains(TEXT("havoc")) ? FMath::Clamp(CVarNeck.GetValueOnGameThread(), 0.6f, 1.f) : 1.0;
		const int32 Neck1Body = BodyRef.FindBoneIndex(TEXT("neck_01")), Neck2Body = BodyRef.FindBoneIndex(TEXT("neck_02")) != INDEX_NONE ? BodyRef.FindBoneIndex(TEXT("neck_02")) : BodyRef.FindBoneIndex(TEXT("head"));
		Plain.SetNumUninitialized(N);
		Final.SetNumUninitialized(N);
		for (int32 i = 0; i < N; ++i)
		{
			const bool bNeck = Map[i] >= 199999;
			const bool bChest = !bNeck && Map[i] >= 99999;
			const int32 B = bNeck ? Map[i] - 200000 : bChest ? Map[i] - 100000 : Map[i];
			const int32 Par = R.GetParentIndex(i);
			Plain[i] = BodyCS.IsValidIndex(B) ? BodyCS[B] : Par != INDEX_NONE ? Ref[i] * Plain[Par] : Ref[i];
			Plain[i].SetScale3D(FVector::OneVector); // the body's own slimming (women) is not for the head
			Final[i] = Plain[i];
			if (bChest)
			{
				Final[i].SetScale3D(FVector(Squeeze));
				Final[i].AddToTranslation(FVector(0.f, 0.f, -Drop));
			}
			else if (bNeck && NeckK < 0.999 && BodyCS.IsValidIndex(Neck1Body) && BodyCS.IsValidIndex(Neck2Body))
			{
				// full squeeze at the collar, none from the throat upwards
				const FVector Base = BodyCS[Neck1Body].GetLocation(), Up = (BodyCS[Neck2Body].GetLocation() - Base).GetSafeNormal();
				const FVector Off = Plain[i].GetLocation() - Base;
				const double H = Off | Up;
				const double K = FMath::Lerp(NeckK, 1.0, FMath::Clamp((H - 1.0) / 6.0, 0.0, 1.0));
				Final[i].SetLocation(Base + Up * H + (Off - Up * H) * K);
				Final[i].SetScale3D(FVector(K));
			}
			Pose->BoneSpaceTransforms[i] = Par != INDEX_NONE ? Final[i].GetRelativeTransform(Final[Par]) : Final[i];
		}
		Pose->MarkRefreshTransformDirty();
		Pose->RefreshBoneTransforms();
	}

	/** Copies the face and the hair pieces out of the MetaHuman blueprint and hangs them on the soldier. */
	static void PutHead(UPoseableMeshComponent* Body, UBlueprintGeneratedClass* Class, TArray<TWeakObjectPtr<UPrimitiveComponent>>& Parts)
	{
		if (!Class || !Class->SimpleConstructionScript) return;
		// A40: simulated hair flew over the face on every quick turn (and cost GPU time): it follows the head instead
		if (IConsoleVariable* Sim = IConsoleManager::Get().FindConsoleVariable(TEXT("r.HairStrands.Simulation"))) if (Sim->GetInt() != 0) Sim->Set(0, ECVF_SetByGameSetting);
		const TArray<USCS_Node*>& Nodes = Class->SimpleConstructionScript->GetAllNodes();
		USkeletalMeshComponent* Face = nullptr;
		auto Common = [Body](UPrimitiveComponent* C, USceneComponent* Parent)
		{
			C->CreationMethod = EComponentCreationMethod::Instance;
			C->SetupAttachment(Parent);
			C->SetRelativeTransform(FTransform::Identity);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->LightingChannels = Body->LightingChannels;
			C->SetCastShadow(Body->CastShadow);
			C->SetHiddenInGame(false);
			C->SetVisibility(true);
		};
		for (const USCS_Node* Node : Nodes)
		{
			USkeletalMeshComponent* T = Node ? Cast<USkeletalMeshComponent>(Node->ComponentTemplate) : nullptr;
			if (!T || !Node->GetVariableName().ToString().Equals(TEXT("Face"))) continue;
			Face = NewObject<USkeletalMeshComponent>(Body->GetOwner(), USkeletalMeshComponent::StaticClass(), NAME_None, RF_Transient, T);
			Face->SetAnimInstanceClass(nullptr);
			Face->SetDisablePostProcessBlueprint(true);
			Common(Face, Body);
			Face->SetBoundsScale(3.f);
			Face->RegisterComponent();
			// A33: the face follows an unseen copy of itself, so its shoulders can be drawn in under the shirt (TuckChest)
			UPoseableMeshComponent* Pose = NewObject<UPoseableMeshComponent>(Body->GetOwner(), NAME_None, RF_Transient);
			Pose->SetSkinnedAssetAndUpdate(Face->GetSkeletalMeshAsset());
			Common(Pose, Body);
			Pose->SetCastShadow(false);
			Pose->SetHiddenInGame(true);
			Pose->RegisterComponent();
			GFacePose.Add(Body, Pose);
			Face->SetLeaderPoseComponent(Pose, true);
			Parts.Add(Face);
			Parts.Add(Pose);
			break;
		}
		if (!Face) return;
		int32 Hair = 0;
		for (const USCS_Node* Node : Nodes)
		{
			UPrimitiveComponent* T = Node ? Cast<UPrimitiveComponent>(Node->ComponentTemplate) : nullptr;
			if (!T || !T->GetClass()->GetName().Contains(TEXT("GroomComponent"))) continue;
			const FObjectProperty* Asset = FindFProperty<FObjectProperty>(T->GetClass(), TEXT("GroomAsset"));
			if (!Asset || !Asset->GetObjectPropertyValue_InContainer(T)) continue;
			UPrimitiveComponent* G = NewObject<UPrimitiveComponent>(Body->GetOwner(), T->GetClass(), NAME_None, RF_Transient, T);
			Common(G, Face);
			G->RegisterComponent();
			Parts.Add(G);
			++Hair;
		}
		UE_LOG(LogTemp, Log, TEXT("COOMBIE: head %s, %d hair pieces, lods %d"), *Class->GetName(), Hair, Face->GetNumLODs());
	}

	bool Wear(USkeletalMeshComponent* Driver, EPart Part, const FString& OperatorId, bool bWanted)
	{
		struct FWorn { TWeakObjectPtr<UPoseableMeshComponent> Out; TArray<TWeakObjectPtr<UPrimitiveComponent>> Head; FString Id; TArray<TWeakObjectPtr<UMaterialInterface>> Old; };
		static TMap<TWeakObjectPtr<USkeletalMeshComponent>, FWorn> All;
		if (!Driver || !Driver->GetOwner() || !Driver->IsRegistered()) return false;
		USkeletalMesh* DMesh = Driver->GetSkeletalMeshAsset();
		static TWeakObjectPtr<USkeletalMesh> Meshes[2];
		TWeakObjectPtr<USkeletalMesh> OMesh = Part == EPart::Arms ? nullptr : OwnBody(OperatorId);
		if (OMesh.IsValid() && Part == EPart::Body) bWanted = true; // the women too, now that they have bodies
		if (!bWanted && Part != EPart::Legs && IsWoman(OperatorId) && CVarOwnBody.GetValueOnGameThread() == 0 && HeadClass(OperatorId)) bWanted = true; // A34: with a MetaHuman head
		UBlueprintGeneratedClass* HeadBP = Part == EPart::Body && !OMesh.IsValid() ? HeadClass(OperatorId) : nullptr;
		TWeakObjectPtr<USkeletalMesh>& Common = Meshes[Part == EPart::Arms ? 1 : 0];
		if (!OMesh.IsValid()) OMesh = Common;
		if (!OMesh.IsValid())
		{
			OMesh = LoadObject<USkeletalMesh>(nullptr, Part != EPart::Arms ? TEXT("/Game/CB/Quantum/SKM_Character.SKM_Character") : TEXT("/Game/CB/Quantum/SKM_Arms.SKM_Arms"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (OMesh.IsValid()) OMesh->AddToRoot();
			Common = OMesh;
		}
		static TWeakObjectPtr<UMaterialInterface> Hidden;
		if (!Hidden.IsValid())
		{
			Hidden = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/CB/Quantum/M_CB_QHidden.M_CB_QHidden"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (Hidden.IsValid()) Hidden->AddToRoot();
		}
		const bool bOn = bWanted && DMesh && OMesh.IsValid() && Hidden.IsValid() && CVarSoldier.GetValueOnGameThread() != 0;
		FWorn* W = All.Find(Driver);
		// the kit draws hands and gun with one mesh: only its hand slots are replaced
		auto OurSlot = [Driver](int32 i)
		{
			const TArray<FName> Slots = Driver->GetMaterialSlotNames();
			const FString N = Slots.IsValidIndex(i) ? Slots[i].ToString() : FString();
			return !(N.Contains(TEXT("M4")) || N.Contains(TEXT("Bullet")));
		};
		if (!bOn)
		{
			if (W && W->Out.IsValid() && W->Out->IsVisible())
			{
				W->Out->SetVisibility(false, true);
				for (int32 i = 0; i < Driver->GetNumMaterials(); ++i)
					if (Driver->GetMaterial(i) == Hidden.Get() && W->Old.IsValidIndex(i) && W->Old[i].IsValid()) Driver->SetMaterial(i, W->Old[i].Get());
			}
			return false;
		}
		if (!W || !W->Out.IsValid())
		{
			for (auto It = All.CreateIterator(); It; ++It) if (!It.Key().IsValid()) It.RemoveCurrent();
			FWorn New;
			UPoseableMeshComponent* P = NewObject<UPoseableMeshComponent>(Driver->GetOwner());
			P->SetupAttachment(Driver);
			P->SetSkinnedAssetAndUpdate(OMesh.Get());
			P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			P->LightingChannels = Driver->LightingChannels;
			P->SetCastShadow(Driver->CastShadow);
			P->SetBoundsScale(4.f);
			P->RegisterComponent();
			New.Out = P;
			W = &All.Add(Driver, MoveTemp(New));
		}
		UPoseableMeshComponent* Out = W->Out.Get();
		if (W->Id != OperatorId || Out->GetNumMaterials() == 0)
		{
			W->Id = OperatorId;
			Out->EmptyOverrideMaterials();
			if (Out->GetSkinnedAsset() != OMesh.Get()) Out->SetSkinnedAssetAndUpdate(OMesh.Get());
			FLinearColor Shirt, Pants, Gear;
			Outfit(OperatorId, Shirt, Pants, Gear);
			for (const TWeakObjectPtr<UPrimitiveComponent>& C : W->Head) if (C.IsValid()) C->DestroyComponent();
			W->Head.Reset();
			if (HeadBP) PutHead(Out, HeadBP, W->Head);
			const bool bNewHead = W->Head.Num() > 0;
			const TArray<FName> Slots = Out->GetMaterialSlotNames();
			for (int32 i = 0; i < Slots.Num(); ++i)
			{
				if (bNewHead)
				{
					const FString H = Slots[i].ToString();
					if (H.Contains(TEXT("Cap")) || H.Contains(TEXT("Eye")) || H.Contains(TEXT("Sclera")) || H.Contains(TEXT("Teeth")) || H.Contains(TEXT("Head"))) { Out->SetMaterial(i, Hidden.Get()); continue; }
				}
				const FString N = Slots[i].ToString();
				const bool bShirt = N.Contains(TEXT("Shirt")), bPants = N.Contains(TEXT("Jeans"));
				const bool bGear = N.Contains(TEXT("Cap")) || N.Contains(TEXT("Bulletproof")) || N.Contains(TEXT("Holster")) || N.Contains(TEXT("Drops"));
				if (Part == EPart::Legs && !bPants && !N.Contains(TEXT("Holster")) && !N.Contains(TEXT("Drops")) && !N.Contains(TEXT("Pistol"))) { Out->SetMaterial(i, Hidden.Get()); continue; }
				if (N.Contains(TEXT("Patches"))) { Out->SetMaterial(i, Hidden.Get()); continue; } // the shop's own name badge
				if (N.Contains(TEXT("Quantum_Arms")))
				{
					Out->SetMaterial(i, nullptr);
					if (UMaterialInstanceDynamic* Skin = Out->CreateDynamicMaterialInstance(i)) Skin->SetVectorParameterValue(TEXT("ClothTint"), HandTone(OperatorId));
					continue;
				}
				if (!bShirt && !bPants && !bGear) continue;
				Out->SetMaterial(i, nullptr);
				if (UMaterialInstanceDynamic* M = Out->CreateDynamicMaterialInstance(i)) M->SetVectorParameterValue(TEXT("ClothTint"), bShirt ? Shirt : bPants ? Pants : Gear);
			}
		}
		const bool bShow = Driver->IsVisible() && !Driver->bHiddenInGame;
		if (Out->IsVisible() != bShow) Out->SetVisibility(bShow, true);
		if (!bShow) return true;
		W->Old.SetNum(FMath::Max(W->Old.Num(), Driver->GetNumMaterials()));
		for (int32 i = 0; i < Driver->GetNumMaterials(); ++i)
		{
			UMaterialInterface* Cur = Driver->GetMaterial(i);
			if (Cur == Hidden.Get() || !OurSlot(i)) continue;
			W->Old[i] = Cur;
			Driver->SetMaterial(i, Hidden.Get());
		}

		const FRig* Rig = GetRig(DMesh, OMesh.Get());
		const TArray<FTransform>& DP = Driver->GetComponentSpaceTransforms();
		const FReferenceSkeleton& OR = OMesh->GetRefSkeleton();
		const int32 N = OR.GetNum();
		if (!Rig || DP.Num() != DMesh->GetRefSkeleton().GetNum() || Out->BoneSpaceTransforms.Num() != N) return true;
		const TArray<FTransform>& Ref = OR.GetRefBonePose();
		static TArray<FTransform> CS;
		CS.SetNumUninitialized(N, EAllowShrinking::No);
		const FCBFists* Fists = Part == EPart::Arms ? GFists.Find(Driver) : nullptr;
		const TArray<uint8>* Codes = Fists ? &FingerCodes(OMesh.Get()) : nullptr;
		static TArray<FQuat> ClipRot; // rotations before the fingers are opened
		ClipRot.SetNumUninitialized(N, EAllowShrinking::No);
		if (Codes)
			for (int32 i = 0; i < N; ++i)
			{
				const int32 Par = OR.GetParentIndex(i), d = Rig->Drv[i];
				ClipRot[i] = d != INDEX_NONE ? (DP[d].GetRotation() * Rig->Pre[i]).GetNormalized()
					: ((Par != INDEX_NONE ? ClipRot[Par] : FQuat::Identity) * Ref[i].GetRotation()).GetNormalized();
			}
		for (int32 i = 0; i < N; ++i)
		{
			const int32 Par = OR.GetParentIndex(i);
			const FTransform PT = Par != INDEX_NONE ? CS[Par] : FTransform::Identity;
			FTransform T = Ref[i] * PT;
			const int32 d = Rig->Drv[i];
			if (d != INDEX_NONE)
			{
				T.SetRotation((DP[d].GetRotation() * Rig->Pre[i]).GetNormalized());
				if (Rig->CopyPos[i] && Part != EPart::Legs) T.SetLocation(DP[d].GetLocation());
				else if (i == Rig->Pelvis) { FVector L = DP[d].GetLocation(); L.Z *= Rig->HipRatio; T.SetLocation(L); }
			}
			else if (Rig->TwistHand[i] != INDEX_NONE && Rig->Drv[Rig->TwistHand[i]] != INDEX_NONE)
			{
				// share of the wrist roll, so the skin does not wring at the wrist
				const int32 h = Rig->TwistHand[i];
				const FQuat HandLocal = PT.GetRotation().Inverse() * (DP[Rig->Drv[h]].GetRotation() * Rig->Pre[h]);
				const FQuat Delta = (HandLocal * Ref[h].GetRotation().Inverse()).GetNormalized();
				FVector Axis = Ref[h].GetLocation().GetSafeNormal();
				const float Roll = FRotator::NormalizeAxis(FMath::RadiansToDegrees(Delta.GetTwistAngle(Axis))) * Rig->TwistPart[i];
				T.SetRotation((PT.GetRotation() * FQuat(Axis, FMath::DegreesToRadians(Roll)) * Ref[i].GetRotation()).GetNormalized());
			}
			if (Codes && Par != INDEX_NONE && (*Codes)[i] != 0)
			{
				const int32 Code = (*Codes)[i] - 1;
				double Close = (Code >= 3 ? Fists->L : Fists->R)[Code % 3];
				FQuat Local = (ClipRot[Par].Inverse() * ClipRot[i]).GetNormalized();
				if (Close >= 2.0)
				{
					// the clip's left hand lies flat under a handguard: it borrows the right hand's fist
					Close -= 2.0;
					const FString Me = OR.GetBoneName(i).ToString();
					const int32 m = OR.FindBoneIndex(FName(*(Me.LeftChop(2) + TEXT("_r"))));
					const int32 mp = m != INDEX_NONE ? OR.GetParentIndex(m) : INDEX_NONE;
					if (mp != INDEX_NONE) Local = (Ref[i].GetRotation() * Ref[m].GetRotation().Inverse() * (ClipRot[mp].Inverse() * ClipRot[m])).GetNormalized();
				}
				T.SetRotation((PT.GetRotation() * FQuat::Slerp(Ref[i].GetRotation(), Local, FMath::Clamp(Close, 0.0, 1.3))).GetNormalized());
				T.SetLocation(PT.TransformPosition(Ref[i].GetLocation()));
			}
			T.SetScale3D(FVector::OneVector);
			CS[i] = T;
		}
		if (Part == EPart::Arms)
			if (const FVector* Nudge = GNudge.Find(Driver))
				if (!Nudge->IsNearlyZero(0.05)) ReachLeft(OR, CS, Out->GetComponentTransform().InverseTransformVector(*Nudge));
		if (IsWoman(OperatorId) && (Part == EPart::Arms || HeadBP) && CVarSlim.GetValueOnGameThread() > 0.f)
		{
			const double K = FMath::Clamp(CVarSlim.GetValueOnGameThread(), 0.f, 1.5f);
			for (int32 i = 0; i < N; ++i) CS[i].SetScale3D(FMath::Lerp(FVector::OneVector, SlimScale(OR.GetBoneName(i)), K));
		}
		for (int32 i = 0; i < N; ++i)
		{
			const int32 Par = OR.GetParentIndex(i);
			Out->BoneSpaceTransforms[i] = Par != INDEX_NONE ? CS[i].GetRelativeTransform(CS[Par]) : CS[i];
		}
		Out->MarkRefreshTransformDirty();
		Out->RefreshBoneTransforms();
		if (W->Head.Num() > 0) TuckChest(Out, OR, CS);
		return true;
	}
}
