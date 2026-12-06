#include "CBProfile.h"

#include "Kismet/GameplayStatics.h"

static const TCHAR* GSlot = TEXT("CoombieProfile");

UCBProfile* UCBProfile::Load()
{
	if (UGameplayStatics::DoesSaveGameExist(GSlot, 0))
	{
		if (UCBProfile* P = Cast<UCBProfile>(UGameplayStatics::LoadGameFromSlot(GSlot, 0)))
		{
			return P;
		}
	}
	return Cast<UCBProfile>(UGameplayStatics::CreateSaveGameObject(UCBProfile::StaticClass()));
}

void UCBProfile::Save()
{
	UGameplayStatics::SaveGameToSlot(this, GSlot, 0);
}

FString UCBProfile::GetPrimary(const FString& Op) const
{
	if (const FString* V = Primary.Find(Op)) return *V;
	return CBData::GetOperator(CBData::OperatorFromId(Op)).DefaultWeapon;
}

int32 UCBProfile::GetAbilityLevel(const FString& Op, int32 Slot) const
{
	const FString Key = FString::Printf(TEXT("%s.%d"), *Op, FMath::Min(Slot, 2));
	if (const int32* L = AbilityLevels.Find(Key)) return FMath::Clamp(*L, 1, 5);
	return 1;
}

bool UCBProfile::OwnsWeapon(const FString& Variant) const
{
	const FCBWeaponStats W = CBData::GetWeaponByVariant(Variant);
	return W.Cost <= 0 || Owned.Contains(Variant);
}
