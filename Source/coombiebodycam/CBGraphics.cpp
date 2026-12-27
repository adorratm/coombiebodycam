#include "CBGraphics.h"

#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Engine/Engine.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	struct FPreset
	{
		const TCHAR* Name;
		const TCHAR* Hint;
		int32 Scal;          // sg.* level 0..4
		float ScreenPct;     // TSR input resolution
		int32 LumenDown;     // r.Lumen.ScreenProbeGather.DownsampleFactor (lower = sharper GI)
		int32 VolFog;        // 0/1
		int32 FogGrid;       // r.VolumetricFog.GridPixelSize (lower = sharper beams)
		int32 FogDepth;      // r.VolumetricFog.GridSizeZ
		int32 VsmBias;       // r.Shadow.Virtual.ResolutionLodBias*
		int32 TsrHistory;    // r.TSR.History.ScreenPercentage
	};

	const FPreset GPresets[CBGraphics::Count] =
	{
		{ TEXT("PERFORMANS"), TEXT("En yüksek FPS: %50 çözünürlükten TSR, sis ışını kapalı"), 1, 50.f, 64, 0, 16, 64, 2, 100 },
		{ TEXT("DENGELİ"),   TEXT("Yüksek FPS, fener ışını ve hacimsel sis açık"),                 2, 62.f, 32, 1, 16, 64, 1, 100 },
		{ TEXT("KALİTE"),    TEXT("Önerilen: Epic ayarlar, %77 TSR (yerel çözünürlüğe yakın)"), 3, 77.f, 16, 1, 12, 96, 1, 200 },
		{ TEXT("ULTRA"),     TEXT("RTX ışın izlemeli ışık ve yansıma, %77 TSR"),                                  3, 77.f, 16, 1, 8, 128, 0, 200 },
		{ TEXT("SİNEMATİK"), TEXT("En yüksek kalite: tam ışın izlemeli yansımalar (RTX); FPS düşer"),                                                   4, 85.f, 16, 1, 8, 128, 0, 200 },
	};

	void Set(const TCHAR* Name, const FString& Value)
	{
		if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Name))
			V->Set(*Value, ECVF_SetByCode); // same priority as the GameMode render budget, applied after it
	}
	void SetI(const TCHAR* Name, int32 V) { Set(Name, FString::FromInt(V)); }
	void SetF(const TCHAR* Name, float V) { Set(Name, FString::SanitizeFloat(V)); }

	int32 GLast = -1;
	bool GInMenu = false;
	bool GAuthored = false;
	TAutoConsoleVariable<int32> CVarAuthoredHrt(TEXT("cb.gfx.AuthoredHRT"), 0, TEXT("1 = hardware ray tracing on the hand-made maps too (Ultra / Cinematic), much slower"));

	FAutoConsoleCommand GPresetCmd(TEXT("cb.gfx.Preset"), TEXT("Graphics preset 0=Performance 1=Balanced 2=Quality 3=Ultra 4=Cinematic"),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			CBGraphics::Apply(Args.Num() > 0 ? FCString::Atoi(*Args[0]) : CBGraphics::Quality);
		}));
}

namespace CBGraphics
{
	const TCHAR* Name(int32 P) { return GPresets[FMath::Clamp(P, 0, Count - 1)].Name; }
	const TCHAR* Hint(int32 P) { return GPresets[FMath::Clamp(P, 0, Count - 1)].Hint; }

	int32 Current()
	{
		if (GLast >= 0) return GLast;
		int32 P = Quality;
		if (GConfig) GConfig->GetInt(TEXT("COOMBIE.Graphics"), TEXT("Preset"), P, GGameUserSettingsIni);
		return FMath::Clamp(P, 0, Count - 1);
	}

