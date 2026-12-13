#include "CBAudio.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

void UCBAudio::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Attenuation = NewObject<USoundAttenuation>(this, TEXT("CBAttenuation"));
	FSoundAttenuationSettings& S = Attenuation->Attenuation;
	S.bAttenuate = true;
	S.bSpatialize = true;
	S.AttenuationShape = EAttenuationShape::Sphere;
	S.AttenuationShapeExtents = FVector(300.f, 0.f, 0.f);
	S.FalloffDistance = 4500.f;
	S.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
	// A22.7: wall occlusion — muffled + quieter behind cover
	S.bEnableOcclusion = true;
	S.bUseComplexCollisionForOcclusion = true;
	S.OcclusionTraceChannel = ECC_Visibility;
	S.OcclusionLowPassFilterFrequency = 900.f;
	S.OcclusionVolumeAttenuation = 0.45f;
	S.OcclusionInterpolationTime = 0.2f;
	S.bAttenuateWithLPF = true;
	S.LPFRadiusMin = 1200.f;
	S.LPFRadiusMax = 4500.f;
}

UCBAudio* UCBAudio::From(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UCBAudio>() : nullptr;
}

USoundBase* UCBAudio::Get(const FString& Name)
{
	if (TObjectPtr<USoundBase>* Found = Cache.Find(Name)) return Found->Get();
	if (Missing.Contains(Name)) return nullptr;
	const FString Leaf = FPaths::GetCleanFilename(Name);
	const FString Path = FString::Printf(TEXT("/Game/CB/Audio/%s.%s"), *Name, *Leaf);
	USoundBase* S = LoadObject<USoundBase>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (S) Cache.Add(Name, S);
	else Missing.Add(Name);
	return S;
}

static void CBAudioCollectVariants(UCBAudio* A, const FString& Name, int32 MaxVariants, TArray<FString, TInlineAllocator<8>>& Options)
{
	if (!A) return;
	if (A->Get(Name)) Options.Add(Name);
	for (int32 i = 2; i <= MaxVariants; ++i)
	{
		const FString N = FString::Printf(TEXT("%s%d"), *Name, i);
		if (A->Get(N)) Options.Add(N);
	}
}

FString UCBAudio::Variant(const UObject* WorldContext, const FString& Name, int32 MaxVariants)
{
	UCBAudio* A = From(WorldContext);
	TArray<FString, TInlineAllocator<8>> Options;
	CBAudioCollectVariants(A, Name, MaxVariants, Options);
	return Options.Num() > 0 ? Options[FMath::RandRange(0, Options.Num() - 1)] : Name;
}

FString UCBAudio::VariantSeeded(const UObject* WorldContext, const FString& Name, int32 MaxVariants, int32 Seed)
{
	UCBAudio* A = From(WorldContext);
	TArray<FString, TInlineAllocator<8>> Options;
	CBAudioCollectVariants(A, Name, MaxVariants, Options);
	if (Options.Num() == 0) return Name;
	const uint32 H = static_cast<uint32>(Seed) * 2654435761u;
	return Options[static_cast<int32>(H % static_cast<uint32>(Options.Num()))];
}

FString UCBAudio::SelectCasingSound(const UObject* WorldContext, const FString& BaseName, FName SurfaceType)
{
	UCBAudio* A = From(WorldContext);
	if (!A) return FString::Printf(TEXT("weapons/%s"), *BaseName);

	// Map physical material names to surface type suffixes
	FString Suffix;
	if (SurfaceType == NAME_None)
	{
		Suffix = TEXT("");
	}
	else
	{
		const FString Surf = SurfaceType.ToString();
		// Common physical material naming patterns
		if (Surf.Contains(TEXT("Concrete")) || Surf.Contains(TEXT("Stone")) || Surf.Contains(TEXT("Brick")) || Surf.Contains(TEXT("Asphalt")) || Surf.Contains(TEXT("Cement")))
		{
			Suffix = TEXT("_Concrete");
		}
		else if (Surf.Contains(TEXT("Dirt")) || Surf.Contains(TEXT("Ground")) || Surf.Contains(TEXT("Soil")) || Surf.Contains(TEXT("Sand")) || Surf.Contains(TEXT("Gravel")) || Surf.Contains(TEXT("Grass")))
		{
			Suffix = TEXT("_Dirt");
		}
		else if (Surf.Contains(TEXT("Metal")) || Surf.Contains(TEXT("Steel")) || Surf.Contains(TEXT("Iron")) || Surf.Contains(TEXT("SheetMetal")))
		{
			Suffix = TEXT("_Metal");
		}
		else if (Surf.Contains(TEXT("Water")) || Surf.Contains(TEXT("Liquid")) || Surf.Contains(TEXT("Puddle")))
		{
			Suffix = TEXT("_Water");
		}
		else if (Surf.Contains(TEXT("Wood")) || Surf.Contains(TEXT("Timber")) || Surf.Contains(TEXT("Floor")) || Surf.Contains(TEXT("Parquet")))
		{
			Suffix = TEXT("_Wood");
		}
		else if (Surf.Contains(TEXT("Glass")) || Surf.Contains(TEXT("Window")))
		{
			Suffix = TEXT("_Glass");
		}
		else
		{
			Suffix = TEXT("");
		}
	}

	// Try surface-specific variants first (e.g., "casing_Concrete", "casing2_Concrete", etc.)
	const FString Base = FString::Printf(TEXT("weapons/%s%s"), *BaseName, *Suffix);
	TArray<FString, TInlineAllocator<8>> Options;
	CBAudioCollectVariants(A, Base, 4, Options);
	if (Options.Num() > 0)
	{
		return Options[FMath::RandRange(0, Options.Num() - 1)];
	}

	// Fallback to generic variants
	const FString GenericBase = FString::Printf(TEXT("weapons/%s"), *BaseName);
	CBAudioCollectVariants(A, GenericBase, 4, Options);
	if (Options.Num() > 0)
	{
		return Options[FMath::RandRange(0, Options.Num() - 1)];
	}

	// Ultimate fallback
	return GenericBase;
}

