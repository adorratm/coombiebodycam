#include "CBLobbyStage.h"

#include "CBAnimInstance.h"
#include "CBOperatorKit.h"
#include "CBTypes.h"
#include "CBWeaponModels.h"

#include "Animation/AnimData/IAnimationDataModel.h"
#include "Animation/AnimSequence.h"
#include "Animation/MorphTarget.h"
#include "Animation/Skeleton.h"
#include "AnimationRuntime.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Misc/App.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

#include "HAL/IConsoleManager.h"

// Body right/forward from the shoulder bones. (A21.7 briefly flipped this when it pointed away from the lobby
// camera; that flipped the gun whenever the operator was dragged round past side-on, and the backwards MP7 was
// really a mis-normalised model - so the frame is the shoulders alone again.)
static void CBLobbyBodyFrame(const FVector& SL, const FVector& SR, const UCameraComponent* /*Cam*/, FVector& OutRight, FVector& OutFwd)
{
	OutRight = (SR - SL).GetSafeNormal2D();
	OutFwd = FVector::CrossProduct(OutRight, FVector::UpVector).GetSafeNormal();
}

static TAutoConsoleVariable<float> CVarLobbyYaw(TEXT("cb.lobby.Yaw"), 22.f, TEXT("lobby: three-quarter turn for the armed stance"));
static TAutoConsoleVariable<float> CVarLobbyElbowDown(TEXT("cb.lobby.ElbowDown"), 55.f, TEXT("lobby: how far the support elbow pole drops"));
static TAutoConsoleVariable<float> CVarLobbyRElbowDown(TEXT("cb.lobby.RElbowDown"), 55.f, TEXT("lobby: firing elbow pole drop"));
static TAutoConsoleVariable<float> CVarLobbyRElbowIn(TEXT("cb.lobby.RElbowIn"), 22.f, TEXT("lobby: pull the firing elbow pole in toward the body"));
static TAutoConsoleVariable<FString> CVarLobbyGrip(TEXT("cb.lobby.Grip"), TEXT(""), TEXT("lobby long-gun grip: fwd(spans),up(cm),right(spans)"));
static TAutoConsoleVariable<FString> CVarLobbyBarrel(TEXT("cb.lobby.Barrel"), TEXT(""), TEXT("lobby long-gun barrel dir: fwd,up,right"));
static TAutoConsoleVariable<FString> CVarLobbySupport(TEXT("cb.lobby.Support"), TEXT(""), TEXT("lobby support wrist offset in gun space"));
static TAutoConsoleVariable<FString> CVarLobbyOffR(TEXT("cb.lobby.OffR"), TEXT(""), TEXT("firing wrist from the measured grip, gun space"));
static TAutoConsoleVariable<FString> CVarLobbyOffL(TEXT("cb.lobby.OffL"), TEXT(""), TEXT("support wrist from the measured handguard, gun space"));
static TAutoConsoleVariable<FString> CVarLobbyOffS(TEXT("cb.lobby.OffS"), TEXT(""), TEXT("extra for guns without a pistol grip"));
static TAutoConsoleVariable<float> CVarLobbyViewYaw(TEXT("cb.lobby.ViewYaw"), -35.f, TEXT("lobby: three-quarter turn of the stand (gun side towards the camera)"));
static TAutoConsoleVariable<FString> CVarLobbyRWrist(TEXT("cb.lobby.RWrist"), TEXT(""), TEXT("lobby firing wrist extra offset in gun space"));
static FVector LobbyVec(const TAutoConsoleVariable<FString>& V, const FVector& D)
{
	TArray<FString> P; V.GetValueOnGameThread().ParseIntoArray(P, TEXT(","), true);
	return P.Num() == 3 ? FVector(FCString::Atof(*P[0]), FCString::Atof(*P[1]), FCString::Atof(*P[2])) : D;
}
static TAutoConsoleVariable<int32> CVarLobbyLyra(TEXT("cb.lobby.Lyra"), 0, TEXT("lobby: Lyra body stance + IK hands on the gun"));

namespace
{
	/** Live-Coding-safe face-cull latch (no ACBLobbyStage layout change). */
	TSet<uint32> GFaceCulledIds;

