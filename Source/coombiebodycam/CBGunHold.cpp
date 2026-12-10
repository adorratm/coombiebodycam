#include "CBGunHold.h"

#include "CBAnimInstance.h"
#include "CBCharacter.h"
#include "CBWeaponModels.h"

#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "Dom/JsonObject.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

// Live-tunable hand poses (gun space: X barrel, Y right, Z up). "x,y,z"; empty = JSON / built-in default.
static TAutoConsoleVariable<FString> CVarRWrist(TEXT("cb.hand.RWrist"), TEXT(""), TEXT("right wrist offset from the grip"));
static TAutoConsoleVariable<FString> CVarRFinger(TEXT("cb.hand.RFinger"), TEXT(""), TEXT("right hand wrist->knuckle direction"));
static TAutoConsoleVariable<FString> CVarRThumb(TEXT("cb.hand.RThumb"), TEXT(""), TEXT("right hand thumb-side direction"));
static TAutoConsoleVariable<FString> CVarLWrist(TEXT("cb.hand.LWrist"), TEXT(""), TEXT("left wrist offset from the support point"));
static TAutoConsoleVariable<FString> CVarLFinger(TEXT("cb.hand.LFinger"), TEXT(""), TEXT("left hand wrist->knuckle direction"));
static TAutoConsoleVariable<FString> CVarLThumb(TEXT("cb.hand.LThumb"), TEXT(""), TEXT("left hand thumb-side direction"));
static TAutoConsoleVariable<FString> CVarSupport(TEXT("cb.hand.Support"), TEXT(""), TEXT("extra offset added to the support point"));
static TAutoConsoleVariable<int32> CVarHandSnap(TEXT("cb.hand.Snap"), 1, TEXT("1 = snap procedural gun into the right palm after IK"));

struct FCBGripRow
{
	bool bSupport = false, bMagwell = false, bCharge = false;
	bool bRWrist = false, bRFinger = false, bRThumb = false;
	bool bLWrist = false, bLFinger = false, bLThumb = false;
	bool bSupportExtra = false;
	bool bMeleeRoll = false, bGripFromEnd = false;
	bool bTwoHand = false;
	FVector Support = FVector::ZeroVector;
	FVector Magwell = FVector::ZeroVector;
	FVector Charge = FVector::ZeroVector;
	FVector RWrist = FVector::ZeroVector;
	FVector RFinger = FVector::ZeroVector;
	FVector RThumb = FVector::ZeroVector;
	FVector LWrist = FVector::ZeroVector;
	FVector LFinger = FVector::ZeroVector;
	FVector LThumb = FVector::ZeroVector;
	FVector SupportExtra = FVector::ZeroVector;
	float MeleeRoll = 90.f;
	float GripFromEnd = 9.f;
};

static TMap<FString, FCBGripRow> GRows;
static bool GTriedLoad = false;

static FVector CVarVec(const TAutoConsoleVariable<FString>& V, const FVector& Default)
{
	const FString S = V.GetValueOnGameThread();
	if (S.IsEmpty()) return Default;
	TArray<FString> P;
	S.ParseIntoArray(P, TEXT(","), true);
	if (P.Num() != 3) return Default;
	return FVector(FCString::Atof(*P[0]), FCString::Atof(*P[1]), FCString::Atof(*P[2]));
}

static bool GunHoldReadVec(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, FVector& Out)
{
	const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
	if (!Obj.IsValid() || !Obj->TryGetArrayField(Key, Arr) || !Arr || Arr->Num() != 3) return false;
	Out = FVector((*Arr)[0]->AsNumber(), (*Arr)[1]->AsNumber(), (*Arr)[2]->AsNumber());
	return true;
}

static TSharedPtr<FJsonValue> GunHoldVecJson(const FVector& V)
{
	TArray<TSharedPtr<FJsonValue>> A;
	A.Add(MakeShared<FJsonValueNumber>(V.X));
	A.Add(MakeShared<FJsonValueNumber>(V.Y));
	A.Add(MakeShared<FJsonValueNumber>(V.Z));
	return MakeShared<FJsonValueArray>(A);
}