FString UCBAudio::SelectFootstepSound(const UObject* WorldContext, FName SurfaceType)
{
	UCBAudio* A = From(WorldContext);
	if (!A) return TEXT("player/footstep");

	// Map physical material names to surface type suffixes
	FString Suffix;
	if (SurfaceType == NAME_None)
	{
		Suffix = TEXT("");
	}
	else
	{
		const FString Surf = SurfaceType.ToString();
		// Common physical material naming patterns
		if (Surf.Contains(TEXT("Concrete")) || Surf.Contains(TEXT("Stone")) || Surf.Contains(TEXT("Brick")) || Surf.Contains(TEXT("Asphalt")) || Surf.Contains(TEXT("Cement")))
		{
			Suffix = TEXT("_Concrete");
		}
		else if (Surf.Contains(TEXT("Dirt")) || Surf.Contains(TEXT("Ground")) || Surf.Contains(TEXT("Soil")) || Surf.Contains(TEXT("Sand")) || Surf.Contains(TEXT("Gravel")) || Surf.Contains(TEXT("Grass")))
		{
			Suffix = TEXT("_Dirt");
		}
		else if (Surf.Contains(TEXT("Metal")) || Surf.Contains(TEXT("Steel")) || Surf.Contains(TEXT("Iron")) || Surf.Contains(TEXT("SheetMetal")) || Surf.Contains(TEXT("Grate")))
		{
			Suffix = TEXT("_Metal");
		}
		else if (Surf.Contains(TEXT("Water")) || Surf.Contains(TEXT("Liquid")) || Surf.Contains(TEXT("Puddle")) || Surf.Contains(TEXT("Mud")) || Surf.Contains(TEXT("Wet")))
		{
			Suffix = TEXT("_Water");
		}
		else if (Surf.Contains(TEXT("Wood")) || Surf.Contains(TEXT("Timber")) || Surf.Contains(TEXT("Floor")) || Surf.Contains(TEXT("Plank")) || Surf.Contains(TEXT("Parquet")))
		{
			Suffix = TEXT("_Wood");
		}
		else if (Surf.Contains(TEXT("Glass")) || Surf.Contains(TEXT("Window")))
		{
			Suffix = TEXT("_Glass");
		}
		else
		{
			Suffix = TEXT("");
		}
	}

	// Try surface-specific variants first (e.g., "player/footstep_Concrete", "player/footstep2_Concrete", etc.)
	const FString Base = FString::Printf(TEXT("player/footstep%s"), *Suffix);
	TArray<FString, TInlineAllocator<8>> Options;
	CBAudioCollectVariants(A, Base, 4, Options);
	if (Options.Num() > 0)
	{
		return Options[FMath::RandRange(0, Options.Num() - 1)];
	}

	// Fallback to generic footstep variants
	const FString GenericBase = TEXT("player/footstep");
	CBAudioCollectVariants(A, GenericBase, 4, Options);
	if (Options.Num() > 0)
	{
		return Options[FMath::RandRange(0, Options.Num() - 1)];
	}

	// Ultimate fallback
	return GenericBase;
}

void UCBAudio::Play(const UObject* WorldContext, const FString& Name, const FVector& Location, float Volume, float Pitch)
{
	UCBAudio* A = From(WorldContext);
	if (!A) return;
	if (USoundBase* S = A->Get(Name))
	{
		UGameplayStatics::PlaySoundAtLocation(WorldContext, S, Location, FRotator::ZeroRotator, Volume, Pitch * FMath::FRandRange(0.94f, 1.06f), 0.f, A->Attenuation);
	}
}

void UCBAudio::Play2D(const UObject* WorldContext, const FString& Name, float Volume, float Pitch)
{
	UCBAudio* A = From(WorldContext);
	if (!A) return;
	if (USoundBase* S = A->Get(Name))
	{
		UGameplayStatics::PlaySound2D(WorldContext, S, Volume, Pitch * FMath::FRandRange(0.97f, 1.03f));
	}
}
