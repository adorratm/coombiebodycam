#include "CBAnimInstance.h"

#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "BonePose.h"
#include "Engine/World.h"
#include "TwoBoneIK.h"

namespace
{
	/** Live-Coding-safe: no UCLASS layout change. */
	TSet<uint32> GLobbyFaceAnimIds;
}

void UCBAnimInstance::SetLobbyFaceSanitize(bool bEnable)
{
	if (bEnable) GLobbyFaceAnimIds.Add(GetUniqueID());
	else GLobbyFaceAnimIds.Remove(GetUniqueID());
}

bool UCBAnimInstance::IsLobbyFaceSanitize() const
{
	return GLobbyFaceAnimIds.Contains(GetUniqueID());
}

// ------------------------------------------------------------------ game thread

void UCBAnimInstance::SetLoop(UAnimSequence* Seq, float Rate, float BlendTime)
{
	if (!Seq) return;
	if (Seq != Pending.Base.Seq)
	{
		Pending.Base.Seq = Seq;
		Pending.Base.Rate = Rate;
		Pending.Base.bLoop = true;
		Pending.BaseBlendTime = FMath::Max(0.01f, BlendTime);
		bResetBase = true;
	}
	else
	{
		Pending.Base.Rate = Rate;
	}
}

float UCBAnimInstance::PlayAction(UAnimSequence* Seq, float Rate, bool bUpperBody, float BlendIn, float BlendOut)
{
	if (!Seq) return 0.f;
	Pending.Action.Seq = Seq;
	Pending.Action.Rate = FMath::Max(0.05f, Rate);
	Pending.Action.bLoop = false;
	Pending.bActionUpperBody = bUpperBody;
	Pending.ActionBlendIn = BlendIn;
	Pending.ActionBlendOut = BlendOut;
	bNewAction = true;
	bStopAction = false;
	const float Len = Seq->GetPlayLength() / Pending.Action.Rate;
	if (UWorld* W = GetWorld()) ActionEndTime = W->GetTimeSeconds() + Len;
	return Len;
}

void UCBAnimInstance::StopAction()
{
	bStopAction = true;
	ActionEndTime = 0.f;
}

bool UCBAnimInstance::IsActionPlaying() const
{
	const UWorld* W = GetWorld();
	return W && W->GetTimeSeconds() < ActionEndTime;
}

void UCBAnimInstance::SetAim(float PitchDegrees, const FVector& BendAxisComponentSpace)
{
	Pending.AimPitch = PitchDegrees;
	Pending.AimAxisCS = BendAxisComponentSpace;
}

FAnimInstanceProxy* UCBAnimInstance::CreateAnimInstanceProxy()
{
	return new FCBAnimProxy(this);
}

void UCBAnimInstance::DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy)
{
	delete InProxy;
}

// ------------------------------------------------------------------ proxy

void FCBAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	UCBAnimInstance* I = Cast<UCBAnimInstance>(InAnimInstance);
	if (!I) return;
	bSanitizeFace = I->IsLobbyFaceSanitize();

	if (I->bResetBase)
	{
		I->bResetBase = false;
		State.PrevBase = State.Base;
		State.Base = I->Pending.Base;
		State.Base.Time = 0.f;
		State.BaseBlend = State.PrevBase.Seq ? 0.f : 1.f;
		State.BaseBlendTime = I->Pending.BaseBlendTime;
	}
	else
	{
		State.Base.Rate = I->Pending.Base.Rate;
	}

	if (I->bNewAction)
	{
		I->bNewAction = false;
		State.Action = I->Pending.Action;
		State.Action.Time = 0.f;
		State.bActionUpperBody = I->Pending.bActionUpperBody;
		State.ActionBlendIn = I->Pending.ActionBlendIn;
		State.ActionBlendOut = I->Pending.ActionBlendOut;
		State.bActionActive = true;
	}
	if (I->bStopAction)
	{
		I->bStopAction = false;
		State.bActionActive = false;
		State.ActionWeight = 0.f;
	}

	State.AimPitch = I->Pending.AimPitch;
	State.AimAxisCS = I->Pending.AimAxisCS;
	State.UpperRoot = I->Pending.UpperRoot;
	for (int32 s = 0; s < 2; ++s)
	{
		State.IKTarget[s] = I->Pending.IKTarget[s];
		State.IKFinger[s] = I->Pending.IKFinger[s];
		State.IKThumb[s] = I->Pending.IKThumb[s];
		State.IKPole[s] = I->Pending.IKPole[s];
		State.IKWeight[s] = I->Pending.IKWeight[s];
	}
	State.bFPArmsOnly = I->Pending.bFPArmsOnly;
}

