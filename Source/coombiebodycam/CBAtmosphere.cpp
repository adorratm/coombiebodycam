#include "CBAtmosphere.h"

#include "CBGameMode.h"
#include "CBWeather.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "CBGraphics.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PointLight.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<float> CVarSunStep(TEXT("cb.sky.SunStep"), 0.5f, TEXT("the sun moves in steps of this many degrees (0 = every frame: all shadow maps are drawn anew in every frame)"));

ACBAtmosphere::ACBAtmosphere()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
}

void ACBAtmosphere::BeginPlay()
{
	Super::BeginPlay();
	BindScene();
	CaptureBases();

	if (!PreferredWeather.IsEmpty() && PreferredWeather != TEXT("none"))
	{
		const FString K = PreferredWeather.ToLower();
		if (K == TEXT("rain")) Weather = ECBWeatherState::Rain;
		else if (K == TEXT("snow")) Weather = ECBWeatherState::Snow;
		else if (K == TEXT("dust")) Weather = ECBWeatherState::Dust;
		else if (K == TEXT("ash")) Weather = ECBWeatherState::Ash;
		else Weather = ECBWeatherState::Cloudy;
	}
	WeatherFrom = WeatherTo = Weather;
	WeatherBlend = 1.f;
	NextWeatherAt = GetWorld()->GetTimeSeconds() + WeatherHoldSeconds * FMath::FRandRange(0.55f, 1.1f);
	SyncParticles();
	ApplyLighting(1.f);
}

void ACBAtmosphere::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bBasesCaptured) CaptureBases();

	if (ACBGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ACBGameMode>() : nullptr)
	{
		NightBias = GM->GetDarkness();
	}

	if (bAdvanceTime && DayLengthSeconds > 1.f)
	{
		// A27: the clock runs slowly by day and fast by night: 06-19 takes 3/4 of the cycle, 19-06 the rest
		const bool bDayHours = TimeOfDay >= 6.f && TimeOfDay < 19.f;
		const float HoursPerSecond = bDayHours ? 13.f / (DayLengthSeconds * 0.75f) : 11.f / (DayLengthSeconds * 0.25f);
		TimeOfDay = FMath::Fmod(TimeOfDay + HoursPerSecond * DeltaSeconds + 24.f, 24.f);
	}

	TickWeather(DeltaSeconds);
	ApplyLighting(FMath::Clamp(WeatherBlend, 0.f, 1.f));
}

void ACBAtmosphere::SetWeather(ECBWeatherState NewWeather, bool bInstant)
{
	if (bInstant)
	{
		Weather = WeatherFrom = WeatherTo = NewWeather;
		WeatherBlend = 1.f;
		SyncParticles();
		return;
	}
	if (NewWeather == WeatherTo) return;
	WeatherFrom = Weather;
	WeatherTo = NewWeather;
	WeatherBlend = 0.f;
	Weather = NewWeather;
	SyncParticles();
}

void ACBAtmosphere::SetPreferredWeather(const FString& Kind)
{
	PreferredWeather = Kind;
}

FString ACBAtmosphere::GetWeatherLabel() const
{
	switch (Weather)
	{
	case ECBWeatherState::Clear:  return TEXT("ACIK");
	case ECBWeatherState::Cloudy: return TEXT("BULUTLU");
	case ECBWeatherState::Foggy:  return TEXT("SIS");
	case ECBWeatherState::Rain:   return TEXT("YAGMUR");
	case ECBWeatherState::Storm:  return TEXT("FIRTINA");
	case ECBWeatherState::Snow:   return TEXT("KAR");
	case ECBWeatherState::Dust:   return TEXT("TOZ");
	case ECBWeatherState::Ash:    return TEXT("KUL");
	default: return TEXT("?");
	}
}

float ACBAtmosphere::GetDayFraction() const
{
	return FMath::Clamp(TimeOfDay / 24.f, 0.f, 1.f);
}

