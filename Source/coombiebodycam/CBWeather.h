// COOMBIE BODYCAM - camera-following weather (rain / snow / dust / ash) from the web maps' "weather" field
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CBWeather.generated.h"

class UInstancedStaticMeshComponent;

UCLASS()
class COOMBIEBODYCAM_API ACBWeather : public AActor
{
	GENERATED_BODY()

public:
	ACBWeather();

	/** rain | snow | dust | ash | none */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "COOMBIE|Weather") FString Kind = TEXT("rain");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "COOMBIE|Weather") int32 Count = 600;
	/** half size of the box that follows the camera (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "COOMBIE|Weather") float Extent = 2200.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "COOMBIE|Weather") FVector Wind = FVector(120.f, 60.f, 0.f);

	UPROPERTY(VisibleAnywhere, Category = "COOMBIE|Weather") TObjectPtr<UInstancedStaticMeshComponent> Particles;

	/** Rebuild particle field for a new kind (rain|snow|dust|ash|none). */
	UFUNCTION(BlueprintCallable, Category = "COOMBIE|Weather") void SetKind(const FString& NewKind);

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void Rebuild();

	TArray<FVector> Offsets;
	TArray<float> Phase;
	TArray<FTransform> Xf;
	FVector Fall = FVector(0.f, 0.f, -1000.f);
	FVector Scale = FVector(0.004f, 0.004f, 0.55f);
	float Sway = 0.f;
	float NextFlash = 0.f;
	float FlashEnd = 0.f;
	TWeakObjectPtr<class UDirectionalLightComponent> Moon;
	float MoonBase = 0.f;
	bool bBuilt = false;
};