void FCBAnimProxy::Advance(FCBAnimLayer& L, float Dt)
{
	if (!L.Seq) return;
	const float Len = FMath::Max(0.01f, L.Seq->GetPlayLength());
	L.Time += Dt * L.Rate;
	if (L.bLoop)
	{
		L.Time = FMath::Fmod(L.Time, Len);
		if (L.Time < 0.f) L.Time += Len;
	}
	else
	{
		L.Time = FMath::Min(L.Time, Len);
	}
}

void FCBAnimProxy::Update(float DeltaSeconds)
{
	FAnimInstanceProxy::Update(DeltaSeconds);

	Advance(State.Base, DeltaSeconds);
	if (State.BaseBlend < 1.f)
	{
		Advance(State.PrevBase, DeltaSeconds);
		State.BaseBlend = FMath::Min(1.f, State.BaseBlend + DeltaSeconds / FMath::Max(0.01f, State.BaseBlendTime));
	}

	if (State.bActionActive && State.Action.Seq)
	{
		Advance(State.Action, DeltaSeconds);
		const float Len = State.Action.Seq->GetPlayLength();
		const float In = FMath::Clamp(State.Action.Time / FMath::Max(0.01f, State.ActionBlendIn), 0.f, 1.f);
		const float Out = FMath::Clamp((Len - State.Action.Time) / FMath::Max(0.01f, State.ActionBlendOut * State.Action.Rate), 0.f, 1.f);
		State.ActionWeight = FMath::Min(In, Out);
		if (State.Action.Time >= Len - KINDA_SMALL_NUMBER)
		{
			State.bActionActive = false;
			State.ActionWeight = 0.f;
		}
	}
	else
	{
		State.ActionWeight = 0.f;
	}
}

bool FCBAnimProxy::Sample(const FCBAnimLayer& L, FPoseContext& Out)
{
	if (!L.Seq) return false;
	FAnimationPoseData Data(Out);
	L.Seq->GetAnimationPose(Data, FAnimExtractContext(static_cast<double>(L.Time), false));
	// Retargeted Lyra clips carry translations in the source's cm space while the Rocketbox rig is scaled
	// (glTF root): keep the target's own bone lengths / pelvis height and take rotations only.
	if (L.Seq->GetName().Contains(TEXT("lyra_")))
	{
		const FBoneContainer& Bones = Out.Pose.GetBoneContainer();
		for (FCompactPoseBoneIndex I : Out.Pose.ForEachBoneIndex())
		{
			const FTransform& R = Bones.GetRefPoseTransform(I);
			// (the glTF hips carry a 0.01 scale: keep it, or the whole body is drawn 100x away)
			Out.Pose[I].SetTranslation(R.GetTranslation());
			Out.Pose[I].SetScale3D(R.GetScale3D());
		}
	}
	return true;
}

void FCBAnimProxy::SanitizeFaceBones(FPoseContext& Output) const
{
	// Lobby: do not rewrite Bip01 face bones \u2014 Interchange ref poses are often worse than
	// the clip. Only drop morph curves (mesh has morphs=0 anyway for Rocketbox atlas).
	Output.Curve.Empty();

	// Force non-zero scale on eye/jaw if a clip collapses them (black socket holes).
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	const FReferenceSkeleton& Ref = Bones.GetReferenceSkeleton();
	for (FCompactPoseBoneIndex I : Output.Pose.ForEachBoneIndex())
	{
		const int32 MeshIdx = Bones.MakeMeshPoseIndex(I).GetInt();
		const FString N = Ref.GetBoneName(MeshIdx).ToString().ToLower();
		const bool bFace = N.Contains(TEXT("jaw")) || N.Contains(TEXT("eye"))
			|| N.Contains(TEXT("mouth")) || N.Contains(TEXT("blink"));
		if (!bFace) continue;
		FTransform T = Output.Pose[I];
		if (T.GetScale3D().GetAbsMin() < 0.35f)
		{
			T.SetScale3D(FVector(1.f));
			Output.Pose[I] = T;
		}
	}
}

