#include "CBPlayerController.h"
#include "CBGraphics.h"

#include "CBAbilityComponent.h"
#include "CBAbilityData.h"
#include "CBAudio.h"
#include "CBCharacter.h"
#include "CBGameMode.h"
#include "CBLobbyStage.h"
#include "CBProfile.h"
#include "CBTypes.h"

#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerStart.h"
#include "Misc/Paths.h"
#include "Fonts/CompositeFont.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/Layout/SBackgroundBlur.h"
#include "Widgets/Text/STextBlock.h"

// ============================================================================ web lobby look (lobby.ts CSS)

struct FCBUiPool
{
	TArray<TSharedPtr<FSlateBrush>> Brushes;
	TArray<TSharedPtr<FButtonStyle>> Styles;
};

namespace
{
	FCBUiPool* GP = nullptr;

	FLinearColor PCHex(uint32 C, float A = 1.f)
	{
		FLinearColor L(FColor((C >> 16) & 255, (C >> 8) & 255, C & 255));
		L.A = A;
		return L;
	}

	// --text, --dim, --gold, #00ff87, --line, --line-strong, panels
	const FLinearColor CText = PCHex(0xf3f5f7);
	const FLinearColor CDim = PCHex(0x9aa3ad);
	const FLinearColor CGold = PCHex(0xe8b84a);
	const FLinearColor CGreen = PCHex(0x00ff87);
	const FLinearColor CDanger = PCHex(0xff5a5a);
	const FLinearColor CLine = PCHex(0xdce6f0, 0.16f);
	const FLinearColor CLineStrong = PCHex(0xdce6f0, 0.32f);
	const FLinearColor CItem = PCHex(0x0e1216, 0.82f);
	const FLinearColor CBar = PCHex(0x06080a, 0.78f);
	const FLinearColor CSide = PCHex(0x06080a, 0.72f);
	const FLinearColor TierCol[] = { PCHex(0x8a948c), PCHex(0x8a948c), PCHex(0x3b82f6), PCHex(0xa855f7), PCHex(0xe0b040), PCHex(0xe0b040) };

	FSlateFontInfo FontFile(const TCHAR* File, float Px, const TCHAR* Fallback)
	{
		const FString Path = FPaths::ProjectContentDir() / TEXT("Slate/Fonts") / File;
		const int32 Pt = FMath::Max(6, FMath::RoundToInt(Px * 0.75f));
		if (FPaths::FileExists(Path))
		{
			static TMap<FString, TSharedPtr<const FCompositeFont>> Fonts;
			TSharedPtr<const FCompositeFont>& F = Fonts.FindOrAdd(Path);
			if (!F.IsValid()) F = MakeShared<FStandaloneCompositeFont>(NAME_None, Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
			return FSlateFontInfo(F, Pt);
		}
		return FCoreStyle::GetDefaultFontStyle(Fallback, Pt);
	}
	/** --display: Rajdhani 700 */
	FSlateFontInfo Disp(float Px) { return FontFile(TEXT("Rajdhani-Bold.ttf"), Px, TEXT("Bold")); }
	FSlateFontInfo DispSemi(float Px) { return FontFile(TEXT("Rajdhani-SemiBold.ttf"), Px, TEXT("Bold")); }
	/** --font: Barlow */
	FSlateFontInfo Body(float Px) { return FontFile(TEXT("Barlow-Medium.ttf"), Px, TEXT("Regular")); }

	const FSlateBrush* Solid(const FLinearColor& C)
	{
		TSharedPtr<FSlateBrush> B = MakeShared<FSlateColorBrush>(C);
		GP->Brushes.Add(B);
		return B.Get();
	}
	const FSlateBrush* Box(const FLinearColor& Fill, const FLinearColor& Line, float W = 1.f)
	{
		TSharedPtr<FSlateBrush> B = MakeShared<FSlateRoundedBoxBrush>(Fill, 1.f, Line, W);
		GP->Brushes.Add(B);
		return B.Get();
	}
	const FButtonStyle* Style(const FLinearColor& Fill, const FLinearColor& Line, const FLinearColor& HoverLine, float W = 1.f)
	{
		TSharedPtr<FButtonStyle> S = MakeShared<FButtonStyle>();
		S->SetNormal(*Box(Fill, Line, W));
		S->SetHovered(*Box(Fill * FLinearColor(1.25f, 1.25f, 1.25f, 1.f), HoverLine, W));
		S->SetPressed(*Box(Fill * FLinearColor(0.8f, 0.8f, 0.8f, 1.f), HoverLine, W));
		S->SetDisabled(*Box(Fill, Line, W));
		S->SetNormalPadding(FMargin(0.f));
		S->SetPressedPadding(FMargin(0.f));
		GP->Styles.Add(S);
		return S.Get();
	}

	TSharedRef<STextBlock> T(const FString& S, const FSlateFontInfo& F, const FLinearColor& C = CText, bool bWrap = false)
	{
		return SNew(STextBlock).Text(FText::FromString(S)).Font(F).ColorAndOpacity(FSlateColor(C)).AutoWrapText(bWrap);
	}

	void Click() { UCBAudio::Play2D(GWorld, TEXT("weapons/switch"), 0.3f, 1.6f); }

	/** .item / .hero / .mapc card: dark fill, 1px line, green when selected */
	TSharedRef<SWidget> Card(const TSharedRef<SWidget>& Content, bool bOn, TFunction<void()> OnClick, const FLinearColor& Accent = FLinearColor::Transparent, const FMargin& Pad = FMargin(10.f, 9.f), bool bAccentTop = false)
	{
		const FLinearColor Fill = bOn && Accent.A > 0.f ? FLinearColor::LerpUsingHSV(CItem, Accent, 0.14f).CopyWithNewOpacity(0.9f) : (bOn ? PCHex(0x0e1a14, 0.9f) : CItem);
		const FLinearColor Line = bOn ? (Accent.A > 0.f ? Accent : CGreen) : CLine;
		TSharedRef<SWidget> Inner = SNew(SBox).Padding(Pad)[Content];
		if (Accent.A > 0.f)
		{
			if (bAccentTop)
			{
				Inner = SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(3.f)[SNew(SImage).Image(Solid(Accent))]]
					+ SVerticalBox::Slot().AutoHeight()[Inner];
			}
			else
			{
				Inner = SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(3.f)[SNew(SImage).Image(Solid(Accent))]]
					+ SHorizontalBox::Slot().FillWidth(1.f)[Inner];
			}
		}
		return SNew(SButton).ButtonStyle(Style(Fill, Line, bOn ? Line : CLineStrong)).ContentPadding(FMargin(0.f))
			.OnClicked_Lambda([OnClick]() { Click(); if (OnClick) OnClick(); return FReply::Handled(); })[Inner];
	}

	/** .btn / .btn.go */
	TSharedRef<SWidget> Button(const FString& Label, TFunction<void()> OnClick, bool bGo = false, bool bEnabled = true, float Px = 13.f, const FMargin& Pad = FMargin(12.f, 7.f))
	{
		const FLinearColor Fill = bGo ? CGreen : PCHex(0x141b22);
		const FLinearColor Line = bGo ? CGreen : CLineStrong;
		return SNew(SButton).ButtonStyle(Style(Fill, Line, bGo ? FLinearColor::White : CText)).IsEnabled(bEnabled).ContentPadding(Pad).HAlign(HAlign_Center).VAlign(VAlign_Center)
			.OnClicked_Lambda([OnClick]() { Click(); if (OnClick) OnClick(); return FReply::Handled(); })
			[T(Label, Disp(Px), bGo ? PCHex(0x04110a) : (bEnabled ? CText : CDim))];
	}

	TSharedRef<SWidget> H3(const FString& S)
	{
		return SNew(SBox).Padding(FMargin(0.f, 14.f, 0.f, 8.f))[T(CBData::Upper(S), Disp(13.f), CDim)];
	}

	TSharedRef<SWidget> StatBar(const FString& Label, const FString& Value, float Frac, const FLinearColor& Col = CGreen)
	{
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f)[T(Label, Disp(11.f), CDim)]
				+ SHorizontalBox::Slot().AutoWidth()[T(Value, Disp(11.f), CText)]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f, 0.f, 4.f)
			[
				SNew(SBox).HeightOverride(4.f)
				[
					SNew(SOverlay)
					+ SOverlay::Slot()[SNew(SImage).Image(Solid(PCHex(0xffffff, 0.08f)))]
					+ SOverlay::Slot()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(FMath::Clamp(Frac, 0.001f, 1.f))[SNew(SImage).Image(Solid(Col))]
						+ SHorizontalBox::Slot().FillWidth(FMath::Clamp(1.f - Frac, 0.001f, 1.f))[SNew(SSpacer)]
					]
				]
			];
	}

	TSharedRef<SWidget> Pips(int32 Level, int32 Max = 5)
	{
		TSharedRef<SHorizontalBox> H = SNew(SHorizontalBox);
		for (int32 i = 0; i < Max; ++i)
		{
			H->AddSlot().AutoWidth().Padding(0.f, 0.f, 3.f, 0.f)[SNew(SBox).WidthOverride(22.f).HeightOverride(5.f)[SNew(SImage).Image(Solid(i < Level ? CGreen : PCHex(0x222a31)))]];
		}
		return H;
	}

	FString FamilyLabel(const FCBWeaponStats& W)
	{
		if (W.bMelee || W.Archetype == ECBWeaponArchetype::Melee) return TEXT("Yak\u0131n D\u00F6v\u00FC\u015F");
		switch (W.Archetype)
		{
		case ECBWeaponArchetype::Rifle:   return TEXT("T\u00FCfekler");
		case ECBWeaponArchetype::Carbine: return TEXT("T\u00FCfekler");
		case ECBWeaponArchetype::SMG:     return TEXT("Hafif Makineli");
		case ECBWeaponArchetype::Shotgun: return TEXT("Pompal\u0131lar");
		case ECBWeaponArchetype::Sniper:  return TEXT("Keskin Ni\u015Fanc\u0131");
		case ECBWeaponArchetype::LMG:     return TEXT("A\u011F\u0131r Silahlar");
		default:                          return TEXT("Tabancalar");
		}
	}
	const TCHAR* TierName(int32 T) { static const TCHAR* N[] = { TEXT(""), TEXT("Standart"), TEXT("Geli\u015Fmi\u015F"), TEXT("Elit"), TEXT("Efsanevi"), TEXT("Efsanevi") }; return N[FMath::Clamp(T, 0, 5)]; }

	const FLinearColor MapAccent[] = { PCHex(0x60a5fa), PCHex(0x34d399), PCHex(0xf59e0b), PCHex(0x38bdf8), PCHex(0x84cc16), PCHex(0xfbbf24), PCHex(0xf97316), PCHex(0xe2e8f0),
		PCHex(0xfacc15), PCHex(0xa78bfa), PCHex(0xa3e635), PCHex(0xf472b6), PCHex(0x93c5fd), PCHex(0x2dd4bf), PCHex(0x22d3ee), PCHex(0xfb923c), PCHex(0xf87171), PCHex(0xef4444), PCHex(0xc084fc), PCHex(0xff6ad5) };
}

