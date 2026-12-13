// COOMBIE BODYCAM - sound helper: plays the web game's CC0 SFX by name ("weapons/rifle", "zombie/grunt_idle"...)
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "CBAudio.generated.h"

class USoundBase;
class USoundAttenuation;

UCLASS()
class COOMBIEBODYCAM_API UCBAudio : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** 3D sound at a location. Name = path under /Game/CB/Audio without extension. */
	static void Play(const UObject* WorldContext, const FString& Name, const FVector& Location, float Volume = 1.f, float Pitch = 1.f);
	/** Non-positional (UI, own weapon, own voice). */
	static void Play2D(const UObject* WorldContext, const FString& Name, float Volume = 1.f, float Pitch = 1.f);
	/** Random pick among Name, Name2, Name3 ... that exist. */
	static FString Variant(const UObject* WorldContext, const FString& Name, int32 MaxVariants = 3);
	/** Deterministic pick from the same pool (per-weapon voice / shot index). */
	static FString VariantSeeded(const UObject* WorldContext, const FString& Name, int32 MaxVariants, int32 Seed);
	/** A11.4: pick casing/hull sound variant based on surface physical material. */
	static FString SelectCasingSound(const UObject* WorldContext, const FString& BaseName, FName SurfaceType);
	/** A22.8: pick footstep sound variant based on surface physical material. */
	static FString SelectFootstepSound(const UObject* WorldContext, FName SurfaceType);

	USoundBase* Get(const FString& Name);

private:
	static UCBAudio* From(const UObject* WorldContext);

	UPROPERTY() TMap<FString, TObjectPtr<USoundBase>> Cache;
	UPROPERTY() TSet<FString> Missing;
	UPROPERTY() TObjectPtr<USoundAttenuation> Attenuation;
};