bool FCBAnimProxy::Evaluate(FPoseContext& Output)
{
	if (!State.Base.Seq)
	{
		return false; // reference pose
	}

	// 1) locomotion (with cross-fade)
	if (State.BaseBlend < 1.f && State.PrevBase.Seq)
	{
		FPoseContext A(Output);
		FPoseContext B(Output);
		Sample(State.Base, A);
		Sample(State.PrevBase, B);
		FAnimationPoseData DA(A);
		FAnimationPoseData DB(B);
		FAnimationPoseData DOut(Output);
		FAnimationRuntime::BlendTwoPosesTogether(DA, DB, State.BaseBlend, DOut);
	}
	else
	{
		Sample(State.Base, Output);
	}

	// 2) one-shot action (full body or upper body)
	if (State.ActionWeight > 0.001f && State.Action.Seq)
	{
		FPoseContext Loco(Output);
		Loco.Pose.CopyBonesFrom(Output.Pose);
		Loco.Curve.CopyFrom(Output.Curve);
		FPoseContext Act(Output);
		Sample(State.Action, Act);
		FAnimationPoseData DLoco(Loco);
		FAnimationPoseData DAct(Act);
		FAnimationPoseData DOut(Output);

		if (State.bActionUpperBody && State.UpperRoot != NAME_None)
		{
			const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
			const int32 Num = Output.Pose.GetNumBones();
			if (CachedUpperBones != Num || CachedUpperRoot != State.UpperRoot)
			{
				CachedUpperBones = Num;
				CachedUpperRoot = State.UpperRoot;
				UpperWeights.SetNumZeroed(Num);
				for (FCompactPoseBoneIndex I : Output.Pose.ForEachBoneIndex())
				{
					const FName Name = Bones.GetReferenceSkeleton().GetBoneName(Bones.MakeMeshPoseIndex(I).GetInt());
					const FCompactPoseBoneIndex P = Bones.GetParentBoneIndex(I);
					float W = 0.f;
					if (Name == State.UpperRoot) W = 1.f;
					else if (P.IsValid()) W = UpperWeights[P.GetInt()];
					UpperWeights[I.GetInt()] = W;
				}
			}
			TArray<float> W;
			W.SetNumUninitialized(Num);
			for (int32 i = 0; i < Num; ++i) W[i] = UpperWeights[i] * State.ActionWeight;
			FAnimationRuntime::BlendTwoPosesTogetherPerBone(DLoco, DAct, W, DOut);
		}
		else
		{
			FAnimationRuntime::BlendTwoPosesTogether(DAct, DLoco, State.ActionWeight, DOut);
		}
	}

	// 3) bend the spine to the aim pitch (component space)
	if (FMath::Abs(State.AimPitch) > 0.5f && !State.AimAxisCS.IsNearlyZero())
	{
		const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
		TArray<FCompactPoseBoneIndex, TInlineAllocator<6>> Spine;
		for (FCompactPoseBoneIndex I : Output.Pose.ForEachBoneIndex())
		{
			const FString Name = Bones.GetReferenceSkeleton().GetBoneName(Bones.MakeMeshPoseIndex(I).GetInt()).ToString().ToLower();
			// Mixamo: Spine/Spine1/Spine2 \u2014 Rocketbox: spine, chest, upperChest
			if (Name.EndsWith(TEXT("spine")) || Name.EndsWith(TEXT("spine1")) || Name.EndsWith(TEXT("spine2"))
				|| Name == TEXT("chest") || Name == TEXT("upperchest"))
			{
				Spine.Add(I);
			}
		}
		if (Spine.Num() > 0)
		{
			FCSPose<FCompactPose> CS;
			CS.InitPose(Output.Pose);
			const float Step = FMath::DegreesToRadians(State.AimPitch) / Spine.Num();
			const FQuat Q(State.AimAxisCS.GetSafeNormal(), Step);
			for (const FCompactPoseBoneIndex& I : Spine)
			{
				FTransform T = CS.GetComponentSpaceTransform(I);
				T.SetRotation(Q * T.GetRotation());
				TArray<FBoneTransform> Set;
				Set.Add(FBoneTransform(I, T));
				CS.SafeSetCSBoneTransforms(Set);
			}
			FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CS), Output.Pose);
		}
	}

	// 4) hands on the gun (two-bone IK) + first-person arms-only viewmodel
	if (State.IKWeight[0] > 0.001f || State.IKWeight[1] > 0.001f || State.bFPArmsOnly) ApplyHandIK(Output);

	// Face last \u2014 action/aim blends must not reintroduce collapsed jaw/eye tracks.
	if (bSanitizeFace) SanitizeFaceBones(Output);
	return true;
}