	UMaterialInstanceDynamic* MakeBoothMat(UObject* Outer, const FLinearColor& Color, float Emissive = 0.f)
	{
		// Unlit solid colour \u2014 menu lighting is unreliable at Z=-80000.
		// Project colour master (Color / Emissive / EmissiveStrength / Roughness). The engine's EmissiveMeshMaterial
		// ignored our Color and rendered the booth as washed cyan bands.
		UMaterialInterface* Src = LoadObject<UMaterialInterface>(
			nullptr, TEXT("/Game/CB/Materials/M_CB_Color.M_CB_Color"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Src)
		{
			Src = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"),
				nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		if (!Src)
		{
			Src = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"),
				nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		if (!Src) return nullptr;
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Src, Outer);
		if (!MID) return nullptr;
		// EmissiveMeshMaterial outputs Color as unlit. Keep values in a readable mid-grey range.
		const FLinearColor Lit(
			FMath::Clamp(Color.R, 0.02f, 0.22f),
			FMath::Clamp(Color.G, 0.02f, 0.22f),
			FMath::Clamp(Color.B, 0.02f, 0.22f),
			1.f);
		MID->SetVectorParameterValue(TEXT("Color"), Lit);
		MID->SetVectorParameterValue(TEXT("BaseColor"), Lit);
		MID->SetVectorParameterValue(TEXT("EmissiveColor"), Lit);
		MID->SetVectorParameterValue(TEXT("Emissive"), Lit);
		MID->SetScalarParameterValue(TEXT("EmissiveStrength"), 0.35f);
		MID->SetScalarParameterValue(TEXT("Roughness"), 0.85f);
		MID->SetScalarParameterValue(TEXT("Metallic"), 0.f);
		MID->SetScalarParameterValue(TEXT("Multiplier"), 1.f);
		(void)Emissive;
		return MID;
	}

	UStaticMesh* BasicMesh(const TCHAR* Path)
	{
		return LoadObject<UStaticMesh>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	FName FindHandBone(USkeletalMeshComponent* Mesh)
	{
		static const TCHAR* Names[] = {
			TEXT("rightHand"), TEXT("RightHand"), TEXT("hand_r"), TEXT("Hand_R"), TEXT("mixamorig:RightHand")
		};
		if (!Mesh) return NAME_None;
		for (const TCHAR* N : Names)
		{
			if (Mesh->GetBoneIndex(FName(N)) != INDEX_NONE) return FName(N);
		}
		const int32 Num = Mesh->GetNumBones();
		for (int32 i = 0; i < Num; ++i)
		{
			const FString B = Mesh->GetBoneName(i).ToString().ToLower();
			if (B.Contains(TEXT("righthand")) || B.EndsWith(TEXT("hand_r"))) return Mesh->GetBoneName(i);
		}
		return NAME_None;
	}

	FName FindLeftHandBone(USkeletalMeshComponent* Mesh)
	{
		static const TCHAR* Names[] = {
			TEXT("leftHand"), TEXT("LeftHand"), TEXT("hand_l"), TEXT("Hand_L"), TEXT("mixamorig:LeftHand")
		};
		if (!Mesh) return NAME_None;
		for (const TCHAR* N : Names)
		{
			if (Mesh->GetBoneIndex(FName(N)) != INDEX_NONE) return FName(N);
		}
		const int32 Num = Mesh->GetNumBones();
		for (int32 i = 0; i < Num; ++i)
		{
			const FString B = Mesh->GetBoneName(i).ToString().ToLower();
			if (B.Contains(TEXT("lefthand")) || B.EndsWith(TEXT("hand_l"))) return Mesh->GetBoneName(i);
		}
		return NAME_None;
	}

	FName FindArmBone(USkeletalMeshComponent* Mesh, bool bRight, bool bUpper)
	{
		if (!Mesh) return NAME_None;
		const TCHAR* RUpper[] = { TEXT("rightUpperArm"), TEXT("RightArm"), TEXT("upperarm_r"), TEXT("mixamorig:RightArm") };
		const TCHAR* LUpper[] = { TEXT("leftUpperArm"), TEXT("LeftArm"), TEXT("upperarm_l"), TEXT("mixamorig:LeftArm") };
		const TCHAR* RLower[] = { TEXT("rightLowerArm"), TEXT("RightForeArm"), TEXT("lowerarm_r"), TEXT("mixamorig:RightForeArm") };
		const TCHAR* LLower[] = { TEXT("leftLowerArm"), TEXT("LeftForeArm"), TEXT("lowerarm_l"), TEXT("mixamorig:LeftForeArm") };
		const TCHAR* const* Names = bRight ? (bUpper ? RUpper : RLower) : (bUpper ? LUpper : LLower);
		for (int32 i = 0; i < 4; ++i)
		{
			if (Mesh->GetBoneIndex(FName(Names[i])) != INDEX_NONE) return FName(Names[i]);
		}
		return NAME_None;
	}

	/** Set a bone's component-space transform, preserving its scale. */
	void SetBoneCS(USkeletalMeshComponent* Mesh, FName Bone, const FTransform& ComponentSpace)
	{
		const int32 Idx = Mesh->GetBoneIndex(Bone);
		if (Idx == INDEX_NONE) return;
		TArray<FTransform>& CS = Mesh->GetEditableComponentSpaceTransforms();
		if (!CS.IsValidIndex(Idx)) return;
		FTransform T = ComponentSpace;
		T.SetScale3D(CS[Idx].GetScale3D());
		CS[Idx] = T;
	}

	void HardenLobbyMesh(USkeletalMeshComponent* Mesh)
	{
		if (!Mesh) return;
		Mesh->SetForcedLOD(0);
		Mesh->bEnableUpdateRateOptimizations = false;
		Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		Mesh->PrimaryComponentTick.bTickEvenWhenPaused = true;
		Mesh->PrimaryComponentTick.bStartWithTickEnabled = true;
		Mesh->SetComponentTickEnabled(true);
		Mesh->SetCastShadow(false);
		Mesh->bPauseAnims = false;
		Mesh->bNoSkeletonUpdate = false;
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	void SanitizeLobbyFace(USkeletalMeshComponent* Mesh)
	{
		if (!Mesh || !Mesh->GetSkeletalMeshAsset()) return;
		if (Mesh->GetNumComponentSpaceTransforms() <= 0) return;

		Mesh->SetAllowAnimCurveEvaluation(false);
		Mesh->bDisableMorphTarget = true;
		if (USkeletalMesh* Skel = Mesh->GetSkeletalMeshAsset())
		{
			for (UMorphTarget* MT : Skel->GetMorphTargets())
			{
				if (MT) Mesh->SetMorphTarget(MT->GetFName(), 0.f);
			}
			const TArray<FSkeletalMaterial>& Mats = Skel->GetMaterials();
			UMaterialInterface* Body = nullptr;
			for (const FSkeletalMaterial& M : Mats)
			{
				if (!M.MaterialInterface) continue;
				const FString N = M.MaterialInterface->GetName().ToLower();
				const FString Slot = M.MaterialSlotName.ToString().ToLower();
				if (N.Contains(TEXT("atlas")) || N.Contains(TEXT("body")) || N.Contains(TEXT("skin"))
					|| Slot.Contains(TEXT("body")) || Slot.Contains(TEXT("skin")) || Slot.Contains(TEXT("atlas")))
				{
					Body = M.MaterialInterface;
					break;
				}
			}
			if (!Body && Mats.Num() > 0) Body = Mats[0].MaterialInterface;
			for (int32 i = 0; i < Mats.Num(); ++i)
			{
				const FString Slot = Mats[i].MaterialSlotName.ToString().ToLower();
				const FString MatName = Mats[i].MaterialInterface ? Mats[i].MaterialInterface->GetName().ToLower() : FString();
				const bool bFaceExtra = Slot.Contains(TEXT("eye")) || Slot.Contains(TEXT("teeth"))
					|| Slot.Contains(TEXT("tongue")) || Slot.Contains(TEXT("lash"))
					|| Slot.Contains(TEXT("cornea")) || Slot.Contains(TEXT("sclera"))
					|| Slot.Contains(TEXT("mouth")) || Slot.Contains(TEXT("head"))
					|| MatName.Contains(TEXT("eye")) || MatName.Contains(TEXT("teeth"))
					|| MatName.Contains(TEXT("tongue")) || MatName.Contains(TEXT("cornea"))
					|| MatName.Contains(TEXT("mouth"));
				if (!bFaceExtra) continue;
				if (Body) Mesh->SetMaterial(i, Body);
			}
		}
	}

	/** Hide eye/jaw extras only after a live pose exists. Never call while xforms==0. */
	void CullLobbyFaceExtras(USkeletalMeshComponent* Mesh)
	{
		// HideBone on Rocketbox face bones collapses skinned verts into black holes.
		// Face fix is AnimInstance SanitizeFaceBones (ref pose) + morph disable only.
		(void)Mesh;
	}

	void ResetBoneVisibility(USkeletalMeshComponent* Mesh)
	{
		if (!Mesh) return;
		for (int32 i = 0; i < Mesh->GetNumBones(); ++i)
		{
			Mesh->UnHideBoneByName(Mesh->GetBoneName(i));
		}
	}

	UCBAnimInstance* EnsureLobbyAnim(USkeletalMeshComponent* Mesh)
	{
		if (!Mesh) return nullptr;
		HardenLobbyMesh(Mesh);
		if (Mesh->GetAnimationMode() != EAnimationMode::AnimationBlueprint
			|| !Mesh->GetAnimInstance() || !Mesh->GetAnimInstance()->IsA<UCBAnimInstance>())
		{
			Mesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
			Mesh->SetAnimInstanceClass(UCBAnimInstance::StaticClass());
			Mesh->InitAnim(true);
		}
		if (UCBAnimInstance* Anim = Cast<UCBAnimInstance>(Mesh->GetAnimInstance()))
		{
			Anim->SetLobbyFaceSanitize(true);
			return Anim;
		}
		return nullptr;
	}

	FName FindNamedBone(USkeletalMeshComponent* Mesh, const TCHAR* const* Names, int32 Count)
	{
		if (!Mesh) return NAME_None;
		for (int32 i = 0; i < Count; ++i)
		{
			if (Mesh->GetBoneIndex(FName(Names[i])) != INDEX_NONE) return FName(Names[i]);
		}
		return NAME_None;
	}

	/**
	 * Face actor +X using REF-POSE shoulders. Animated fire/pocket arms sit in front of the
	 * torso, so live bone positions look like a side-profile shoulder line and pick the wrong yaw.
	 */
	void FaceLobbyCamera(USkeletalMeshComponent* Mesh)
	{
		if (!Mesh || !Mesh->GetSkeletalMeshAsset()) return;
		const FReferenceSkeleton& Ref = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
		static const TCHAR* LNames[] = { TEXT("leftUpperArm"), TEXT("LeftArm"), TEXT("left_upperarm"), TEXT("mixamorig:LeftArm") };
		static const TCHAR* RNames[] = { TEXT("rightUpperArm"), TEXT("RightArm"), TEXT("right_upperarm"), TEXT("mixamorig:RightArm") };
		int32 LIdx = INDEX_NONE, RIdx = INDEX_NONE;
		for (const TCHAR* N : LNames) { LIdx = Ref.FindBoneIndex(FName(N)); if (LIdx != INDEX_NONE) break; }
		for (const TCHAR* N : RNames) { RIdx = Ref.FindBoneIndex(FName(N)); if (RIdx != INDEX_NONE) break; }
		if (LIdx == INDEX_NONE || RIdx == INDEX_NONE) return;

		const FVector L0 = FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, LIdx).GetLocation();
		const FVector R0 = FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, RIdx).GetLocation();
		FVector Right0 = (R0 - L0); Right0.Z = 0.f;
		if (Right0.SizeSquared() < 1.f) return;
		Right0.Normalize();
		const FVector Fwd0 = FVector::CrossProduct(Right0, FVector::UpVector).GetSafeNormal();

		const FVector Scale = Mesh->GetRelativeScale3D();
		const FVector Loc = Mesh->GetRelativeLocation();
		float BestYaw = 0.f;
		float BestScore = -1.e9f;
		for (float TestYaw : { 0.f, 90.f, -90.f, 180.f })
		{
			const FVector Forward = FRotator(0.f, TestYaw, 0.f).RotateVector(Fwd0);
			const float Score = Forward.X;
			UE_LOG(LogTemp, Log, TEXT("COOMBIE: lobby yawTry=%.0f refFwd=%s score=%.2f"),
				TestYaw, *Forward.ToCompactString(), Score);
			if (Score > BestScore) { BestScore = Score; BestYaw = TestYaw; }
		}
		// Align() already aims the mesh at actor +X; BestYaw matches that (tox: -90).
		// An extra +180 flipped every operator to a rear-quarter view.
		BestYaw = FRotator::NormalizeAxis(BestYaw);
		Mesh->SetRelativeLocationAndRotation(Loc, FRotator(0.f, BestYaw, 0.f));
		Mesh->SetRelativeScale3D(Scale);
		Mesh->RefreshBoneTransforms();
		UE_LOG(LogTemp, Log, TEXT("COOMBIE: lobby faceYaw=%.0f shoulderFwd=%.2f"), BestYaw, BestScore);
	}

	bool PlayLobbyLoop(USkeletalMeshComponent* Mesh, UAnimSequence* Clip)
	{
		UCBAnimInstance* Anim = EnsureLobbyAnim(Mesh);
		if (!Anim || !Clip) return false;
		SanitizeLobbyFace(Mesh);
		Anim->SetLobbyFaceSanitize(true);
		Anim->SetLoop(Clip, 1.f, 0.f);
		const float Len = FMath::Max(0.2f, Clip->GetPlayLength());
		const int32 Steps = FMath::Clamp(FMath::CeilToInt(Len * 0.3f / 0.033f), 6, 20);
		for (int32 i = 0; i < Steps; ++i) Mesh->TickAnimation(0.033f, false);
		Mesh->RefreshBoneTransforms();
		return Anim->GetLoop() == Clip;
	}

	bool PlayLobbyAction(USkeletalMeshComponent* Mesh, UAnimSequence* Clip)
	{
		UCBAnimInstance* Anim = EnsureLobbyAnim(Mesh);
		if (!Anim || !Clip) return false;
		SanitizeLobbyFace(Mesh);
		Anim->SetLobbyFaceSanitize(true);
		Anim->PlayAction(Clip, 1.f, false, 0.08f, 0.15f);
		Mesh->TickAnimation(0.016f, false);
		Mesh->RefreshBoneTransforms();
		return true;
	}
}

ACBLobbyStage::ACBLobbyStage()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	SetTickableWhenPaused(true);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Turntable = CreateDefaultSubobject<USceneComponent>(TEXT("Turntable"));
	Turntable->SetupAttachment(Root);

	Model = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Model"));
	Model->SetupAttachment(Turntable);
	Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HardenLobbyMesh(Model);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cyl(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneFinder(TEXT("/Engine/BasicShapes/Plane.Plane"));

	Floor = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Floor"));
	Floor->SetupAttachment(Root);
	Floor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Floor->SetCastShadow(false);
	if (Cyl.Succeeded())
	{
		Floor->SetStaticMesh(Cyl.Object);
		Floor->SetRelativeScale3D(FVector(2.8f, 2.8f, 0.06f));
		Floor->SetRelativeLocation(FVector(0.f, 0.f, 2.f));
	}

	Backdrop = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Backdrop"));
	Backdrop->SetupAttachment(Root);
	Backdrop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Backdrop->SetCastShadow(false);
	if (PlaneFinder.Succeeded())
	{
		Backdrop->SetStaticMesh(PlaneFinder.Object);
		Backdrop->SetRelativeLocationAndRotation(FVector(-280.f, 0.f, 220.f), FRotator(0.f, 90.f, 90.f));
		Backdrop->SetRelativeScale3D(FVector(55.f, 36.f, 1.f));
		Backdrop->SetHiddenInGame(false);
	}

	PreviewGun = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PreviewGun"));
	PreviewGun->SetupAttachment(Model);
	PreviewGun->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PreviewGun->SetCastShadow(false);
	PreviewGun->SetHiddenInGame(true);
	PreviewGun->SetUsingAbsoluteScale(true);

	Key = CreateDefaultSubobject<USpotLightComponent>(TEXT("Key"));
	Key->SetupAttachment(Root);
	Key->SetRelativeLocationAndRotation(FVector(360.f, -120.f, 280.f), FRotator(-30.f, 165.f, 0.f));
	Key->SetIntensityUnits(ELightUnits::Candelas);
	Key->SetIntensity(70.f);
	Key->SetOuterConeAngle(52.f);
	Key->SetInnerConeAngle(16.f);
	Key->SetAttenuationRadius(1800.f);
	Key->SetLightColor(FLinearColor(1.f, 0.97f, 0.93f));
	Key->SetCastShadows(false);
	Key->SetSpecularScale(0.05f);
	Key->SetAffectGlobalIllumination(false);

	Rim = CreateDefaultSubobject<UPointLightComponent>(TEXT("Rim"));
	Rim->SetupAttachment(Root);
	Rim->SetRelativeLocation(FVector(-80.f, 160.f, 220.f));
	Rim->SetIntensityUnits(ELightUnits::Candelas);
	Rim->SetIntensity(55.f);
	Rim->SetAttenuationRadius(1000.f);
	Rim->SetCastShadows(false);
	Rim->SetSpecularScale(0.04f);
	Rim->SetAffectGlobalIllumination(false);

	Fill = CreateDefaultSubobject<UPointLightComponent>(TEXT("Fill"));
	Fill->SetupAttachment(Root);
	Fill->SetRelativeLocation(FVector(260.f, 190.f, 140.f));
	Fill->SetIntensityUnits(ELightUnits::Candelas);
	Fill->SetIntensity(50.f);
	Fill->SetAttenuationRadius(1000.f);
	Fill->SetCastShadows(false);
	Fill->SetLightColor(FLinearColor(0.78f, 0.86f, 1.f));
	Fill->SetSpecularScale(0.04f);
	Fill->SetAffectGlobalIllumination(false);

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Root);
	Camera->SetRelativeLocationAndRotation(FVector(520.f, 20.f, 150.f), FRotator(-4.f, 185.f, 0.f));
	Camera->SetFieldOfView(ZoomFov);
	FPostProcessSettings& PP = Camera->PostProcessSettings;
	Camera->PostProcessBlendWeight = 1.f;
	PP.bOverride_AutoExposureMethod = true; PP.AutoExposureMethod = AEM_Manual;
	PP.bOverride_AutoExposureBias = true; PP.AutoExposureBias = -0.35f;
	PP.bOverride_AutoExposureMinBrightness = true; PP.AutoExposureMinBrightness = 1.f;
	PP.bOverride_AutoExposureMaxBrightness = true; PP.AutoExposureMaxBrightness = 1.f;
	PP.bOverride_VignetteIntensity = true; PP.VignetteIntensity = 0.22f;
	PP.bOverride_BloomIntensity = true; PP.BloomIntensity = 0.02f;
	PP.bOverride_AmbientCubemapIntensity = true; PP.AmbientCubemapIntensity = 0.f;
	PP.bOverride_IndirectLightingIntensity = true; PP.IndirectLightingIntensity = 0.f;
	PP.bOverride_DynamicGlobalIlluminationMethod = true;
	PP.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
	PP.bOverride_ReflectionMethod = true;
	PP.ReflectionMethod = EReflectionMethod::None;
	PP.bOverride_MotionBlurAmount = true; PP.MotionBlurAmount = 0.f;
	PP.bOverride_AmbientOcclusionIntensity = true; PP.AmbientOcclusionIntensity = 0.2f;
	PP.bOverride_SceneColorTint = true; PP.SceneColorTint = FLinearColor(0.94f, 0.95f, 0.98f);
}

void ACBLobbyStage::EnsureStudioBooth()
{
	UStaticMesh* Cube = BasicMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Plane = BasicMesh(TEXT("/Engine/BasicShapes/Plane.Plane"));

	// Dark charcoal studio \u2014 must read as walls, not a washed cyan void.
	const FLinearColor Wall(0.04f, 0.05f, 0.07f);
	const FLinearColor Pedestal(0.07f, 0.08f, 0.09f);

	if (Floor)
	{
		if (UMaterialInstanceDynamic* FloorMID = MakeBoothMat(this, Pedestal, 0.55f)) Floor->SetMaterial(0, FloorMID);
		Floor->SetHiddenInGame(false);
		Floor->SetVisibility(true);
	}

	if (Backdrop)
	{
		if (Cube) Backdrop->SetStaticMesh(Cube);
		else if (Plane && !Backdrop->GetStaticMesh()) Backdrop->SetStaticMesh(Plane);
		// Large cyc immediately behind the operator \u2014 fills the lens even at FOV 40.
		Backdrop->SetRelativeLocationAndRotation(FVector(-90.f, 0.f, 200.f), FRotator::ZeroRotator);
		Backdrop->SetRelativeScale3D(FVector(1.0f, 70.f, 28.f));
		Backdrop->SetHiddenInGame(false);
		Backdrop->SetVisibility(true);
		if (UMaterialInstanceDynamic* CycMID = MakeBoothMat(this, FLinearColor(0.05f, 0.07f, 0.10f), 1.f)) Backdrop->SetMaterial(0, CycMID);
	}

	if (!Cube) return;

	auto SpawnPanel = [&](const TCHAR* Name, UStaticMesh* MeshAsset, const FVector& Loc, const FRotator& Rot, const FVector& Scale, const FLinearColor& Color, float Emissive)
	{
		UStaticMeshComponent* Existing = nullptr;
		TArray<UStaticMeshComponent*> Comps;
		GetComponents<UStaticMeshComponent>(Comps);
		for (UStaticMeshComponent* C : Comps)
		{
			if (C && C->GetName().StartsWith(Name)) { Existing = C; break; }
		}
		UStaticMeshComponent* W = Existing;
		if (!W)
		{
			W = NewObject<UStaticMeshComponent>(this, FName(Name));
			W->CreationMethod = EComponentCreationMethod::Instance;
			W->SetMobility(EComponentMobility::Movable);
			W->SetupAttachment(Root);
			AddInstanceComponent(W);
			W->RegisterComponent();
			W->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			W->SetCastShadow(false);
			W->SetAffectDistanceFieldLighting(false);
			W->bReceivesDecals = false;
		}
		W->SetStaticMesh(MeshAsset);
		W->SetRelativeLocationAndRotation(Loc, Rot);
		W->SetRelativeScale3D(Scale);
		W->SetHiddenInGame(false);
		W->SetVisibility(true);
		if (UMaterialInstanceDynamic* MID = MakeBoothMat(this, Color, Emissive)) W->SetMaterial(0, MID);
	};

	SpawnPanel(TEXT("BoothBack"), Cube, FVector(-80.f, 0.f, 200.f), FRotator::ZeroRotator, FVector(1.0f, 80.f, 30.f), FLinearColor(0.035f, 0.045f, 0.06f), 1.f);
	SpawnPanel(TEXT("BoothAccent"), Cube, FVector(-70.f, 0.f, 48.f), FRotator::ZeroRotator, FVector(0.7f, 80.f, 1.6f), FLinearColor(0.02f, 0.40f, 0.22f), 1.f);
	SpawnPanel(TEXT("BoothLeft"), Cube, FVector(160.f, -480.f, 220.f), FRotator::ZeroRotator, FVector(24.f, 0.8f, 26.f), Wall, 1.f);
	SpawnPanel(TEXT("BoothRight"), Cube, FVector(160.f, 480.f, 220.f), FRotator::ZeroRotator, FVector(24.f, 0.8f, 26.f), Wall, 1.f);
	SpawnPanel(TEXT("BoothCeil"), Cube, FVector(160.f, 0.f, 560.f), FRotator::ZeroRotator, FVector(24.f, 70.f, 0.8f), Wall, 1.f);
	SpawnPanel(TEXT("BoothFloor"), Cube, FVector(160.f, 0.f, -70.f), FRotator::ZeroRotator, FVector(24.f, 70.f, 0.8f), Pedestal, 1.f);
	SpawnPanel(TEXT("BoothFront"), Cube, FVector(850.f, 0.f, 220.f), FRotator::ZeroRotator, FVector(0.8f, 70.f, 26.f), Wall, 1.f);

	{
		TArray<UStaticMeshComponent*> Comps;
		GetComponents<UStaticMeshComponent>(Comps);
		int32 BoothN = 0;
		for (UStaticMeshComponent* C : Comps)
		{
			if (C && C->GetName().StartsWith(TEXT("Booth"))) ++BoothN;
		}
		UE_LOG(LogTemp, Log, TEXT("COOMBIE: booth panels=%d backdrop=%s floor=%s"),
			BoothN,
			Backdrop && Backdrop->IsVisible() ? TEXT("vis") : TEXT("hid"),
			Floor && Floor->IsVisible() ? TEXT("vis") : TEXT("hid"));
	}

	if (Key)
	{
		Key->SetVisibility(true); Key->SetHiddenInGame(false);
		Key->SetIntensity(70.f);
		Key->SetAttenuationRadius(1800.f);
		Key->SetSpecularScale(0.35f);
	}
	if (Rim)
	{
		Rim->SetVisibility(true); Rim->SetHiddenInGame(false);
		Rim->SetIntensity(40.f);
		Rim->SetSpecularScale(0.25f);
	}
	if (Fill)
	{
		Fill->SetVisibility(true); Fill->SetHiddenInGame(false);
		Fill->SetIntensity(32.f);
	}
	if (Camera)
	{
		FPostProcessSettings& PP = Camera->PostProcessSettings;
		PP.bOverride_VignetteIntensity = true; PP.VignetteIntensity = 0.28f;
		PP.bOverride_AutoExposureBias = true; PP.AutoExposureBias = -1.1f;
		PP.bOverride_AutoExposureMinBrightness = true; PP.AutoExposureMinBrightness = 1.f;
		PP.bOverride_AutoExposureMaxBrightness = true; PP.AutoExposureMaxBrightness = 1.f;
		PP.bOverride_BloomIntensity = true; PP.BloomIntensity = 0.01f;
		PP.bOverride_SceneColorTint = true; PP.SceneColorTint = FLinearColor(0.96f, 0.97f, 1.f);
	}
}

void ACBLobbyStage::BeginPlay()
{
	Super::BeginPlay();
	if (IConsoleVariable* D = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Upscale.Panini.D"))) D->Set(0.f, ECVF_SetByConsole); // flat studio lens (the run sets the bodycam Panini via console)
	EnsureStudioBooth();
	HardenLobbyMesh(Model);
	GFaceCulledIds.Remove(GetUniqueID());
}

void ACBLobbyStage::SetOperator(const FString& OperatorId, const FLinearColor& Accent, const FLinearColor& CostumeA, const FLinearColor& CostumeB)
{
	EnsureStudioBooth();
	// neutral rim: a hero-coloured rim light painted the metal guns cyan / pink / purple
	if (Rim) Rim->SetLightColor(FLinearColor::LerpUsingHSV(FLinearColor(1.f, 0.96f, 0.9f), Accent, 0.12f));
	// Always rebuild mesh/anim \u2014 Live Coding + same-operator refresh must reapply pose/face fixes.
	{
		Current = OperatorId;
		CurrentGun.Reset();
		GestureEnd = 0.f;
		Idle.Reset();
		bFaceLocked = false;
		bLobbyGunFollowHand = false;
		Yaw = 0.f;
		SpinVel = 0.f;
		if (Turntable) Turntable->SetRelativeRotation(FRotator::ZeroRotator);
		GFaceCulledIds.Remove(GetUniqueID());

		const FCBOperatorKit& Kit = CBOperatorKit::Get(OperatorId);
		ResetBoneVisibility(Model);
		Model->EmptyOverrideMaterials();
		HardenLobbyMesh(Model);
		Model->SetSkeletalMeshAsset(Kit.Mesh);
		CBOperatorKit::ApplySkin(Model);
		Model->SetVisibility(Kit.IsValid());
		if (Kit.IsValid())
		{
			if (USkeletalMesh* Skel = Kit.Mesh)
			{
				const TArray<FSkeletalMaterial>& Mats = Skel->GetMaterials();
				for (int32 i = 0; i < Mats.Num(); ++i)
				{
					UE_LOG(LogTemp, Log, TEXT("COOMBIE: lobby mat[%d] slot=%s mat=%s"),
						i,
						*Mats[i].MaterialSlotName.ToString(),
						Mats[i].MaterialInterface ? *Mats[i].MaterialInterface->GetName() : TEXT("null"));
				}
				UE_LOG(LogTemp, Log, TEXT("COOMBIE: lobby morphs=%d bones=%d"),
					Skel->GetMorphTargets().Num(), Model->GetNumBones());
				for (int32 bi = 0; bi < Model->GetNumBones(); ++bi)
				{
					const FString BN = Model->GetBoneName(bi).ToString().ToLower();
					if (BN.Contains(TEXT("eye")) || BN.Contains(TEXT("jaw")) || BN.Contains(TEXT("mouth"))
						|| BN.Contains(TEXT("teeth")) || BN.Contains(TEXT("lid")) || BN.Contains(TEXT("face")))
					{
						UE_LOG(LogTemp, Log, TEXT("COOMBIE: lobby faceBone[%d]=%s"), bi, *Model->GetBoneName(bi).ToString());
					}
				}
			}
			Model->SetRelativeScale3D(FVector(1.f));
			CBOperatorKit::Align(Model, 0.f);

			// Rocketbox "idle" is near-bind; radioCall lifts the hand to the ear (gun floats on chest).
			// Prefer weapon-ready clips first so the preview grips the gun and reads as a pose.
			// NOTE: do not use function-static Prefer[] \u2014 Live Coding keeps the old static forever.
			// Armed lobby: reload/fire put both hands on a long gun \u2014 freeze early in the clip.
			// Breathing idle; the arms are driven onto the preview gun by two-bone IK (ApplyLobbyRifleHold),
			// so no frozen reload / fire frame (those left the arms twisted).
			const TCHAR* Prefer[] = { TEXT("idle"), TEXT("pocket"), TEXT("pointFwd") };
			UAnimSequence* Hold = nullptr;
			for (const TCHAR* Id : Prefer)
			{
				if (UAnimSequence* S = Kit.Find(Id))
				{
					Hold = S;
					break; // Use first available
				}
			}
			Idle = Hold;

			const bool bOk = PlayLobbyLoop(Model, Hold);
			// Freeze early in the fire clip (aim / two-hand grip), not mid-recoil.
			if (bOk)
			{
				if (UCBAnimInstance* A = Cast<UCBAnimInstance>(Model->GetAnimInstance()))
				{
					const float Len = FMath::Max(0.05f, Hold->GetPlayLength());
					for (int32 i = 0; i < 4; ++i) Model->TickAnimation(Len * 0.02f, false);
					Model->RefreshBoneTransforms();
					A->SetLoop(Hold, 1.f, 0.f);
				}
			}
			SanitizeLobbyFace(Model);
			FaceLobbyCamera(Model);
			bFaceLocked = true;
			Model->UpdateBounds();
			FrameCamera();
			ReframeLeft = 36;

			FVector HandCS = FVector::ZeroVector;
			const FName Hand = FindHandBone(Model);
			if (Hand != NAME_None)
			{
				HandCS = Model->GetBoneTransform(Hand).GetLocation() - Model->GetComponentLocation();
			}

			int32 Tracks = 0;
			float Len = 0.f;
			if (Hold)
			{
				Len = Hold->GetPlayLength();
				// Tracks = Hold->GetDataModel()->GetNumBoneTracks(); // Not available in UE 5.8
			}

			UE_LOG(LogTemp, Log, TEXT("COOMBIE: lobby op=%s clip=%s tracks=%d len=%.2f animOK=%d bones=%d xforms=%d handCS=%s mode=%d faceSan=%d"),
				*OperatorId,
				Hold ? *Hold->GetName() : TEXT("NONE"),
				Tracks, Len,
				bOk ? 1 : 0,
				Model->GetNumBones(),
				Model->GetNumComponentSpaceTransforms(),
				*HandCS.ToCompactString(),
				static_cast<int32>(Model->GetAnimationMode()),
				(Cast<UCBAnimInstance>(Model->GetAnimInstance()) && Cast<UCBAnimInstance>(Model->GetAnimInstance())->IsLobbyFaceSanitize()) ? 1 : 0);
		}
		else if (PreviewGun) PreviewGun->SetHiddenInGame(true);
	}
	(void)CostumeA;
	(void)CostumeB;
}

void ACBLobbyStage::SetPreviewWeapon(const FString& Variant)
{
	if (!PreviewGun || !Model || !Model->GetSkeletalMeshAsset()) return;
	if (Variant == CurrentGun && PreviewGun->GetStaticMesh() && !PreviewGun->bHiddenInGame && ReframeLeft <= 0) return;
	CurrentGun = Variant;

	const FCBWeaponStats Stats = CBData::GetWeaponByVariant(Variant);
	const FCBGunModel* Gun = CBWeaponModels::Find(Variant, Stats.bMelee, static_cast<int32>(Stats.Archetype));
	UStaticMesh* Mesh = Gun ? CBWeaponModels::LoadMesh(Gun->File) : nullptr;
	if (!Mesh)
	{
		PreviewGun->SetStaticMesh(nullptr);
		PreviewGun->SetHiddenInGame(true);
		bLobbyGunFollowHand = false;
		return;
	}

	Model->TickAnimation(0.016f, false);
	Model->RefreshBoneTransforms();
	const FName Hand = FindHandBone(Model);
	PreviewGun->EmptyOverrideMaterials();
	PreviewGun->SetStaticMesh(Mesh);
	PreviewGun->SetHiddenInGame(false);
	PreviewGun->SetVisibility(true);
	PreviewGun->SetCastShadow(true);
	PreviewGun->bCastDynamicShadow = true;
	PreviewGun->SetBoundsScale(2.f);

	const FBox B = Mesh->GetBoundingBox();
	const FVector Size = B.GetSize();
	// A21.8: barrel lies along the longer horizontal axis (sfw_ models import barrel = UE +Y); the forced BarrelAxis=0 turned every gun 90 deg
	const int32 Axis = (Size.X >= Size.Y) ? 0 : 1;
	// real (sfw_) models are normalised muzzle-forward (+X); for others, guess from bounding box
	const bool bSfwModel = Gun && FString(Gun->File).StartsWith(TEXT("sfw_"));
	const bool bPositive = bSfwModel ? true : FMath::Abs(B.Max[Axis]) >= FMath::Abs(B.Min[Axis]);
	FRotator MeshAlign = FRotator::ZeroRotator;
	if (Axis == 0) MeshAlign.Yaw = bPositive ? 0.f : 180.f;
	else if (Axis == 1) MeshAlign.Yaw = bPositive ? -90.f : 90.f;
	else MeshAlign.Pitch = bPositive ? -90.f : 90.f;

	bLobbyGunMelee = Stats.bMelee || Stats.Archetype == ECBWeaponArchetype::Melee;
	// Match FP seating: MeshAlign alone puts barrel along +X (character forward).
	// real-world size next to a 1.7 m operator (the FP viewmodel scale was making rifles ~1.3 m long)
	float TypeScale = 0.84f;
	FVector GripShift(-(Gun ? Gun->GripZ * 100.f : 0.f), 0.f, 0.f);
	if (bLobbyGunMelee)
	{
		TypeScale = 0.95f;
		MeshAlign.Roll += 90.f;
		GripShift = FVector(-4.f, 0.f, 1.f);
	}
	else if (Stats.Archetype == ECBWeaponArchetype::Pistol)
	{
		TypeScale = 0.9f;
		MeshAlign.Roll += -8.f;
		GripShift += FVector(-2.f, 0.f, -1.f);
	}
	else
	{
		MeshAlign.Roll += -12.f;
		GripShift += FVector(-3.f, 1.f, -2.f);
	}
	const float S = TypeScale * (Gun ? Gun->Scale : 1.f);

	LobbyGunAlign = MeshAlign;
	LobbyGunScale = S;
	LobbyGunGripZ = Gun ? Gun->GripZ : 0.f;
	LobbyGunGripShift = GripShift;
	bLobbyGunFollowHand = true;
	LobbyGrips = CBGunHold::Make(Gun, Stats, S);

	PreviewGun->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	PreviewGun->SetUsingAbsoluteScale(false);
	PreviewGun->AttachToComponent(Model, FAttachmentTransformRules::KeepRelativeTransform);
	PreviewGun->SetRelativeScale3D(FVector(S));
	PreviewGun->SetRelativeRotation(LobbyGunAlign);
	PreviewGun->SetHiddenInGame(false);
	PreviewGun->SetVisibility(true);
	ApplyLobbyRifleHold();

	CBWeaponModels::PolishMesh(PreviewGun, Gun, bLobbyGunMelee);

	UE_LOG(LogTemp, Log, TEXT("COOMBIE: lobby gun %s hand=%s scale=%.2f seat=%s file=%s"),
		*Variant, *Hand.ToString(), S, *PreviewGun->GetRelativeLocation().ToCompactString(), Gun ? Gun->File : TEXT("?"));
}

void ACBLobbyStage::ApplyLobbyRifleHold()
{
	bLobbyRWristValid = false;
	if (!bLobbyGunFollowHand || !PreviewGun || !Model || !Model->GetSkeletalMeshAsset()) return;
	(void)&FindLeftHandBone; // legacy helper kept for the gesture code paths
	UCBAnimInstance* Anim = Cast<UCBAnimInstance>(Model->GetAnimInstance());
	const FReferenceSkeleton& Ref = Model->GetSkeletalMeshAsset()->GetRefSkeleton();
	const int32 LI = Ref.FindBoneIndex(TEXT("leftUpperArm"));
	const int32 RI = Ref.FindBoneIndex(TEXT("rightUpperArm"));
	if (!Anim || LI == INDEX_NONE || RI == INDEX_NONE) return;

	if (PreviewGun->GetAttachParent() != Model) PreviewGun->AttachToComponent(Model, FAttachmentTransformRules::KeepWorldTransform);

	// body frame from the bind-pose shoulders (idle barely moves them)
	const FTransform Comp = Model->GetComponentTransform();
	// Lyra stance: the body is authored (bladed stance, weight shift, breathing), so take the live shoulders
	const FVector SL = bLyraHold ? Model->GetBoneLocation(TEXT("leftUpperArm"), EBoneSpaces::WorldSpace)
		: Comp.TransformPosition(FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, LI).GetLocation());
	const FVector SR = bLyraHold ? Model->GetBoneLocation(TEXT("rightUpperArm"), EBoneSpaces::WorldSpace)
		: Comp.TransformPosition(FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, RI).GetLocation());
	const FVector Up = FVector::UpVector;
	FVector Right, Fwd;
	CBLobbyBodyFrame(SL, SR, Camera, Right, Fwd);
	const float Span = FMath::Max(20.f, FVector::Dist(SL, SR));
	const float T = GetWorld()->GetRealTimeSeconds();
	const FVector Breath = Up * FMath::Sin(T * 1.6f) * 0.6f;

