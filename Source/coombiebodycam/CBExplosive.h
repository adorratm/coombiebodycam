// COOMBIE BODYCAM - shootable explosive barrel (web mapBuilder "explosive" props)
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CBExplosive.generated.h"

class UStaticMeshComponent;
class UStaticMesh;

UCLASS(Config = Game)
class COOMBIEBODYCAM_API ACBExplosive : public AActor
{
	GENERATED_BODY()

public:
	ACBExplosive();
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	UPROPERTY(EditAnywhere, Config, Category = "COOMBIE|Explosive") TSoftObjectPtr<UStaticMesh> BarrelMesh;
	UPROPERTY(EditAnywhere, Category = "COOMBIE|Explosive") float Health = 40.f;
	/** cm */
	UPROPERTY(EditAnywhere, Category = "COOMBIE|Explosive") float Radius = 520.f;
	UPROPERTY(EditAnywhere, Category = "COOMBIE|Explosive") float ZombieDamage = 320.f;
	UPROPERTY(EditAnywhere, Category = "COOMBIE|Explosive") float PlayerDamage = 38.f;

	UPROPERTY(VisibleAnywhere, Category = "COOMBIE|Explosive") TObjectPtr<UStaticMeshComponent> Mesh;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	void Explode();
	bool bExploded = false;
	bool bFuse = false;
	float FuseAt = 0.f;
	TWeakObjectPtr<AController> LastInstigator;
};