const TArray<ACBPlayerController::FCostume>& ACBPlayerController::Costumes()
{
	static const TArray<FCostume> L = {
		{ TEXT("standard"), TEXT("Standart"), 0x3a4032, 0x23271f, 0 },
		{ TEXT("urban_night"), TEXT("Gece Operasyonu"), 0x2a2e33, 0x1a1d21, 250 },
		{ TEXT("desert"), TEXT("\u00C7\u00F6l Kamuflaj"), 0xc2a16a, 0x8f7046, 250 },
		{ TEXT("woodland"), TEXT("Orman"), 0x55603a, 0x2f3a22, 250 },
		{ TEXT("digital"), TEXT("Dijital Kamuflaj"), 0x6b7356, 0x4a5139, 300 },
		{ TEXT("arctic"), TEXT("Kutup"), 0xe4eaee, 0xb5c0c8, 350 },
		{ TEXT("tiger"), TEXT("Kaplan \u00C7izgisi"), 0x6a7a44, 0x8b8a52, 400 },
		{ TEXT("crimson"), TEXT("K\u0131z\u0131l Birlik"), 0x7a1414, 0x3a0e0e, 450 },
		{ TEXT("navy_digital"), TEXT("Deniz Dijital"), 0x2e3e5a, 0x1c2638, 450 },
		{ TEXT("jandarma"), TEXT("Jandarma"), 0x4a5a62, 0x2e383e, 450 },
		{ TEXT("sand_tiger"), TEXT("Kum Kaplan\u0131"), 0xb89a62, 0x6a5434, 500 },
		{ TEXT("neon_ops"), TEXT("Neon Ops"), 0x101418, 0x1e2a30, 650 },
		{ TEXT("toxic_ops"), TEXT("Zehirli Birlik"), 0x1a2014, 0x2a3a1a, 750 },
		{ TEXT("blood_moon"), TEXT("Kanl\u0131 Ay"), 0x1a0c0c, 0x3a1010, 850 },
		{ TEXT("shadow"), TEXT("G\u00F6lge"), 0x0c0c10, 0x1a1824, 950 },
		{ TEXT("frost_ops"), TEXT("Buz Birli\u011Fi"), 0xd8e4ec, 0x8aa0b0, 950 },
		{ TEXT("gold_elite"), TEXT("Alt\u0131n Elit"), 0xc9a23a, 0x2a2418, 1200 },
	};
	return L;
}

void ACBPlayerController::ApplyCostume(ACBCharacter* C, const UCBProfile* P)
{
	if (!C || !P) return;
	const FString* Id = P->Costume.Find(CBData::OperatorId(C->GetOperator()));
	for (const FCostume& K : Costumes())
	{
		if (Id ? *Id == K.Id : K.Cost == 0)
		{
			C->SetCostume(PCHex(K.Primary), PCHex(K.Secondary));
			return;
		}
	}
}

ACBGameMode* ACBPlayerController::GM() const
{
	return GetWorld() ? GetWorld()->GetAuthGameMode<ACBGameMode>() : nullptr;
}

// ============================================================================ lifecycle

void ACBPlayerController::BeginPlay()
{
	Super::BeginPlay();
	PrimaryActorTick.bTickEvenWhenPaused = true;
	SetTickableWhenPaused(true);
	if (!IsLocalController()) return;
	CBGraphics::Apply(CBGraphics::Current());
	// Share one profile with GameMode \u2014 separate Load() copies made lobby MapId/ModeId edits invisible to StartFromMenu.
	if (ACBGameMode* G = GM())
	{
		if (G->GetProfile()) Profile = G->GetProfile();
		else
		{
			Profile = UCBProfile::Load();
			G->SetProfile(Profile);
		}
		UE_LOG(LogTemp, Log, TEXT("COOMBIE: PC BeginPlay menu=%d"), G->IsMenuLevel() ? 1 : 0);
		if (G->IsMenuLevel()) ShowMainMenu();
		else
		{
			// the lobby switched the viewport to UI capture; it survives the level change, so reset it
			Menu = ECBMenu::None;
			SetInputMode(FInputModeGameOnly());
			bShowMouseCursor = false;
			SetPause(false);
		}
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("COOMBIE: PC BeginPlay \u2014 no GameMode yet"));
		Profile = UCBProfile::Load();
	}
}

void ACBPlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Root.IsValid() && GEngine && GEngine->GameViewport) GEngine->GameViewport->RemoveViewportWidgetContent(Root.ToSharedRef());
	Root.Reset();
	Pool.Reset();
	PrevPool.Reset();
	Super::EndPlay(Reason);
}

void ACBPlayerController::SetUiMode(bool bUi, bool bPauseGame)
{
	if (bUi)
	{
		// Main lobby must be UI-only \u2014 GameAndUI still lets LMB fire the dormant pawn gun through map cards.
		if (Menu == ECBMenu::Main)
		{
			FInputModeUIOnly M;
			M.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			SetInputMode(M);
		}
		else
		{
			FInputModeGameAndUI M;
			M.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			M.SetHideCursorDuringCapture(false);
			SetInputMode(M);
		}
		bShowMouseCursor = true;
		SetPause(bPauseGame);
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
		bShowMouseCursor = false;
		SetPause(false);
	}
}

void ACBPlayerController::CloseMenu()
{
	Menu = ECBMenu::None;
	if (ACBCharacter* C = Cast<ACBCharacter>(GetPawn())) C->SetLobbyDormant(false);
	Rebuild();
	SetUiMode(false, false);
}

void ACBPlayerController::ShowMainMenu()
{
	Menu = ECBMenu::Main;
	if (ACBCharacter* C = Cast<ACBCharacter>(GetPawn()))
	{
		C->SetLobbyDormant(true);
		C->DisableInput(this);
	}
	else if (APawn* P = GetPawn()) P->DisableInput(this);
	{
		// Always respawn so Live Coding / booth mesh changes actually apply (old Stage keeps stale components).
		if (Stage)
		{
			Stage->Destroy();
			Stage = nullptr;
		}
		FRotator Face = GetPawn() ? GetPawn()->GetActorRotation() : FRotator::ZeroRotator;
		for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
		{
			if (It->GetClass()->GetName().Contains(TEXT("PlayerStartPIE"))) continue;
			Face = It->GetActorRotation();
			break;
		}
		Face.Pitch = Face.Roll = 0.f;
		// Isolate the booth far below the city so Lumen/VSM sparkle and street props cannot leak in.
		const FVector Ground(0.f, 0.f, -80000.f);
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Stage = GetWorld()->SpawnActor<ACBLobbyStage>(Ground, FRotator(0.f, Face.Yaw + 180.f, 0.f), SP);
	}
	if (Stage) SetViewTargetWithBlend(Stage, 0.f);
	if (ACBGameMode* G = GM()) G->RefreshRenderBudget(); // hide city + kill VSM/Lumen spam after stage exists
	RefreshStage();
	Rebuild();
	SetUiMode(true, false);
}

void ACBPlayerController::TogglePauseMenu()
{
	ACBGameMode* G = GM();
	if (!G || G->IsMenuLevel() || G->IsRunOver() || Menu == ECBMenu::LevelUp) return;
	if (Menu == ECBMenu::Pause) CloseMenu();
	else
	{
		Menu = ECBMenu::Pause;
		Rebuild();
		SetUiMode(true, true);
	}
}

void ACBPlayerController::ShowLevelUp()
{
	if (Menu == ECBMenu::End) return;
	Menu = ECBMenu::LevelUp;
	Rebuild();
	SetUiMode(true, false); // don't pause game - preserve minigun spin-up, aim state
}