void FCBAnimProxy::ApplyHandIK(FPoseContext& Output) const
{
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	const FReferenceSkeleton& Ref = Bones.GetReferenceSkeleton();
	auto Idx = [&](const TCHAR* N) -> FCompactPoseBoneIndex
	{
		const int32 Mesh = Ref.FindBoneIndex(FName(N));
		if (Mesh == INDEX_NONE) return FCompactPoseBoneIndex(INDEX_NONE);
		return Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Mesh));
	};

	FCSPose<FCompactPose> CS;
	CS.InitPose(Output.Pose);

	if (State.bFPArmsOnly)
	{
		// viewmodel: shoulders sit at their bind pose so the camera-space shoulder offset stays exact
		TArray<FBoneTransform> Sh;
		for (const TCHAR* N : { TEXT("leftShoulder"), TEXT("rightShoulder") })
		{
			const int32 MI = Ref.FindBoneIndex(FName(N));
			if (MI == INDEX_NONE) continue;
			const FCompactPoseBoneIndex CI = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MI));
			if (CI.IsValid()) Sh.Add(FBoneTransform(CI, FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, MI)));
		}
		if (Sh.Num() > 0) { Sh.Sort(FCompareBoneTransformIndex()); CS.SafeSetCSBoneTransforms(Sh); }
	}

	static const TCHAR* Names[2][5] = {
		{ TEXT("rightUpperArm"), TEXT("rightLowerArm"), TEXT("rightHand"), TEXT("rightMiddleProximal"), TEXT("rightThumbProximal") },
		{ TEXT("leftUpperArm"), TEXT("leftLowerArm"), TEXT("leftHand"), TEXT("leftMiddleProximal"), TEXT("leftThumbProximal") } };

	for (int32 Side = 0; Side < 2; ++Side)
	{
		const float W = State.IKWeight[Side];
		if (W <= 0.001f) continue;
		const FCompactPoseBoneIndex IU = Idx(Names[Side][0]), IL = Idx(Names[Side][1]), IH = Idx(Names[Side][2]);
		if (!IU.IsValid() || !IL.IsValid() || !IH.IsValid()) continue;
		const FCompactPoseBoneIndex IM = Idx(Names[Side][3]), IT = Idx(Names[Side][4]);

		const FTransform U0 = CS.GetComponentSpaceTransform(IU);
		const FTransform L0 = CS.GetComponentSpaceTransform(IL);
		const FTransform H0 = CS.GetComponentSpaceTransform(IH);
		FTransform U = U0, L = L0, H = H0;

		// finger / thumb directions in the hand's own frame (no assumptions about Rocketbox bone axes)
		bool bOrient = IM.IsValid() && IT.IsValid();
		FVector FingerL = FVector::ForwardVector, ThumbL = FVector::UpVector;
		if (bOrient)
		{
			FingerL = H0.InverseTransformVectorNoScale(CS.GetComponentSpaceTransform(IM).GetLocation() - H0.GetLocation()).GetSafeNormal();
			ThumbL = H0.InverseTransformVectorNoScale(CS.GetComponentSpaceTransform(IT).GetLocation() - H0.GetLocation()).GetSafeNormal();
			bOrient = !FingerL.IsNearlyZero() && !ThumbL.IsNearlyZero() && FMath::Abs(FVector::DotProduct(FingerL, ThumbL)) < 0.98f;
		}

		AnimationCore::SolveTwoBoneIK(U, L, H, State.IKPole[Side], State.IKTarget[Side], true, 1.0, 1.15);

		if (bOrient)
		{
			const FVector Fd = State.IKFinger[Side].GetSafeNormal();
			FVector Td = State.IKThumb[Side] - Fd * FVector::DotProduct(State.IKThumb[Side], Fd);
			if (!Fd.IsNearlyZero() && !Td.IsNearlyZero())
			{
				const FQuat Qd = FRotationMatrix::MakeFromXY(Fd, Td.GetSafeNormal()).ToQuat();
				const FQuat Ql = FRotationMatrix::MakeFromXY(FingerL, ThumbL).ToQuat();
				H.SetRotation(Qd * Ql.Inverse());
			}
		}
		if (W < 0.999f)
		{
			U.BlendWith(U0, 1.f - W);
			L.BlendWith(L0, 1.f - W);
			H.BlendWith(H0, 1.f - W);
		}
		TArray<FBoneTransform> Set;
		Set.Add(FBoneTransform(IU, U));
		Set.Add(FBoneTransform(IL, L));
		Set.Add(FBoneTransform(IH, H));
		Set.Sort(FCompareBoneTransformIndex());
		CS.SafeSetCSBoneTransforms(Set);
	}

	if (State.bFPArmsOnly)
	{
		// trigger finger: the frozen 'fire' frame leaves the right index straight out; bend it onto the trigger,
		// borrowing most of the middle finger's curl (the middle finger is wrapped around the grip)
		static const TCHAR* IdxN[3] = { TEXT("rightIndexProximal"), TEXT("rightIndexIntermediate"), TEXT("rightIndexDistal") };
		static const TCHAR* MidN[3] = { TEXT("rightMiddleProximal"), TEXT("rightMiddleIntermediate"), TEXT("rightMiddleDistal") };
		FCompactPoseBoneIndex Parent = Idx(TEXT("rightHand")), MidParent = Parent;
		for (int32 k = 0; k < 3 && Parent.IsValid(); ++k)
		{
			const FCompactPoseBoneIndex IIdx = Idx(IdxN[k]), IMid = Idx(MidN[k]);
			if (!IIdx.IsValid() || !IMid.IsValid() || !MidParent.IsValid()) break;
			const FTransform P = CS.GetComponentSpaceTransform(Parent);
			const FTransform LocalIdx = CS.GetComponentSpaceTransform(IIdx).GetRelativeTransform(P);
			const FTransform LocalMid = CS.GetComponentSpaceTransform(IMid).GetRelativeTransform(CS.GetComponentSpaceTransform(MidParent));
			FTransform NewLocal = LocalIdx;
			NewLocal.SetRotation(FQuat::Slerp(LocalIdx.GetRotation(), LocalMid.GetRotation(), 0.7f));
			TArray<FBoneTransform> One;
			One.Add(FBoneTransform(IIdx, NewLocal * P));
			CS.SafeSetCSBoneTransforms(One);
			Parent = IIdx; MidParent = IMid;
		}

		// keep arms, hands and fingers; every other bone - shoulders and the face rig included - shrinks to a point.
		// Shoulders used to stay full size while the chest collapsed, stretching the vest between them into a flat
		// brown slab in the bottom-right of the view.
		TArray<FBoneTransform> All;
		for (FCompactPoseBoneIndex I : Output.Pose.ForEachBoneIndex())
		{
			FTransform T = CS.GetComponentSpaceTransform(I);
			const FString N = Ref.GetBoneName(Bones.MakeMeshPoseIndex(I).GetInt()).ToString();
			const bool bSide = N.StartsWith(TEXT("left")) || N.StartsWith(TEXT("right"));
			const bool bArm = bSide && (N.Contains(TEXT("Arm")) || N.Contains(TEXT("Hand")) || N.Contains(TEXT("Thumb")) || N.Contains(TEXT("Index"))
				|| N.Contains(TEXT("Middle")) || N.Contains(TEXT("Ring")) || N.Contains(TEXT("Little")));
			if (!bArm) T.SetScale3D(FVector(0.001f));
			All.Add(FBoneTransform(I, T));
		}
		CS.SafeSetCSBoneTransforms(All);
	}
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CS), Output.Pose);
}
