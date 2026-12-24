#include "CBPropActor.h"
#include "CBTypes.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/RotatingMovementComponent.h"
#include "Modules/ModuleManager.h"

namespace CBProps
{
	// meshes named rotor_main / rotor_tail (split out of helicopter models) spin around their own hub
	static bool CBPropIsRotor(const UStaticMesh* M) { return M && M->GetName().Contains(TEXT("rotor_"), ESearchCase::IgnoreCase); }
	// meshes named wheel_N (split out of ground vehicles) roll on their own axle; never the main mesh
	static bool CBPropIsWheel(const UStaticMesh* M) { return M && M->GetName().StartsWith(TEXT("wheel_"), ESearchCase::IgnoreCase); }
	static bool CBPropIsSpinner(const UStaticMesh* M) { return CBPropIsRotor(M) || CBPropIsWheel(M); }

	const TArray<UStaticMesh*>& LoadAll(const TCHAR* Name)
	{
		// A22.2: the cache also keeps weak refs - a re-import in the running editor destroys the old meshes, and the
		// raw pointers left behind crashed Bounds() the next time a vehicle was called. Any dead entry = reload.
		static TMap<FString, TArray<UStaticMesh*>> Cache;
		static TMap<FString, TArray<TWeakObjectPtr<UStaticMesh>>> Alive;
		if (const TArray<UStaticMesh*>* C = Cache.Find(Name))
		{
			bool bOk = true;
			if (const TArray<TWeakObjectPtr<UStaticMesh>>* W = Alive.Find(Name))
				for (const TWeakObjectPtr<UStaticMesh>& P : *W) if (!P.IsValid()) { bOk = false; break; }
			if (bOk) return *C;
			Cache.Remove(Name);
			Alive.Remove(Name);
		}
		TArray<UStaticMesh*> All;
		IAssetRegistry& AR = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		TArray<FAssetData> Assets;
		AR.GetAssetsByPath(FName(*FString::Printf(TEXT("/Game/CB/Env/Props/%s"), Name)), Assets, true);
		for (const FAssetData& D : Assets)
			if (UStaticMesh* M = Cast<UStaticMesh>(D.GetAsset())) { M->AddToRoot(); All.Add(M); }
		// body parts first (biggest first), rotors last so a rotor disc never becomes the main mesh
		All.Sort([](const UStaticMesh& A, const UStaticMesh& B)
		{
			const bool RA = CBPropIsSpinner(&A), RB = CBPropIsSpinner(&B);
			if (RA != RB) return !RA;
			return A.GetBoundingBox().GetSize().Size() > B.GetBoundingBox().GetSize().Size();
		});
		TArray<TWeakObjectPtr<UStaticMesh>>& W = Alive.Add(Name);
		for (UStaticMesh* M : All) W.Add(M);
		return Cache.Add(Name, All);
	}

	FBox Bounds(const TCHAR* Name)
	{
		FBox B(ForceInit);
		for (UStaticMesh* M : LoadAll(Name)) B += M->GetBoundingBox();
		return B;
	}