void ACBPlayerController::ShowEndScreen()
{
	Menu = ECBMenu::End;
	Rebuild();
	SetUiMode(true, true);
}

void ACBPlayerController::ApplyProfileToPawn()
{
	if (!Profile) return;
	Profile->Save();
	if (ACBCharacter* C = Cast<ACBCharacter>(GetPawn()))
	{
		const ECBOperator Op = CBData::OperatorFromId(Profile->OperatorId);
		const FString OpId = CBData::OperatorId(Op);
		TArray<FString> L = { Profile->GetPrimary(OpId), Profile->Secondary, Profile->Melee };
		const int32 Lv[3] = { Profile->GetAbilityLevel(OpId, 0), Profile->GetAbilityLevel(OpId, 1), Profile->GetAbilityLevel(OpId, 2) };
		C->MouseSensitivity = Profile->MouseSensitivity;
		C->ApplyLoadout(Op, L, Lv);
		ApplyCostume(C, Profile);
	}
}

void ACBPlayerController::RefreshStage()
{
	if (!Stage || !Profile) return;
	const FCBOperatorDef OD = CBData::GetOperator(CBData::OperatorFromId(Profile->OperatorId));
	const FString* Cid = Profile->Costume.Find(OD.Id);
	FLinearColor A = PCHex(0x3a4032), B = PCHex(0x23271f);
	for (const FCostume& K : Costumes())
	{
		if (Cid && *Cid == K.Id) { A = PCHex(K.Primary); B = PCHex(K.Secondary); }
	}
	Stage->SetOperator(OD.Id, OD.Accent, A, B);
	Stage->SetPreviewWeapon(Profile->GetPrimary(OD.Id));
}

void ACBPlayerController::Changed()
{
	ApplyProfileToPawn();
	RefreshStage();
	Rebuild();
}

const FSlateBrush* ACBPlayerController::MapThumb(const FString& MapId)
{
	TObjectPtr<UTexture2D>& Tex = Thumbs.FindOrAdd(MapId);
	if (!Tex) Tex = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/CB/UI/Maps/%s.%s"), *MapId, *MapId), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Tex) return nullptr;
	TSharedPtr<FSlateBrush> B = MakeShared<FSlateBrush>();
	B->SetResourceObject(Tex);
	B->ImageSize = FVector2D(256.f, 96.f);
	B->DrawAs = ESlateBrushDrawType::Image;
	Pool->Brushes.Add(B);
	return B.Get();
}

void ACBPlayerController::Rebuild()
{
	if (!GEngine || !GEngine->GameViewport) return;
	// keep the previous brushes alive one more build: Slate may still paint the old tree this frame
	PrevPool = Pool;
	Pool = MakeShared<FCBUiPool>();
	GP = Pool.Get();

	TSharedPtr<SWidget> Old = Root;
	Root.Reset();
	if (Menu != ECBMenu::None)
	{
		TSharedRef<SWidget> Content = SNullWidget::NullWidget;
		switch (Menu)
		{
		case ECBMenu::Main:    Content = BuildMain(); break;
		case ECBMenu::Pause:   Content = BuildPause(); break;
		case ECBMenu::LevelUp: Content = BuildLevelUp(); break;
		case ECBMenu::End:     Content = BuildEnd(); break;
		default: break;
		}
		Root = Content;
	}
	if (Old.IsValid()) GEngine->GameViewport->RemoveViewportWidgetContent(Old.ToSharedRef());
	if (Root.IsValid()) GEngine->GameViewport->AddViewportWidgetContent(Root.ToSharedRef(), 50);
	GP = nullptr;
}

// ============================================================================ lobby

namespace
{
	/** Full-screen layer under the lobby panels: drag = turn the operator, wheel = zoom. */
	class SCBTurntable : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SCBTurntable) {}
			SLATE_ARGUMENT(TWeakObjectPtr<ACBLobbyStage>, Stage)
		SLATE_END_ARGS()

		void Construct(const FArguments& A) { Stage = A._Stage; }
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1.f, 1.f); }
		virtual int32 OnPaint(const FPaintArgs&, const FGeometry&, const FSlateRect&, FSlateWindowElementList&, int32 LayerId, const FWidgetStyle&, bool) const override { return LayerId; }
		virtual FReply OnMouseButtonDown(const FGeometry&, const FPointerEvent& E) override
		{
			if (E.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled();
			bDrag = true;
			if (Stage.IsValid()) Stage->MarkUserInput();
			return FReply::Handled().CaptureMouse(SharedThis(this));
		}
		virtual FReply OnMouseButtonUp(const FGeometry&, const FPointerEvent& E) override
		{
			if (!bDrag) return FReply::Unhandled();
			bDrag = false;
			return FReply::Handled().ReleaseMouseCapture();
		}
		virtual FReply OnMouseMove(const FGeometry&, const FPointerEvent& E) override
		{
			if (!bDrag || !Stage.IsValid()) return FReply::Unhandled();
			Stage->DragSpin(E.GetCursorDelta().X);
			return FReply::Handled();
		}
		virtual FReply OnMouseWheel(const FGeometry&, const FPointerEvent& E) override
		{
			if (Stage.IsValid()) Stage->AddZoom(E.GetWheelDelta());
			return FReply::Handled();
		}
		virtual FCursorReply OnCursorQuery(const FGeometry&, const FPointerEvent&) const override
		{
			return FCursorReply::Cursor(bDrag ? EMouseCursor::GrabHandClosed : EMouseCursor::GrabHand);
		}
	private:
		TWeakObjectPtr<ACBLobbyStage> Stage;
		bool bDrag = false;
	};

	/** frosted glass panel: blurred scene behind, dark tint, hairline border */
	TSharedRef<SWidget> GlassPanel(const TSharedRef<SWidget>& Content, float Blur = 10.f)
	{
		return SNew(SBackgroundBlur).BlurStrength(Blur).Padding(0.f)
		[
			SNew(SBorder).BorderImage(Box(PCHex(0x0a0d11, 0.52f), PCHex(0xffffff, 0.10f))).Padding(0.f)[Content]
		];
	}
}

TSharedRef<SWidget> ACBPlayerController::BuildMain()
{
	if (!Profile) Profile = UCBProfile::Load();
	TWeakObjectPtr<ACBPlayerController> Self(this);

	const ECBOperator Op = CBData::OperatorFromId(Profile->OperatorId);
	const FCBOperatorDef OD = CBData::GetOperator(Op);
	FString MapLabel = Profile->MapId;
	for (const FCBMapInfo& M : CBData::Maps()) if (M.Id == Profile->MapId) MapLabel = M.Name;
	const FCBModeDef MD = CBData::GetMode(CBData::ModeFromId(Profile->ModeId));
	const FCBDifficultyDef DD = CBData::GetDifficulty(static_cast<ECBDifficulty>(FMath::Clamp(Profile->Difficulty, 0, 4)));
	FString CostumeName = TEXT("Standart");
	if (const FString* C = Profile->Costume.Find(OD.Id)) for (const FCostume& K : Costumes()) if (*C == K.Id) CostumeName = K.Name;

	// top bar: logo + credits
	TSharedRef<SWidget> Top = SNew(SBorder).BorderImage(Box(FLinearColor::Transparent, FLinearColor::Transparent)).Padding(FMargin(22.f, 0.f)).VAlign(VAlign_Center)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[T(TEXT("COOM"), Disp(28.f), CText)]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[T(TEXT("BIE"), Disp(28.f), CGreen)]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10.f, 0.f)
		[
			SNew(SBorder).BorderImage(Box(FLinearColor::Transparent, CLineStrong)).Padding(FMargin(6.f, 2.f))[T(TEXT("B O D Y C A M"), Disp(11.f), CDim)]
		]
		+ SHorizontalBox::Slot().FillWidth(1.f)[SNew(SSpacer)]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 16.f, 0.f)[T(Toast, Body(13.f), CGold)]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[T(FString::Printf(TEXT("%d KR"), Profile->Credits), Disp(20.f), CGold)]
	];

	// bottom bar: summary + start
	TSharedRef<SWidget> Bottom = SNew(SBorder).BorderImage(Box(FLinearColor::Transparent, FLinearColor::Transparent)).Padding(FMargin(22.f, 0.f)).VAlign(VAlign_Center)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[T(MapLabel, Disp(14.f), CText)]
			+ SHorizontalBox::Slot().AutoWidth()[T(FString::Printf(TEXT("  \u00B7  %s  \u00B7  "), *MD.Name), Body(13.f), CDim)]
			+ SHorizontalBox::Slot().AutoWidth()[T(DD.Name, Disp(14.f), DD.Color)]
			+ SHorizontalBox::Slot().AutoWidth()[T(TEXT("  \u2014  "), Body(13.f), CDim)]
			+ SHorizontalBox::Slot().AutoWidth()[T(OD.Codename, Disp(14.f), CText)]
			+ SHorizontalBox::Slot().AutoWidth()[T(FString::Printf(TEXT("  \u00B7  %s  \u00B7  %s"), *CBData::GetWeaponByVariant(Profile->GetPrimary(OD.Id)).Name, *CostumeName), Body(13.f), CDim)]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			Button(TEXT("G\u00D6REVE BA\u015ELA"), [Self]() { if (Self.IsValid() && Self->GM()) { Self->Profile->Save(); Self->GM()->StartFromMenu(); } }, true, true, 22.f, FMargin(46.f, 14.f))
		]
	];

	// modern layout: the operator fills the screen (drag to turn), roster and loadout float on glass panels
	return SNew(SOverlay)
		+ SOverlay::Slot()[SNew(SCBTurntable).Stage(Stage.Get())]
		+ SOverlay::Slot().VAlign(VAlign_Top)[SNew(SBox).HeightOverride(56.f)[GlassPanel(Top, 6.f)]]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Fill).Padding(FMargin(16.f, 72.f, 0.f, 92.f))
		[
			SNew(SBox).WidthOverride(244.f)[GlassPanel(BuildHeroList())]
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Fill).Padding(FMargin(0.f, 72.f, 16.f, 92.f))
		[
			SNew(SBox).WidthOverride(560.f)[GlassPanel(BuildStep())]
		]
		+ SOverlay::Slot().Padding(FMargin(276.f, 72.f, 592.f, 92.f))
		[
			SNew(SBox).Visibility(EVisibility::HitTestInvisible)[BuildStageInfo()]
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(FMargin(276.f, 0.f, 592.f, 100.f))
		[
			SNew(SBox).Visibility(EVisibility::HitTestInvisible)
			[
				T(TEXT("\u25C0   S\u00DCR\u00DCKLE: D\u00D6ND\u00DCR   \u00B7   TEKERLEK: YAKINLA\u015E   \u25B6"), Disp(11.f), PCHex(0xffffff, 0.35f))
			]
		]
		+ SOverlay::Slot().VAlign(VAlign_Bottom)[SNew(SBox).HeightOverride(76.f)[GlassPanel(Bottom, 6.f)]];
}

