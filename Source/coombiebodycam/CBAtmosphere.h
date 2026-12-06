// COOMBIE BODYCAM - runtime day cycle + weather that drives sun / sky / fog / particles
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CBAtmosphere.generated.h"

class ACBWeather;
class ADirectionalLight;
class ASkyLight;
class AExponentialHeightFog;
class APointLight;
class UDirectionalLightComponent;
class USkyLightComponent;
class UExponentialHeightFogComponent;

UENUM(BlueprintType)
enum class ECBWeatherState : uint8
{
	Clear,
	Cloudy,
	Foggy,
	Rain,
	Storm,
	Snow,
	Dust,
	Ash
};

UCLASS()
class COOMBIEBODYCAM_API ACBAtmosphere : public AActor
{
	GENERATED_BODY()

public:
	ACBAtmosphere();

	/** Hours in [0, 24). Dawn ~6, noon ~12, dusk ~18. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "COOMBIE|Atmosphere") float TimeOfDay = 16.5f;
	/** Real seconds for a full 24h cycle. ~12 min default. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "COOMBIE|Atmosphere") float DayLengthSeconds = 720.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "COOMBIE|Atmosphere") bool bAdvanceTime = true;
	/** Seconds between weather rolls. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "COOMBIE|Atmosphere") float WeatherHoldSeconds = 90.f;
	/** Preferred particle weather from map data (rain/snow/dust/ash/none). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "COOMBIE|Atmosphere") FString PreferredWeather = TEXT("none");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "COOMBIE|Atmosphere") ECBWeatherState Weather = ECBWeatherState::Clear;
	/** Extra night pull from Darkness mode (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "COOMBIE|Atmosphere") float NightBias = 0.f;

	UFUNCTION(BlueprintCallable, Category = "COOMBIE|Atmosphere") void SetWeather(ECBWeatherState NewWeather, bool bInstant = false);
	UFUNCTION(BlueprintCallable, Category = "COOMBIE|Atmosphere") void SetPreferredWeather(const FString& Kind);
	UFUNCTION(BlueprintPure, Category = "COOMBIE|Atmosphere") float GetTimeOfDay() const { return TimeOfDay; }
	UFUNCTION(BlueprintPure, Category = "COOMBIE|Atmosphere") FString GetWeatherLabel() const;
	UFUNCTION(BlueprintPure, Category = "COOMBIE|Atmosphere") float GetDayFraction() const;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void BindScene();
	void CaptureBases();
	void ApplyLighting(float Alpha);
	void TickWeather(float Dt);
	void RollWeather();
	void SyncParticles();
	ECBWeatherState PickWeather() const;
	static FString ParticleKind(ECBWeatherState S);
	static FLinearColor LerpColor(const FLinearColor& A, const FLinearColor& B, float T);

	TWeakObjectPtr<ADirectionalLight> SunActor;
	TWeakObjectPtr<UDirectionalLightComponent> Sun;
	TWeakObjectPtr<USkyLightComponent> Sky;
	TWeakObjectPtr<UExponentialHeightFogComponent> Fog;
	TWeakObjectPtr<ACBWeather> WeatherActor;
	TArray<TWeakObjectPtr<APointLight>> StreetLights;

	float SunBaseIntensity = 10.f;
	float SkyBaseIntensity = 1.2f;
	float FogBaseDensity = 0.018f;
	FLinearColor FogBaseColor = FLinearColor(0.12f, 0.1f, 0.12f);
	TArray<float> StreetBase;

	float WeatherBlend = 1.f;
	ECBWeatherState WeatherFrom = ECBWeatherState::Clear;
	ECBWeatherState WeatherTo = ECBWeatherState::Clear;
	float NextWeatherAt = 0.f;
	float SkyRecaptureAt = 0.f;
	bool bBasesCaptured = false;
};
