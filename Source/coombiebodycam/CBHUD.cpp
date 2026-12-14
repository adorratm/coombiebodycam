#include "CBHUD.h"

#include "CBCharacter.h"
#include "CBGameMode.h"
#include "CBAbilityComponent.h"
#include "CBWeaponModels.h"

#include "CanvasItem.h"
#include "RenderUtils.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "CBZombie.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "HAL/IConsoleManager.h"

void ACBHUD::DrawShadowed(const FString& Text, float X, float Y, const FLinearColor& Color, UFont* Font, float Scale)
{
	DrawText(Text, FLinearColor(0.f, 0.f, 0.f, Color.A * 0.7f), X + 1.5f, Y + 1.5f, Font, Scale);
	DrawText(Text, Color, X, Y, Font, Scale);
}

void ACBHUD::DrawRightAligned(const FString& Text, float RightX, float Y, const FLinearColor& Color, UFont* Font, float Scale)
{
	float W = 0.f, H = 0.f;
	GetTextSize(Text, W, H, Font, Scale);
	DrawShadowed(Text, RightX - W, Y, Color, Font, Scale);
}

void ACBHUD::DrawCentered(const FString& Text, float CenterX, float Y, const FLinearColor& Color, UFont* Font, float Scale)
{
	float W = 0.f, H = 0.f;
	GetTextSize(Text, W, H, Font, Scale);
	DrawShadowed(Text, CenterX - W * 0.5f, Y, Color, Font, Scale);
}

int32 CBGetOpticOverlay(const ACBCharacter* C, float& OutAlpha); // CBCharacter.cpp (A23.5)

// A23.5: sight picture for optics (the gun + arms are hidden at full ADS)
static void CBDrawOptic(UCanvas* Canvas, int32 Kind, float Alpha)
{
	if (!Canvas || Kind <= 0 || Alpha <= 0.01f) return;
	const float SX = Canvas->ClipX, SY = Canvas->ClipY, Cx = SX * 0.5f, Cy = SY * 0.5f;
	const float A = FMath::Clamp(Alpha, 0.f, 1.f);
	auto Ring = [&](float R0, float R1, const FLinearColor& C, int32 Steps)
	{
		FCanvasTriangleItem Tri(FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector, GWhiteTexture);
		Tri.TriangleList.Reset();
		for (int32 k = 0; k < Steps; ++k)
		{
			const float T0 = 2.f * PI * k / Steps, T1 = 2.f * PI * (k + 1) / Steps;
			const FVector2D I0(Cx + FMath::Cos(T0) * R0, Cy + FMath::Sin(T0) * R0), O0(Cx + FMath::Cos(T0) * R1, Cy + FMath::Sin(T0) * R1);
			const FVector2D I1(Cx + FMath::Cos(T1) * R0, Cy + FMath::Sin(T1) * R0), O1(Cx + FMath::Cos(T1) * R1, Cy + FMath::Sin(T1) * R1);
			FCanvasUVTri T; T.V0_Color = T.V1_Color = T.V2_Color = C;
			T.V0_Pos = I0; T.V1_Pos = O0; T.V2_Pos = O1; Tri.TriangleList.Add(T);
			T.V0_Pos = I0; T.V1_Pos = O1; T.V2_Pos = I1; Tri.TriangleList.Add(T);
		}
		Tri.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Tri);
	};
	if (Kind == 2)
	{
		// scope tube: everything outside the eyepiece black, soft dark rim, fine crosshair with a thicker outer post
		const float R = SY * 0.44f, Far = FMath::Sqrt(SX * SX + SY * SY);
		Ring(R, Far, FLinearColor(0.f, 0.f, 0.f, A), 72);
		Ring(R * 0.9f, R, FLinearColor(0.f, 0.f, 0.f, 0.55f * A), 72);
		const FLinearColor L(0.02f, 0.02f, 0.02f, 0.9f * A);
		const float Gap = SY * 0.012f, Thin = FMath::Max(1.f, SY / 900.f), Post = Thin * 4.f;
		Canvas->K2_DrawLine(FVector2D(Cx - R, Cy), FVector2D(Cx - R * 0.45f, Cy), Post, L);
		Canvas->K2_DrawLine(FVector2D(Cx + R * 0.45f, Cy), FVector2D(Cx + R, Cy), Post, L);
		Canvas->K2_DrawLine(FVector2D(Cx, Cy + R * 0.45f), FVector2D(Cx, Cy + R), Post, L);
		Canvas->K2_DrawLine(FVector2D(Cx - R * 0.45f, Cy), FVector2D(Cx - Gap, Cy), Thin, L);
		Canvas->K2_DrawLine(FVector2D(Cx + Gap, Cy), FVector2D(Cx + R * 0.45f, Cy), Thin, L);
		Canvas->K2_DrawLine(FVector2D(Cx, Cy - R * 0.9f), FVector2D(Cx, Cy - Gap), Thin, L);
		Canvas->K2_DrawLine(FVector2D(Cx, Cy + Gap), FVector2D(Cx, Cy + R * 0.45f), Thin, L);
		Ring(0.f, FMath::Max(1.5f, SY / 700.f), FLinearColor(0.9f, 0.08f, 0.05f, A), 12); // lit centre dot
	}
	else
	{
		// reflex / red-dot: thin dark housing ring at the edge of view, lit dot (soft halo) in the middle
		const float R = SY * 0.36f;
		Ring(R, R + SY * 0.018f, FLinearColor(0.03f, 0.03f, 0.035f, 0.75f * A), 64);
		Ring(R - SY * 0.006f, R, FLinearColor(0.2f, 0.25f, 0.3f, 0.18f * A), 64);       // faint glass edge tint
		const float D = FMath::Max(2.f, SY / 420.f);
		Ring(0.f, D * 2.4f, FLinearColor(1.f, 0.1f, 0.05f, 0.18f * A), 16);
		Ring(0.f, D, FLinearColor(1.f, 0.15f, 0.08f, A), 16);
	}
}

void ACBHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas || !GEngine) return;

	const float SX = Canvas->ClipX;
	const float SY = Canvas->ClipY;
	const float UI = FMath::Max(0.75f, SY / 1080.f);
	const float Now = GetWorld()->GetTimeSeconds();

	UFont* Small = GEngine->GetSmallFont();
	UFont* Medium = GEngine->GetMediumFont();
	UFont* Large = GEngine->GetLargeFont();

	const FLinearColor White(0.95f, 0.95f, 0.92f, 0.92f);
	const FLinearColor Dim(0.85f, 0.85f, 0.82f, 0.6f);
	const FLinearColor Red(1.f, 0.12f, 0.08f, 1.f);

	ACBCharacter* Player = Cast<ACBCharacter>(GetOwningPawn());
	ACBGameMode* GM = GetWorld()->GetAuthGameMode<ACBGameMode>();
	if (GM && GM->IsMenuLevel()) return;
	if (Player)
	{
		float OpticA = 0.f;
		const int32 OpticK = CBGetOpticOverlay(Player, OpticA);
		CBDrawOptic(Canvas, OpticK, OpticA);
	}

	// ---- body camera burn-in (top right) ----
	const float Pad = 36.f * UI;
	float Y = Pad;
	const float Right = SX - Pad;

	const bool bBlink = FMath::Fmod(Now, 1.2f) < 0.7f;
	DrawRightAligned(TEXT("REC"), Right, Y, Red, Medium, 1.f * UI);
	if (bBlink)
	{
		float W = 0.f, H = 0.f;
		GetTextSize(TEXT("REC"), W, H, Medium, UI);
		DrawRect(Red, Right - W - 20.f * UI, Y + H * 0.3f, 11.f * UI, 11.f * UI);
	}
	Y += 26.f * UI;

	if (GM && !GM->IsMenuLevel())
	{
		const int32 H = FMath::FloorToInt(GM->GetTimeOfDay());
		const int32 M = FMath::FloorToInt(FMath::Fmod(GM->GetTimeOfDay(), 1.f) * 60.f);
		DrawRightAligned(FString::Printf(TEXT("%02d:%02d  //  %s"), H, M, *GM->GetWeatherLabel()), Right, Y, White, Medium, UI);
	}
	else
	{
		DrawRightAligned(FDateTime::Now().ToString(TEXT("%Y-%m-%d  %H:%M:%S")), Right, Y, White, Medium, UI);
	}
	Y += 24.f * UI;
	DrawRightAligned(FString::Printf(TEXT("COOMBIE BC-3  %s"), *UnitId), Right, Y, Dim, Small, 1.1f * UI);
	Y += 18.f * UI;
	if (Player)
	{
		const FCBOperatorDef& Op = Player->GetOperatorDef();
		DrawRightAligned(FString::Printf(TEXT("%s  //  %s"), *Op.Codename, *Op.DisplayName), Right, Y, Dim, Small, 1.1f * UI);
	}

	// ---- objective (top left) ----
	if (GM && !GM->IsMenuLevel())
	{
		float OY = Pad;
		DrawShadowed(GM->GetObjectiveText(), Pad, OY, White, Medium, 1.05f * UI);
		OY += 26.f * UI;
		if (!GM->GetObjectiveSub().IsEmpty())
		{
			DrawShadowed(GM->GetObjectiveSub(), Pad, OY, Dim, Small, 1.1f * UI);
			OY += 18.f * UI;
		}
		if (GM->GetObjectiveBar() >= 0.f)
		{
			DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.12f), Pad, OY + 4.f * UI, 260.f * UI, 4.f * UI);
			DrawRect(FLinearColor(0.35f, 0.85f, 1.f, 0.9f), Pad, OY + 4.f * UI, 260.f * UI * FMath::Clamp(GM->GetObjectiveBar(), 0.f, 1.f), 4.f * UI);
			OY += 14.f * UI;
		}
		const int32 T = FMath::FloorToInt(GM->GetSimTime());
		DrawShadowed(FString::Printf(TEXT("%s  //  %s  //  %02d:%02d  //  DALGA %d%s"), *GM->GetModeDef().Name.ToUpper(), *GM->GetDifficultyDef().Name.ToUpper(), T / 60, T % 60, GM->GetWave(), GM->IsHordeNow() ? TEXT("  S\u00DCR\u00DC") : TEXT("")), Pad, OY + 4.f * UI, Dim, Small, UI);

		DrawMarkers(Player, GM, UI);
	}

	// ---- health / level (bottom left) ----
	if (Player && GM && !GM->IsMenuLevel())
	{
		const float BX = Pad;
		const float BY = SY - Pad - 70.f * UI;
		const float W = 280.f * UI;
		const float HpF = FMath::Clamp(Player->GetHealth() / FMath::Max(1.f, Player->GetMaxHealth()), 0.f, 1.f);
		const FLinearColor HpCol = HpF < 0.3f ? FLinearColor(1.f, 0.25f, 0.2f, 0.95f) : FLinearColor(0.9f, 0.92f, 0.88f, 0.9f);
		DrawShadowed(FString::Printf(TEXT("%d"), FMath::CeilToInt(Player->GetHealth())), BX, BY, HpCol, Medium, 1.1f * UI);
		DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.12f), BX, BY + 26.f * UI, W, 5.f * UI);
		DrawRect(HpCol, BX, BY + 26.f * UI, W * HpF, 5.f * UI);
		// stamina (melee / V): thin line under the health bar, only while not full
		const float StF = Player->GetStamina() / 100.f;
		if (StF < 0.999f)
		{
			DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.08f), BX, BY + 33.f * UI, W, 2.f * UI);
			DrawRect(StF < 0.25f ? FLinearColor(1.f, 0.55f, 0.2f, 0.9f) : FLinearColor(0.55f, 0.85f, 1.f, 0.8f), BX, BY + 33.f * UI, W * StF, 2.f * UI);
		}
		DrawShadowed(FString::Printf(TEXT("SV %d"), GM->GetLevel()), BX, BY + 38.f * UI, FLinearColor(1.f, 0.75f, 0.25f, 0.95f), Small, 1.15f * UI);
		DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.1f), BX + 50.f * UI, BY + 45.f * UI, W - 50.f * UI, 3.f * UI);
		DrawRect(FLinearColor(1.f, 0.75f, 0.25f, 0.9f), BX + 50.f * UI, BY + 45.f * UI, (W - 50.f * UI) * GM->GetXpFraction(), 3.f * UI);
		DrawShadowed(FString::Printf(TEXT("\u00D6L\u00DC %d   //   D\u0130R\u0130LME %d"), GM->GetKills(), GM->GetRevivesLeft()), BX, BY + 54.f * UI, Dim, Small, UI);
	}

	if (!Player) return;
	if (const IConsoleVariable* DS = IConsoleManager::Get().FindConsoleVariable(TEXT("cb.debug.Shots")); DS && DS->GetInt() != 0)
	{
		// screen centre = where the trace goes; red = projected impacts. Lets the sights be checked against real hits.
		DrawRect(FLinearColor(0.f, 1.f, 0.2f, 1.f), SX * 0.5f - 1.f, SY * 0.5f - 1.f, 2.f, 2.f);
		for (const FVector& P : Player->DebugImpacts)
		{
			const FVector S = Project(P, false);
			if (S.Z > 0.f) DrawRect(FLinearColor(1.f, 0.f, 0.f, 0.9f), S.X - 2.f, S.Y - 2.f, 4.f, 4.f);
		}
	}

	// ---- ammo (bottom right, minimal) ----
	if (bShowAmmo && !Player->IsDead())
	{
		const float BY = SY - Pad - 40.f * UI;
		const FString Ammo = Player->IsReloading()
			? FString(TEXT("\u015EARJ\u00D6R DE\u011E\u0130\u015E\u0130YOR"))
			: FString::Printf(TEXT("%d  /  %d"), Player->GetAmmoInMag(), Player->GetReserveAmmo());
		const FLinearColor AmmoCol = (Player->GetAmmoInMag() <= Player->GetWeapon().MagSize / 5 && !Player->IsReloading()) ? FLinearColor(1.f, 0.45f, 0.2f, 0.95f) : White;
		DrawRightAligned(Ammo, Right, BY, AmmoCol, Medium, UI);
		DrawRightAligned(Player->GetWeapon().Name, Right, BY + 22.f * UI, Dim, Small, 1.1f * UI);
		const TArray<FCBWeaponStats>& Ws = Player->GetWeapons();
		FString Slots;
		for (int32 i = 0; i < Ws.Num(); ++i) Slots += (i == Player->GetWeaponSlot() ? FString(TEXT("[")) + Ws[i].Name + TEXT("]  ") : Ws[i].Name + TEXT("  "));
		DrawRightAligned(Slots, Right, BY - 20.f * UI, FLinearColor(0.8f, 0.8f, 0.78f, 0.45f), Small, UI);
	}

	// ---- gas mask on (Tox): rubber frame closing in on the edges, faint green filter, breath fog ----
	if (Player->Abilities && Player->Abilities->IsWearingGasMask() && !Player->IsDead())
	{
		const float T = GetWorld()->GetTimeSeconds();
		for (int32 k = 0; k < 10; ++k)
		{
			const float A = 0.09f * (10 - k) / 10.f + 0.02f;
			const float E = (0.03f + k * 0.012f);
			DrawRect(FLinearColor(0.f, 0.f, 0.f, A), 0.f, 0.f, SX * E, SY);
			DrawRect(FLinearColor(0.f, 0.f, 0.f, A), SX * (1.f - E), 0.f, SX * E, SY);
			DrawRect(FLinearColor(0.f, 0.f, 0.f, A), 0.f, 0.f, SX, SY * E * 1.3f);
			DrawRect(FLinearColor(0.f, 0.f, 0.f, A), 0.f, SY * (1.f - E * 1.6f), SX, SY * E * 1.6f);
		}
		DrawRect(FLinearColor(0.05f, 0.08f, 0.02f, 0.06f), 0.f, 0.f, SX, SY);
		const float Breath = FMath::Max(0.f, FMath::Sin(T * 1.6f));
		DrawRect(FLinearColor(0.85f, 0.88f, 0.9f, 0.05f * Breath), SX * 0.3f, SY * 0.72f, SX * 0.4f, SY * 0.28f);
	}

	// ---- abilities (bottom center, bodycam-minimal) ----
	if (Player->Abilities && !Player->IsDead())
	{
		static const TCHAR* Keys[] = { TEXT("1"), TEXT("2"), TEXT("3"), TEXT("H") };
		const float Slot = 230.f * UI;
		const float Start = SX * 0.5f - Slot * 2.5f;
		const float BY = SY - Pad - 34.f * UI;
		for (int32 i = 0; i < 4; ++i)
		{
			const FCBAbilityDef& D = Player->Abilities->GetDef(i);
			const float Left = Player->Abilities->GetCooldownLeft(i);
			const float X = Start + Slot * i;
			const float Fill = Left > 0.f ? 1.f - Left / FMath::Max(0.1f, D.Cooldown) : 1.f;
			DrawRect(FLinearColor(D.Color.R, D.Color.G, D.Color.B, Left > 0.f ? 0.3f : 0.8f), X, BY + 20.f * UI, (Slot - 14.f * UI) * Fill, 2.f * UI);
			const FString Lv = i < 3 ? FString::Printf(TEXT(" %d"), Player->Abilities->GetLevel(i)) : FString();
			const bool bAimingThis = Player->Abilities->GetAimSlot() == i;
			DrawShadowed(FString::Printf(TEXT("[%s] %s%s"), Keys[i], *D.Name, *Lv), X, BY, bAimingThis ? FLinearColor(D.Color.R, D.Color.G, D.Color.B, 1.f) : (Left > 0.f ? Dim : White), Small, 1.05f * UI);
			if (Left > 0.f)
			{
				DrawShadowed(FString::Printf(TEXT("%.0f"), FMath::CeilToFloat(Left)), X, BY + 24.f * UI, Dim, Small, 1.f * UI);
			}
		}

		{
			// [B] radio fire support
			const float X = Start + Slot * 4.f;
			const float Left = Player->GetSupportCooldownLeft();
			const float Fill = Left > 0.f ? 1.f - Left / FMath::Max(0.1f, Player->GetSupportCooldownTotal()) : 1.f;
			const FLinearColor Amber(1.f, 0.72f, 0.25f, Left > 0.f ? 0.3f : 0.85f);
			DrawRect(Amber, X, BY + 20.f * UI, (Slot - 14.f * UI) * Fill, 2.f * UI);
			DrawShadowed(FString::Printf(TEXT("[B] %s"), *Player->GetSupportName()), X, BY, Left > 0.f ? Dim : FLinearColor(1.f, 0.85f, 0.5f, 1.f), Small, 1.05f * UI);
			if (Left > 0.f) DrawShadowed(FString::Printf(TEXT("%.0f"), FMath::CeilToFloat(Left)), X, BY + 24.f * UI, Dim, Small, 1.f * UI);
		}
		// radio subtitles (web ctx.say)
		const float RA = Player->GetRadioSubtitleAlpha();
		if (RA > 0.f)
		{
			const FString Line = FString::Printf(TEXT("%s:  \"%s\""), *Player->GetRadioSpeaker(), *Player->GetRadioText());
			const float W = FMath::Min(SX * 0.8f, (Line.Len() * 9.5f + 40.f) * UI);
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.45f * RA), SX * 0.5f - W * 0.5f, SY * 0.78f - 6.f * UI, W, 30.f * UI);
			DrawCentered(Line, SX * 0.5f, SY * 0.78f, FLinearColor(1.f, 0.9f, 0.6f, RA), Medium, 1.f * UI);
		}
		if (Player->IsJammed())
		{
			const float Blink = 0.6f + 0.4f * FMath::Sin(GetWorld()->GetTimeSeconds() * 10.f);
			DrawCentered(TEXT("TUTUKLUK!  [SOL TIK / R] temizle"), SX * 0.5f, SY * 0.5f + 70.f * UI, FLinearColor(1.f, 0.35f, 0.2f, Blink), Medium, 1.f * UI);
		}

		if (Player->Abilities->IsAiming())
		{
			const FCBAbilityDef& AD = Player->Abilities->GetDef(Player->Abilities->GetAimSlot());
			DrawCentered(AD.Name.ToUpper(), SX * 0.5f, SY * 0.5f + 62.f * UI, FLinearColor(AD.Color.R, AD.Color.G, AD.Color.B, 1.f), Medium, 1.f * UI);
			DrawCentered(AD.Desc, SX * 0.5f, SY * 0.5f + 86.f * UI, FLinearColor(1.f, 1.f, 1.f, 0.85f), Small, 1.05f * UI);
			DrawCentered(TEXT("hedefi fareyle se\u00E7  //  BIRAK ya da SOL TIK: at  //  SA\u011E TIK: iptal"), SX * 0.5f, SY * 0.5f + 40.f * UI, FLinearColor(1.f, 1.f, 1.f, 0.75f), Small, 1.1f * UI);
		}
		const FString ZoneHint = Player->Abilities->GetZoneHint(Player->GetActorLocation());
		if (!ZoneHint.IsEmpty()) DrawCentered(ZoneHint, SX * 0.5f, SY * 0.5f + 120.f * UI, FLinearColor(1.f, 0.95f, 0.8f, 0.8f), Small, 1.05f * UI);
		// active buffs (defensive ones show their damage reduction)
		TArray<TTuple<FString, float, FLinearColor>> Active;
		Player->Abilities->GetActiveBuffs(Active);
		float BY2 = BY - 34.f * UI;
		for (const TTuple<FString, float, FLinearColor>& B : Active)
		{
			const FLinearColor C(B.Get<2>().R, B.Get<2>().G, B.Get<2>().B, 0.95f);
			DrawCentered(FString::Printf(TEXT("%s  %.0f sn"), *B.Get<0>(), FMath::CeilToFloat(B.Get<1>())), SX * 0.5f, BY2, C, Small, 1.1f * UI);
			BY2 -= 18.f * UI;
		}
		const float ShoutAge = Player->Abilities->GetShoutAge();
		if (ShoutAge >= 0.f && ShoutAge < 2.5f && !Player->Abilities->GetShoutText().IsEmpty())
		{
			const FLinearColor C(1.f, 0.85f, 0.3f, FMath::Clamp(2.5f - ShoutAge, 0.f, 1.f));
			DrawCentered(Player->Abilities->GetShoutText(), SX * 0.5f, SY * 0.62f, C, Large, 1.f * UI);
		}
	}

	// ---- A19.4 grab / bite QTE ----
	if (Player->IsGrabbed() && !Player->IsDead())
	{
		const float G = Player->GetGrabEscape();
		DrawRect(FLinearColor(0.25f, 0.02f, 0.02f, 0.45f), 0.f, 0.f, SX, SY);
		DrawCentered(TEXT("ISIRILIYORSUN — Space / F!"), SX * 0.5f, SY * 0.42f, FLinearColor(1.f, 0.35f, 0.25f, 1.f), Large, 1.15f * UI);
		const float BW = 320.f * UI;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), SX * 0.5f - BW * 0.5f, SY * 0.5f, BW, 14.f * UI);
		DrawRect(FLinearColor(1.f, 0.55f, 0.15f, 0.95f), SX * 0.5f - BW * 0.5f, SY * 0.5f, BW * FMath::Clamp(G, 0.f, 1.f), 14.f * UI);
	}

	// ---- A17 Tab weapon wheel (A17.2 redesign: filled ring, slot info, centre read-out) ----
	if (Player->IsWeaponWheelOpen() || Player->GetWeaponWheelAlpha() > 0.02f)
	{
		const float A = Player->GetWeaponWheelAlpha();
		const TArray<FCBWeaponStats>& Ws = Player->GetWeapons();
		const int32 N = FMath::Max(1, Ws.Num());
		const int32 Hover = Player->GetWeaponWheelHover();
		const int32 Cur = Player->GetWeaponSlot();
		const float Cx = SX * 0.5f, Cy = SY * 0.5f;
		const float Pop = 1.f - FMath::Pow(1.f - FMath::Clamp(A, 0.f, 1.f), 3.f); // ease-out scale-in
		const float ROut = 250.f * UI * (0.9f + 0.1f * Pop), RIn = 118.f * UI * (0.9f + 0.1f * Pop);
		const float Gap = 1.6f; // degrees between slices

		auto Ring = [&](float R0, float R1, float D0, float D1, const FLinearColor& C)
		{
			const int32 Steps = FMath::Max(2, FMath::CeilToInt((D1 - D0) / 4.f));
			FCanvasTriangleItem Tri(FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector, GWhiteTexture);
			Tri.TriangleList.Reset();
			for (int32 k = 0; k < Steps; ++k)
			{
				const float T0 = FMath::DegreesToRadians(FMath::Lerp(D0, D1, float(k) / Steps));
				const float T1 = FMath::DegreesToRadians(FMath::Lerp(D0, D1, float(k + 1) / Steps));
				const FVector2D I0(Cx + FMath::Cos(T0) * R0, Cy + FMath::Sin(T0) * R0), O0(Cx + FMath::Cos(T0) * R1, Cy + FMath::Sin(T0) * R1);
				const FVector2D I1(Cx + FMath::Cos(T1) * R0, Cy + FMath::Sin(T1) * R0), O1(Cx + FMath::Cos(T1) * R1, Cy + FMath::Sin(T1) * R1);
				FCanvasUVTri T; T.V0_Color = T.V1_Color = T.V2_Color = C;
				T.V0_Pos = I0; T.V1_Pos = O0; T.V2_Pos = O1; Tri.TriangleList.Add(T);
				T.V0_Pos = I0; T.V1_Pos = O1; T.V2_Pos = I1; Tri.TriangleList.Add(T);
			}
			Tri.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Tri);
		};
		auto Kind = [](const FCBWeaponStats& W) -> const TCHAR*
		{
			switch (W.Archetype)
			{
			case ECBWeaponArchetype::Pistol: return TEXT("TABANCA");
			case ECBWeaponArchetype::SMG: return TEXT("HAFİF MAKİNELİ");
			case ECBWeaponArchetype::Shotgun: return TEXT("POMPALI");
			case ECBWeaponArchetype::Sniper: return TEXT("KESKİN NİŞANCI");
			case ECBWeaponArchetype::LMG: return TEXT("MAKİNELİ TÜFEK");
			case ECBWeaponArchetype::Carbine: return TEXT("KARABİNA");
			case ECBWeaponArchetype::Melee: return TEXT("YAKIN DÖVÜŞ");
			default: return TEXT("PİYADE TÜFEĞİ");
			}
		};

		// backdrop: darken + soft disc behind the ring so text reads over any scene
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.42f * A), 0.f, 0.f, SX, SY);
		Ring(0.f, ROut + 26.f * UI, 0.f, 360.f, FLinearColor(0.f, 0.f, 0.f, 0.35f * A));

		for (int32 i = 0; i < N; ++i)
		{
			const float D0 = -90.f + 360.f * float(i) / float(N) + Gap * 0.5f;
			const float D1 = -90.f + 360.f * float(i + 1) / float(N) - Gap * 0.5f;
			const float Dm = FMath::DegreesToRadians((D0 + D1) * 0.5f);
			const bool bHot = (i == Hover);
			const bool bCur = (i == Cur);
			const float R1 = ROut + (bHot ? 14.f * UI : 0.f);
			const FLinearColor Fill = bHot ? FLinearColor(0.93f, 0.63f, 0.17f, 0.92f * A)
				: (bCur ? FLinearColor(0.07f, 0.11f, 0.08f, 0.82f * A) : FLinearColor(0.045f, 0.05f, 0.055f, 0.8f * A));
			Ring(RIn, R1, D0, D1, Fill);
			// outer accent band / equipped band on the inner edge
			Ring(R1, R1 + 3.f * UI, D0, D1, bHot ? FLinearColor(1.f, 0.85f, 0.45f, A) : FLinearColor(0.6f, 0.6f, 0.55f, 0.25f * A));
			if (bCur) Ring(RIn, RIn + 4.f * UI, D0, D1, FLinearColor(0.35f, 1.f, 0.45f, 0.9f * A));

			const float Rm = (RIn + R1) * 0.5f;
			const float Lx = Cx + FMath::Cos(Dm) * Rm, Ly = Cy + FMath::Sin(Dm) * Rm;
			const FLinearColor Ink = bHot ? FLinearColor(0.06f, 0.04f, 0.02f, A) : FLinearColor(0.92f, 0.92f, 0.88f, 0.9f * A);
			const FLinearColor Sub = bHot ? FLinearColor(0.15f, 0.1f, 0.03f, 0.85f * A) : FLinearColor(0.75f, 0.75f, 0.7f, 0.6f * A);
			// slot number near the outer edge
			const float Nx = Cx + FMath::Cos(Dm) * (R1 - 20.f * UI), Ny = Cy + FMath::Sin(Dm) * (R1 - 20.f * UI);
			DrawText(FString::FromInt(i + 1), Sub, Nx - 4.f * UI, Ny - 7.f * UI, Small, UI);
			if (!Ws.IsValidIndex(i)) continue;
			const FCBWeaponStats& W = Ws[i];
			FString Label = W.Name;
			if (Label.Len() > 16) Label = Label.Left(15) + TEXT("…");
			const float NameScale = (N > 6 ? 0.82f : 0.95f) * UI;
			float TW = 0.f, TH = 0.f;
			GetTextSize(Label, TW, TH, Medium, NameScale);
			DrawText(Label, Ink, Lx - TW * 0.5f, Ly - TH * 0.75f, Medium, NameScale);
			const FString Ammo = W.bMelee ? FString(TEXT("—")) : FString::Printf(TEXT("%d / %d"), Player->GetSlotAmmo(i), Player->GetSlotReserve(i));
			GetTextSize(Ammo, TW, TH, Small, UI);
			DrawText(Ammo, Sub, Lx - TW * 0.5f, Ly + 6.f * UI, Small, UI);
		}

		// centre read-out for the highlighted weapon
		Ring(0.f, RIn - 8.f * UI, 0.f, 360.f, FLinearColor(0.02f, 0.025f, 0.03f, 0.9f * A));
		Ring(RIn - 10.f * UI, RIn - 8.f * UI, 0.f, 360.f, FLinearColor(0.93f, 0.63f, 0.17f, 0.6f * A));
		const int32 Show = Ws.IsValidIndex(Hover) ? Hover : Cur;
		if (Ws.IsValidIndex(Show))
		{
			const FCBWeaponStats& W = Ws[Show];
			const FLinearColor Amber(1.f, 0.72f, 0.25f, A);
			DrawCentered(Kind(W), Cx, Cy - 62.f * UI, FLinearColor(0.75f, 0.75f, 0.7f, 0.75f * A), Small, UI);
			FString Big = W.Name;
			if (Big.Len() > 18) Big = Big.Left(17) + TEXT("…");
			DrawCentered(Big, Cx, Cy - 44.f * UI, FLinearColor(1.f, 0.97f, 0.9f, A), Medium, 1.05f * UI);
			if (!W.bMelee)
			{
				const float BW = 120.f * UI, BX = Cx - BW * 0.5f + 18.f * UI;
				auto Bar = [&](const TCHAR* Lbl, float V, float RowY)
				{
					DrawText(Lbl, FLinearColor(0.7f, 0.7f, 0.66f, 0.8f * A), Cx - BW * 0.5f - 34.f * UI, RowY - 5.f * UI, Small, 0.85f * UI);
					DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.12f * A), BX, RowY, BW, 5.f * UI);
					DrawRect(Amber, BX, RowY, BW * FMath::Clamp(V, 0.05f, 1.f), 5.f * UI);
				};
				Bar(TEXT("HSR"), W.Damage * FMath::Max(1, W.Pellets) / 120.f, Cy - 8.f * UI);
				Bar(TEXT("HIZ"), W.RPM / 900.f, Cy + 8.f * UI);
				Bar(TEXT("ŞJR"), W.MagSize / 100.f, Cy + 24.f * UI);
				DrawCentered(FString::Printf(TEXT("%d / %d"), Player->GetSlotAmmo(Show), Player->GetSlotReserve(Show)), Cx, Cy + 40.f * UI, FLinearColor(0.9f, 0.9f, 0.85f, 0.85f * A), Small, UI);
			}
			if (Show == Cur) DrawCentered(TEXT("ELDE"), Cx, Cy + 58.f * UI, FLinearColor(0.35f, 1.f, 0.45f, 0.9f * A), Small, UI);
		}
		// pointer: where the mouse is steering
		const FVector2D Cursor = Player->GetWeaponWheelCursor();
		if (Cursor.Size() > 0.35f)
		{
			const float Ang = FMath::RadiansToDegrees(FMath::Atan2(Cursor.Y, Cursor.X));
			Ring(RIn - 7.f * UI, RIn - 1.f * UI, Ang - 9.f, Ang + 9.f, FLinearColor(1.f, 0.85f, 0.45f, A));
		}
		DrawCentered(TEXT("Fareyi kaydır / tekerlek · Tıkla veya Tab bırak = seç"), Cx, Cy + ROut + 42.f * UI, FLinearColor(0.9f, 0.9f, 0.85f, 0.7f * A), Small, UI);
	}

	// ---- interaction prompt (hold F) ----
	{
		const FString Prompt = Player->GetInteractPrompt();
		if (!Prompt.IsEmpty() && !Player->IsDead())
		{
			const float PY = SY * 0.62f;
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.45f), SX * 0.5f - 210.f * UI, PY - 6.f * UI, 420.f * UI, 28.f * UI);
			DrawCentered(Prompt, SX * 0.5f, PY, FLinearColor(1.f, 0.95f, 0.8f, 1.f), Medium, 1.2f * UI);
			const float IPr = Player->GetInteractProgress();
			if (IPr > 0.f)
			{
				const float IBW = 220.f * UI;
				DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), SX * 0.5f - IBW * 0.5f, PY + 26.f * UI, IBW, 5.f * UI);
				DrawRect(FLinearColor(1.f, 0.8f, 0.3f, 0.95f), SX * 0.5f - IBW * 0.5f, PY + 26.f * UI, IBW * FMath::Clamp(IPr, 0.f, 1.f), 5.f * UI);
			}
		}
	}

	// ---- hit marker ----
	{
		float Age = 99.f;
		const int32 HM = Player->GetHitMarker(Age);
		const float Life = HM == 2 ? 0.35f : 0.2f;
		if (HM >= 0 && Age < Life)
		{
			const float A = 1.f - Age / Life;
			const FLinearColor C = HM == 2 ? FLinearColor(1.f, 0.15f, 0.1f, A) : FLinearColor(1.f, 1.f, 1.f, A);
			const float In = (HM == 0 ? 7.f : 9.f) * UI, Out = (HM == 0 ? 15.f : 20.f) * UI + Age * 30.f * UI;
			const float Cx = SX * 0.5f, Cy = SY * 0.5f;
			for (int32 k = 0; k < 4; ++k)
			{
				const float Sx = (k & 1) ? 1.f : -1.f, Sy = (k & 2) ? 1.f : -1.f;
				DrawLine(Cx + Sx * In, Cy + Sy * In, Cx + Sx * Out, Cy + Sy * Out, C, (HM == 0 ? 2.f : 3.f) * UI);
			}
		}
	}

	// ---- tiny center dot (hip only) ----
	if (bShowCenterDot && !Player->IsAiming() && !Player->IsDead())
	{
		const float D = 3.f * UI;
		DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.55f), SX * 0.5f - D * 0.5f, SY * 0.5f - D * 0.5f, D, D);
	}

	// ---- A10B.2: ADS sight with fade (50ms) ----
	if (!Player->IsDead())
	{
		const float AimA = Player->GetAimAlpha();
		if (AimA > 0.001f)
		{
			// Fade in/out: 50ms = 0.05s -> sharp transition
			const float SightAlpha = FMath::Clamp(AimA * 20.f, 0.f, 1.f);
			if (SightAlpha > 0.01f)
			{
				const FCBWeaponStats& W = Player->GetWeapon();
				const float CX = SX * 0.5f;
				const float CY = SY * 0.5f;

				// Look up the gun model to check for real sights
				const FCBGunModel* Model = CBWeaponModels::Find(W.Variant, W.bMelee, static_cast<int32>(W.Archetype));
				FVector2D SightPos;
				const bool bHasRealSight = Model && CBWeaponModels::SightFor(Model->File, SightPos);

				if (bHasRealSight)
				{
					// Real model has iron sights / optic - draw a subtle reticle indicating the sight picture
					// Small circle at center with gap for front post
					const float R = 12.f * UI;
					const FLinearColor C(1.f, 1.f, 0.9f, 0.7f * SightAlpha);
					DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f * SightAlpha), CX - R - 1.f, CY - R - 1.f, (R * 2.f) + 2.f, (R * 2.f) + 2.f);
					// Circle outline
					for (float Ang = 0.f; Ang < 360.f; Ang += 15.f)
					{
						const float Rad = FMath::DegreesToRadians(Ang);
						const float X1 = CX + FMath::Cos(Rad) * (R * 0.7f);
						const float Y1 = CY + FMath::Sin(Rad) * (R * 0.7f);
						const float X2 = CX + FMath::Cos(Rad) * R;
						const float Y2 = CY + FMath::Sin(Rad) * R;
						DrawLine(X1, Y1, X2, Y2, C, 1.f * UI);
					}
					// Front post indicator (small dot at bottom of circle)
					DrawRect(FLinearColor(1.f, 0.1f, 0.05f, 0.9f * SightAlpha), CX - 1.5f * UI, CY + R * 0.85f, 3.f * UI, 3.f * UI);
				}
				else
				{
					// A10B.3: No real sight - draw simple red dot fallback
					const float DotSize = 4.f * UI;
					const FLinearColor RedDot(1.f, 0.15f, 0.08f, 0.95f * SightAlpha);
					DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f * SightAlpha), CX - DotSize - 1.f, CY - DotSize - 1.f, (DotSize * 2.f) + 2.f, (DotSize * 2.f) + 2.f);
					DrawRect(RedDot, CX - DotSize * 0.5f, CY - DotSize * 0.5f, DotSize, DotSize);
				}
			}
		}
	}

	// ---- announcements ----
	if (GM)
	{
		const float A = GM->GetAnnouncementAlpha();
		if (A > 0.f)
		{
			FLinearColor C = Player->IsDead() ? Red : White;
			C.A *= A;
			DrawCentered(GM->GetAnnouncement(), SX * 0.5f, SY * 0.3f, C, Large, 0.9f * UI);
		}
	}

	if (GM && GM->GetPickupNoteAge() < 2.5f && !GM->GetPickupNote().IsEmpty())
	{
		const float A = FMath::Clamp(2.5f - GM->GetPickupNoteAge(), 0.f, 1.f);
		DrawCentered(GM->GetPickupNote(), SX * 0.5f, SY * 0.7f, FLinearColor(1.f, 0.85f, 0.45f, A), Medium, UI);
	}
	if (Player->IsDead() && GM)
	{
		const float RL = GM->GetReviveLeft();
		if (RL >= 0.f) DrawCentered(FString::Printf(TEXT("AYA\u011EA KALKIYORSUN  %d"), FMath::CeilToInt(RL)), SX * 0.5f, SY * 0.3f + 48.f * UI, White, Medium, UI);
		else if (GM->IsRunOver()) DrawCentered(TEXT("[ENTER]  YEN\u0130DEN BA\u015ELA"), SX * 0.5f, SY * 0.3f + 48.f * UI, Dim, Medium, UI);
	}
}