TSharedRef<SWidget> ACBPlayerController::BuildHeroList()
{
	TWeakObjectPtr<ACBPlayerController> Self(this);
	const ECBOperator Cur = CBData::OperatorFromId(Profile->OperatorId);
	TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	for (int32 i = 0; i < static_cast<int32>(ECBOperator::Count); ++i)
	{
		const FCBOperatorDef D = CBData::GetOperator(static_cast<ECBOperator>(i));
		const FString Id = D.Id;
		TSharedRef<SWidget> Row = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(38.f).HeightOverride(38.f)
				[
					SNew(SBorder).BorderImage(Box(D.Accent.CopyWithNewOpacity(0.12f), CLineStrong)).HAlign(HAlign_Center).VAlign(VAlign_Center)[T(D.Icon, Disp(14.f), D.Accent)]
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(10.f, 0.f, 0.f, 0.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[T(D.Codename, Disp(16.f), CText)]
				+ SVerticalBox::Slot().AutoHeight()[T(FString::Printf(TEXT("%s \u00B7 %s"), *D.Role, *D.Special), Body(12.f), CDim)]
			];
		V->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
		[
			Card(Row, i == static_cast<int32>(Cur), [Self, Id]() { if (Self.IsValid()) { Self->Profile->OperatorId = Id; Self->SelectedWeapon.Reset(); Self->Toast.Reset(); Self->Changed(); } }, FLinearColor::Transparent, FMargin(10.f, 8.f))
		];
	}
	return SNew(SBorder).BorderImage(Box(FLinearColor::Transparent, FLinearColor::Transparent)).Padding(12.f)[SNew(SScrollBox) + SScrollBox::Slot()[V]];
}

TSharedRef<SWidget> ACBPlayerController::BuildStageInfo()
{
	const ECBOperator Op = CBData::OperatorFromId(Profile->OperatorId);
	const FCBOperatorDef OD = CBData::GetOperator(Op);
	TSharedRef<SVerticalBox> Abil = SNew(SVerticalBox);
	static const TCHAR* Keys[] = { TEXT("1"), TEXT("2"), TEXT("3"), TEXT("H") };
	for (int32 s = 0; s < 4; ++s)
	{
		const FCBAbilityDef A = CBAbilities::Get(Op, s);
		Abil->AddSlot().AutoHeight().Padding(0.f, 2.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(26.f)[T(Keys[s], Disp(13.f), A.Color)]]
			+ SHorizontalBox::Slot().AutoWidth()[T(A.Name, Disp(14.f), CText)]
		];
	}
	return SNew(SOverlay)
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(FMargin(24.f, 18.f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[T(OD.Codename, Disp(44.f), CText)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)[T(FString::Printf(TEXT("%s  \u00B7  %s  \u00B7  %s"), *OD.DisplayName, *OD.Role, *OD.Special), Body(14.f), CDim)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 0.f)[T(FString(TEXT("Pasif: ")) + OD.Passive, Body(13.f), OD.Accent)]
		]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(FMargin(24.f, 18.f))
		[
			SNew(SBox).WidthOverride(260.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[StatBar(TEXT("CAN"), FString::FromInt(FMath::RoundToInt(OD.Health)), OD.Health / 160.f)]
				+ SVerticalBox::Slot().AutoHeight()[StatBar(TEXT("ZIRH"), FString::FromInt(FMath::RoundToInt(OD.Armor)), OD.Armor / 100.f, PCHex(0x60a5fa))]
				+ SVerticalBox::Slot().AutoHeight()[StatBar(TEXT("HIZ"), FString::Printf(TEXT("%.1f m/sn"), OD.WalkSpeed / 100.f), OD.WalkSpeed / 450.f, CGold)]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)[Abil]
			]
		];
}

TSharedRef<SWidget> ACBPlayerController::BuildStep()
{
	TWeakObjectPtr<ACBPlayerController> Self(this);
	struct FStepDef { const TCHAR* Group; const TCHAR* Title; const TCHAR* Hint; };
	static const FStepDef Steps[] = {
		{ TEXT("G\u00D6REV"), TEXT("B\u00D6LGE"), TEXT("Operasyonun ge\u00E7ece\u011Fi haritay\u0131 se\u00E7.") },
		{ TEXT("G\u00D6REV"), TEXT("MOD"), TEXT("G\u00F6rev tipini ve zorlu\u011Fu belirle \u2014 zorluk \u00F6d\u00FCl\u00FC art\u0131r\u0131r.") },
		{ TEXT("DOLAP"), TEXT("KAMUFLAJ"), TEXT("B\u00F6lgeye uygun kamuflaj\u0131 giy.") },
		{ TEXT("S\u0130LAHLAR"), TEXT("CEPHANEL\u0130K"), TEXT("Slot se\u00E7, silaha t\u0131kla, alttaki d\u00FC\u011Fmeyle tak.") },
		{ TEXT("YETENEK"), TEXT("YETENEKLER"), TEXT("1 / 2 / 3 yeteneklerini kal\u0131c\u0131 olarak geli\u015Ftir.") },
		{ TEXT("HAZIR"), TEXT("HAZIR"), TEXT("Son kontrol \u2014 her \u015Fey tamamsa ba\u015Fla.") },
	};
	TSharedRef<SHorizontalBox> Tabs = SNew(SHorizontalBox);
	for (int32 i = 0; i < 6; ++i)
	{
		const bool bOn = Step == i;
		Tabs->AddSlot().FillWidth(1.f)
		[
			SNew(SButton).ButtonStyle(Style(FLinearColor::Transparent, FLinearColor::Transparent, FLinearColor::Transparent, 0.f)).ContentPadding(FMargin(0.f))
			.OnClicked_Lambda([Self, i]() { Click(); if (Self.IsValid()) { Self->Step = i; Self->Rebuild(); } return FReply::Handled(); })
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 8.f, 0.f, 0.f)[T(Steps[i].Group, Disp(9.f), bOn ? CGreen : PCHex(0x6b737c))]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 8.f)[T(Steps[i].Title, Disp(15.f), bOn ? CText : CDim)]
				+ SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(2.f)[SNew(SImage).Image(Solid(bOn ? CGreen : FLinearColor::Transparent))]]
			]
		];
	}

	TSharedRef<SWidget> Body_ = SNullWidget::NullWidget;
	switch (Step)
	{
	case 0: Body_ = StepMap(); break;
	case 1: Body_ = StepMode(); break;
	case 2: Body_ = StepCamo(); break;
	case 3: Body_ = StepArmory(); break;
	case 4: Body_ = StepSkills(); break;
	default: Body_ = StepReady(); break;
	}

	return SNew(SBorder).BorderImage(Box(FLinearColor::Transparent, FLinearColor::Transparent)).Padding(0.f)
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[SNew(SBorder).BorderImage(Box(FLinearColor::Transparent, CLine)).Padding(0.f)[Tabs]]
		+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(14.f, 10.f, 14.f, 0.f))[T(Steps[FMath::Clamp(Step, 0, 5)].Hint, Body(12.5f), CDim, true)]
		+ SVerticalBox::Slot().FillHeight(1.f).Padding(FMargin(14.f, 4.f, 14.f, 14.f))[SNew(SScrollBox) + SScrollBox::Slot()[Body_]]
	];
}