static FString GunHoldGripsPath(bool bSaved)
{
	return bSaved
		? FPaths::ProjectSavedDir() / TEXT("weapon_grips.json")
		: FPaths::ProjectDir() / TEXT("SourceArt/Weapons/Parts/weapon_grips.json");
}

static void GunHoldParseRow(const TSharedPtr<FJsonObject>& Obj, FCBGripRow& Row)
{
	Row.bSupport = GunHoldReadVec(Obj, TEXT("support"), Row.Support);
	Row.bMagwell = GunHoldReadVec(Obj, TEXT("magwell"), Row.Magwell);
	Row.bCharge = GunHoldReadVec(Obj, TEXT("charge"), Row.Charge);
	Row.bRWrist = GunHoldReadVec(Obj, TEXT("rWrist"), Row.RWrist);
	Row.bRFinger = GunHoldReadVec(Obj, TEXT("rFinger"), Row.RFinger);
	Row.bRThumb = GunHoldReadVec(Obj, TEXT("rThumb"), Row.RThumb);
	Row.bLWrist = GunHoldReadVec(Obj, TEXT("lWrist"), Row.LWrist);
	Row.bLFinger = GunHoldReadVec(Obj, TEXT("lFinger"), Row.LFinger);
	Row.bLThumb = GunHoldReadVec(Obj, TEXT("lThumb"), Row.LThumb);
	Row.bSupportExtra = GunHoldReadVec(Obj, TEXT("supportExtra"), Row.SupportExtra);
	if (Obj->HasField(TEXT("meleeRoll"))) { Row.bMeleeRoll = true; Row.MeleeRoll = static_cast<float>(Obj->GetNumberField(TEXT("meleeRoll"))); }
	if (Obj->HasField(TEXT("gripFromEnd"))) { Row.bGripFromEnd = true; Row.GripFromEnd = static_cast<float>(Obj->GetNumberField(TEXT("gripFromEnd"))); }
	if (Obj->HasField(TEXT("twoHand"))) { Row.bTwoHand = Obj->GetBoolField(TEXT("twoHand")); }
}

static void GunHoldLoadFromFile(const FString& Path)
{
	FString Raw;
	if (!FFileHelper::LoadFileToString(Raw, *Path)) return;
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Raw);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("COOMBIE hand: bad JSON %s"), *Path);
		return;
	}
	for (const auto& Pair : Root->Values)
	{
		const TSharedPtr<FJsonObject> Obj = Pair.Value->AsObject();
		if (!Obj.IsValid()) continue;
		FCBGripRow Loaded;
		GunHoldParseRow(Obj, Loaded);
		const FString GripKey(Pair.Key);
		if (FCBGripRow* Existing = GRows.Find(GripKey))
		{
			*Existing = Loaded;
		}
		else
		{
			GRows.Add(GripKey, Loaded);
		}
	}
	UE_LOG(LogTemp, Log, TEXT("COOMBIE hand: loaded %d grip rows from %s"), GRows.Num(), *Path);
}

static void GunHoldEnsureLoaded()
{
	if (GTriedLoad) return;
	GTriedLoad = true;
	GunHoldLoadFromFile(GunHoldGripsPath(false));
	// Saved overrides win (PIE fine-tuning without touching SourceArt until Save)
	GunHoldLoadFromFile(GunHoldGripsPath(true));
}

static const FCBGripRow* GunHoldFindRow(const FString& Key)
{
	GunHoldEnsureLoaded();
	if (Key.IsEmpty()) return nullptr;
	if (const FCBGripRow* R = GRows.Find(Key)) return R;
	return nullptr;
}

