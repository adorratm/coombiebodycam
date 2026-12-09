// COOMBIE BODYCAM - player controller: the web lobby (hero list, 3D operator stage, step panel: region, mode,
// camo, armory, skills, ready), pause menu, level-up cards and end-of-run screen. Slate only, no editor assets.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "CBPlayerController.generated.h"

class SWidget;
class UCBProfile;
class ACBGameMode;
class ACBLobbyStage;
class UTexture2D;
struct FCBUiPool;

UENUM()
enum class ECBMenu : uint8 { None, Main, Pause, LevelUp, End };

UCLASS()
class COOMBIEBODYCAM_API ACBPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	void ShowMainMenu();
	void TogglePauseMenu();
	void ShowLevelUp();
	void ShowEndScreen();
	void CloseMenu();
	bool IsMenuOpen() const { return Menu != ECBMenu::None; }
	UCBProfile* GetProfile() const { return Profile; }

	struct FCostume { const TCHAR* Id; const TCHAR* Name; uint32 Primary; uint32 Secondary; int32 Cost; };
	static const TArray<FCostume>& Costumes();
	/** applies the profile's costume for the pawn's operator */
	static void ApplyCostume(class ACBCharacter* C, const UCBProfile* P);

private:
	void Rebuild();
	void SetUiMode(bool bUi, bool bPauseGame);
	TSharedRef<SWidget> BuildMain();
	TSharedRef<SWidget> BuildPause();
	TSharedRef<SWidget> BuildLevelUp();
	TSharedRef<SWidget> BuildEnd();

	TSharedRef<SWidget> BuildHeroList();
	TSharedRef<SWidget> BuildStageInfo();
	TSharedRef<SWidget> BuildStep();
	/** graphics preset buttons (Performans .. Sinematik) + hint line */
	TSharedRef<SWidget> BuildGraphics();
	TSharedRef<SWidget> StepMap();
	TSharedRef<SWidget> StepMode();
	TSharedRef<SWidget> StepCamo();
	TSharedRef<SWidget> StepArmory();
	TSharedRef<SWidget> StepSkills();
	TSharedRef<SWidget> StepReady();

	ACBGameMode* GM() const;
	void ApplyProfileToPawn();
	void RefreshStage();
	void Changed();
	const struct FSlateBrush* MapThumb(const FString& MapId);

	ECBMenu Menu = ECBMenu::None;
	int32 Step = 0;
	int32 WeaponSlot = 0;
	FString SelectedWeapon;
	FString Toast;
	TSharedPtr<SWidget> Root;
	TSharedPtr<FCBUiPool> Pool;
	TSharedPtr<FCBUiPool> PrevPool;
	UPROPERTY() TObjectPtr<UCBProfile> Profile;
	UPROPERTY() TObjectPtr<ACBLobbyStage> Stage;
	UPROPERTY() TMap<FString, TObjectPtr<UTexture2D>> Thumbs;
};