TSharedRef<SWidget> ACBPlayerController::StepMap()
{
	TWeakObjectPtr<ACBPlayerController> Self(this);
	TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	V->AddSlot().AutoHeight()[H3(TEXT("B\u00F6lge"))];
	TSharedRef<SUniformGridPanel> G = SNew(SUniformGridPanel).SlotPadding(FMargin(3.f));
	int32 i = 0;
	for (const FCBMapInfo& M : CBData::Maps())
	{
		const FString Id = M.Id;
		const FLinearColor Ac = MapAccent[i % UE_ARRAY_COUNT(MapAccent)];
		TSharedRef<SVerticalBox> C = SNew(SVerticalBox);
		if (const FSlateBrush* Img = MapThumb(Id))
		{
			C->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)[SNew(SBox).HeightOverride(78.f)[SNew(SImage).Image(Img)]];
		}
		C->AddSlot().AutoHeight()[T(M.Name, Disp(15.f), CText)];
		C->AddSlot().AutoHeight()[T(M.Tagline, DispSemi(11.f), Ac)];
		G->AddSlot(i % 2, i / 2)[Card(C, Profile->MapId == Id, [Self, Id]() { if (Self.IsValid()) { Self->Profile->MapId = Id; Self->Changed(); } }, Ac, FMargin(10.f, 8.f))];
		++i;
	}
	V->AddSlot().AutoHeight()[G];
	return V;
}

TSharedRef<SWidget> ACBPlayerController::StepMode()
{
	TWeakObjectPtr<ACBPlayerController> Self(this);
	TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	V->AddSlot().AutoHeight()[H3(TEXT("Zorluk"))];
	TSharedRef<SUniformGridPanel> D = SNew(SUniformGridPanel).SlotPadding(FMargin(2.f));
	for (int32 d = 0; d < static_cast<int32>(ECBDifficulty::Count); ++d)
	{
		const FCBDifficultyDef X = CBData::GetDifficulty(static_cast<ECBDifficulty>(d));
		TSharedRef<SWidget> C = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[T(X.Name, Disp(13.f), X.Color)]
			+ SVerticalBox::Slot().AutoHeight()[T(X.Desc, Body(10.f), CDim, true)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 3.f, 0.f, 0.f)[T(FString::Printf(TEXT("\u00F6d\u00FCl \u00D7%.1f"), X.Reward), DispSemi(10.f), CGold)];
		D->AddSlot(d, 0)[Card(C, Profile->Difficulty == d, [Self, d]() { if (Self.IsValid()) { Self->Profile->Difficulty = d; Self->Changed(); } }, X.Color, FMargin(8.f, 6.f), true)];
	}
	V->AddSlot().AutoHeight()[D];

	V->AddSlot().AutoHeight()[H3(TEXT("Mod"))];
	TSharedRef<SUniformGridPanel> G = SNew(SUniformGridPanel).SlotPadding(FMargin(3.f));
	const ECBMode CurMode = CBData::ModeFromId(Profile->ModeId);
	for (int32 m = 0; m < static_cast<int32>(ECBMode::Count); ++m)
	{
		const FCBModeDef X = CBData::GetMode(static_cast<ECBMode>(m));
		const FString Id = X.Id;
		TSharedRef<SWidget> C = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[T(X.Name, Disp(14.f), CText)]
			+ SVerticalBox::Slot().AutoHeight()[T(X.Desc, Body(11.f), CDim, true)];
		G->AddSlot(m % 2, m / 2)[Card(C, m == static_cast<int32>(CurMode), [Self, Id]() { if (Self.IsValid()) { Self->Profile->ModeId = Id; Self->Changed(); } })];
	}
	V->AddSlot().AutoHeight()[G];
	return V;
}

TSharedRef<SWidget> ACBPlayerController::StepCamo()
{
	TWeakObjectPtr<ACBPlayerController> Self(this);
	const FCBOperatorDef OD = CBData::GetOperator(CBData::OperatorFromId(Profile->OperatorId));
	const FString* CurPtr = Profile->Costume.Find(OD.Id);
	const FString Cur = CurPtr ? *CurPtr : FString(TEXT("standard"));
	TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	V->AddSlot().AutoHeight()[H3(FString::Printf(TEXT("Kamuflaj \u2014 %s"), *OD.Codename))];
	TSharedRef<SUniformGridPanel> G = SNew(SUniformGridPanel).SlotPadding(FMargin(3.f));
	int32 i = 0;
	for (const FCostume& K : Costumes())
	{
		const FString Id = K.Id;
		const FString OwnKey = FString(TEXT("costume:")) + Id;
		const bool bOwned = K.Cost <= 0 || Profile->Owned.Contains(OwnKey);
		const int32 Cost = K.Cost;
		const FString OpId = OD.Id;
		const bool bAfford = Profile->Credits >= Cost;
		TSharedRef<SWidget> C = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(22.f).HeightOverride(22.f)
				[
					SNew(SBorder).BorderImage(Box(PCHex(K.Primary), PCHex(0xffffff, 0.25f))).Padding(FMargin(11.f, 11.f, 0.f, 0.f))[SNew(SImage).Image(Solid(PCHex(K.Secondary)))]
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(6.f, 0.f, 0.f, 0.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[T(K.Name, Disp(12.f), CText)]
				+ SVerticalBox::Slot().AutoHeight()[T(bOwned ? FString(Cur == Id ? TEXT("giyili") : TEXT("sahipsin")) : FString::Printf(TEXT("%d KR"), Cost), DispSemi(11.f), bOwned ? CDim : (bAfford ? CGold : CDanger))]
			];
		G->AddSlot(i % 3, i / 3)[Card(C, Cur == Id, [Self, Id, OwnKey, bOwned, Cost, OpId]()
		{
			if (!Self.IsValid()) return;
			UCBProfile* P = Self->Profile;
			if (!bOwned)
			{
				if (P->Credits < Cost) { Self->Toast = TEXT("Yetersiz kredi"); Self->Rebuild(); return; }
				P->Credits -= Cost;
				P->Owned.Add(OwnKey);
			}
			P->Costume.Add(OpId, Id);
			if (Self->Stage) Self->Stage->PlayGesture(TEXT("pointFwd"));
			Self->Toast.Reset();
			Self->Changed();
		}, FLinearColor::Transparent, FMargin(6.f))];
		++i;
	}
	V->AddSlot().AutoHeight()[G];
	return V;
}

TSharedRef<SWidget> ACBPlayerController::StepArmory()
{
	TWeakObjectPtr<ACBPlayerController> Self(this);
	const FCBOperatorDef OD = CBData::GetOperator(CBData::OperatorFromId(Profile->OperatorId));
	const FString Equipped[3] = { Profile->GetPrimary(OD.Id), Profile->Secondary, Profile->Melee };
	if (SelectedWeapon.IsEmpty()) SelectedWeapon = Equipped[WeaponSlot];

	// slot buttons (.slotb)
	static const TCHAR* SlotName[] = { TEXT("B\u0130R\u0130NC\u0130L"), TEXT("\u0130K\u0130NC\u0130L"), TEXT("YAKIN") };
	TSharedRef<SHorizontalBox> Slots = SNew(SHorizontalBox);
	for (int32 s = 0; s < 3; ++s)
	{
		const bool bOn = WeaponSlot == s;
		Slots->AddSlot().FillWidth(1.f).Padding(0.f, 0.f, 5.f, 0.f)
		[
			SNew(SButton).ButtonStyle(Style(CItem, bOn ? CGold : CLineStrong, CGold)).ContentPadding(FMargin(8.f, 7.f))
			.OnClicked_Lambda([Self, s, Equipped]() { Click(); if (Self.IsValid()) { Self->WeaponSlot = s; Self->SelectedWeapon = Equipped[s]; Self->Rebuild(); } return FReply::Handled(); })
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[T(FString::Printf(TEXT("%d "), s + 1), Disp(12.f), CGold)]
				+ SHorizontalBox::Slot().FillWidth(1.f)[T(FString::Printf(TEXT("%s \u00B7 %s"), SlotName[s], *CBData::GetWeaponByVariant(Equipped[s]).Name), DispSemi(12.f), CText)]
			]
		];
	}

	TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	V->AddSlot().AutoHeight()[H3(TEXT("Slotlar"))];
	V->AddSlot().AutoHeight()[Slots];

	// selected weapon detail + action
	const FCBWeaponStats Sel = CBData::GetWeaponByVariant(SelectedWeapon);
	const bool bSelOwned = Profile->OwnsWeapon(Sel.Variant);
	const bool bSelOn = Sel.Variant == Equipped[WeaponSlot];
	const float Dmg = Sel.Damage * (Sel.bMelee ? 1 : FMath::Max(1, Sel.Pellets));
	{
		const FString Variant = Sel.Variant;
		const int32 Cost = Sel.Cost;
		const int32 SlotIdx = WeaponSlot;
		const FString OpId = OD.Id;
		TSharedRef<SWidget> Action = Button(bSelOn ? FString(TEXT("TAKILI")) : (bSelOwned ? FString(TEXT("TAK")) : FString::Printf(TEXT("SATIN AL  %d KR"), Cost)),
			[Self, Variant, Cost, bSelOwned, SlotIdx, OpId]()
			{
				if (!Self.IsValid()) return;
				UCBProfile* P = Self->Profile;
				if (!bSelOwned)
				{
					if (P->Credits < Cost) { Self->Toast = TEXT("Yetersiz kredi"); Self->Rebuild(); return; }
					P->Credits -= Cost;
					P->Owned.Add(Variant);
				}
				if (SlotIdx == 0) P->Primary.Add(OpId, Variant);
				else if (SlotIdx == 1) P->Secondary = Variant;
				else P->Melee = Variant;
				if (Self->Stage) Self->Stage->PlayGesture(TEXT("reload"));
				Self->Toast.Reset();
				Self->Changed();
			}, !bSelOn, !bSelOn, 13.f);
		V->AddSlot().AutoHeight().Padding(0.f, 10.f, 0.f, 0.f)
		[
			SNew(SBorder).BorderImage(Box(CItem, CLineStrong)).Padding(12.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()[T(Sel.Name, Disp(18.f), CText)]
						+ SVerticalBox::Slot().AutoHeight()[T(FString::Printf(TEXT("%s  \u00B7  %s"), *FamilyLabel(Sel), TierName(Sel.Tier)), DispSemi(11.f), TierCol[FMath::Clamp(Sel.Tier, 0, 5)])]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Action]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f, 0.f, 8.f)[T(Sel.Desc, Body(11.5f), CDim, true)]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SUniformGridPanel).SlotPadding(FMargin(4.f, 0.f))
					+ SUniformGridPanel::Slot(0, 0)[StatBar(TEXT("HASAR"), FString::Printf(TEXT("%.1f"), Dmg), FMath::Sqrt(Dmg / 140.f))]
					+ SUniformGridPanel::Slot(1, 0)[StatBar(TEXT("ATI\u015E HIZI"), FString::Printf(TEXT("%.1f/sn"), Sel.RPM / 60.f), Sel.RPM / 1200.f)]
					+ SUniformGridPanel::Slot(0, 1)[StatBar(TEXT("\u015EARJ\u00D6R"), Sel.bMelee ? FString(TEXT("\u2014")) : FString::FromInt(Sel.MagSize), Sel.bMelee ? 0.f : Sel.MagSize / 100.f)]
					+ SUniformGridPanel::Slot(1, 1)[StatBar(TEXT("MENZ\u0130L"), FString::Printf(TEXT("%.0f m"), Sel.Range / 100.f), Sel.Range / 9000.f)]
				]
			]
		];
	}

	// weapon list grouped by family (.grid of .item)
	FString LastFamily;
	TSharedPtr<SUniformGridPanel> G;
	int32 n = 0;
	for (int32 i = 0; i < CBData::NumWeapons(); ++i)
	{
		const FCBWeaponStats W = CBData::GetWeaponByIndex(i);
		const bool bMelee = W.bMelee || W.Archetype == ECBWeaponArchetype::Melee;
		const bool bPistol = W.Archetype == ECBWeaponArchetype::Pistol;
		if (WeaponSlot == 0 && (bMelee || bPistol)) continue;
		if (WeaponSlot == 1 && !bPistol) continue;
		if (WeaponSlot == 2 && !bMelee) continue;
		if (!W.HeroOnly.IsEmpty() && !W.HeroOnly.Equals(OD.Id, ESearchCase::IgnoreCase)) continue;
		const FString Fam = FamilyLabel(W);
		if (Fam != LastFamily)
		{
			LastFamily = Fam;
			V->AddSlot().AutoHeight()[H3(Fam)];
			G = SNew(SUniformGridPanel).SlotPadding(FMargin(3.f));
			V->AddSlot().AutoHeight()[G.ToSharedRef()];
			n = 0;
		}
		const bool bOwned = Profile->OwnsWeapon(W.Variant);
		const bool bEq = W.Variant == Equipped[WeaponSlot];
		const FString Variant = W.Variant;
		TSharedRef<SWidget> C = SNew(SOverlay)
			+ SOverlay::Slot()
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[T(W.Name, Disp(14.f), CText)]
				+ SVerticalBox::Slot().AutoHeight()[T(W.Desc, Body(11.f), CDim, true)]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 3.f, 0.f, 0.f)
				[
					T(bEq ? FString(TEXT("TAKILI")) : (bOwned ? FString(TEXT("SAH\u0130PS\u0130N")) : FString::Printf(TEXT("%d KR"), W.Cost)), Disp(12.f), bEq ? CGreen : (bOwned ? CDim : (Profile->Credits >= W.Cost ? CGold : CDanger)))
				]
			]
			+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top)[T(W.HeroOnly.IsEmpty() ? FString::Printf(TEXT("T%d"), W.Tier) : FString(TEXT("KAHRAMAN")), Disp(10.f), W.HeroOnly.IsEmpty() ? CDim : OD.Accent)];
		const FLinearColor Tier = W.Tier >= 2 ? TierCol[FMath::Clamp(W.Tier, 0, 5)] : FLinearColor::Transparent;
		G->AddSlot(n % 2, n / 2)[Card(C, Variant == SelectedWeapon, [Self, Variant]() { if (Self.IsValid()) { Self->SelectedWeapon = Variant; Self->Rebuild(); } }, Variant == SelectedWeapon ? FLinearColor::Transparent : Tier)];
		++n;
	}
	return V;
}

