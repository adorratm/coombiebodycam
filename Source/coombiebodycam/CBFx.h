// COOMBIE BODYCAM - lightweight ability VFX (glowing shapes + lights), no Niagara assets needed
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CBFx.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class UMaterialInstanceDynamic;

UENUM()
enum class ECBFxShape : uint8
{
	Sphere,
	Disc,
	Pillar,
	Beam
};

UCLASS()
class COOMBIEBODYCAM_API ACBFx : public AActor
{
	GENERATED_BODY()

public:
	ACBFx();
	virtual void Tick(float DeltaSeconds) override;

	/** Glow sphere / ground disc / vertical pillar. Radius & height in cm. */
	static ACBFx* Spawn(UWorld* World, ECBFxShape Shape, const FVector& Location, float StartRadius, float EndRadius, float Height,
		const FLinearColor& Color, float Duration, float LightIntensity = 0.f, AActor* Follow = nullptr);

	/** Thin glowing line between two points (tracers, lightning). */
	static ACBFx* SpawnBeam(UWorld* World, const FVector& From, const FVector& To, float Thickness, const FLinearColor& Color, float Duration, float LightIntensity = 0.f);

	/** Move / resize a persistent effect (beams that track the aim, follow zones). */
	void SetRadius(float Radius);

	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> Light;

private:
	void Setup(ECBFxShape InShape, float InStart, float InEnd, float InHeight, const FLinearColor& InColor, float InDuration, float InLight);
	void ApplyScale(float Radius);

	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MID;
	UPROPERTY() TWeakObjectPtr<AActor> FollowTarget;

	ECBFxShape Shape = ECBFxShape::Sphere;
	float StartRadius = 50.f;
	float EndRadius = 50.f;
	float Height = 10.f;
	float Duration = 0.5f;
	float Age = 0.f;
	float BaseLight = 0.f;
	FLinearColor Color = FLinearColor::White;
	bool bManualRadius = false;
};