	// low-ready: grip below the firing shoulder, muzzle down and across the body
	FTransform LyraRoot;
	if (bLyraHold && !bLobbyGunMelee && !bLobbyReloadGesture && LobbyLyraGunRoot(LyraRoot))
	{
		const FTransform LocalL(LobbyGunAlign, LobbyGunGripShift * LobbyGunScale, FVector(LobbyGunScale));
		PreviewGun->SetWorldTransform(LocalL * LyraRoot);
		FCBHandPose LL = CBGunHold::LeftOnGun(LyraRoot, LobbyGrips);
		FCBHandPose RR = CBGunHold::RightOnGun(LyraRoot, LobbyGrips);
		if (!LobbyGrips.bPistol) LL.Wrist += LyraRoot.TransformVectorNoScale(FVector(-7.f, 0.f, 10.f));
		// right arm keeps the authored pose (weight 0); only the support hand is pulled onto the gun
		// both arms are authored by the clip; IK only nudges the support hand onto the rail
		CBGunHold::Apply(Model, Anim, RR, LL, 0.f, LobbyGrips.bPistol ? LobbyLeftW * 0.6f : LobbyLeftW, -Up, Right);
		return;
	}
	FVector GripW;
	FVector Barrel;
	if (bLobbyGunMelee)
	{
		GripW = SR + Fwd * 22.f - Up * 52.f + Right * 2.f;
		Barrel = (Fwd * 0.55f + Up * 0.8f - Right * 0.15f).GetSafeNormal();
	}
	else if (LobbyGrips.bPistol)
	{
		GripW = SR + Fwd * (Span * 1.0f) - Up * 40.f - Right * (Span * 0.35f);
		Barrel = (Fwd * 0.75f - Up * 0.6f - Right * 0.2f).GetSafeNormal();
	}
	else
	{
		// grip in front of the firing side of the chest, stock tucked toward the shoulder pocket.
		// cb.lobby.Grip = "fwd,up,right" (fwd/right in shoulder spans, up in cm); cb.lobby.Barrel = "fwd,up,right"
		const FVector GP = LobbyVec(CVarLobbyGrip, FVector(0.55f, -26.f, -0.1f));
		GripW = SR + Fwd * (Span * GP.X) + Up * GP.Y + Right * (Span * GP.Z);
		// low ready, muzzle down and across the body; a touch more across in the bladed Lyra stance so the rifle reads in profile
		const FVector BV = LobbyVec(CVarLobbyBarrel, FVector(0.9f, -0.38f, -0.22f));
		Barrel = bLyraHold ? (Fwd * 0.7f - Up * 0.5f - Right * 0.65f).GetSafeNormal() : (Fwd * BV.X + Up * BV.Y + Right * BV.Z).GetSafeNormal();
	}
	GripW += Breath;
	const FRotator GunRot = FRotationMatrix::MakeFromXZ(Barrel, Up).Rotator() + FRotator(0.f, 0.f, bLobbyGunMelee ? 0.f : -12.f);
	// A21.8: root stays unscaled - hand grip offsets are in cm; only the mesh (Local) carries LobbyGunScale
	const FTransform GunRoot(GunRot, GripW);