TSharedRef<SWidget> ACBPlayerController::StepSkills()
{
	TWeakObjectPtr<ACBPlayerController> Self(this);
	const ECBOperator Op = CBData::OperatorFromId(Profile->OperatorId);
	const FCBOperatorDef OD = CBData::GetOperator(Op);
	static const TCHAR* Keys[] = { TEXT("1"), TEXT("2"), TEXT("3"), TEXT("H") };
	static const TCHAR* Gesture[] = { TEXT("castThrow"), TEXT("ability"), TEXT("pointFwd"), TEXT("radioCall") };
	TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	V->AddSlot().AutoHeight()[H3(FString::Printf(TEXT("Yetenekler \u2014 %s"), *OD.Codename))];
	for (int32 s = 0; s < 4; ++s)
	{
		const FCBAbilityDef A = CBAbilities::Get(Op, s);
		const int32 L = s < 3 ? Profile->GetAbilityLevel(OD.Id, s) : 0;
		const int32 Cost = 250 * FMath::Max(1, L);
		const FString Key = FString::Printf(TEXT("%s.%d"), *OD.Id, s);
		const TCHAR* G = Gesture[s];
		TSharedRef<SVerticalBox> Info = SNew(SVerticalBox);
		Info->AddSlot().AutoHeight()[T(A.Name, Disp(16.f), CText)];
		Info->AddSlot().AutoHeight().Padding(0.f, 2.f)[T(A.Desc, Body(12.f), CDim, true)];
		Info->AddSlot().AutoHeight()[T(FString::Printf(TEXT("bekleme %.0f sn%s"), A.Cooldown,
			A.AimRange > 0.f ? *FString::Printf(TEXT("  \u00B7  ni\u015Fanl\u0131, menzil %.0f m \u2014 tu\u015Fu bas\u0131l\u0131 tut, hedefi se\u00E7, b\u0131rak"), A.AimRange / 100.f) : TEXT("")), Body(11.f), PCHex(0x6b737c), true)];
		if (s < 3)
		{
			Info->AddSlot().AutoHeight()[Pips(L)];
			Info->AddSlot().AutoHeight().HAlign(HAlign_Left)
			[
				Button(L >= 5 ? FString(TEXT("MAKS\u0130MUM")) : FString::Printf(TEXT("GEL\u0130\u015ET\u0130R  %d KR"), Cost), [Self, Key, L, Cost, G]()
				{
					if (!Self.IsValid() || L >= 5) return;
					if (Self->Profile->Credits < Cost) { Self->Toast = TEXT("Yetersiz kredi"); Self->Rebuild(); return; }
					Self->Profile->Credits -= Cost;
					Self->Profile->AbilityLevels.Add(Key, L + 1);
					Self->Toast = TEXT("Yetenek geli\u015Ftirildi");
					UCBAudio::Play2D(Self.Get(), TEXT("ui/levelup"), 0.6f);
					if (Self->Stage) Self->Stage->PlayGesture(G);
					Self->Changed();
				}, false, L < 5, 12.f)
			];
		}
		else Info->AddSlot().AutoHeight()[T(TEXT("Nara: H tu\u015Fu \u2014 tak\u0131m\u0131 g\u00FC\u00E7lendirir"), Body(11.f), CDim)];

		TSharedRef<SWidget> Row = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top)
			[
				SNew(SBox).WidthOverride(52.f).HeightOverride(52.f)
				[
					SNew(SBorder).BorderImage(Box(A.Color.CopyWithNewOpacity(0.14f), CLineStrong)).Padding(FMargin(4.f, 1.f))[T(Keys[s], Disp(12.f), A.Color)]
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(12.f, 0.f, 0.f, 0.f)[Info];
		V->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)[Card(Row, false, [Self, G]() { if (Self.IsValid() && Self->Stage) Self->Stage->PlayGesture(G); }, FLinearColor::Transparent, FMargin(12.f))];
	}
	return V;
}