static void GunHoldApplyRow(FCBGunGrips& G, const FCBGripRow& Row, float /*S*/)
{
	if (Row.bSupport) G.Support = Row.Support;
	if (Row.bMagwell) G.Magwell = Row.Magwell;
	if (Row.bCharge) G.Charge = Row.Charge;
	if (Row.bRWrist) { G.RWrist = Row.RWrist; G.bRWrist = true; }
	if (Row.bRFinger) { G.RFinger = Row.RFinger; G.bRFinger = true; }
	if (Row.bRThumb) { G.RThumb = Row.RThumb; G.bRThumb = true; }
	if (Row.bLWrist) { G.LWrist = Row.LWrist; G.bLWrist = true; }
	if (Row.bLFinger) { G.LFinger = Row.LFinger; G.bLFinger = true; }
	if (Row.bLThumb) { G.LThumb = Row.LThumb; G.bLThumb = true; }
	if (Row.bMeleeRoll) G.MeleeRoll = Row.MeleeRoll;
	if (Row.bGripFromEnd) G.GripFromEnd = Row.GripFromEnd;
	if (Row.bTwoHand) G.bTwoHandMelee = true;
	// supportExtra only when the row did not already set an absolute support point
	if (Row.bSupportExtra && !Row.bSupport && !G.bPistol) G.Support += Row.SupportExtra;
}

namespace CBGunHold
{
	bool SnapEnabled() { return CVarHandSnap.GetValueOnGameThread() != 0; }

	void ReloadTable()
	{
		GRows.Reset();
		GTriedLoad = false;
		GunHoldEnsureLoaded();
	}

	FString ActiveKey(const FCBGunGrips& G) { return G.Key; }

	void Dump(const FCBGunGrips& G)
	{
		UE_LOG(LogTemp, Log, TEXT("COOMBIE hand dump key=%s pistol=%d melee=%d twoHand=%d"), *G.Key, G.bPistol ? 1 : 0, G.bMelee ? 1 : 0, G.bTwoHandMelee ? 1 : 0);
		UE_LOG(LogTemp, Log, TEXT("  support=%s magwell=%s charge=%s meleeRoll=%.1f gripFromEnd=%.1f"),
			*G.Support.ToCompactString(), *G.Magwell.ToCompactString(), *G.Charge.ToCompactString(), G.MeleeRoll, G.GripFromEnd);
		UE_LOG(LogTemp, Log, TEXT("  rWrist=%s rFinger=%s rThumb=%s"),
			*CVarVec(CVarRWrist, G.bRWrist ? G.RWrist : FVector(-7.f, 1.5f, -8.5f)).ToCompactString(),
			*CVarVec(CVarRFinger, G.bRFinger ? G.RFinger : FVector(0.9f, -0.2f, 0.35f)).ToCompactString(),
			*CVarVec(CVarRThumb, G.bRThumb ? G.RThumb : FVector(0.35f, -0.3f, 0.9f)).ToCompactString());
		UE_LOG(LogTemp, Log, TEXT("  lWrist=%s lFinger=%s lThumb=%s supportExtra=%s"),
			*CVarVec(CVarLWrist, G.bLWrist ? G.LWrist : FVector(-7.f, -3.f, -8.f)).ToCompactString(),
			*CVarVec(CVarLFinger, G.bLFinger ? G.LFinger : FVector(0.35f, 0.75f, 0.55f)).ToCompactString(),
			*CVarVec(CVarLThumb, G.bLThumb ? G.LThumb : FVector(1.f, -0.25f, 0.2f)).ToCompactString(),
			*CVarVec(CVarSupport, FVector(10.f, 0.f, 0.f)).ToCompactString());
	}

