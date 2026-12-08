#include "CBGunHold.h"

#include "CBAnimInstance.h"
#include "CBWeaponModels.h"

#include "Components/SkeletalMeshComponent.h"
#include "HAL/IConsoleManager.h"

// Live-tunable hand poses (gun space: X barrel, Y right, Z up). "x,y,z"; empty = built-in default.
static TAutoConsoleVariable<FString> CVarRWrist(TEXT("cb.hand.RWrist"), TEXT(""), TEXT("right wrist offset from the grip"));
static TAutoConsoleVariable<FString> CVarRFinger(TEXT("cb.hand.RFinger"), TEXT(""), TEXT("right hand wrist->knuckle direction"));
static TAutoConsoleVariable<FString> CVarRThumb(TEXT("cb.hand.RThumb"), TEXT(""), TEXT("right hand thumb-side direction"));
static TAutoConsoleVariable<FString> CVarLWrist(TEXT("cb.hand.LWrist"), TEXT(""), TEXT("left wrist offset from the support point"));
static TAutoConsoleVariable<FString> CVarLFinger(TEXT("cb.hand.LFinger"), TEXT(""), TEXT("left hand wrist->knuckle direction"));
static TAutoConsoleVariable<FString> CVarLThumb(TEXT("cb.hand.LThumb"), TEXT(""), TEXT("left hand thumb-side direction"));
static TAutoConsoleVariable<FString> CVarSupport(TEXT("cb.hand.Support"), TEXT(""), TEXT("extra offset added to the support point"));

static FVector CVarVec(const TAutoConsoleVariable<FString>& V, const FVector& Default)
{
	const FString S = V.GetValueOnGameThread();
	if (S.IsEmpty()) return Default;
	TArray<FString> P;
	S.ParseIntoArray(P, TEXT(","), true);
	if (P.Num() != 3) return Default;
	return FVector(FCString::Atof(*P[0]), FCString::Atof(*P[1]), FCString::Atof(*P[2]));
}

namespace CBGunHold
{
	FCBGunGrips Make(const FCBGunModel* Model, const FCBWeaponStats& W, float S)
	{
		FCBGunGrips G;
		G.bMelee = W.bMelee || W.Archetype == ECBWeaponArchetype::Melee;
		G.bPistol = W.Archetype == ECBWeaponArchetype::Pistol;
		const FString File = Model ? FString(Model->File) : FString();
		G.bShotgun = W.Archetype == ECBWeaponArchetype::Shotgun || File.StartsWith(TEXT("shotgun"));
		G.bPump = File.StartsWith(TEXT("shotgun_pump")) && !W.Variant.Equals(TEXT("double_barrel"));
		G.bBolt = File.StartsWith(TEXT("sniper_material")) || W.Variant.Equals(TEXT("hunter_bolt"));

		// barrel length / height from the web model metadata (metres -> cm)
		float MZ = 45.f * S, MY = 9.f * S;
		if (Model)
		{
			MZ = (Model->Muzzle.Z - Model->GripZ) * 100.f * S;
			MY = Model->Muzzle.Y * 100.f * S;
		}
		if (G.bMelee)
		{
			G.Support = G.Grip;
			G.Magwell = G.Grip;
			G.Charge = G.Grip;
			return G;
		}
		if (G.bPistol)
		{
			// support hand cups the firing hand under the grip (web addSupportPoint 'cup')
			G.Support = FVector(-0.5f, -1.5f, -7.5f * S);
			G.Magwell = FVector(-1.5f, 0.f, -10.f * S);
			G.Charge = FVector(-5.f * S, 0.f, MY * 0.95f);
			return G;
		}
		float Frac = 0.5f;
		if (File.StartsWith(TEXT("sniper_material"))) Frac = 0.33f;
		else if (File.StartsWith(TEXT("sniper"))) Frac = 0.36f;
		G.Support = FVector(MZ * Frac, 0.f, MY - 6.5f * S);
		G.Magwell = G.bShotgun ? FVector(MZ * 0.22f, 0.f, MY - 7.f * S) : FVector(7.5f * S, 0.f, -3.5f * S);
		G.Charge = G.bShotgun ? G.Support : FVector(-2.f * S, -2.5f, MY + 0.5f);
		return G;
	}

