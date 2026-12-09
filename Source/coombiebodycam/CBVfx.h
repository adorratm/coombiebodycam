// COOMBIE BODYCAM - lightweight CPU particle system for realistic-looking effects without Niagara assets:
// camera-facing smoke / fire / glow sprites (instanced, per-instance colour+alpha), tumbling debris,
// thrown projectiles with trails, light flashes and scorch decals. One actor per world (ACBVfx::Get).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CBVfx.generated.h"

class UInstancedStaticMeshComponent;
class UPointLightComponent;
class UMaterialInterface;

UENUM()
enum class ECBVfxKind : uint8
{
	Fire,        // molotov / burning ground
	Toxic,       // green gas
	Cryo,        // frost mist
	Heal,        // green motes
	Shock,       // electric sparks
	Smoke,       // grey smoke
	Dust,        // brown dust
	Blood,       // blood mist
	Acid,        // acid splash
	Holy         // golden motes (angels / buffs)
};

UENUM()
enum class ECBProjKind : uint8 { Grenade, Flask, Missile, AcidGlob, Bolt };

UCLASS()
class COOMBIEBODYCAM_API ACBVfx : public AActor
{
	GENERATED_BODY()

public:
	ACBVfx();
	virtual void Tick(float DeltaSeconds) override;

	static ACBVfx* Get(const UObject* WorldContext);

	// ---- one-shots ----
	static void Explosion(const UObject* Ctx, const FVector& Loc, float Radius, const FLinearColor& FireTint = FLinearColor(1.f, 0.45f, 0.12f), bool bScorch = true, bool bDebris = true);
	static void Burst(const UObject* Ctx, const FVector& Loc, ECBVfxKind Kind, float Radius, int32 Count = 0);
	static void Ring(const UObject* Ctx, const FVector& Loc, float Radius, ECBVfxKind Kind);
	static void Flash(const UObject* Ctx, const FVector& Loc, const FLinearColor& Color, float Candelas, float Radius, float Duration);
	static void Lightning(const UObject* Ctx, const FVector& From, const FVector& To, const FLinearColor& Color, float Width = 3.f);
	static void Scorch(const UObject* Ctx, const FVector& Loc, float Radius, float Life = 25.f);
	static void MuzzleSmoke(const UObject* Ctx, const FVector& Loc, const FVector& Dir);
	static void Impact(const UObject* Ctx, const FVector& Loc, const FVector& Normal, bool bFlesh);
	/** muzzle bloom: hot core + petals + sparks along the bore, one or two frames */
	static void MuzzleBurst(const UObject* Ctx, const FVector& Loc, const FVector& Dir, const FLinearColor& Color, float Scale = 1.f);
	/** wet blood decal projected onto the surface (Normal points out of it); oldest ones recycle */
	static void BloodSplat(const UObject* Ctx, const FVector& Loc, const FVector& Normal, float Size, float Life = 45.f);
	/** spatter behind a flesh hit (wall / floor along the shot) plus drips under the wound */
	static void BloodFromHit(const UObject* Ctx, const FVector& Loc, const FVector& ShotDir, const AActor* Victim, float Power = 1.f);

	// ---- continuous ----
	/** returns an id for StopEmitter; Follow keeps it on an actor */
	static int32 Emitter(const UObject* Ctx, const FVector& Loc, ECBVfxKind Kind, float Radius, float Duration, AActor* Follow = nullptr);
	static void StopEmitter(const UObject* Ctx, int32 Id);
	static void MoveEmitter(const UObject* Ctx, int32 Id, const FVector& Loc);

	/** visual projectile from A to B (game logic does its own timing); OnLand fires on arrival */
	static void Projectile(const UObject* Ctx, const FVector& From, const FVector& To, float FlightTime, float ArcHeight, ECBProjKind Kind, TFunction<void()> OnLand = nullptr);

	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> SmokeISM;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> FireISM;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> GlowISM;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> DebrisISM;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lights;

private:
	enum ELayer : uint8 { LSmoke, LFire, LGlow, LDebris, LCount };
	struct FPart
	{
		FVector Pos, Vel;
		float Size = 50.f, Growth = 0.f, Age = 0.f, Life = 1.f, Roll = 0.f, RollVel = 0.f;
		float Drag = 0.f, Gravity = 0.f, GroundZ = -1e9f;
		FLinearColor C0 = FLinearColor::White, C1 = FLinearColor::White;
		float Alpha = 1.f;
		FVector Stretch = FVector::OneVector; // debris / streaks
		FQuat Spin = FQuat::Identity;
	};
	struct FEmit
	{
		int32 Id = 0;
		FVector Loc;
		ECBVfxKind Kind;
		float Radius = 100.f, End = 0.f, Acc = 0.f;
		TWeakObjectPtr<AActor> Follow;
	};
	struct FProj
	{
		FVector From, To;
		float Start = 0.f, Dur = 1.f, Arc = 0.f, NextTrail = 0.f;
		ECBProjKind Kind;
		TFunction<void()> OnLand;
		int32 Slot = -1;
	};
	struct FLight { float Start = 0.f, End = 0.f, Peak = 0.f; };

	struct FDraw { FVector Pos; FQuat Rot; FVector Scale; FLinearColor Color; bool bFace; };
	FPart& Add(ELayer L);
	void Draw(ELayer L, const FVector& P, float Size, const FLinearColor& C, const FVector& Stretch = FVector::OneVector, const FQuat& Rot = FQuat::Identity, bool bFace = true);
	void EmitKind(const FVector& At, ECBVfxKind Kind, float Radius, int32 Count, bool bBurst);
	void SyncLayer(ELayer L, UInstancedStaticMeshComponent* ISM, const FVector& Cam);
	float GroundAt(const FVector& P) const;

	TArray<FPart> Parts[LCount];
	TArray<FDraw> Frame[LCount];
	TArray<FEmit> Emitters;
	TArray<FProj> Projs;
	TArray<FLight> LightState;
	int32 NextEmitterId = 1;
	int32 NextLight = 0;
	UPROPERTY() TObjectPtr<UMaterialInterface> ScorchMat;
	UPROPERTY() TObjectPtr<UMaterialInterface> BloodMat;
	UPROPERTY() TArray<TWeakObjectPtr<class UDecalComponent>> BloodDecals;
};