void ACBAtmosphere::BindScene()
{
	UWorld* World = GetWorld();
	if (!World || CBData::IsIndoor(World)) return;

	ADirectionalLight* Best = nullptr;
	float BestI = -1.f;
	for (TActorIterator<ADirectionalLight> It(World); It; ++It)
	{
		UDirectionalLightComponent* C = Cast<UDirectionalLightComponent>(It->GetLightComponent());
		const float I = C ? C->Intensity : 0.f;
		if (I > BestI) { BestI = I; Best = *It; }
	}
	SunActor = Best;
	Sun = Best ? Cast<UDirectionalLightComponent>(Best->GetLightComponent()) : nullptr;
	if (Sun.IsValid())
	{
		if (Sun->Mobility != EComponentMobility::Movable) Sun->SetMobility(EComponentMobility::Movable);
		Sun->SetAtmosphereSunLight(true);
		Sun->ForwardShadingPriority = 1;
		Sun->SetCastShadows(true);
		Sun->SetVisibility(true);
	}

	for (TActorIterator<ASkyLight> It(World); It; ++It)
	{
		Sky = It->GetLightComponent();
		if (Sky.IsValid())
		{
			if (Sky->Mobility != EComponentMobility::Movable) Sky->SetMobility(EComponentMobility::Movable);
			Sky->bRealTimeCapture = true;
			break;
		}
	}

	for (TActorIterator<AExponentialHeightFog> It(World); It; ++It)
	{
		Fog = It->GetComponent();
		break;
	}

	StreetLights.Reset();
	for (TActorIterator<APointLight> It(World); It; ++It)
	{
		if (UPointLightComponent* C = Cast<UPointLightComponent>(It->GetLightComponent()))
		{
			if (C->Mobility != EComponentMobility::Movable) C->SetMobility(EComponentMobility::Movable);
			C->SetVolumetricScatteringIntensity(0.22f); // A26: lamps were huge white balls in the fog
			StreetLights.Add(*It);
		}
	}

	for (TActorIterator<ACBWeather> It(World); It; ++It)
	{
		WeatherActor = *It;
		if (!PreferredWeather.IsEmpty() && PreferredWeather != TEXT("none")) break;
		if (!It->Kind.IsEmpty() && It->Kind != TEXT("none"))
		{
			PreferredWeather = It->Kind;
		}
		break;
	}
}

void ACBAtmosphere::CaptureBases()
{
	if (Sun.IsValid()) SunBaseIntensity = FMath::Max(6.f, Sun->Intensity);
	if (Sky.IsValid()) SkyBaseIntensity = FMath::Max(1.0f, Sky->Intensity);
	if (Fog.IsValid())
	{
		FogBaseDensity = FMath::Max(0.006f, Fog->FogDensity);
		FogBaseColor = Fog->FogInscatteringLuminance;
	}
	StreetBase.SetNum(StreetLights.Num());
	for (int32 i = 0; i < StreetLights.Num(); ++i)
	{
		APointLight* L = StreetLights[i].Get();
		UPointLightComponent* C = L ? Cast<UPointLightComponent>(L->GetLightComponent()) : nullptr;
		// weak web lamps still get a usable night pool after StreetMul (A12.5)
		StreetBase[i] = C ? FMath::Max(C->Intensity > 1.f ? C->Intensity : 160.f, 80.f) : 160.f;
	}
	bBasesCaptured = Sun.IsValid() || Sky.IsValid() || Fog.IsValid();
}

FLinearColor ACBAtmosphere::LerpColor(const FLinearColor& A, const FLinearColor& B, float T)
{
	return A + (B - A) * T;
}