	// mesh under the gun root exactly like the first-person WeaponMesh (origin = grip)
	const FTransform Local(LobbyGunAlign, LobbyGunGripShift * LobbyGunScale, FVector(LobbyGunScale));
	PreviewGun->SetWorldTransform(Local * GunRoot);

	FCBHandPose R = CBGunHold::RightOnGun(GunRoot, LobbyGrips);
	FCBHandPose L = CBGunHold::LeftOnGun(GunRoot, LobbyGrips);
	// third person: the firing hand sits back and high on the pistol grip (web of the hand under the
	// tang, index finger at the trigger guard) instead of forward on the magazine (tuned live in PIE)
	if (!LobbyGrips.bPistol && !bLobbyGunMelee) R.Wrist += GunRoot.TransformVectorNoScale(LobbyVec(CVarLobbyRWrist, FVector(-7.f, 2.6f, 4.f)));
	// third-person low ready: the support hand rides on top of the handguard rail line (tuned live in PIE)
	if (!LobbyGrips.bPistol && !bLobbyGunMelee) L.Wrist += GunRoot.TransformVectorNoScale(LobbyVec(CVarLobbySupport, FVector(-21.f, -2.5f, 6.5f)));
	bool bFrontGrip = false;
	if (const FCBGunPoints* Pt = !LobbyGrips.bPistol && !bLobbyGunMelee ? CBGunHold::Points(LobbyGrips.Key) : nullptr)
	{
		// A32: both hands go to the measured grip and handguard of this very model, offset like on the reference rifle
		const FCBGunPoints* RefGun = CBGunHold::Points(TEXT("rifle_assault_west"));
		const FVector Sz = PreviewGun->GetStaticMesh() ? PreviewGun->GetStaticMesh()->GetBoundingBox().GetSize() : FVector::ZeroVector;
		const bool bAlongX = Sz.X >= Sz.Y;
		auto At = [&](const FVector2D& P, float Scale, bool bX) { return FTransform(LobbyGunAlign, LobbyGunGripShift * Scale, FVector(Scale)).TransformPosition(bX ? FVector(P.X, 0.0, P.Y) : FVector(0.0, P.X, P.Y)); };
		const FVector RefG = At(RefGun->Grip, 0.84f, bAlongX), RefH = At(RefGun->Hold, 0.84f, bAlongX);
		const FVector Side = FVector(0.f, CBWeaponModels::CentreLineFor(*LobbyGrips.Key) * LobbyGunScale, 0.f);
		const FVector GripAt = At(Pt->Grip, LobbyGunScale, bAlongX) + Side, HoldAt = At(Pt->Hold, LobbyGunScale, bAlongX) + Side;
		const FVector OffR = LobbyVec(CVarLobbyOffR, FVector(-14.f, 4.1f, -4.5f) - RefG);
		const FVector OffL = LobbyVec(CVarLobbyOffL, FVector(8.f, -5.5f, 2.5f) - RefH);
		R.Wrist = GunRoot.TransformPosition(GripAt + OffR + (Pt->bStockWrist ? LobbyVec(CVarLobbyOffS, FVector(-2.f, 0.5f, 2.f)) : FVector::ZeroVector));
		if (Pt->bFrontGrip)
		{
			// the left hand closes round the front grip like the right one round the pistol grip, mirrored
			bFrontGrip = true;
			L.Wrist = GunRoot.TransformPosition(HoldAt + FVector(OffR.X, -OffR.Y - 1.f, OffR.Z));
			L.Finger = GunRoot.TransformVectorNoScale(FVector(0.9f, 0.2f, 0.35f)).GetSafeNormal();
			L.Thumb = GunRoot.TransformVectorNoScale(FVector(0.35f, 0.3f, 0.9f)).GetSafeNormal();
		}
		else L.Wrist = GunRoot.TransformPosition(HoldAt + OffL);
	}
	if (!LobbyGrips.bPistol && !bLobbyGunMelee && !bFrontGrip)
	{
		// long barrels (double barrel, LMG) put the support point out of reach: the arm locked straight and
		// the hand floated under the gun. Slide the hand back along the handguard until the elbow can bend.
		const FVector LS = Model->GetBoneLocation(TEXT("leftUpperArm"), EBoneSpaces::WorldSpace);
		const FVector LE = Model->GetBoneLocation(TEXT("leftLowerArm"), EBoneSpaces::WorldSpace);
		const FVector LH = Model->GetBoneLocation(TEXT("leftHand"), EBoneSpaces::WorldSpace);
		// live lengths (IK may stretch them up to 15% when out of reach; the margin converges either way)
		const float Arm = FVector::Dist(LS, LE) + FVector::Dist(LE, LH);
		const float MaxReach = Arm * 0.85f;
		const FVector Back = -GunRoot.GetUnitAxis(EAxis::X);
		for (int32 i = 0; i < 40 && FVector::Dist(LS, L.Wrist) > MaxReach; ++i) L.Wrist += Back * 1.f;
	}
	if (bLobbyReloadGesture)
	{
		// mag check: strip to the magwell, tilt, seat it again
		const float P = FMath::Clamp((T - GestureStart) / 1.5f, 0.f, 1.f);
		const FCBHandPose Mag = [&]() { FCBHandPose M; M.Wrist = GunRoot.TransformPosition(LobbyGrips.Magwell + FVector(-2.f, -3.f, -11.f));
			M.Finger = GunRoot.TransformVectorNoScale(FVector(0.15f, 0.25f, 1.f)).GetSafeNormal(); M.Thumb = GunRoot.GetUnitAxis(EAxis::X); M.Weight = 1.f; return M; }();
		FCBHandPose Low = Mag;
		Low.Wrist -= Up * 14.f;
		if (P < 0.2f) L = CBGunHold::Lerp(L, Mag, P / 0.2f);
		else if (P < 0.45f) L = CBGunHold::Lerp(Mag, Low, (P - 0.2f) / 0.25f);
		else if (P < 0.7f) L = CBGunHold::Lerp(Low, Mag, (P - 0.45f) / 0.25f);
		else L = CBGunHold::Lerp(Mag, L, (P - 0.7f) / 0.3f);
	}
	// support elbow hangs down and stays out by the ribs instead of winging up and in across the chest
	const FVector LeftElbowBias = -Up * CVarLobbyElbowDown.GetValueOnGameThread() - Right * 12.f - Fwd * 8.f;
	// firing elbow tucked down by the ribs (it used to wing out sideways and up)
	const FVector RightElbowBias = -Up * CVarLobbyRElbowDown.GetValueOnGameThread() - Right * CVarLobbyRElbowIn.GetValueOnGameThread() - Fwd * 6.f;
	CBGunHold::Apply(Model, Anim, R, L, 1.f, bLobbyGunMelee ? 0.f : LobbyLeftW, -Up, Right, LeftElbowBias, RightElbowBias);
	LobbyRWristTarget = R.Wrist;
	bLobbyRWristValid = true;
}