void ACBHUD::DrawMarkers(ACBCharacter* Player, ACBGameMode* GM, float UI)
{
	APlayerController* PC = GetOwningPlayerController();
	if (!PC || !Player) return;
	const float SX = Canvas->ClipX;
	const float SY = Canvas->ClipY;
	UFont* Small = GEngine->GetSmallFont();

	auto Mark = [&](const FVector& World, const FString& Label, const FLinearColor& Col, float Progress)
	{
		FVector2D P;
		const bool bFront = PC->ProjectWorldLocationToScreen(World, P, true);
		const float Margin = 50.f * UI;
		bool bEdge = !bFront || P.X < Margin || P.X > SX - Margin || P.Y < Margin || P.Y > SY - Margin;
		if (bEdge)
		{
			// clamp to the screen edge in the direction of the target
			const FVector Local = PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraRotation().UnrotateVector(World - PC->PlayerCameraManager->GetCameraLocation()) : FVector::ForwardVector;
			FVector2D Dir(Local.Y, -Local.Z);
			if (Dir.IsNearlyZero()) Dir = FVector2D(0.f, 1.f);
			Dir.Normalize();
			const FVector2D C(SX * 0.5f, SY * 0.5f);
			const float Sx = (SX * 0.5f - Margin) / FMath::Max(0.001f, FMath::Abs(Dir.X));
			const float Sy = (SY * 0.5f - Margin) / FMath::Max(0.001f, FMath::Abs(Dir.Y));
			P = C + Dir * FMath::Min(Sx, Sy);
		}
		const float D = FVector::Dist(Player->GetActorLocation(), World) / 100.f;
		const float S = 8.f * UI;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), P.X - S * 0.5f - 1.f, P.Y - S * 0.5f - 1.f, S + 2.f, S + 2.f);
		DrawRect(Col, P.X - S * 0.5f, P.Y - S * 0.5f, S, S);
		DrawCentered(FString::Printf(TEXT("%s  %.0fm"), *Label, D), P.X, P.Y + 8.f * UI, FLinearColor(Col.R, Col.G, Col.B, 0.9f), Small, UI);
		if (Progress >= 0.f)
		{
			DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.15f), P.X - 30.f * UI, P.Y + 26.f * UI, 60.f * UI, 3.f * UI);
			DrawRect(Col, P.X - 30.f * UI, P.Y + 26.f * UI, 60.f * UI * FMath::Clamp(Progress, 0.f, 1.f), 3.f * UI);
		}
	};

	for (const FCBObjective& O : GM->GetObjectives())
	{
		if (!O.bActive) continue;
		if (O.Kind == CBObj::Sample && FVector::Dist(O.Location, Player->GetActorLocation()) > 2500.f) continue;
		float Prog = -1.f;
		if (O.MaxHp > 0.f) Prog = O.Hp / O.MaxHp;
		else if (O.Need > 1.f) Prog = O.Progress / O.Need;
		Mark(O.Location + FVector(0.f, 0.f, 180.f), O.Label, FLinearColor(O.Color.R, O.Color.G, O.Color.B, 1.f), Prog);
	}
	for (ACBZombie* Z : GM->GetMarkedZombies())
	{
		Mark(Z->GetActorLocation() + FVector(0.f, 0.f, 140.f * Z->GetActorScale3D().Z), Z->IsBoss() ? FString(TEXT("BOSS")) : FString(TEXT("HEDEF")), FLinearColor(1.f, 0.25f, 0.2f, 1.f), Z->GetHealthFraction());
	}
}