	bool SaveActive(const FCBGunGrips& G, const FString& OverrideKey)
	{
		GunHoldEnsureLoaded();
		const FString Key = !OverrideKey.IsEmpty() ? OverrideKey : G.Key;
		if (Key.IsEmpty())
		{
			UE_LOG(LogTemp, Warning, TEXT("COOMBIE hand.Save: no active grip key"));
			return false;
		}

		FCBGripRow& SavedRow = GRows.FindOrAdd(Key);
		SavedRow.bSupport = true; SavedRow.Support = G.Support;
		SavedRow.bMagwell = true; SavedRow.Magwell = G.Magwell;
		SavedRow.bCharge = true; SavedRow.Charge = G.Charge;
		SavedRow.RWrist = CVarVec(CVarRWrist, G.bRWrist ? G.RWrist : (G.bMelee ? FVector(-6.f, 1.f, -6.f) : (G.bPistol ? FVector(-6.f, 1.5f, -8.f) : FVector(-7.f, 1.5f, -8.5f))));
		SavedRow.RFinger = CVarVec(CVarRFinger, G.bRFinger ? G.RFinger : FVector(0.9f, -0.2f, 0.35f));
		SavedRow.RThumb = CVarVec(CVarRThumb, G.bRThumb ? G.RThumb : FVector(0.35f, -0.3f, 0.9f));
		SavedRow.LWrist = CVarVec(CVarLWrist, G.bLWrist ? G.LWrist : FVector(-7.f, -3.f, -8.f));
		SavedRow.LFinger = CVarVec(CVarLFinger, G.bLFinger ? G.LFinger : FVector(0.35f, 0.75f, 0.55f));
		SavedRow.LThumb = CVarVec(CVarLThumb, G.bLThumb ? G.LThumb : FVector(1.f, -0.25f, 0.2f));
		SavedRow.SupportExtra = CVarVec(CVarSupport, FVector(10.f, 0.f, 0.f));
		SavedRow.bRWrist = SavedRow.bRFinger = SavedRow.bRThumb = true;
		SavedRow.bLWrist = SavedRow.bLFinger = SavedRow.bLThumb = true;
		SavedRow.bSupportExtra = true;
		SavedRow.bMeleeRoll = true; SavedRow.MeleeRoll = G.MeleeRoll;
		SavedRow.bGripFromEnd = true; SavedRow.GripFromEnd = G.GripFromEnd;
		SavedRow.bTwoHand = G.bTwoHandMelee;

		TSharedPtr<FJsonObject> Root = MakeShared<FJsonObject>();
		// Keep prior keys: reload SourceArt base then overlay memory
		{
			FString Raw;
			if (FFileHelper::LoadFileToString(Raw, *GunHoldGripsPath(false)))
			{
				TSharedPtr<FJsonObject> Base;
				const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Raw);
				if (FJsonSerializer::Deserialize(Reader, Base) && Base.IsValid()) Root = Base;
			}
		}
		for (const auto& Pair : GRows)
		{
			TSharedPtr<FJsonObject> Obj = MakeShared<FJsonObject>();
			const FCBGripRow& R = Pair.Value;
			if (R.bSupport) Obj->SetField(TEXT("support"), GunHoldVecJson(R.Support));
			if (R.bMagwell) Obj->SetField(TEXT("magwell"), GunHoldVecJson(R.Magwell));
			if (R.bCharge) Obj->SetField(TEXT("charge"), GunHoldVecJson(R.Charge));
			if (R.bRWrist) Obj->SetField(TEXT("rWrist"), GunHoldVecJson(R.RWrist));
			if (R.bRFinger) Obj->SetField(TEXT("rFinger"), GunHoldVecJson(R.RFinger));
			if (R.bRThumb) Obj->SetField(TEXT("rThumb"), GunHoldVecJson(R.RThumb));
			if (R.bLWrist) Obj->SetField(TEXT("lWrist"), GunHoldVecJson(R.LWrist));
			if (R.bLFinger) Obj->SetField(TEXT("lFinger"), GunHoldVecJson(R.LFinger));
			if (R.bLThumb) Obj->SetField(TEXT("lThumb"), GunHoldVecJson(R.LThumb));
			if (R.bSupportExtra) Obj->SetField(TEXT("supportExtra"), GunHoldVecJson(R.SupportExtra));
			if (R.bMeleeRoll) Obj->SetNumberField(TEXT("meleeRoll"), R.MeleeRoll);
			if (R.bGripFromEnd) Obj->SetNumberField(TEXT("gripFromEnd"), R.GripFromEnd);
			if (R.bTwoHand) Obj->SetBoolField(TEXT("twoHand"), true);
			Root->SetObjectField(Pair.Key, Obj);
		}