void ACBLobbyStage::SnapLobbyGunToHand()
{
	// The IK can fall a few cm short (arm length, joint limits). Whatever pose the right arm actually
	// reached, carry the gun with it so the grip is always in the palm and never floats.
	if (!bLobbyRWristValid || !PreviewGun || PreviewGun->bHiddenInGame || !Model) return;
	if (Model->GetBoneIndex(TEXT("rightHand")) == INDEX_NONE) return;
	const FVector Actual = Model->GetBoneLocation(TEXT("rightHand"), EBoneSpaces::WorldSpace);
	FVector Delta = Actual - LobbyRWristTarget;
	if (Delta.Size() > 25.f) Delta = Delta.GetSafeNormal() * 25.f;
	PreviewGun->SetWorldLocation(PreviewGun->GetComponentLocation() + Delta);
}

void ACBLobbyStage::MarkUserInput()
{
	if (GetWorld()) LastUserInput = GetWorld()->GetTimeSeconds();
	AutoSpin = 0.f;
}

void ACBLobbyStage::DragSpin(float DeltaPx)
{
	const float Deg = DeltaPx * 0.45f;
	Yaw += Deg;
	const float Dt = GetWorld() ? FMath::Max(0.008f, GetWorld()->GetDeltaSeconds()) : 0.016f;
	SpinVel = FMath::Clamp(Deg / Dt * 0.35f, -540.f, 540.f);
	MarkUserInput();
}