	bool VolumetricFog() { return !GInMenu && GPresets[Current()].VolFog != 0; }
	bool HardwareRayTracing() { return !GInMenu && Current() >= Ultra && (!GAuthored || CVarAuthoredHrt.GetValueOnGameThread() != 0); }
	void SetAuthoredMap(bool bAuthored) { GAuthored = bAuthored; }
	void SetInMenu(bool bMenu) { GInMenu = bMenu; }

	void Apply(int32 Preset)
	{
		Preset = FMath::Clamp(Preset, 0, Count - 1);
		const FPreset& P = GPresets[Preset];
		GLast = Preset;

		if (UGameUserSettings* S = GEngine ? GEngine->GetGameUserSettings() : nullptr)
		{
			S->SetOverallScalabilityLevel(P.Scal);
			S->SetVSyncEnabled(false);
			S->SetFrameRateLimit(0.f);
			S->SetResolutionScaleNormalized(1.f); // screen percentage below drives TSR instead
			S->ApplySettings(false);
			S->SaveSettings();
		}
		// temporal super resolution: render fewer pixels, reconstruct to native
		SetI(TEXT("r.AntiAliasingMethod"), 4);
		SetF(TEXT("r.ScreenPercentage"), P.ScreenPct);
		SetI(TEXT("r.TSR.History.ScreenPercentage"), P.TsrHistory);
		SetI(TEXT("r.Lumen.ScreenProbeGather.DownsampleFactor"), P.LumenDown);
		SetI(TEXT("r.VolumetricFog"), P.VolFog);
		SetI(TEXT("r.VolumetricFog.GridPixelSize"), P.FogGrid);
		SetI(TEXT("r.VolumetricFog.GridSizeZ"), P.FogDepth);
		SetI(TEXT("r.Shadow.Virtual.ResolutionLodBiasDirectional"), P.VsmBias);
		SetI(TEXT("r.Shadow.Virtual.ResolutionLodBiasLocal"), P.VsmBias);
		if (!GInMenu)
		{
			// Lumen GI + reflections from Kalite up; the cheaper presets keep SSR and no dynamic GI
			const bool bLumen = Preset >= Quality;
			SetI(TEXT("r.DynamicGlobalIlluminationMethod"), bLumen ? 1 : 0);
			SetI(TEXT("r.ReflectionMethod"), bLumen ? 1 : 2);
			SetI(TEXT("r.Lumen.DiffuseIndirect.Allow"), bLumen ? 1 : 0);
			SetI(TEXT("r.Lumen.Reflections.Allow"), bLumen ? 1 : 0);
			// A12.3: Ultra/Cinematic ask for hardware RT; GameMode budget will honour when not in menu
			const bool bHrt = HardwareRayTracing();
			SetI(TEXT("r.Lumen.HardwareRayTracing"), bHrt ? 1 : 0);
			// A26: 1 = reflections are lit at the hit point (the merged buildings have poor surface-cache coverage)
			SetI(TEXT("r.Lumen.HardwareRayTracing.LightingMode"), Preset >= Count - 1 ? 1 : 0);
			SetI(TEXT("r.RayTracing.ForceAllRayTracingEffects"), 0);
			SetI(TEXT("r.ShadowQuality"), Preset == Performance ? 3 : 5);
			SetI(TEXT("r.BloomQuality"), Preset == Performance ? 3 : 5);
			SetI(TEXT("r.EyeAdaptationQuality"), 2);
		}
		else SetI(TEXT("r.VolumetricFog"), 0);
		SetI(TEXT("t.MaxFPS"), 0);
		SetI(TEXT("r.VSync"), 0);
		if (GConfig)
		{
			GConfig->SetInt(TEXT("COOMBIE.Graphics"), TEXT("Preset"), Preset, GGameUserSettingsIni);
			GConfig->Flush(false, GGameUserSettingsIni);
		}
		UE_LOG(LogTemp, Log, TEXT("COOMBIE: graphics preset %d (%s) sp=%.0f"), Preset, P.Name, P.ScreenPct);
	}
}