	void AddParts(UStaticMeshComponent* Main, const TCHAR* Name)
	{
		if (!Main || !Main->GetOwner()) return;
		const TArray<UStaticMesh*>& All = LoadAll(Name);
		for (int32 i = 1; i < All.Num(); ++i)
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Main->GetOwner());
			C->SetStaticMesh(All[i]);
			if (CBPropIsRotor(All[i]))
			{
				// pivot on the hub (centre of the blade disc), spin around the disc's thin axis
				const FBox RB = All[i]->GetBoundingBox();
				const FVector Hub = RB.GetCenter(), Ext = RB.GetSize();
				USceneComponent* Pivot = NewObject<USceneComponent>(Main->GetOwner());
				Pivot->SetMobility(EComponentMobility::Movable);
				Pivot->SetupAttachment(Main);
				Pivot->SetRelativeLocation(Hub);
				Pivot->RegisterComponent();
				C->SetMobility(EComponentMobility::Movable);
				C->SetupAttachment(Pivot);
				C->SetRelativeLocation(-Hub);
				const bool bTail = All[i]->GetName().Contains(TEXT("tail"), ESearchCase::IgnoreCase);
				const float Deg = bTail ? 1500.f : 660.f; // deg/s, slow enough not to strobe backwards at 30-60 fps
				FRotator Rate(0.f, Deg, 0.f);                     // thin along Z: main rotor (yaw)
				if (Ext.X <= Ext.Y && Ext.X <= Ext.Z) Rate = FRotator(0.f, 0.f, Deg); // thin along X: roll
				else if (Ext.Y <= Ext.X && Ext.Y <= Ext.Z) Rate = FRotator(Deg, 0.f, 0.f); // thin along Y: pitch
				URotatingMovementComponent* Spin = NewObject<URotatingMovementComponent>(Main->GetOwner());
				Spin->RotationRate = Rate;
				Spin->bRotationInLocalSpace = true;
				Spin->SetUpdatedComponent(Pivot);
				Spin->bAutoActivate = true;
				Spin->RegisterComponent();
				Spin->Activate(true);
				Spin->SetComponentTickEnabled(true);
			}
			else if (CBPropIsWheel(All[i]))
			{
				// A22.1: pivot on the wheel centre; the vehicle rolls it by distance travelled (CBProps::RollWheels).
				// Tags: "cb_wheel", radius in mesh units, axle axis (thinnest side).
				const FBox WB = All[i]->GetBoundingBox();
				const FVector Hub = WB.GetCenter(), Ext = WB.GetSize();
				int32 Axle = 0;
				if (Ext.Y < Ext.X && Ext.Y <= Ext.Z) Axle = 1;
				else if (Ext.Z < Ext.X && Ext.Z < Ext.Y) Axle = 2;
				const float Radius = 0.5f * FMath::Max3(Axle == 0 ? 0.f : Ext.X, Axle == 1 ? 0.f : Ext.Y, Axle == 2 ? 0.f : Ext.Z);
				USceneComponent* Pivot = NewObject<USceneComponent>(Main->GetOwner());
				Pivot->SetMobility(EComponentMobility::Movable);
				Pivot->SetupAttachment(Main);
				Pivot->SetRelativeLocation(Hub);
				Pivot->ComponentTags.Add(TEXT("cb_wheel"));
				Pivot->ComponentTags.Add(FName(*FString::Printf(TEXT("cbwr_%d"), FMath::RoundToInt(Radius * 10.f))));
				Pivot->ComponentTags.Add(FName(*FString::Printf(TEXT("cbwa_%d"), Axle)));
				Pivot->RegisterComponent();
				C->SetMobility(EComponentMobility::Movable);
				C->SetupAttachment(Pivot);
				C->SetRelativeLocation(-Hub);
			}
			else C->SetupAttachment(Main);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCastShadow(Main->CastShadow);
			C->LightingChannels = Main->LightingChannels;
			C->RegisterComponent();
		}
	}

	float NoseYaw(const TCHAR* Name)
	{
		static const TCHAR* NoseY[] = { TEXT("sf_apache"), TEXT("sf_huey"), TEXT("sf_f16"), TEXT("sf_mrap"), TEXT("sf_technical"), TEXT("sf_minibus"),
			TEXT("sf_ambulance"), TEXT("sf_firetruck"), TEXT("sf_harvester"), TEXT("sf_bucket_truck") };
		for (const TCHAR* N : NoseY) if (FCString::Stricmp(N, Name) == 0) return -90.f;
		return 0.f;
	}

	UStaticMesh* Load(const TCHAR* Name)
	{
		static TMap<FString, TWeakObjectPtr<UStaticMesh>> Cache;
		if (TWeakObjectPtr<UStaticMesh>* C = Cache.Find(Name); C && C->IsValid()) return C->Get();
		UStaticMesh* Found = nullptr;
		IAssetRegistry& AR = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		TArray<FAssetData> Assets;
		AR.GetAssetsByPath(FName(*FString::Printf(TEXT("/Game/CB/Env/Props/%s"), Name)), Assets, true);
		// multi-mesh glTFs import as several statics: take the biggest one
		float Best = -1.f;
		for (const FAssetData& D : Assets)
		{
			if (UStaticMesh* M = Cast<UStaticMesh>(D.GetAsset()); M && !CBPropIsSpinner(M))
			{
				const float S = M->GetBoundingBox().GetSize().Size();
				if (S > Best) { Best = S; Found = M; }
			}
		}
		if (Found) Found->AddToRoot();
		else UE_LOG(LogTemp, Warning, TEXT("COOMBIE: prop %s not imported (run SourceArt/cb_build_world.py)"), Name);
		if (Found) Cache.Add(Name, Found);
		return Found;
	}
}

ACBPropActor::ACBPropActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetMobility(EComponentMobility::Movable);
}

