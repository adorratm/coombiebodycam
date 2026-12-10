// COOMBIE BODYCAM - persistent player profile (lobby choices, credits, unlocks, ability levels)
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "CBTypes.h"
#include "CBProfile.generated.h"

UCLASS()
class COOMBIEBODYCAM_API UCBProfile : public USaveGame
{
	GENERATED_BODY()

public:
	static UCBProfile* Load();
	void Save();

	UPROPERTY() FString OperatorId = TEXT("reis");
	UPROPERTY() FString MapId = TEXT("city");
	UPROPERTY() FString ModeId = TEXT("survival");
	UPROPERTY() int32 Difficulty = 1;
	UPROPERTY() int32 Credits = 500;
	/** per operator: "<op>" -> primary variant */
	UPROPERTY() TMap<FString, FString> Primary;
	UPROPERTY() FString Secondary = TEXT("pistol");
	UPROPERTY() FString Melee = TEXT("knife");
	/** "<op>.<slot>" -> 1..5 */
	UPROPERTY() TMap<FString, int32> AbilityLevels;
	/** weapons / costumes owned (variant ids, "costume:<id>") */
	UPROPERTY() TSet<FString> Owned;
	/** per operator costume id */
	UPROPERTY() TMap<FString, FString> Costume;
	UPROPERTY() float MouseSensitivity = 0.45f;
	/** A22.9 / A17.4: mouse wheel changes weapons without Tab when true */
	UPROPERTY() bool bWheelScrollSwitch = false;
	UPROPERTY() float MasterVolume = 1.f;
	UPROPERTY() int32 BestWave = 0;
	UPROPERTY() int32 TotalKills = 0;

	FString GetPrimary(const FString& Op) const;
	int32 GetAbilityLevel(const FString& Op, int32 Slot) const;
	bool OwnsWeapon(const FString& Variant) const;
};