void ACBLobbyStage::AddZoom(float Steps)
{
	ZoomFov = FMath::Clamp(ZoomFov - Steps * 3.f, 22.f, 46.f);
	MarkUserInput();
}

void ACBLobbyStage::FrameCamera()
{
	if (!Camera || !Model || !Model->GetSkeletalMeshAsset()) return;
	Model->RefreshBoneTransforms();
	Model->UpdateBounds();
	const FBoxSphereBounds WB = Model->Bounds;
	const FVector Center = GetActorTransform().InverseTransformPosition(WB.Origin);
	const float Height = FMath::Max(120.f, WB.BoxExtent.Z * 2.f);
	const float Dist = FMath::Clamp(Height * 2.0f, 390.f, 540.f);
	const float LookZ = Center.Z + Height * 0.05f;
	const FVector CamLoc(Dist, 18.f, FMath::Clamp(LookZ, 120.f, 180.f));
	Camera->SetRelativeLocation(CamLoc);
	Camera->SetRelativeRotation((FVector(Center.X, Center.Y + 3.f, LookZ) - CamLoc).Rotation());
	Camera->SetFieldOfView(ZoomFov);
}

void ACBLobbyStage::PlayGesture(const TCHAR* ClipId)
{
	const FCBOperatorKit& Kit = CBOperatorKit::Get(Current);
	FString Id = FString(ClipId).ToLower();
	GestureStart = GetWorld()->GetRealTimeSeconds();
	// never "fire" in the lobby; reload = procedural mag check on the IK'd gun
	if (bLyraHold && !Id.Contains(TEXT("reload")))
	{
		const FCBOperatorKit& LK = CBOperatorKit::Get(Current);
		const TCHAR* Pick = Id.Contains(TEXT("reload")) ? (LobbyGrips.bPistol ? TEXT("lyra_pistol_reload") : TEXT("lyra_rifle_reload"))
			: (LobbyGrips.bPistol ? TEXT("lyra_pistol_scan") : (FMath::RandBool() ? TEXT("lyra_rifle_scan") : TEXT("lyra_rifle_fidget")));
		if (UAnimSequence* G = LK.Find(Pick))
		{
			bLobbyReloadGesture = false;
			PlayLobbyAction(Model, G);
			SanitizeLobbyFace(Model);
			GestureEnd = GetWorld()->GetRealTimeSeconds() + G->GetPlayLength() * 0.95f;
			return;
		}
	}
	if (Id.Contains(TEXT("fire"))) Id = TEXT("pointfwd");
	if (Id.Contains(TEXT("reload")))
	{
		if (bLobbyGunMelee || !PreviewGun || PreviewGun->bHiddenInGame) return;
		bLobbyReloadGesture = true;
		GestureEnd = GestureStart + 1.6f;
		return;
	}
	if (Id.Contains(TEXT("shout")) || Id.Contains(TEXT("scream"))) Id = TEXT("pointFwd");
	if (Id == TEXT("pointfwd")) Id = TEXT("pointFwd");
	UAnimSequence* G = Kit.Find(*Id);
	if (!G) G = Kit.Find(TEXT("pointFwd"));
	if (G)
	{
		bLobbyReloadGesture = false;
		PlayLobbyAction(Model, G);
		SanitizeLobbyFace(Model);
		GestureEnd = GetWorld()->GetRealTimeSeconds() + G->GetPlayLength() * 0.85f;
	}
}