TSharedRef<SWidget> ACBPlayerController::StepReady()
{
	TWeakObjectPtr<ACBPlayerController> Self(this);
	const FCBOperatorDef OD = CBData::GetOperator(CBData::OperatorFromId(Profile->OperatorId));
	FString MapLabel = Profile->MapId;
	for (const FCBMapInfo& M : CBData::Maps()) if (M.Id == Profile->MapId) MapLabel = M.Name;
	const FCBModeDef MD = CBData::GetMode(CBData::ModeFromId(Profile->ModeId));
	const FCBDifficultyDef DD = CBData::GetDifficulty(static_cast<ECBDifficulty>(FMath::Clamp(Profile->Difficulty, 0, 4)));
	auto Row = [](const FString& K, const FString& Val, const FLinearColor& C)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(130.f)[T(K, Disp(12.f), CDim)]]
			+ SHorizontalBox::Slot().FillWidth(1.f)[T(Val, Disp(16.f), C, true)];
	};
	TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	V->AddSlot().AutoHeight()[H3(TEXT("G\u00F6reve haz\u0131r"))];
	TSharedRef<SVerticalBox> Box_ = SNew(SVerticalBox);
	Box_->AddSlot().AutoHeight().Padding(0.f, 4.f)[Row(TEXT("OPERAT\u00D6R"), FString::Printf(TEXT("%s \u00B7 %s"), *OD.Codename, *OD.Role), OD.Accent)];
	Box_->AddSlot().AutoHeight().Padding(0.f, 4.f)[Row(TEXT("B\u00D6LGE"), MapLabel, CText)];
	Box_->AddSlot().AutoHeight().Padding(0.f, 4.f)[Row(TEXT("MOD"), MD.Name, CText)];
	Box_->AddSlot().AutoHeight().Padding(0.f, 4.f)[Row(TEXT("ZORLUK"), DD.Name, DD.Color)];
	Box_->AddSlot().AutoHeight().Padding(0.f, 4.f)[Row(TEXT("S\u0130LAHLAR"), FString::Printf(TEXT("%s / %s / %s"), *CBData::GetWeaponByVariant(Profile->GetPrimary(OD.Id)).Name,
		*CBData::GetWeaponByVariant(Profile->Secondary).Name, *CBData::GetWeaponByVariant(Profile->Melee).Name), CText)];
	Box_->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)[T(MD.Desc, Body(12.f), CDim, true)];
	V->AddSlot().AutoHeight()[SNew(SBorder).BorderImage(Box(CItem, CLine)).Padding(12.f)[Box_]];

	V->AddSlot().AutoHeight()[H3(TEXT("Ayarlar"))];
	V->AddSlot().AutoHeight()[T(FString::Printf(TEXT("Fare hassasiyeti  %.2f"), Profile->MouseSensitivity), Body(12.f), CText)];
	V->AddSlot().AutoHeight().Padding(0.f, 4.f, 0.f, 10.f)
	[
		SNew(SSlider).Value((Profile->MouseSensitivity - 0.05f) / 1.45f).SliderBarColor(CLineStrong).SliderHandleColor(CGreen)
		.OnValueChanged_Lambda([Self](float Val) { if (Self.IsValid()) Self->Profile->MouseSensitivity = 0.05f + Val * 1.45f; })
		.OnMouseCaptureEnd_Lambda([Self]() { if (Self.IsValid()) Self->Changed(); })
	];
	V->AddSlot().AutoHeight()[H3(TEXT("Grafik"))];
	V->AddSlot().AutoHeight().Padding(0.f, 2.f, 0.f, 10.f)[BuildGraphics()];
	V->AddSlot().AutoHeight()[H3(TEXT("Tu\u015Flar"))];
	V->AddSlot().AutoHeight()[T(TEXT(
		"WASD hareket \u00B7 Shift ko\u015F \u00B7 C \u00E7\u00F6mel \u00B7 Space z\u0131pla\n"
		"Sol t\u0131k ate\u015F \u00B7 Sa\u011F t\u0131k ni\u015Fan \u00B7 R \u015Farj\u00F6r \u00B7 Tekerlek silah \u00B7 V b\u0131\u00E7ak\n"
		"Q / E e\u011Fil \u00B7 L fener \u00B7 F etkile\u015Fim (bas\u0131l\u0131 tut) \u00B7 H nara \u00B7 P duraklat (edit\u00F6rde Esc oyunu kapat\u0131r)\n"
		"1 / 2 / 3: bas\u0131l\u0131 tut = hedef halkas\u0131, fareyle uzakl\u0131k se\u00E7, b\u0131rak = at. Sa\u011F t\u0131k iptal."), Body(12.f), CDim, true)];
	return V;
}

// ============================================================================ in-run screens

TSharedRef<SWidget> ACBPlayerController::BuildGraphics()
{
	TWeakObjectPtr<ACBPlayerController> Self(this);
	const int32 Cur = CBGraphics::Current();
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	for (int32 i = 0; i < CBGraphics::Count; ++i)
	{
		Row->AddSlot().FillWidth(1.f).Padding(2.f, 0.f)
		[
			Button(CBGraphics::Name(i), [Self, i]() { CBGraphics::Apply(i); if (Self.IsValid()) Self->Rebuild(); }, i == Cur, true, 11.f, FMargin(6.f, 7.f))
		];
	}
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[Row]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 5.f, 0.f, 0.f)[T(CBGraphics::Hint(Cur), Body(11.5f), CDim, true)];
}

TSharedRef<SWidget> ACBPlayerController::BuildPause()
{
	TWeakObjectPtr<ACBPlayerController> Self(this);
	ACBGameMode* G = GM();
	TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	V->AddSlot().AutoHeight().HAlign(HAlign_Center)[T(TEXT("DURAKLATILDI"), Disp(34.f), CText)];
	if (G)
	{
		V->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 4.f)[T(FString::Printf(TEXT("%s  \u00B7  %s  \u00B7  %s"), *G->GetMapName(), *G->GetModeDef().Name, *G->GetDifficultyDef().Name), DispSemi(14.f), CDim)];
		V->AddSlot().AutoHeight().Padding(0.f, 6.f)[T(G->GetModeDef().Desc, Body(12.5f), CDim, true)];
		V->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 8.f, 0.f, 14.f)
		[
			T(FString::Printf(TEXT("DALGA %d   \u00B7   %d \u00D6L\u00DC   \u00B7   SEV\u0130YE %d   \u00B7   %d D\u0130R\u0130LME"), G->GetWave(), G->GetKills(), G->GetLevel(), G->GetRevivesLeft()), Disp(15.f), CGold)
		];
	}
	auto Big = [](const FString& L, TFunction<void()> F, bool bGo) { return SNew(SBox).HeightOverride(46.f)[Button(L, F, bGo, true, 16.f)]; };
	V->AddSlot().AutoHeight().Padding(0.f, 3.f)[Big(TEXT("DEVAM ET"), [Self]() { if (Self.IsValid()) Self->CloseMenu(); }, true)];
	V->AddSlot().AutoHeight().Padding(0.f, 3.f)[Big(TEXT("YEN\u0130DEN BA\u015ELA"), [Self]() { if (Self.IsValid() && Self->GM()) Self->GM()->RestartRun(); }, false)];
	V->AddSlot().AutoHeight().Padding(0.f, 3.f)[Big(TEXT("LOB\u0130YE D\u00D6N"), [Self]() { if (Self.IsValid() && Self->GM()) Self->GM()->BackToMenu(); }, false)];
	if (Profile)
	{
		V->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 2.f)[T(TEXT("FARE HASSAS\u0130YET\u0130"), Disp(12.f), CDim)];
		V->AddSlot().AutoHeight()
		[
			SNew(SSlider).Value((Profile->MouseSensitivity - 0.05f) / 1.45f).SliderBarColor(CLineStrong).SliderHandleColor(CGreen)
			.OnValueChanged_Lambda([Self](float Val) { if (Self.IsValid()) Self->Profile->MouseSensitivity = 0.05f + Val * 1.45f; })
			.OnMouseCaptureEnd_Lambda([Self]() { if (Self.IsValid()) { Self->Profile->Save(); if (ACBCharacter* C = Cast<ACBCharacter>(Self->GetPawn())) C->MouseSensitivity = Self->Profile->MouseSensitivity; } })
		];
		// A22.9: controls + Tab wheel scroll preference
		const bool bScroll = Profile->bWheelScrollSwitch;
		V->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 2.f)[T(TEXT("KONTROLLER"), Disp(12.f), CDim)];
		V->AddSlot().AutoHeight().Padding(0.f, 2.f)[T(TEXT("WASD hareket  \u00B7  Fare bak  \u00B7  Sol t\u0131k ate\u015F  \u00B7  Sa\u011F t\u0131k ni\u015Fan  \u00B7  R doldur  \u00B7  V it / melee  \u00B7  Tab silah \u00E7ark\u0131  \u00B7  1/2/3 yetenek  \u00B7  B destek  \u00B7  F etkile\u015Fim"), Body(11.f), CDim, true)];
		V->AddSlot().AutoHeight().Padding(0.f, 8.f, 0.f, 2.f)
		[
			SNew(SBox).HeightOverride(40.f)
			[
				Button(bScroll ? TEXT("TEKERLEK: S\u0130LAH DE\u011E\u0130\u015ET\u0130R\u0130R (A\u00C7IK)") : TEXT("TEKERLEK: S\u0130LAH DE\u011E\u0130\u015ET\u0130RMEZ (KAPALI)"),
				[Self]()
				{
					if (!Self.IsValid() || !Self->Profile) return;
					Self->Profile->bWheelScrollSwitch = !Self->Profile->bWheelScrollSwitch;
					Self->Profile->Save();
					Self->Rebuild();
				}, false, true, 13.f)
			]
		];
	}
	V->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 4.f)[T(TEXT("GRAF\u0130K"), Disp(12.f), CDim)];
	V->AddSlot().AutoHeight()[BuildGraphics()];
	// CC BY 4.0 credits (Sketchfab models, SourceArt/Sketchfab/CREDITS.md)
	V->AddSlot().AutoHeight().Padding(0.f, 14.f, 0.f, 0.f)
	[
		T(TEXT("Modeller (CC BY 4.0, Sketchfab): Riot Shield \u2013 FoxxAssets \u00B7 Chainsaw \u2013 thesidekick \u00B7 Flamethrower \u2013 ZachWilkins1997 \u00B7 Taser \u2013 richardsp8.2 \u00B7 FPV drone \u2013 Viktor.Zhuravlev \u00B7 Drone \u2013 PolytricityLtd \u00B7 C4 \u2013 Maha_Knox \u00B7 GP-5 gas mask \u2013 frankthefish \u00B7 Ka-Bar \u2013 vitvitskyi \u00B7 Beretta M9 \u2013 emran.bayati \u00B7 AK-47S \u2013 Frostoise \u00B7 M249 \u2013 Buce \u00B7 Remington 870 \u2013 milinam2002 \u00B7 M4 Super 90 \u2013 haoliu95 \u00B7 Hunting Rifle \u2013 Tnkii \u00B7 MP5 \u2013 dani-zzz \u00B7 MP7 \u2013 Trinitite_Studio \u00B7 RPK-74M \u2013 petresco \u00B7 PKM \u2013 futureoverhope \u00B7 M134 \u2013 boriseviav \u00B7 Desert Eagle \u2013 javadbayat \u00B7 P90 \u2013 Rotuma \u00B7 S&W .44 \u2013 Hafed.72 \u00B7 USP \u2013 Urpo \u00B7 Colt 1911 \u2013 hungdo \u00B7 Flare Gun \u2013 soidev \u00B7 Nail Gun \u2013 kutejnikov \u00B7 HK416 \u2013 r4m \u00B7 AKS-74U \u2013 fdfxd2 \u00B7 SCAR-L \u2013 Hitansh_3DArtist \u00B7 G36C \u2013 itsmeskylar \u00B7 AUG A3 \u2013 mobzver3d \u00B7 M14 EBR \u2013 gergilin \u00B7 G3 \u2013 best3deu \u00B7 UMP \u2013 NanouJune \u00B7 Thompson \u2013 MaX3Dd \u00B7 Skorpion \u2013 Maxim_Van_Daele \u00B7 Uzi \u2013 emelyarules \u00B7 Double Barrel \u2013 Pepego \u00B7 SPAS-12 \u2013 ecler \u00B7 Saiga-12 \u2013 42manako \u00B7 AA-12 \u2013 Naudaff3D \u00B7 M79 \u2013 denis1.eremin \u00B7 AWM \u2013 erhanmatur \u00B7 Railgun \u2013 iedalton \u00B7 M60 \u2013 Badboy17Aiden \u00B7 M32 \u2013 aBraM_ \u00B7 Vector \u2013 antoniocastro \u00B7 MAC-10 \u2013 steingames \u00B7 Barrett \u2013 DU1701 \u00B7 Balyoz \u2013 dorbekdaw \u00B7 Katana \u2013 SuperiorOne \u00B7 Wooden door \u2013 7ASSAN \u00B7 AH-64D Apache, F-16D \u2013 MirzaArrafiERV_45 \u00B7 M-ATV \u2013 42manako \u00B7 L200 \u2013 Kvasovich \u00B7 Sprinter \u2013 Max-7215 \u00B7 Vito ambulans \u2013 solid3ddd \u00B7 Ural itfaiye \u2013 tnikita \u00B7 John Deere bi\u00E7erd\u00F6ver \u2013 OwenNielsen \u00B7 Altec sepetli kamyon \u2013 corspye. Ad\u0131m sesleri (CC BY, Freesound): swuing, Eelke, EminYILDIRIM (C-Dogs SDL). Zombi sesleri (CC BY, Freesound): -sihiL, missozzy, LittleRobotSoundFactory, Audionautics, tim.kahn, nuFF3. Poly Haven, OpenGameArt, Free Firearm Library: CC0."), Body(10.5f), PCHex(0x9aa3ad, 0.7f), true)
	];
	return SNew(SOverlay)
		+ SOverlay::Slot()[SNew(SImage).Image(Solid(PCHex(0x000000, 0.55f)))]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(560.f)[SNew(SBorder).BorderImage(Box(PCHex(0x07090c, 0.94f), CLineStrong)).Padding(28.f)[V]]
		];
}