	FCBHandPose RightOnGun(const FTransform& Gun, const FCBGunGrips& G)
	{
		FCBHandPose P;
		// wrist sits behind and right of the grip; fingers wrap round it to the left, thumb along the frame
		// Forearm in line with the bore: wrist behind / below the grip, knuckles forward along the frame,
		// back of the hand to the right, thumb side up (palm faces the gun's left side).
		// wrist sits behind and well below the grip origin (origin = top of the grip, where the web of the hand is)
		const FVector Off = G.bMelee ? FVector(-6.f, 1.f, -6.f) : (G.bPistol ? FVector(-6.f, 1.5f, -8.f) : FVector(-7.f, 1.5f, -8.5f));
		P.Wrist = Gun.TransformPosition(G.Grip + CVarVec(CVarRWrist, Off));
		P.Finger = Gun.TransformVectorNoScale(CVarVec(CVarRFinger, FVector(0.9f, -0.2f, 0.35f))).GetSafeNormal();
		P.Thumb = Gun.TransformVectorNoScale(CVarVec(CVarRThumb, FVector(0.35f, -0.3f, 0.9f))).GetSafeNormal();
		P.Weight = 1.f;
		return P;
	}

	FCBHandPose LeftOnGun(const FTransform& Gun, const FCBGunGrips& G)
	{
		FCBHandPose P;
		if (G.bPistol)
		{
			// support hand wraps the firing hand from the left, thumb forward along the frame
			P.Wrist = Gun.TransformPosition(G.Support + FVector(-6.f, -6.f, -2.f));
			P.Finger = Gun.TransformVectorNoScale(FVector(0.55f, 0.75f, -0.1f)).GetSafeNormal();
			P.Thumb = Gun.TransformVectorNoScale(FVector(0.7f, 0.1f, 0.7f)).GetSafeNormal();
		}
		else
		{
			// under the handguard: fingers wrap up the right side, thumb along the left
			// under the handguard: forearm from below-left, palm up / right, fingers wrap the right side,
			// thumb along the left side pointing forward
			// tuned live in PIE: hand further out on the handguard, palm up, fingers wrapping over the right side
			const FVector Sup = G.Support + CVarVec(CVarSupport, FVector(10.f, 0.f, 0.f));
			P.Wrist = Gun.TransformPosition(Sup + CVarVec(CVarLWrist, FVector(-7.f, -3.f, -8.f)));
			P.Finger = Gun.TransformVectorNoScale(CVarVec(CVarLFinger, FVector(0.35f, 0.75f, 0.55f))).GetSafeNormal();
			P.Thumb = Gun.TransformVectorNoScale(CVarVec(CVarLThumb, FVector(1.f, -0.25f, 0.2f))).GetSafeNormal();
		}
		P.Weight = 1.f;
		return P;
	}

	FCBHandPose Lerp(const FCBHandPose& A, const FCBHandPose& B, float T)
	{
		T = FMath::Clamp(T, 0.f, 1.f);
		const float S = T * T * (3.f - 2.f * T);
		FCBHandPose P;
		P.Wrist = FMath::Lerp(A.Wrist, B.Wrist, S);
		P.Finger = FMath::Lerp(A.Finger, B.Finger, S).GetSafeNormal();
		P.Thumb = FMath::Lerp(A.Thumb, B.Thumb, S).GetSafeNormal();
		P.Weight = FMath::Lerp(A.Weight, B.Weight, S);
		return P;
	}

	void Apply(USkeletalMeshComponent* Mesh, UCBAnimInstance* Anim, const FCBHandPose& R, const FCBHandPose& L,
		float RW, float LW, const FVector& Down, const FVector& Side, const FVector& LeftPoleBias, const FVector& RightPoleBias)
	{
		if (!Mesh || !Anim) return;
		const FTransform C = Mesh->GetComponentTransform();
		auto Push = [&](int32 SideIdx, const FCBHandPose& P, float W, float Out)
		{
			// elbows hang down and out to their own side
			const FVector Pole = P.Wrist + Down * 35.f + Side * (Out * 30.f) - P.Finger * 5.f + (SideIdx == 1 ? LeftPoleBias : RightPoleBias);
			Anim->SetHandIK(SideIdx,
				C.InverseTransformPosition(P.Wrist),
				C.InverseTransformVectorNoScale(P.Finger),
				C.InverseTransformVectorNoScale(P.Thumb),
				C.InverseTransformPosition(Pole), W);
		};
		Push(0, R, RW, 1.f);
		Push(1, L, LW, -1.f);
	}
}