// A31: look at any operator / gun without clicking (tests): cb.lobby.Op ironclad, cb.lobby.Gun rifle
static TAutoConsoleVariable<FString> CVarLobbyOp(TEXT("cb.lobby.Op"), TEXT(""), TEXT("operator id shown in the lobby, empty = the chosen one"));
static TAutoConsoleVariable<float> CVarLobbyTurn(TEXT("cb.lobby.Turn"), 999.f, TEXT("fixed turntable yaw for pictures, 999 = turns by itself"));
static TAutoConsoleVariable<FString> CVarLobbyGun(TEXT("cb.lobby.Gun"), TEXT(""), TEXT("weapon variant shown in the lobby together with cb.lobby.Op"));

void ACBLobbyStage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Dt = FApp::GetDeltaTime();
	{
		const FString TestOp = CVarLobbyOp.GetValueOnGameThread(), TestGun = CVarLobbyGun.GetValueOnGameThread();
		if (!TestOp.IsEmpty() && TestOp != Current) SetOperator(TestOp, FLinearColor::White, FLinearColor::White, FLinearColor::White);
		if (!TestGun.IsEmpty() && TestGun != CurrentGun && ReframeLeft <= 0) SetPreviewWeapon(TestGun);
	}

	if (Model && Model->GetSkeletalMeshAsset())
	{
		// Menu/UIOnly can starve skeletal mesh anim ticks \u2014 drive pose every frame.
		Model->bPauseAnims = false;
		Model->bNoSkeletonUpdate = false;
		// both hands stay on the gun the whole time (gestures no longer let go of the handguard)
		LobbyLeftW = FMath::FInterpTo(LobbyLeftW, 1.f, Dt, 7.f);
		ApplyLobbyRifleHold();
		Model->TickAnimation(FMath::Max(0.001f, Dt), false);
		Model->RefreshBoneTransforms();
		SnapLobbyGunToHand();
		if (bLyraHold) ApplyLobbyRifleHold(); // gun follows this frame's authored hand
		{
			// A27: the male operators wear the realistic soldier body
			bool bWoman = false;
			for (int32 o = 0; o < 32; ++o)
			{
				const ECBOperator Op = static_cast<ECBOperator>(o);
				if (CBData::OperatorId(Op).Equals(Current, ESearchCase::IgnoreCase)) { bWoman = CBData::GetOperator(Op).bFemale; break; }
			}
			CBSoldier::Wear(Model, CBSoldier::EPart::Body, Current, !bWoman);
		}
		SanitizeLobbyFace(Model);
		if (!GFaceCulledIds.Contains(GetUniqueID())
			&& Model->GetNumBones() > 0
			&& Model->GetNumComponentSpaceTransforms() == Model->GetNumBones())
		{
			CullLobbyFaceExtras(Model);
			GFaceCulledIds.Add(GetUniqueID());
		}

		{
			// prefer the authored Lyra weapon idle for the gun in hand
			const FCBOperatorKit& LK = CBOperatorKit::Get(Current);
			UAnimSequence* Want = nullptr;
			if (!bLobbyGunMelee && PreviewGun && !PreviewGun->bHiddenInGame && CVarLobbyLyra.GetValueOnGameThread() != 0)
				Want = LK.Find(LobbyGrips.bPistol ? TEXT("lyra_pistol_idle") : TEXT("lyra_rifle_idle"));
			if (Want && Idle.Get() != Want) { Idle = Want; if (GestureEnd <= 0.f) PlayLobbyLoop(Model, Want); }
			bLyraHold = Want != nullptr;
		}
		if (Idle.IsValid() && GestureEnd <= 0.f)
		{
			if (UCBAnimInstance* Anim = Cast<UCBAnimInstance>(Model->GetAnimInstance()))
			{
				Anim->SetLobbyFaceSanitize(true);
				if (Anim->GetLoop() != Idle.Get())
				{
					PlayLobbyLoop(Model, Idle.Get());
				}
			}
			else
			{
				PlayLobbyLoop(Model, Idle.Get());
			}
		}


		static int32 PosePulse = 0;
		if ((++PosePulse % 60) == 0)
		{
			const FName Hand = FindHandBone(Model);
			const FVector HandCS = (Hand != NAME_None)
				? Model->GetComponentTransform().InverseTransformPosition(Model->GetBoneTransform(Hand).GetLocation())
				: FVector::ZeroVector;
			UE_LOG(LogTemp, Log, TEXT("COOMBIE: lobby tick handCS=%s gun=%s loop=%s"),
				*HandCS.ToCompactString(),
				PreviewGun ? *PreviewGun->GetRelativeLocation().ToCompactString() : TEXT("-"),
				Idle.IsValid() ? *Idle->GetName() : TEXT("NONE"));
		}
	}

	static int32 BoothPulse = 0;
	if ((++BoothPulse % 45) == 0) EnsureStudioBooth();

	if (GestureEnd > 0.f && GetWorld()->GetRealTimeSeconds() >= GestureEnd)
	{
		GestureEnd = 0.f;
		bLobbyReloadGesture = false;
		if (Idle.IsValid()) PlayLobbyLoop(Model, Idle.Get());
	}
	if (ReframeLeft > 0)
	{
		--ReframeLeft;
		// Keep the frozen grip \u2014 do NOT PlayLobbyLoop (that restarts rate=1 and melts the pose).
		if (Idle.IsValid() && (ReframeLeft == 24 || ReframeLeft == 12))
		{
			if (UCBAnimInstance* A = Cast<UCBAnimInstance>(Model->GetAnimInstance()))
			{
				A->SetLoop(Idle.Get(), 1.f, 0.2f);
			}
			Model->RefreshBoneTransforms();
			ApplyLobbyRifleHold();
		}
		if (ReframeLeft == 0 || ReframeLeft == 6)
		{
			FrameCamera();
			if (!CurrentGun.IsEmpty())
			{
				const FString Gun = CurrentGun;
				CurrentGun.Reset();
				SetPreviewWeapon(Gun);
			}
		}
	}
	// drag turns it; after 4 s without input it turns slowly by itself (ramps in, stops on the next touch)
	SpinVel = FMath::FInterpTo(SpinVel, 0.f, Dt, 3.f);
	const float IdleFor = GetWorld()->GetTimeSeconds() - LastUserInput;
	AutoSpin = FMath::FInterpTo(AutoSpin, IdleFor > 4.f ? 1.f : 0.f, Dt, IdleFor > 4.f ? 0.6f : 8.f);
	Yaw += (SpinVel + AutoSpin * 14.f) * Dt;
	if (Camera) Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, ZoomFov, Dt, 8.f));
	// armed stance: turn the operator three-quarters so the rifle reads in profile instead of pointing into the lens
	LobbyStanceYaw = FMath::FInterpTo(LobbyStanceYaw, bLyraHold ? CVarLobbyYaw.GetValueOnGameThread() : CVarLobbyViewYaw.GetValueOnGameThread(), Dt, 4.f);
	if (CVarLobbyTurn.GetValueOnGameThread() < 900.f) Yaw = CVarLobbyTurn.GetValueOnGameThread();
	if (Turntable) Turntable->SetRelativeRotation(FRotator(0.f, Yaw + LobbyStanceYaw, 0.f));
}