void ACBAtmosphere::ApplyLighting(float Alpha)
{
	if (CBData::IsIndoor(GetWorld())) return; // A28: the building keeps its authored light
	const float Hour = TimeOfDay;
	// Elevation: +1 noon, 0 horizon, -1 midnight
	const float Elev = FMath::Sin((Hour / 24.f - 0.25f) * 2.f * PI);
	const float DayAmt = FMath::SmoothStep(-0.15f, 0.3f, Elev) /* full daylight from ~07:10 to ~16:50, was 08:15-15:45 */;
	const float NightAmt = 1.f - DayAmt;
	const float DuskAmt = FMath::Clamp(1.f - FMath::Abs(Elev) * 2.2f, 0.f, 1.f) * DayAmt;

	float Cloud = 0.f, RainW = 0.f, FogW = 0.f;
	auto Weight = [&](ECBWeatherState S, float W)
	{
		switch (S)
		{
		case ECBWeatherState::Clear:  break;
		case ECBWeatherState::Cloudy: Cloud += W * 0.55f; break;
		case ECBWeatherState::Foggy:  FogW += W; Cloud += W * 0.35f; break;
		case ECBWeatherState::Rain:   RainW += W; Cloud += W * 0.7f; break;
		case ECBWeatherState::Storm:  RainW += W * 1.35f; Cloud += W; FogW += W * 0.25f; break;
		case ECBWeatherState::Snow:   RainW += W * 0.55f; Cloud += W * 0.8f; FogW += W * 0.4f; break;
		case ECBWeatherState::Dust:   Cloud += W * 0.45f; FogW += W * 0.55f; break;
		case ECBWeatherState::Ash:    Cloud += W * 0.65f; FogW += W * 0.45f; break;
		}
	};
	Weight(WeatherFrom, 1.f - Alpha);
	Weight(WeatherTo, Alpha);

	const float Dark = FMath::Clamp(NightBias, 0.f, 1.f);
	// A12.1: readable blue-grey night — floor was ~0.02 and made the map pitch black
	const float SunMul = FMath::Clamp(FMath::Max(0.14f * NightAmt, DayAmt) * (1.f - Cloud * 0.55f) * (1.f - Dark * 0.75f), 0.1f, 1.2f);
	const float SkyMul = FMath::Clamp((0.28f + DayAmt * 0.85f) * (1.f - Cloud * 0.35f) * (1.f - Dark * 0.7f), 0.18f, 1.3f);

	const FLinearColor NoonSun(1.f, 0.96f, 0.88f);
	const FLinearColor DuskSun(1.f, 0.48f, 0.22f);
	const FLinearColor NightSun(0.55f, 0.65f, 1.f);
	FLinearColor SunCol = LerpColor(LerpColor(NightSun, NoonSun, DayAmt), DuskSun, DuskAmt);
	if (WeatherTo == ECBWeatherState::Ash || WeatherFrom == ECBWeatherState::Ash)
	{
		SunCol = LerpColor(SunCol, FLinearColor(1.f, 0.35f, 0.18f), 0.45f * Alpha);
	}
	else if (WeatherTo == ECBWeatherState::Dust || WeatherFrom == ECBWeatherState::Dust)
	{
		SunCol = LerpColor(SunCol, FLinearColor(1.f, 0.72f, 0.42f), 0.35f * Alpha);
	}

	const float Pitch = FMath::Lerp(18.f, -72.f, FMath::Clamp((Elev + 1.f) * 0.5f, 0.f, 1.f));
	const float Yaw = (Hour / 24.f) * 360.f + 35.f;

	if (Sun.IsValid())
	{
		// A36: the sun crept on in every frame, so every shadow map of the level was drawn anew in every frame.
		// It now moves in small steps; in between the shadow maps are kept.
		const FRotator Now = Sun->GetComponentRotation();
		const float StepDeg = CVarSunStep.GetValueOnGameThread();
		const bool bMove = StepDeg <= 0.f || FMath::Abs(FMath::FindDeltaAngleDegrees(static_cast<float>(Now.Yaw), Yaw)) >= StepDeg
			|| FMath::Abs(FMath::FindDeltaAngleDegrees(static_cast<float>(Now.Pitch), Pitch)) >= StepDeg;
		if (bMove)
		{
			if (SunActor.IsValid()) SunActor->SetActorRotation(FRotator(Pitch, Yaw, 0.f));
			else Sun->SetWorldRotation(FRotator(Pitch, Yaw, 0.f));
		}
		// night: keep a usable moon fill instead of crushing the directional to near-zero
		// A27: the maps' own sun value is a moon (0.9 - 2.3 lux), so noon looked like dusk. By day use real daylight,
		// weaker under rain clouds; the authored value stays the night look.
		const float NightLux = SunBaseIntensity * SunMul * (Elev < 0.f ? 0.85f : 1.f);
		const float DayLux = 9.f * (1.f - Cloud * 0.75f) * (1.f - Dark * 0.85f);
		Sun->SetIntensity(FMath::Lerp(NightLux, DayLux, DayAmt));
		Sun->SetLightColor(SunCol);
		Sun->SetVisibility(true);
	}

	// A27: rain fell out of a clear blue sky. Clouds thicken the haze and wash the blue out (no volumetric clouds: too dear)
	{
		static TWeakObjectPtr<USkyAtmosphereComponent> Air;
		if (!Air.IsValid() || Air->GetWorld() != GetWorld())
			for (TActorIterator<ASkyAtmosphere> It(GetWorld()); It; ++It) { Air = It->GetComponent(); break; }
		static float LastCloud = -1.f;
		static TWeakObjectPtr<USkyAtmosphereComponent> LastAir;
		const float C = FMath::Clamp(Cloud, 0.f, 1.f);
		if (Air.IsValid() && (LastAir != Air || FMath::Abs(C - LastCloud) > 0.01f))
		{
			LastAir = Air; LastCloud = C;
			Air->SetRayleighScatteringScale(FMath::Lerp(0.0331f, 0.009f, C));
			Air->SetMieScatteringScale(FMath::Lerp(0.004f, 0.06f, C));
			Air->SetMieAnisotropy(FMath::Lerp(0.8f, 0.35f, C));
		}
	}

	// A27: every map carries a moonlit HDRI dome; it hid the real sky all day long
	{
		static TWeakObjectPtr<UWorld> DomeWorld;
		static TArray<TWeakObjectPtr<AActor>> Domes;
		if (DomeWorld.Get() != GetWorld())
		{
			DomeWorld = GetWorld();
			Domes.Reset();
			for (TActorIterator<AActor> It(GetWorld()); It; ++It)
				if (It->GetClass()->GetName().Contains(TEXT("HDRIBackdrop"))) Domes.Add(*It);
		}
		for (const TWeakObjectPtr<AActor>& D : Domes)
			if (D.IsValid() && D->IsHidden() != (DayAmt > 0.12f)) D->SetActorHiddenInGame(DayAmt > 0.12f);
	}

	if (Sky.IsValid())
	{
		Sky->SetIntensity(FMath::Lerp(SkyBaseIntensity * SkyMul, FMath::Lerp(1.6f, 3.4f, FMath::Clamp(Cloud, 0.f, 1.f)) * (1.f - Dark * 0.7f), DayAmt) /* overcast: the light comes from the whole sky, not from the sun - facades were black */);
		const FLinearColor SkyTint = LerpColor(FLinearColor(0.12f, 0.15f, 0.26f), FLinearColor(0.92f, 0.96f, 1.f), DayAmt);
		Sky->SetLightColor(LerpColor(SkyTint, FLinearColor(0.35f, 0.32f, 0.3f), Cloud * 0.5f * (1.f - DayAmt)));
		const float Now = GetWorld()->GetTimeSeconds();
		if (Now >= SkyRecaptureAt)
		{
			Sky->RecaptureSky();
			SkyRecaptureAt = Now + 6.f;
		}
	}

	if (Fog.IsValid())
	{
		const float WeatherFog = 1.f + FogW * 1.8f + RainW * 0.9f + Cloud * 0.35f;
		// night fog used to double the blackout — keep some haze for beams, not a wall
		const float NightFog = 1.f + NightAmt * 0.25f + Dark * 0.55f;
		const float Dens = FMath::Clamp(FogBaseDensity * WeatherFog * NightFog, 0.004f, 0.045f);
		Fog->SetFogDensity(Dens);
		Fog->SetFogMaxOpacity(FMath::Clamp(0.48f + FogW * 0.25f + NightAmt * 0.08f, 0.35f, 0.85f));
		FLinearColor FogCol = LerpColor(FogBaseColor, FLinearColor(0.08f, 0.1f, 0.14f), NightAmt * 0.55f);
		FogCol = LerpColor(FogCol, FLinearColor(0.18f, 0.2f, 0.22f), Cloud * 0.4f);
		if (WeatherTo == ECBWeatherState::Dust || WeatherFrom == ECBWeatherState::Dust)
			FogCol = LerpColor(FogCol, FLinearColor(0.28f, 0.2f, 0.1f), 0.55f);
		if (WeatherTo == ECBWeatherState::Ash || WeatherFrom == ECBWeatherState::Ash)
			FogCol = LerpColor(FogCol, FLinearColor(0.16f, 0.1f, 0.08f), 0.55f);
		if (WeatherTo == ECBWeatherState::Snow || WeatherFrom == ECBWeatherState::Snow)
			FogCol = LerpColor(FogCol, FLinearColor(0.35f, 0.38f, 0.42f), 0.4f);
		// A27: the map fog colours are near black (night); daylight haze is bright and grey-blue, dimmed by clouds
		FogCol = LerpColor(FogCol, LerpColor(FLinearColor(0.42f, 0.5f, 0.6f), FLinearColor(0.34f, 0.36f, 0.39f), Cloud) * (1.f - Dark * 0.8f), DayAmt * 0.85f);
		Fog->SetFogInscatteringColor(FogCol);
		// volumetric fog follows the graphics preset: it is what makes the flashlight / muzzle light read as beams in the air
		const bool bVol = CBGraphics::VolumetricFog();
		if (Fog->bEnableVolumetricFog != bVol) Fog->SetVolumetricFog(bVol);
		if (bVol)
		{
			Fog->SetVolumetricFogScatteringDistribution(0.72f);
			Fog->SetVolumetricFogAlbedo(FColor(200, 205, 215));
			Fog->SetVolumetricFogExtinctionScale(FMath::Clamp(1.2f + FogW * 1.5f + RainW * 0.8f, 1.f, 4.f));
			Fog->SetVolumetricFogDistance(5000.f);
		}
	}

	// Street / local lights wake up as the sun dies (A12.5: brighter pools + occasional flicker).
	const float StreetMul = FMath::Clamp(NightAmt * 1.7f + Dark * 0.9f + (1.f - DayAmt) * 0.3f, 0.12f, 2.1f);
	const float NowSec = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	for (int32 i = 0; i < StreetLights.Num(); ++i)
	{
		APointLight* L = StreetLights[i].Get();
		UPointLightComponent* C = L ? Cast<UPointLightComponent>(L->GetLightComponent()) : nullptr;
		if (!C) continue;
		const float Base = StreetBase.IsValidIndex(i) ? StreetBase[i] : 40.f;
		float Flicker = 1.f;
		// ~1 in 4 lamps stutter like failing sodium / emergency lights (deterministic)
		if (NightAmt > 0.45f && (i % 4) == 1)
		{
			const float Pulse = FMath::Abs(FMath::Sin(NowSec * (3.1f + (i % 5) * 0.37f) + i * 1.7f));
			Flicker = 0.55f + 0.45f * Pulse;
			if (FMath::Sin(NowSec * 0.65f + i * 2.1f) > 0.93f) Flicker *= 0.18f;
		}
		C->SetIntensity(Base * StreetMul * Flicker * 0.6f); // A26
	}
}