		FString Out;
		const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Out);
		FJsonSerializer::Serialize(Root.ToSharedRef(), Writer);
		const FString Src = GunHoldGripsPath(false);
		const FString Saved = GunHoldGripsPath(true);
		const bool bSrc = FFileHelper::SaveStringToFile(Out, *Src);
		FFileHelper::SaveStringToFile(Out, *Saved);
		UE_LOG(LogTemp, Log, TEXT("COOMBIE hand.Save: key=%s -> %s (%s)"), *Key, *Src, bSrc ? TEXT("ok") : TEXT("SourceArt locked, wrote Saved/"));
		return true;
	}

	FCBGunGrips Make(const FCBGunModel* Model, const FCBWeaponStats& W, float S, const TCHAR* OverrideKey)
	{
		FCBGunGrips G;
		G.bMelee = W.bMelee || W.Archetype == ECBWeaponArchetype::Melee;
		G.bPistol = W.Archetype == ECBWeaponArchetype::Pistol;
		const FString File = Model ? FString(Model->File) : FString();
		G.Key = OverrideKey ? FString(OverrideKey) : File;
		G.bShotgun = W.Archetype == ECBWeaponArchetype::Shotgun || File.StartsWith(TEXT("shotgun"));
		G.bPump = File.StartsWith(TEXT("shotgun_pump")) && !W.Variant.Equals(TEXT("double_barrel"));
		G.bBolt = File.StartsWith(TEXT("sniper_material")) || W.Variant.Equals(TEXT("hunter_bolt"));

		float MZ = 45.f * S, MY = 9.f * S;
		if (Model)
		{
			MZ = (Model->Muzzle.Z - Model->GripZ) * 100.f * S;
			MY = Model->Muzzle.Y * 100.f * S;
		}
		if (G.bMelee)
		{
			const FString V = W.Variant.ToLower();
			G.bTwoHandMelee = V.Contains(TEXT("bat")) || V.Contains(TEXT("balyoz")) || V.Contains(TEXT("sledge")) || V.Contains(TEXT("axe"));
			G.GripFromEnd = (V.Contains(TEXT("katana")) || V.Contains(TEXT("balyoz")) || V.Contains(TEXT("sledge"))) ? 14.f : 9.f;
			G.MeleeRoll = V.Contains(TEXT("katana")) ? 0.f : (V.Contains(TEXT("machete")) || V.Contains(TEXT("cleaver")) || V.Contains(TEXT("satir")) ? 95.f : 90.f);
			if (G.bTwoHandMelee)
			{
				// left hand further up the handle toward the head
				G.Support = FVector(18.f, 0.f, 0.f);
				G.Magwell = G.Support;
				G.Charge = G.Support;
			}
			else
			{
				G.Support = G.Grip;
				G.Magwell = G.Grip;
				G.Charge = G.Grip;
			}
			if (const FCBGripRow* Found = GunHoldFindRow(G.Key)) GunHoldApplyRow(G, *Found, S);
			else if (!File.IsEmpty())
			{
				if (const FCBGripRow* FoundFile = GunHoldFindRow(File)) GunHoldApplyRow(G, *FoundFile, S);
			}
			return G;
		}
		if (G.bPistol)
		{
			G.Support = FVector(-0.5f, -1.5f, -7.5f * S);
			G.Magwell = FVector(-1.5f, 0.f, -10.f * S);
			G.Charge = FVector(-5.f * S, 0.f, MY * 0.95f);
		}
		else
		{
			float Frac = 0.5f;
			if (File.StartsWith(TEXT("sniper_material"))) Frac = 0.33f;
			else if (File.StartsWith(TEXT("sniper"))) Frac = 0.36f;
			G.Support = FVector(MZ * Frac, 0.f, MY - 6.5f * S);
			G.Magwell = G.bShotgun ? FVector(MZ * 0.22f, 0.f, MY - 7.f * S) : FVector(7.5f * S, 0.f, -3.5f * S);
			G.Charge = G.bShotgun ? G.Support : FVector(-2.f * S, -2.5f, MY + 0.5f);
		}
		if (const FCBGripRow* Found = GunHoldFindRow(G.Key)) GunHoldApplyRow(G, *Found, S);
		return G;
	}

	FCBHandPose RightOnGun(const FTransform& Gun, const FCBGunGrips& G)
	{
		FCBHandPose P;
		const FVector DefOff = G.bMelee ? FVector(-6.f, 1.f, -6.f) : (G.bPistol ? FVector(-6.f, 1.5f, -8.f) : FVector(-7.f, 1.5f, -8.5f));
		const FVector Off = CVarVec(CVarRWrist, G.bRWrist ? G.RWrist : DefOff);
		P.Wrist = Gun.TransformPosition(G.Grip + Off);
		P.Finger = Gun.TransformVectorNoScale(CVarVec(CVarRFinger, G.bRFinger ? G.RFinger : FVector(0.9f, -0.2f, 0.35f))).GetSafeNormal();
		P.Thumb = Gun.TransformVectorNoScale(CVarVec(CVarRThumb, G.bRThumb ? G.RThumb : FVector(0.35f, -0.3f, 0.9f))).GetSafeNormal();
		P.Weight = 1.f;
		return P;
	}

	FCBHandPose LeftOnGun(const FTransform& Gun, const FCBGunGrips& G)
	{
		FCBHandPose P;
		if (G.bPistol)
		{
			P.Wrist = Gun.TransformPosition(G.Support + FVector(-6.f, -6.f, -2.f));
			P.Finger = Gun.TransformVectorNoScale(FVector(0.55f, 0.75f, -0.1f)).GetSafeNormal();
			P.Thumb = Gun.TransformVectorNoScale(FVector(0.7f, 0.1f, 0.7f)).GetSafeNormal();
		}
		else if (G.bMelee && G.bTwoHandMelee)
		{
			const FVector Sup = G.Support + CVarVec(CVarSupport, FVector::ZeroVector);
			P.Wrist = Gun.TransformPosition(Sup + CVarVec(CVarLWrist, G.bLWrist ? G.LWrist : FVector(-5.f, -2.f, -4.f)));
			P.Finger = Gun.TransformVectorNoScale(CVarVec(CVarLFinger, G.bLFinger ? G.LFinger : FVector(0.2f, 0.7f, 0.6f))).GetSafeNormal();
			P.Thumb = Gun.TransformVectorNoScale(CVarVec(CVarLThumb, G.bLThumb ? G.LThumb : FVector(0.9f, -0.2f, 0.3f))).GetSafeNormal();
		}
		else
		{
			const FVector Sup = G.Support + CVarVec(CVarSupport, FVector(10.f, 0.f, 0.f));
			P.Wrist = Gun.TransformPosition(Sup + CVarVec(CVarLWrist, G.bLWrist ? G.LWrist : FVector(-7.f, -3.f, -8.f)));
			P.Finger = Gun.TransformVectorNoScale(CVarVec(CVarLFinger, G.bLFinger ? G.LFinger : FVector(0.35f, 0.75f, 0.55f))).GetSafeNormal();
			P.Thumb = Gun.TransformVectorNoScale(CVarVec(CVarLThumb, G.bLThumb ? G.LThumb : FVector(1.f, -0.25f, 0.2f))).GetSafeNormal();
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

static FAutoConsoleCommand GHandReload(TEXT("cb.hand.Reload"), TEXT("reload weapon_grips.json"),
	FConsoleCommandDelegate::CreateStatic(&CBGunHold::ReloadTable));

static FAutoConsoleCommandWithWorldAndArgs GHandDump(TEXT("cb.hand.Dump"), TEXT("log effective grip for the local pawn"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
	{
		if (!World) return;
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			if (APlayerController* PC = It->Get())
			{
				if (class ACBCharacter* Ch = Cast<class ACBCharacter>(PC->GetPawn()))
				{
					CBGunHold::Dump(Ch->GetGripsForHandTune());
					return;
				}
			}
		}
		UE_LOG(LogTemp, Warning, TEXT("COOMBIE hand.Dump: no local character"));
	}));

static FAutoConsoleCommandWithWorldAndArgs GHandSave(TEXT("cb.hand.Save"), TEXT("merge cb.hand.* into weapon_grips.json [optional key]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (!World) return;
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			if (APlayerController* PC = It->Get())
			{
				if (class ACBCharacter* Ch = Cast<class ACBCharacter>(PC->GetPawn()))
				{
					const FString Key = Args.Num() > 0 ? Args[0] : FString();
					CBGunHold::SaveActive(Ch->GetGripsForHandTune(), Key);
					return;
				}
			}
		}
		UE_LOG(LogTemp, Warning, TEXT("COOMBIE hand.Save: no local character"));
	}));