TSharedRef<SWidget> ACBPlayerController::BuildLevelUp()
{
	TWeakObjectPtr<ACBPlayerController> Self(this);
	ACBGameMode* G = GM();
	TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	V->AddSlot().AutoHeight().HAlign(HAlign_Center)[T(FString::Printf(TEXT("SEV\u0130YE %d"), G ? G->GetLevel() : 1), Disp(44.f), CGold)];
	V->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 18.f)[T(TEXT("B\u0130R KART SE\u00C7"), Disp(14.f), CDim)];
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	if (G)
	{
		const TArray<FCBCard>& Cards = G->GetCards();
		for (int32 i = 0; i < Cards.Num(); ++i)
		{
			const FCBCard& K = Cards[i];
			TSharedRef<SWidget> C = SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[T(K.Type < 3 ? FString(TEXT("YETENEK")) : FString(TEXT("TE\u00C7H\u0130ZAT")), Disp(11.f), CDim)]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f)[T(K.Title, Disp(22.f), K.Color, true)]
				+ SVerticalBox::Slot().AutoHeight()[T(K.Desc, Body(14.f), CText, true)];
			Row->AddSlot().AutoWidth().Padding(8.f, 0.f)
			[
				SNew(SBox).WidthOverride(270.f).HeightOverride(210.f)
				[
					Card(C, false, [Self, i]()
					{
						if (!Self.IsValid() || !Self->GM()) return;
						ACBGameMode* Mode = Self->GM();
						Mode->PickCard(i);
						if (Mode->HasPendingCards()) Self->Rebuild();
						else Self->CloseMenu();
					}, K.Color, FMargin(18.f), true)
				]
			];
		}
	}
	V->AddSlot().AutoHeight().HAlign(HAlign_Center)[Row];
	return SNew(SOverlay)
		+ SOverlay::Slot()[SNew(SImage).Image(Solid(PCHex(0x000000, 0.5f)))]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[V];
}

TSharedRef<SWidget> ACBPlayerController::BuildEnd()
{
	TWeakObjectPtr<ACBPlayerController> Self(this);
	ACBGameMode* G = GM();
	TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	if (G)
	{
		const bool bWin = G->IsVictory();
		const int32 S = FMath::FloorToInt(G->GetSimTime());
		V->AddSlot().AutoHeight().HAlign(HAlign_Center)[T(bWin ? TEXT("G\u00D6REV TAMAMLANDI") : TEXT("S\u0130NYAL KAYBOLDU"), Disp(40.f), bWin ? CGreen : CDanger)];
		V->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 4.f, 0.f, 16.f)[T(FString::Printf(TEXT("%s  \u00B7  %s  \u00B7  %s"), *G->GetMapName(), *G->GetModeDef().Name, *G->GetDifficultyDef().Name), DispSemi(14.f), CDim)];
		TSharedRef<SUniformGridPanel> Stats = SNew(SUniformGridPanel).SlotPadding(FMargin(4.f));
		auto Stat = [](const FString& K, const FString& Val, const FLinearColor& C)
		{
			return SNew(SBorder).BorderImage(Box(CItem, CLine)).Padding(12.f).HAlign(HAlign_Center)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[T(Val, Disp(26.f), C)]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[T(K, Disp(11.f), CDim)]
			];
		};
		Stats->AddSlot(0, 0)[Stat(TEXT("S\u00DCRE"), FString::Printf(TEXT("%02d:%02d"), S / 60, S % 60), CText)];
		Stats->AddSlot(1, 0)[Stat(TEXT("DALGA"), FString::FromInt(G->GetWave()), CText)];
		Stats->AddSlot(2, 0)[Stat(TEXT("\u00D6LD\u00DCRME"), FString::FromInt(G->GetKills()), CText)];
		Stats->AddSlot(3, 0)[Stat(TEXT("SEV\u0130YE"), FString::FromInt(G->GetLevel()), CText)];
		Stats->AddSlot(4, 0)[Stat(TEXT("KRED\u0130"), FString::Printf(TEXT("+%d"), G->GetCreditsEarned()), CGold)];
		V->AddSlot().AutoHeight()[Stats];
	}
	V->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 18.f, 0.f, 0.f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(4.f, 0.f)[Button(TEXT("TEKRAR OYNA"), [Self]() { if (Self.IsValid() && Self->GM()) Self->GM()->RestartRun(); }, true, true, 18.f, FMargin(34.f, 12.f))]
		+ SHorizontalBox::Slot().AutoWidth().Padding(4.f, 0.f)[Button(TEXT("LOB\u0130YE D\u00D6N"), [Self]() { if (Self.IsValid() && Self->GM()) Self->GM()->BackToMenu(); }, false, true, 18.f, FMargin(34.f, 12.f))]
	];
	return SNew(SOverlay)
		+ SOverlay::Slot()[SNew(SImage).Image(Solid(PCHex(0x000000, 0.6f)))]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(820.f)[SNew(SBorder).BorderImage(Box(PCHex(0x07090c, 0.94f), CLineStrong)).Padding(30.f)[V]]
		];
}