ACBPropActor* ACBPropActor::Place(UWorld* World, const TCHAR* Name, const FVector& Loc, float Yaw, float SizeCm, float Life, bool bBlock)
{
	if (!World) return nullptr;
	UStaticMesh* M = CBProps::Load(Name);
	if (!M) return nullptr;
	// negative size: airborne prop (no ground snap, centred on Loc)
	const bool bAir = SizeCm < 0.f;
	SizeCm = FMath::Abs(SizeCm);
	FVector Ground = Loc;
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CBPropGround), false);
	if (!bAir && World->LineTraceSingleByChannel(Hit, Loc + FVector(0.f, 0.f, 150.f), Loc - FVector(0.f, 0.f, 600.f), ECC_WorldStatic, Q)) Ground = Hit.ImpactPoint;

	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACBPropActor* A = World->SpawnActor<ACBPropActor>(ACBPropActor::StaticClass(), FTransform(FRotator(0.f, Yaw, 0.f), Ground), P);
	if (!A) return nullptr;
	const FBox B = CBProps::Bounds(Name).IsValid ? CBProps::Bounds(Name) : M->GetBoundingBox();
	const float S = SizeCm / FMath::Max(1.f, B.GetSize().GetMax());
	A->Mesh->SetStaticMesh(CBProps::LoadAll(Name).Num() > 0 ? CBProps::LoadAll(Name)[0] : M);
	CBProps::AddParts(A->Mesh, Name);
	A->Mesh->SetWorldScale3D(FVector(S));
	A->SetActorLocation(bAir ? Ground - B.GetCenter() * S : Ground - FVector(0.f, 0.f, B.Min.Z * S));
	if (bBlock)
	{
		A->Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		A->Mesh->SetCanEverAffectNavigation(false);
	}
	if (Life > 0.f) A->SetLifeSpan(Life);
	return A;
}

void ACBPropActor::AddSpot(const FVector& LocalPos, const FRotator& LocalRot, float Candelas, float OuterAngle, float Radius, const FLinearColor& Color)
{
	Spot = NewObject<USpotLightComponent>(this);
	Spot->SetupAttachment(Mesh);
	Spot->SetAbsolute(false, false, true);
	Spot->RegisterComponent();
	// LocalPos / LocalRot: offsets from the actor in world axes
	Spot->SetWorldLocation(GetActorLocation() + LocalPos);
	Spot->SetWorldRotation(GetActorRotation() + LocalRot);
	Spot->SetIntensityUnits(ELightUnits::Candelas);
	Spot->SetIntensity(Candelas * CBData::LightGain(GetWorld()));
	Spot->SetOuterConeAngle(OuterAngle);
	Spot->SetInnerConeAngle(OuterAngle * 0.6f);
	Spot->SetAttenuationRadius(Radius);
	Spot->SetLightColor(Color);
	Spot->SetCastShadows(false);
	Spot->SetVolumetricScatteringIntensity(2.f);
}

void ACBPropActor::AddGlow(const FVector& LocalPos, float Candelas, float Radius, const FLinearColor& Color)
{
	Glow = NewObject<UPointLightComponent>(this);
	Glow->SetupAttachment(Mesh);
	Glow->RegisterComponent();
	Glow->SetWorldLocation(GetActorLocation() + GetActorRotation().RotateVector(LocalPos));
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(Candelas * CBData::LightGain(GetWorld()));
	Glow->SetAttenuationRadius(Radius);
	Glow->SetLightColor(Color);
	Glow->SetCastShadows(false);
}

void ACBPropActor::FlyTo(const FVector& From, const FVector& To, float Duration, float Bank)
{
	FlyA = From; FlyB = To; FlyDur = FMath::Max(0.05f, Duration); FlyT = 0.f; FlyBank = Bank;
	SetActorLocationAndRotation(From, FRotator(0.f, (To - From).Rotation().Yaw + FlyYawOffset, 0.f));
	SetActorTickEnabled(true);
}

void ACBPropActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (FlyT < 0.f) return;
	FlyT += DeltaSeconds / FlyDur;
	const float A = FMath::Clamp(FlyT, 0.f, 1.f);
	const FVector Dir = (FlyB - FlyA).GetSafeNormal();
	// pitch / bank about the flight path, then turn the model so its nose leads
	const FQuat Q = FRotator(Dir.Rotation().Pitch, Dir.Rotation().Yaw, FlyBank * FMath::Sin(A * PI)).Quaternion() * FRotator(0.f, FlyYawOffset, 0.f).Quaternion();
	SetActorLocationAndRotation(FMath::Lerp(FlyA, FlyB, A), Q);
	if (FlyT >= 1.f) { FlyT = -1.f; SetActorTickEnabled(false); }
}

FVector ACBPropActor::Top() const
{
	FVector O, E;
	GetActorBounds(false, O, E);
	return O + FVector(0.f, 0.f, E.Z);
}