void ACBAtmosphere::TickWeather(float Dt)
{
	if (WeatherBlend < 1.f)
	{
		WeatherBlend = FMath::Clamp(WeatherBlend + Dt / 8.f, 0.f, 1.f);
		if (WeatherBlend >= 1.f) WeatherFrom = WeatherTo;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	if (Now >= NextWeatherAt)
	{
		RollWeather();
		NextWeatherAt = Now + WeatherHoldSeconds * FMath::FRandRange(0.7f, 1.35f);
	}
}

void ACBAtmosphere::RollWeather()
{
	SetWeather(PickWeather(), false);
}

ECBWeatherState ACBAtmosphere::PickWeather() const
{
	if (CBData::IsIndoor(GetWorld())) return ECBWeatherState::Clear;
	const FString Pref = PreferredWeather.ToLower();
	const float R = FMath::FRand();

	if (Pref == TEXT("snow"))
	{
		if (R < 0.15f) return ECBWeatherState::Clear;
		if (R < 0.35f) return ECBWeatherState::Cloudy;
		if (R < 0.55f) return ECBWeatherState::Foggy;
		return ECBWeatherState::Snow;
	}
	if (Pref == TEXT("dust"))
	{
		if (R < 0.2f) return ECBWeatherState::Clear;
		if (R < 0.45f) return ECBWeatherState::Cloudy;
		return ECBWeatherState::Dust;
	}
	if (Pref == TEXT("ash"))
	{
		if (R < 0.15f) return ECBWeatherState::Cloudy;
		if (R < 0.35f) return ECBWeatherState::Foggy;
		return ECBWeatherState::Ash;
	}
	if (Pref == TEXT("rain"))
	{
		if (R < 0.12f) return ECBWeatherState::Clear;
		if (R < 0.3f) return ECBWeatherState::Cloudy;
		if (R < 0.45f) return ECBWeatherState::Foggy;
		if (R < 0.78f) return ECBWeatherState::Rain;
		return ECBWeatherState::Storm;
	}

	// Generic / none: light cycling for bodycam tension
	if (R < 0.28f) return ECBWeatherState::Clear;
	if (R < 0.48f) return ECBWeatherState::Cloudy;
	if (R < 0.62f) return ECBWeatherState::Foggy;
	if (R < 0.82f) return ECBWeatherState::Rain;
	if (R < 0.92f) return ECBWeatherState::Storm;
	return ECBWeatherState::Dust;
}

FString ACBAtmosphere::ParticleKind(ECBWeatherState S)
{
	switch (S)
	{
	case ECBWeatherState::Rain:
	case ECBWeatherState::Storm: return TEXT("rain");
	case ECBWeatherState::Snow:  return TEXT("snow");
	case ECBWeatherState::Dust:  return TEXT("dust");
	case ECBWeatherState::Ash:   return TEXT("ash");
	default: return TEXT("none");
	}
}

void ACBAtmosphere::SyncParticles()
{
	UWorld* World = GetWorld();
	if (!World) return;

	const FString Kind = ParticleKind(WeatherTo);
	if (!WeatherActor.IsValid())
	{
		for (TActorIterator<ACBWeather> It(World); It; ++It) { WeatherActor = *It; break; }
	}

	if (Kind == TEXT("none"))
	{
		if (WeatherActor.IsValid()) WeatherActor->SetKind(TEXT("none"));
		return;
	}

	if (!WeatherActor.IsValid())
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		WeatherActor = World->SpawnActor<ACBWeather>(FVector::ZeroVector, FRotator::ZeroRotator, P);
	}
	if (WeatherActor.IsValid())
	{
		if (WeatherTo == ECBWeatherState::Storm) WeatherActor->Count = 700;
		else if (WeatherTo == ECBWeatherState::Rain) WeatherActor->Count = 550;
		else WeatherActor->Count = 480;
		WeatherActor->SetKind(Kind);
	}
}
