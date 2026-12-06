// COOMBIE BODYCAM - body camera overlay HUD
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "CBHUD.generated.h"

UCLASS()
class COOMBIEBODYCAM_API ACBHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

	UPROPERTY(EditAnywhere, Category = "COOMBIE|HUD") bool bShowCenterDot = true;
	UPROPERTY(EditAnywhere, Category = "COOMBIE|HUD") bool bShowAmmo = true;
	UPROPERTY(EditAnywhere, Category = "COOMBIE|HUD") FString UnitId = TEXT("X7203");

private:
	void DrawShadowed(const FString& Text, float X, float Y, const FLinearColor& Color, UFont* Font, float Scale);
	void DrawRightAligned(const FString& Text, float RightX, float Y, const FLinearColor& Color, UFont* Font, float Scale);
	void DrawMarkers(class ACBCharacter* Player, class ACBGameMode* GM, float UI);
	void DrawCentered(const FString& Text, float CenterX, float Y, const FLinearColor& Color, UFont* Font, float Scale);
};