bool ACBLobbyStage::LobbyLyraGunRoot(FTransform& Out) const
{
	// Fit the gun to the authored two-hand hold: grip in the right palm, barrel through the support hand
	// (long guns) or along the firing forearm (pistols), top of the gun towards world up.
	if (!Model || !Model->GetSkeletalMeshAsset()) return false;
	const FName RH(TEXT("rightHand")), LH(TEXT("leftHand")), RE(TEXT("rightLowerArm"));
	if (Model->GetBoneIndex(RH) == INDEX_NONE || Model->GetBoneIndex(LH) == INDEX_NONE || Model->GetBoneIndex(RE) == INDEX_NONE) return false;
	const FVector Wr = Model->GetBoneLocation(RH, EBoneSpaces::WorldSpace);
	const FVector Wl = Model->GetBoneLocation(LH, EBoneSpaces::WorldSpace);
	const FVector We = Model->GetBoneLocation(RE, EBoneSpaces::WorldSpace);
	// body forward from the live shoulders (same convention as the procedural hold)
	const FVector SL = Model->GetBoneLocation(TEXT("leftUpperArm"), EBoneSpaces::WorldSpace);
	const FVector SR = Model->GetBoneLocation(TEXT("rightUpperArm"), EBoneSpaces::WorldSpace);
	FVector BodyRight, BodyFwd;
	CBLobbyBodyFrame(SL, SR, Camera, BodyRight, BodyFwd);
	const FVector HandLine = (Wl - Wr).GetSafeNormal();
	const FVector Forearm = (Wr - We).GetSafeNormal();
	// mostly where the chest points, steered by the authored hands, muzzle a little low (ready carry)
	FVector X = LobbyGrips.bPistol ? (BodyFwd * 1.f + Forearm * 0.25f - FVector::UpVector * 0.15f)
		: (BodyFwd * 0.85f + HandLine * 0.35f - FVector::UpVector * 0.25f);
	X = X.GetSafeNormal();
	if (X.IsNearlyZero()) return false;
	const FQuat Q = FRotationMatrix::MakeFromXZ(X, FVector::UpVector).ToQuat();
	const FVector Off = LobbyGrips.bPistol ? FVector(-6.f, 1.5f, -8.f) : FVector(-7.f, 1.5f, -8.5f);
	Out = FTransform(Q, Wr - Q.RotateVector(LobbyGrips.Grip + Off * 0.6f));
	return true;
}
