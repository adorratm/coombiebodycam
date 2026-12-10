#include "CBPropActor.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Modules/ModuleManager.h"

namespace CBProps
{
	const TArray<UStaticMesh*>& LoadAll(const TCHAR* Name)
	{
		static TMap<FString, TArray<UStaticMesh*>> Cache;
		if (const TArray<UStaticMesh*>* C = Cache.Find(Name)) return *C;
		TArray<UStaticMesh*> All;
		IAssetRegistry& AR = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		TArray<FAssetData> Assets;
		AR.GetAssetsByPath(FName(*FString::Printf(TEXT("/Game/CB/Env/Props/%s"), Name)), Assets, true);
		for (const FAssetData& D : Assets)
			if (UStaticMesh* M = Cast<UStaticMesh>(D.GetAsset())) { M->AddToRoot(); All.Add(M); }
		All.Sort([](const UStaticMesh& A, const UStaticMesh& B) { return A.GetBoundingBox().GetSize().Size() > B.GetBoundingBox().GetSize().Size(); });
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
			C->SetupAttachment(Main);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCastShadow(Main->CastShadow);
			C->LightingChannels = Main->LightingChannels;
			C->RegisterComponent();
		}
	}

	UStaticMesh* Load(const TCHAR* Name)
	{
		static TMap<FString, UStaticMesh*> Cache;
		if (UStaticMesh** C = Cache.Find(Name)) return *C;
		UStaticMesh* Found = nullptr;
		IAssetRegistry& AR = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		TArray<FAssetData> Assets;
		AR.GetAssetsByPath(FName(*FString::Printf(TEXT("/Game/CB/Env/Props/%s"), Name)), Assets, true);
		// multi-mesh glTFs import as several statics: take the biggest one
		float Best = -1.f;
		for (const FAssetData& D : Assets)
		{
			if (UStaticMesh* M = Cast<UStaticMesh>(D.GetAsset()))
			{
				const float S = M->GetBoundingBox().GetSize().Size();
				if (S > Best) { Best = S; Found = M; }
			}
		}
		if (Found) Found->AddToRoot();
		else UE_LOG(LogTemp, Warning, TEXT("COOMBIE: prop %s not imported (run SourceArt/cb_build_world.py)"), Name);
		Cache.Add(Name, Found);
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
	Spot->SetIntensity(Candelas);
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
	Glow->SetIntensity(Candelas);
	Glow->SetAttenuationRadius(Radius);
	Glow->SetLightColor(Color);
	Glow->SetCastShadows(false);
}

void ACBPropActor::FlyTo(const FVector& From, const FVector& To, float Duration, float Bank)
{
	FlyA = From; FlyB = To; FlyDur = FMath::Max(0.05f, Duration); FlyT = 0.f; FlyBank = Bank;
	SetActorLocationAndRotation(From, FRotator(0.f, (To - From).Rotation().Yaw, 0.f));
	SetActorTickEnabled(true);
}

void ACBPropActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (FlyT < 0.f) return;
	FlyT += DeltaSeconds / FlyDur;
	const float A = FMath::Clamp(FlyT, 0.f, 1.f);
	const FVector Dir = (FlyB - FlyA).GetSafeNormal();
	SetActorLocationAndRotation(FMath::Lerp(FlyA, FlyB, A), FRotator(Dir.Rotation().Pitch, Dir.Rotation().Yaw, FlyBank * FMath::Sin(A * PI)));
	if (FlyT >= 1.f) { FlyT = -1.f; SetActorTickEnabled(false); }
}

FVector ACBPropActor::Top() const
{
	FVector O, E;
	GetActorBounds(false, O, E);
	return O + FVector(0.f, 0.f, E.Z);
}
