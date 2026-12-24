#include "CBVfx.h"
#include "CBTypes.h"

#include "CBAudio.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/DecalComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	TMap<TWeakObjectPtr<UWorld>, TWeakObjectPtr<ACBVfx>> GVfx;

	UMaterialInterface* Mat(const TCHAR* Name)
	{
		const FString P = FString::Printf(TEXT("/Game/CB/Materials/%s.%s"), Name, Name);
		if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *P, nullptr, LOAD_NoWarn | LOAD_Quiet)) return M;
		return LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/CB/Materials/M_CB_FX.M_CB_FX"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	FLinearColor Lerp(const FLinearColor& A, const FLinearColor& B, float T) { return A + (B - A) * T; }
	float Rand(float A, float B) { return FMath::FRandRange(A, B); }
	FVector RandDir(float UpBias = 0.f)
	{
		FVector V = FMath::VRand();
		V.Z = FMath::Abs(V.Z) * UpBias + V.Z * (1.f - UpBias);
		return V.GetSafeNormal();
	}
}

ACBVfx::ACBVfx()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	SetCanBeDamaged(false);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	auto MakeISM = [this](const TCHAR* Name, UStaticMesh* M, bool bShadow)
	{
		UInstancedStaticMeshComponent* I = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		I->SetupAttachment(RootComponent);
		I->SetStaticMesh(M);
		I->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		I->SetCastShadow(bShadow);
		I->SetMobility(EComponentMobility::Movable);
		I->SetUsingAbsoluteLocation(true);
		I->SetUsingAbsoluteRotation(true);
		I->SetUsingAbsoluteScale(true);
		I->NumCustomDataFloats = 4;
		I->SetCanEverAffectNavigation(false);
		return I;
	};
	SmokeISM = MakeISM(TEXT("Smoke"), Plane.Object, false);
	FireISM = MakeISM(TEXT("Fire"), Plane.Object, false);
	GlowISM = MakeISM(TEXT("Glow"), Plane.Object, false);
	DebrisISM = MakeISM(TEXT("Debris"), Cube.Object, true);

	for (int32 i = 0; i < 8; ++i)
	{
		UPointLightComponent* L = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("Flash%d"), i));
		L->SetupAttachment(RootComponent);
		L->SetUsingAbsoluteLocation(true);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(0.f);
		L->SetCastShadows(false);
		L->SetVisibility(false);
		Lights.Add(L);
	}
	LightState.SetNum(8);
}

ACBVfx* ACBVfx::Get(const UObject* Ctx)
{
	UWorld* W = Ctx ? Ctx->GetWorld() : nullptr;
	if (!W) return nullptr;
	if (TWeakObjectPtr<ACBVfx>* F = GVfx.Find(W))
	{
		if (F->IsValid()) return F->Get();
	}
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACBVfx* V = W->SpawnActor<ACBVfx>(ACBVfx::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, P);
	if (V)
	{
		V->SmokeISM->SetMaterial(0, Mat(TEXT("M_CB_PSmoke")));
		V->FireISM->SetMaterial(0, Mat(TEXT("M_CB_PFire")));
		V->GlowISM->SetMaterial(0, Mat(TEXT("M_CB_PGlow")));
		V->DebrisISM->SetMaterial(0, Mat(TEXT("M_CB_PDebris")));
		V->ScorchMat = Mat(TEXT("M_CB_Scorch"));
		V->BloodMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/CB/Materials/M_CB_BloodDecal.M_CB_BloodDecal"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		GVfx.Add(W, V);
	}
	return V;
}

ACBVfx::FPart& ACBVfx::Add(ELayer L)
{
	// A23.3: safety cap per layer (sustained minigun fire into concrete would otherwise pile up chips)
	if (Parts[L].Num() >= 2500) Parts[L].RemoveAt(0, 250, EAllowShrinking::No);
	return Parts[L].AddDefaulted_GetRef();
}

void ACBVfx::Draw(ELayer L, const FVector& P, float Size, const FLinearColor& C, const FVector& Stretch, const FQuat& Rot, bool bFace)
{
	FDraw& D = Frame[L].AddDefaulted_GetRef();
	D.Pos = P;
	D.Rot = Rot;
	D.Scale = Stretch * (Size / 100.f);
	D.Color = C;
	D.bFace = bFace;
}

float ACBVfx::GroundAt(const FVector& P) const
{
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CBVfxGround), false);
	if (GetWorld()->LineTraceSingleByChannel(Hit, P + FVector(0.f, 0.f, 150.f), P - FVector(0.f, 0.f, 1500.f), ECC_Visibility, Q)) return Hit.ImpactPoint.Z;
	return P.Z - 100.f;
}

// ------------------------------------------------------------------ one-shots

void ACBVfx::Flash(const UObject* Ctx, const FVector& Loc, const FLinearColor& Color, float Candelas, float Radius, float Duration)
{
	ACBVfx* V = Get(Ctx);
	if (!V) return;
	const int32 i = V->NextLight++ % V->Lights.Num();
	UPointLightComponent* L = V->Lights[i];
	L->SetWorldLocation(Loc);
	L->SetLightColor(Color);
	L->SetAttenuationRadius(Radius);
	L->SetIntensity(Candelas * CBData::LightGain(V->GetWorld()));
	L->SetVisibility(true);
	const float Now = V->GetWorld()->GetTimeSeconds();
	V->LightState[i] = { Now, Now + Duration, Candelas };
}

void ACBVfx::Explosion(const UObject* Ctx, const FVector& Loc, float Radius, const FLinearColor& Tint, bool bScorch, bool bDebris)
{
	ACBVfx* V = Get(Ctx);
	if (!V) return;
	const float R = FMath::Max(80.f, Radius);
	const float Ground = V->GroundAt(Loc);
	const float S = FMath::Clamp(R / 300.f, 0.4f, 3.f);
	// fireball: hot sprites that grow fast and burn out
	for (int32 i = 0; i < FMath::RoundToInt(10 * S + 6); ++i)
	{
		FPart& P = V->Add(LFire);
		P.Pos = Loc + RandDir(0.6f) * R * Rand(0.f, 0.35f);
		P.Vel = RandDir(0.7f) * R * Rand(0.6f, 1.6f);
		P.Drag = 4.f;
		P.Gravity = -120.f; // rises
		P.Size = R * Rand(0.35f, 0.6f);
		P.Growth = R * 0.9f;
		P.Life = Rand(0.35f, 0.7f);
		P.Roll = Rand(0.f, 360.f);
		P.RollVel = Rand(-90.f, 90.f);
		P.C0 = FLinearColor(1.f, 0.85f, 0.55f) * 1.4f;
		P.C1 = Tint * 0.6f;
	}
	// thick smoke column that lingers
	for (int32 i = 0; i < FMath::RoundToInt(12 * S + 6); ++i)
	{
		FPart& P = V->Add(LSmoke);
		P.Pos = Loc + RandDir(0.5f) * R * Rand(0.f, 0.5f);
		P.Vel = RandDir(0.8f) * R * Rand(0.3f, 1.1f) + FVector(0.f, 0.f, R * 0.4f);
		P.Drag = 2.2f;
		P.Gravity = -60.f;
		P.Size = R * Rand(0.4f, 0.7f);
		P.Growth = R * Rand(0.4f, 0.8f);
		P.Life = Rand(2.5f, 5.f);
		P.Roll = Rand(0.f, 360.f);
		P.RollVel = Rand(-25.f, 25.f);
		P.C0 = FLinearColor(0.12f, 0.1f, 0.09f);
		P.C1 = FLinearColor(0.28f, 0.27f, 0.26f);
		P.Alpha = 0.85f;
	}
	// ground dust skirt
	Ring(Ctx, FVector(Loc.X, Loc.Y, Ground + 20.f), R * 0.8f, ECBVfxKind::Dust);
	// sparks
	for (int32 i = 0; i < FMath::RoundToInt(18 * S); ++i)
	{
		FPart& P = V->Add(LGlow);
		P.Pos = Loc;
		P.Vel = RandDir(0.5f) * Rand(600.f, 1500.f) * FMath::Sqrt(S);
		P.Gravity = 900.f;
		P.Drag = 1.2f;
		P.Size = Rand(6.f, 12.f);
		P.Life = Rand(0.4f, 1.1f);
		P.C0 = FLinearColor(1.f, 0.75f, 0.35f) * 6.f;
		P.C1 = FLinearColor(1.f, 0.3f, 0.05f) * 2.f;
		P.GroundZ = Ground;
		P.Stretch = FVector(0.25f, 1.f, 1.f);
	}
	if (bDebris)
	{
		for (int32 i = 0; i < FMath::RoundToInt(10 * S); ++i)
		{
			FPart& P = V->Add(LDebris);
			P.Pos = FVector(Loc.X, Loc.Y, Ground + 10.f) + RandDir(0.f) * R * 0.2f;
			P.Vel = RandDir(0.9f) * Rand(300.f, 900.f) * FMath::Sqrt(S);
			P.Gravity = 980.f;
			P.Size = Rand(3.f, 9.f);
			P.Life = Rand(2.f, 4.f);
			P.GroundZ = Ground;
			P.C0 = P.C1 = FLinearColor(0.05f, 0.045f, 0.04f);
			P.Spin = FQuat(FMath::VRand(), Rand(0.f, 6.f));
			P.Stretch = FVector(Rand(0.6f, 1.4f), Rand(0.6f, 1.4f), Rand(0.4f, 1.f));
		}
	}
	// A23.3: the first-frame flash ball, small fires that keep burning on the ground, embers drifting up
	{
		FPart& B = V->Add(LGlow);
		B.Pos = Loc + FVector(0.f, 0.f, R * 0.15f);
		B.Size = R * 0.85f;
		B.Growth = R * 1.5f;
		B.Life = 0.09f;
		B.C0 = FLinearColor(1.f, 0.9f, 0.7f) * 3.f;
		B.C1 = FLinearColor(1.f, 0.5f, 0.15f) * 0.5f;
	}
	for (int32 i = 0; i < FMath::RoundToInt(4 * S + 2); ++i)
	{
		FPart& Fl = V->Add(LFire);
		const FVector Off = RandDir(0.f) * R * Rand(0.15f, 0.65f);
		Fl.Pos = FVector(Loc.X + Off.X, Loc.Y + Off.Y, Ground + 12.f);
		Fl.Vel = FVector(0.f, 0.f, Rand(20.f, 50.f));
		Fl.Drag = 1.f;
		Fl.Gravity = -30.f;
		Fl.Size = Rand(20.f, 45.f) * FMath::Sqrt(S);
		Fl.Growth = 10.f;
		Fl.Life = Rand(1.5f, 3.f);
		Fl.Roll = Rand(0.f, 360.f);
		Fl.RollVel = Rand(-60.f, 60.f);
		Fl.C0 = FLinearColor(1.f, 0.7f, 0.3f) * 1.6f;
		Fl.C1 = FLinearColor(0.6f, 0.15f, 0.03f) * 0.5f;
	}
	for (int32 i = 0; i < FMath::RoundToInt(10 * S + 4); ++i)
	{
		FPart& Em = V->Add(LGlow);
		Em.Pos = Loc + RandDir(0.3f) * R * Rand(0.f, 0.5f);
		Em.Vel = FVector(Rand(-80.f, 80.f), Rand(-80.f, 80.f), Rand(120.f, 320.f));
		Em.Drag = 0.8f;
		Em.Gravity = -40.f;
		Em.Size = Rand(1.2f, 2.6f);
		Em.Life = Rand(1.8f, 3.8f);
		Em.C0 = FLinearColor(1.f, 0.6f, 0.2f) * 5.f;
		Em.C1 = FLinearColor(0.8f, 0.2f, 0.02f) * 0.6f;
	}
	Flash(Ctx, Loc + FVector(0.f, 0.f, 60.f), FLinearColor(1.f, 0.6f, 0.3f), 6000.f * S, R * 6.f, 0.45f);
	if (bScorch) Scorch(Ctx, FVector(Loc.X, Loc.Y, Ground), R * 0.7f);
}

void ACBVfx::EmitKind(const FVector& At, ECBVfxKind Kind, float Radius, int32 Count, bool bBurst)
{
	const float Ground = At.Z;
	for (int32 i = 0; i < Count; ++i)
	{
		const FVector2D D = FMath::RandPointInCircle(Radius);
		const FVector P0 = FVector(At.X + D.X, At.Y + D.Y, Ground);
		switch (Kind)
		{
		case ECBVfxKind::Fire:
		{
			FPart& P = Add(LFire);
			P.Pos = P0 + FVector(0.f, 0.f, Rand(5.f, 30.f));
			P.Vel = FVector(Rand(-20.f, 20.f), Rand(-20.f, 20.f), Rand(90.f, 200.f));
			P.Size = Rand(40.f, 80.f);
			P.Growth = -30.f;
			P.Life = Rand(0.5f, 0.9f);
			P.Roll = Rand(0.f, 360.f);
			P.RollVel = Rand(-60.f, 60.f);
			P.C0 = FLinearColor(1.f, 0.7f, 0.3f) * 1.5f;
			P.C1 = FLinearColor(0.9f, 0.15f, 0.02f) * 0.6f;
			if (FMath::FRand() < 0.35f)
			{
				FPart& S = Add(LSmoke);
				S.Pos = P.Pos + FVector(0.f, 0.f, 60.f);
				S.Vel = FVector(Rand(-15.f, 15.f), Rand(-15.f, 15.f), Rand(80.f, 150.f));
				S.Size = Rand(60.f, 100.f);
				S.Growth = 70.f;
				S.Life = Rand(1.5f, 2.5f);
				S.Roll = Rand(0.f, 360.f);
				S.C0 = S.C1 = FLinearColor(0.06f, 0.05f, 0.05f);
				S.Alpha = 0.6f;
			}
			break;
		}
		case ECBVfxKind::Toxic:
		case ECBVfxKind::Cryo:
		case ECBVfxKind::Smoke:
		case ECBVfxKind::Dust:
		case ECBVfxKind::Blood:
		case ECBVfxKind::Acid:
		{
			FPart& P = Add(LSmoke);
			P.Pos = P0 + FVector(0.f, 0.f, Rand(10.f, 60.f));
			P.Vel = FVector(Rand(-40.f, 40.f), Rand(-40.f, 40.f), Rand(5.f, 40.f));
			P.Drag = 0.8f;
			P.Size = Rand(90.f, 170.f) * (Kind == ECBVfxKind::Blood ? 0.5f : 1.f);
			P.Growth = 50.f;
			P.Life = Rand(1.6f, 3.f);
			P.Roll = Rand(0.f, 360.f);
			P.RollVel = Rand(-15.f, 15.f);
			P.Alpha = 0.55f;
			switch (Kind)
			{
			case ECBVfxKind::Toxic: P.C0 = FLinearColor(0.25f, 0.5f, 0.04f); P.C1 = FLinearColor(0.12f, 0.25f, 0.03f); P.Alpha = 0.5f; break;
			case ECBVfxKind::Cryo:  P.C0 = FLinearColor(0.7f, 0.85f, 1.f); P.C1 = FLinearColor(0.45f, 0.6f, 0.75f); P.Alpha = 0.4f; break;
			case ECBVfxKind::Dust:  P.C0 = FLinearColor(0.3f, 0.24f, 0.17f); P.C1 = FLinearColor(0.35f, 0.3f, 0.24f); P.Alpha = 0.6f; break;
			case ECBVfxKind::Blood: P.C0 = FLinearColor(0.25f, 0.01f, 0.01f); P.C1 = FLinearColor(0.12f, 0.f, 0.f); P.Life *= 0.4f; P.Alpha = 0.8f; break;
			case ECBVfxKind::Acid:  P.C0 = FLinearColor(0.45f, 0.75f, 0.05f); P.C1 = FLinearColor(0.2f, 0.35f, 0.02f); P.Life *= 0.6f; break;
			default:                P.C0 = FLinearColor(0.2f, 0.2f, 0.2f); P.C1 = FLinearColor(0.3f, 0.3f, 0.3f); break;
			}
			if (Kind == ECBVfxKind::Cryo && FMath::FRand() < 0.5f)
			{
				FPart& G = Add(LGlow);
				G.Pos = P0 + FVector(0.f, 0.f, Rand(20.f, 120.f));
				G.Vel = FVector(0.f, 0.f, Rand(-30.f, 30.f));
				G.Size = Rand(4.f, 9.f);
				G.Life = Rand(0.6f, 1.4f);
				G.C0 = G.C1 = FLinearColor(0.7f, 0.9f, 1.f) * 4.f;
			}
			if (Kind == ECBVfxKind::Toxic && FMath::FRand() < 0.25f)
			{
				FPart& G = Add(LGlow);
				G.Pos = P0 + FVector(0.f, 0.f, 10.f);
				G.Vel = FVector(0.f, 0.f, Rand(40.f, 90.f));
				G.Size = Rand(5.f, 10.f);
				G.Life = Rand(0.8f, 1.5f);
				G.C0 = FLinearColor(0.5f, 1.f, 0.1f) * 3.f;
				G.C1 = FLinearColor(0.2f, 0.5f, 0.02f);
			}
			break;
		}
		case ECBVfxKind::Heal:
		case ECBVfxKind::Holy:
		{
			FPart& G = Add(LGlow);
			G.Pos = P0 + FVector(0.f, 0.f, Rand(5.f, 40.f));
			G.Vel = FVector(Rand(-10.f, 10.f), Rand(-10.f, 10.f), Rand(70.f, 160.f));
			G.Size = Rand(8.f, 16.f);
			G.Life = Rand(0.9f, 1.6f);
			G.C0 = (Kind == ECBVfxKind::Heal ? FLinearColor(0.4f, 1.f, 0.55f) : FLinearColor(1.f, 0.85f, 0.4f)) * 4.f;
			G.C1 = G.C0 * 0.2f;
			break;
		}
		case ECBVfxKind::Shock:
		{
			FPart& G = Add(LGlow);
			G.Pos = P0 + FVector(0.f, 0.f, Rand(10.f, 80.f));
			G.Vel = RandDir(0.3f) * Rand(100.f, 400.f);
			G.Drag = 3.f;
			G.Size = Rand(6.f, 12.f);
			G.Life = Rand(0.15f, 0.35f);
			G.C0 = FLinearColor(0.6f, 0.85f, 1.f) * 8.f;
			G.C1 = FLinearColor(0.3f, 0.5f, 1.f);
			G.Stretch = FVector(0.3f, 1.f, 1.f);
			break;
		}
		}
	}
}

void ACBVfx::Burst(const UObject* Ctx, const FVector& Loc, ECBVfxKind Kind, float Radius, int32 Count)
{
	ACBVfx* V = Get(Ctx);
	if (!V) return;
	const int32 N = Count > 0 ? Count : FMath::Clamp(FMath::RoundToInt(Radius / 25.f), 6, 40);
	V->EmitKind(FVector(Loc.X, Loc.Y, V->GroundAt(Loc)), Kind, Radius, N, true);
	if (Kind == ECBVfxKind::Shock) Flash(Ctx, Loc, FLinearColor(0.5f, 0.75f, 1.f), 1500.f, Radius * 3.f, 0.2f);
	if (Kind == ECBVfxKind::Heal) Flash(Ctx, Loc, FLinearColor(0.4f, 1.f, 0.5f), 600.f, Radius * 2.f, 0.6f);
}

void ACBVfx::Ring(const UObject* Ctx, const FVector& Loc, float Radius, ECBVfxKind Kind)
{
	ACBVfx* V = Get(Ctx);
	if (!V) return;
	const int32 N = FMath::Clamp(FMath::RoundToInt(Radius / 30.f), 10, 40);
	for (int32 i = 0; i < N; ++i)
	{
		const float A = 2.f * PI * i / N;
		const FVector Dir(FMath::Cos(A), FMath::Sin(A), 0.f);
		FPart& P = V->Add(LSmoke);
		P.Pos = Loc + Dir * Radius * 0.15f;
		P.Vel = Dir * Radius * Rand(1.6f, 2.4f) + FVector(0.f, 0.f, Rand(10.f, 60.f));
		P.Drag = 3.f;
		P.Size = Rand(60.f, 110.f);
		P.Growth = 120.f;
		P.Life = Rand(0.9f, 1.6f);
		P.Roll = Rand(0.f, 360.f);
		P.Alpha = 0.5f;
		switch (Kind)
		{
		case ECBVfxKind::Cryo:  P.C0 = P.C1 = FLinearColor(0.7f, 0.85f, 1.f); break;
		case ECBVfxKind::Toxic: P.C0 = P.C1 = FLinearColor(0.3f, 0.55f, 0.05f); break;
		case ECBVfxKind::Heal:  P.C0 = P.C1 = FLinearColor(0.4f, 0.9f, 0.5f); P.Alpha = 0.35f; break;
		case ECBVfxKind::Shock: P.C0 = P.C1 = FLinearColor(0.5f, 0.7f, 1.f); P.Alpha = 0.35f; break;
		default:                P.C0 = FLinearColor(0.32f, 0.27f, 0.2f); P.C1 = FLinearColor(0.4f, 0.36f, 0.3f); break;
		}
	}
}

void ACBVfx::Lightning(const UObject* Ctx, const FVector& From, const FVector& To, const FLinearColor& Color, float Width)
{
	ACBVfx* V = Get(Ctx);
	if (!V) return;
	// jagged bolt: short streak particles along a randomised polyline
	const int32 Segs = FMath::Clamp(FMath::RoundToInt(FVector::Dist(From, To) / 60.f), 4, 40);
	FVector Prev = From;
	for (int32 s = 1; s <= Segs; ++s)
	{
		const float T = float(s) / Segs;
		FVector P = FMath::Lerp(From, To, T);
		if (s < Segs) P += FMath::VRand() * FMath::Min(40.f, FVector::Dist(From, To) * 0.06f);
		const int32 Dots = FMath::Max(2, FMath::RoundToInt(FVector::Dist(Prev, P) / 12.f));
		for (int32 d = 0; d < Dots; ++d)
		{
			FPart& G = V->Add(LGlow);
			G.Pos = FMath::Lerp(Prev, P, float(d) / Dots);
			G.Size = Width * Rand(2.5f, 4.f);
			G.Life = Rand(0.08f, 0.18f);
			G.C0 = Color * 10.f;
			G.C1 = Color * 2.f;
		}
		Prev = P;
	}
	Flash(Ctx, To, Color, 1200.f, 700.f, 0.12f);
}

void ACBVfx::Scorch(const UObject* Ctx, const FVector& Loc, float Radius, float Life)
{
	ACBVfx* V = Get(Ctx);
	if (!V || !V->ScorchMat) return;
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(V->ScorchMat, V);
	UDecalComponent* D = UGameplayStatics::SpawnDecalAtLocation(V, MID, FVector(80.f, Radius, Radius), Loc, FRotator(-90.f, FMath::FRandRange(0.f, 360.f), 0.f), Life);
	if (D) D->SetFadeOut(Life - 4.f, 4.f, false);
}

void ACBVfx::MuzzleSmoke(const UObject* Ctx, const FVector& Loc, const FVector& Dir)
{
	ACBVfx* V = Get(Ctx);
	if (!V) return;
	FPart& P = V->Add(LSmoke);
	P.Pos = Loc;
	P.Vel = Dir * Rand(60.f, 140.f) + FVector(0.f, 0.f, 30.f);
	P.Drag = 2.f;
	P.Size = Rand(10.f, 18.f);
	P.Growth = 40.f;
	P.Life = Rand(0.6f, 1.1f);
	P.Roll = Rand(0.f, 360.f);
	P.C0 = P.C1 = FLinearColor(0.45f, 0.45f, 0.45f);
	P.Alpha = 0.3f;
}

void ACBVfx::Impact(const UObject* Ctx, const FVector& Loc, const FVector& Normal, bool bFlesh)
{
	ACBVfx* V = Get(Ctx);
	if (!V) return;
	if (bFlesh)
	{
		for (int32 i = 0; i < 3; ++i)
		{
			FPart& P = V->Add(LSmoke);
			P.Pos = Loc;
			P.Vel = (Normal + FMath::VRand() * 0.6f).GetSafeNormal() * Rand(80.f, 220.f);
			P.Gravity = 300.f;
			P.Drag = 3.f;
			P.Size = Rand(10.f, 22.f);
			P.Growth = 30.f;
			P.Life = Rand(0.25f, 0.45f);
			P.Roll = Rand(0.f, 360.f);
			P.C0 = FLinearColor(0.3f, 0.01f, 0.01f);
			P.C1 = FLinearColor(0.15f, 0.f, 0.f);
			P.Alpha = 0.9f;
		}
		// A23.3: a wider, slower mist cloud and droplets that fall to the floor
		{
			FPart& M = V->Add(LSmoke);
			M.Pos = Loc;
			M.Vel = Normal * Rand(30.f, 70.f);
			M.Drag = 2.f;
			M.Gravity = 60.f;
			M.Size = Rand(24.f, 36.f);
			M.Growth = 45.f;
			M.Life = Rand(0.5f, 0.8f);
			M.Roll = Rand(0.f, 360.f);
			M.C0 = FLinearColor(0.22f, 0.01f, 0.01f);
			M.C1 = FLinearColor(0.1f, 0.f, 0.f);
			M.Alpha = 0.55f;
		}
		const float FleshGround = V->GroundAt(Loc);
		for (int32 i = 0; i < 6; ++i)
		{
			FPart& Dr = V->Add(LDebris);
			Dr.Pos = Loc;
			Dr.Vel = (Normal + FMath::VRand() * 0.7f).GetSafeNormal() * Rand(150.f, 380.f);
			Dr.Gravity = 980.f;
			Dr.Drag = 0.6f;
			Dr.Size = Rand(0.35f, 0.8f);
			Dr.Life = Rand(0.6f, 1.2f);
			Dr.GroundZ = FleshGround;
			Dr.C0 = Dr.C1 = FLinearColor(0.12f, 0.005f, 0.005f);
		}
		return;
	}
	FPart& D = V->Add(LSmoke);
	D.Pos = Loc;
	D.Vel = Normal * Rand(60.f, 140.f);
	D.Drag = 3.f;
	D.Size = Rand(12.f, 22.f);
	D.Growth = 50.f;
	D.Life = Rand(0.5f, 0.9f);
	D.Roll = Rand(0.f, 360.f);
	D.C0 = D.C1 = FLinearColor(0.35f, 0.32f, 0.28f);
	D.Alpha = 0.5f;
	// A23.3: a slower, bigger dust plume that lingers + chips that bounce off and drop; sparks only on some hits
	{
		FPart& D2 = V->Add(LSmoke);
		D2.Pos = Loc + Normal * 6.f;
		D2.Vel = Normal * Rand(20.f, 50.f) + FVector(0.f, 0.f, 15.f);
		D2.Drag = 1.5f;
		D2.Gravity = -10.f;
		D2.Size = Rand(20.f, 30.f);
		D2.Growth = 40.f;
		D2.Life = Rand(1.0f, 1.6f);
		D2.Roll = Rand(0.f, 360.f);
		D2.RollVel = Rand(-20.f, 20.f);
		D2.C0 = FLinearColor(0.4f, 0.37f, 0.33f);
		D2.C1 = FLinearColor(0.45f, 0.43f, 0.4f);
		D2.Alpha = 0.35f;
	}
	const float HardGround = V->GroundAt(Loc);
	for (int32 i = 0; i < 5; ++i)
	{
		FPart& Ch = V->Add(LDebris);
		Ch.Pos = Loc + Normal * 2.f;
		Ch.Vel = (Normal * 1.2f + FMath::VRand() * 0.8f).GetSafeNormal() * Rand(180.f, 520.f);
		Ch.Gravity = 980.f;
		Ch.Size = Rand(0.5f, 1.5f);
		Ch.Life = Rand(0.8f, 1.6f);
		Ch.GroundZ = HardGround;
		const float G = Rand(0.22f, 0.38f);
		Ch.C0 = Ch.C1 = FLinearColor(G, G * 0.95f, G * 0.88f);
		Ch.Spin = FQuat(FMath::VRand(), Rand(0.f, 6.f));
		Ch.Stretch = FVector(Rand(0.6f, 1.4f), Rand(0.6f, 1.4f), Rand(0.4f, 1.f));
	}
	if (FMath::FRand() > 0.5f) return; // concrete / dirt: no sparks every time
	for (int32 i = 0; i < 4; ++i)
	{
		FPart& G = V->Add(LGlow);
		G.Pos = Loc;
		G.Vel = (Normal + FMath::VRand() * 0.8f).GetSafeNormal() * Rand(300.f, 700.f);
		G.Gravity = 900.f;
		G.Size = Rand(2.f, 4.f);
		G.Life = Rand(0.1f, 0.25f);
		G.C0 = FLinearColor(1.f, 0.8f, 0.5f) * 6.f;
		G.C1 = FLinearColor(1.f, 0.4f, 0.1f);
		G.Stretch = FVector(0.3f, 1.f, 1.f);
	}
}

void ACBVfx::MuzzleBurst(const UObject* Ctx, const FVector& Loc, const FVector& Dir, const FLinearColor& Color, float Scale)
{
	ACBVfx* V = Get(Ctx);
	if (!V) return;
	const FVector D = Dir.GetSafeNormal();
	const FLinearColor Hot = FLinearColor(1.f, 0.85f, 0.6f) * 14.f;
	// core: a short hot blob just past the muzzle
	{
		FPart& C = V->Add(LGlow);
		C.Pos = Loc + D * 4.f * Scale;
		C.Vel = D * 60.f;
		C.Size = Rand(6.f, 9.f) * Scale;
		C.Life = 0.035f;
		C.C0 = Hot; C.C1 = Color * 4.f;
	}
	// forward tongue + side petals (velocity-stretched streaks)
	for (int32 i = 0; i < 5; ++i)
	{
		FPart& P = V->Add(LGlow);
		const FVector Side = (i == 0) ? D : (D * 0.35f + FMath::VRand().GetSafeNormal() * 0.9f).GetSafeNormal();
		P.Pos = Loc + D * 2.f * Scale;
		P.Vel = Side * Rand(500.f, 900.f) * Scale * (i == 0 ? 1.6f : 1.f);
		P.Drag = 18.f;
		P.Size = Rand(2.5f, 4.5f) * Scale;
		P.Life = Rand(0.03f, 0.05f);
		P.C0 = Hot * 0.8f; P.C1 = Color * 2.f;
		P.Stretch = FVector(0.35f, 1.f, 1.f);
	}
	// a few sparks that outlive the flash
	for (int32 i = 0; i < 3; ++i)
	{
		FPart& S = V->Add(LGlow);
		S.Pos = Loc;
		S.Vel = (D + FMath::VRand() * 0.35f).GetSafeNormal() * Rand(900.f, 1600.f);
		S.Gravity = 600.f;
		S.Size = Rand(0.8f, 1.4f);
		S.Life = Rand(0.08f, 0.16f);
		S.C0 = Hot; S.C1 = FLinearColor(1.f, 0.35f, 0.08f);
		S.Stretch = FVector(0.2f, 1.f, 1.f);
	}
}

void ACBVfx::BloodSplat(const UObject* Ctx, const FVector& Loc, const FVector& Normal, float Size, float Life)
{
	ACBVfx* V = Get(Ctx);
	if (!V || !V->BloodMat) return;
	// recycle: keep the scene to a bounded number of projected decals
	V->BloodDecals.RemoveAll([](const TWeakObjectPtr<UDecalComponent>& D) { return !D.IsValid(); });
	while (V->BloodDecals.Num() >= 96)
	{
		if (UDecalComponent* Old = V->BloodDecals[0].Get()) Old->DestroyComponent();
		V->BloodDecals.RemoveAt(0);
	}
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(V->BloodMat, V);
	MID->SetScalarParameterValue(TEXT("Seed"), Rand(0.f, 100.f));
	MID->SetScalarParameterValue(TEXT("Darkness"), Rand(0.6f, 1.f));
	FRotator R = (-Normal).Rotation();
	R.Roll = Rand(0.f, 360.f);
	if (UDecalComponent* D = UGameplayStatics::SpawnDecalAtLocation(V, MID, FVector(12.f, Size, Size), Loc, R, Life))
	{
		D->SetFadeOut(Life - 6.f, 6.f, false);
		D->SetFadeScreenSize(0.002f);
		V->BloodDecals.Add(D);
	}
}

void ACBVfx::BloodFromHit(const UObject* Ctx, const FVector& Loc, const FVector& ShotDir, const AActor* Victim, float Power)
{
	ACBVfx* V = Get(Ctx);
	if (!V || !V->BloodMat) return;
	UWorld* W = V->GetWorld();
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CBBlood), false);
	if (Victim) Q.AddIgnoredActor(Victim);
	FCollisionObjectQueryParams Static(ECC_WorldStatic);
	Static.AddObjectTypesToQuery(ECC_WorldDynamic);
	FHitResult H;
	// exit spatter: travels with the round, lands on the wall / floor behind
	const FVector Dir = (ShotDir + FMath::VRand() * 0.15f).GetSafeNormal();
	if (W->LineTraceSingleByObjectType(H, Loc, Loc + Dir * (220.f + 120.f * Power), Static, Q) && !Cast<APawn>(H.GetActor()))
		BloodSplat(Ctx, H.ImpactPoint, H.ImpactNormal, Rand(22.f, 40.f) * FMath::Sqrt(Power));
	// drips under the wound
	if (FMath::FRand() < 0.6f && W->LineTraceSingleByObjectType(H, Loc, Loc - FVector(0.f, 0.f, 260.f), Static, Q))
		BloodSplat(Ctx, H.ImpactPoint + FMath::VRand() * FVector(18.f, 18.f, 0.f), H.ImpactNormal, Rand(10.f, 20.f));
}

// ------------------------------------------------------------------ continuous

int32 ACBVfx::Emitter(const UObject* Ctx, const FVector& Loc, ECBVfxKind Kind, float Radius, float Duration, AActor* Follow)
{
	ACBVfx* V = Get(Ctx);
	if (!V) return 0;
	FEmit& E = V->Emitters.AddDefaulted_GetRef();
	E.Id = V->NextEmitterId++;
	E.Loc = FVector(Loc.X, Loc.Y, V->GroundAt(Loc));
	E.Kind = Kind;
	E.Radius = Radius;
	E.End = V->GetWorld()->GetTimeSeconds() + Duration;
	E.Follow = Follow;
	return E.Id;
}

void ACBVfx::StopEmitter(const UObject* Ctx, int32 Id)
{
	if (ACBVfx* V = Get(Ctx)) V->Emitters.RemoveAll([Id](const FEmit& E) { return E.Id == Id; });
}

void ACBVfx::MoveEmitter(const UObject* Ctx, int32 Id, const FVector& Loc)
{
	if (ACBVfx* V = Get(Ctx))
	{
		for (FEmit& E : V->Emitters) if (E.Id == Id) E.Loc = FVector(Loc.X, Loc.Y, V->GroundAt(Loc));
	}
}

void ACBVfx::Projectile(const UObject* Ctx, const FVector& From, const FVector& To, float FlightTime, float ArcHeight, ECBProjKind Kind, TFunction<void()> OnLand)
{
	ACBVfx* V = Get(Ctx);
	if (!V)
	{
		if (OnLand) OnLand();
		return;
	}
	FProj& P = V->Projs.AddDefaulted_GetRef();
	P.From = From;
	P.To = To;
	P.Start = V->GetWorld()->GetTimeSeconds();
	P.Dur = FMath::Max(0.05f, FlightTime);
	P.Arc = ArcHeight;
	P.Kind = Kind;
	P.OnLand = MoveTemp(OnLand);
}

// ------------------------------------------------------------------ tick

void ACBVfx::SyncLayer(ELayer L, UInstancedStaticMeshComponent* ISM, const FVector& Cam)
{
	TArray<FDraw>& F = Frame[L];
	const int32 Need = F.Num();
	int32 Have = ISM->GetInstanceCount();
	if (Have < Need)
	{
		TArray<FTransform> Add;
		Add.Init(FTransform(FQuat::Identity, FVector(0.f, 0.f, -100000.f), FVector::ZeroVector), Need - Have + 16);
		ISM->AddInstances(Add, false, true);
		Have = ISM->GetInstanceCount();
	}
	TArray<FTransform> Xf;
	Xf.SetNum(Have);
	float Custom[4];
	for (int32 i = 0; i < Have; ++i)
	{
		if (i < Need)
		{
			const FDraw& D = F[i];
			FQuat Q = D.Rot;
			const FVector ToCamRaw = Cam - D.Pos;
			const bool bBad = D.Pos.ContainsNaN() || D.Scale.ContainsNaN() || D.Pos.GetAbsMax() > 1.e7
				|| (D.bFace && ToCamRaw.SizeSquared() < 1.f);
			if (!bBad && D.bFace)
			{
				// plane normal (+Z) towards the camera, then the sprite's own roll
				Q = FRotationMatrix::MakeFromZ(ToCamRaw.GetSafeNormal()).ToQuat() * D.Rot;
			}
			if (!bBad && !Q.ContainsNaN() && Q.SizeSquared() > 1.e-6f)
			{
				Q.Normalize();
				Xf[i] = FTransform(Q, D.Pos, D.Scale);
				Custom[0] = D.Color.R; Custom[1] = D.Color.G; Custom[2] = D.Color.B; Custom[3] = D.Color.A;
			}
			else
			{
				// a particle sitting on the lens or with a broken frame: hide it instead of feeding NaNs to the renderer
				Xf[i] = FTransform(FQuat::Identity, FVector(0.f, 0.f, -100000.f), FVector::ZeroVector);
				Custom[0] = Custom[1] = Custom[2] = Custom[3] = 0.f;
			}
		}
		else
		{
			Xf[i] = FTransform(FQuat::Identity, FVector(0.f, 0.f, -100000.f), FVector::ZeroVector);
			Custom[0] = Custom[1] = Custom[2] = Custom[3] = 0.f;
		}
		ISM->SetCustomData(i, TArrayView<const float>(Custom, 4), false);
	}
	ISM->BatchUpdateInstancesTransforms(0, Xf, true, true, true);
	F.Reset();
}

void ACBVfx::Tick(float Dt)
{
	Super::Tick(Dt);
	UWorld* W = GetWorld();
	const float Now = W->GetTimeSeconds();
	FVector Cam = FVector::ZeroVector;
	if (APlayerController* PC = W->GetFirstPlayerController())
	{
		if (PC->PlayerCameraManager) Cam = PC->PlayerCameraManager->GetCameraLocation();
	}

	// emitters
	for (int32 i = Emitters.Num() - 1; i >= 0; --i)
	{
		FEmit& E = Emitters[i];
		if (Now >= E.End) { Emitters.RemoveAtSwap(i); continue; }
		if (E.Follow.IsValid()) E.Loc = E.Follow->GetActorLocation() - FVector(0.f, 0.f, 85.f);
		const float Area = FMath::Max(1.f, E.Radius / 100.f);
		const float Rate = (E.Kind == ECBVfxKind::Fire ? 22.f : (E.Kind == ECBVfxKind::Heal || E.Kind == ECBVfxKind::Holy ? 14.f : 7.f)) * FMath::Min(Area * Area, 12.f);
		E.Acc += Rate * Dt;
		const int32 N = FMath::FloorToInt(E.Acc);
		E.Acc -= N;
		if (N > 0) EmitKind(E.Loc, E.Kind, E.Radius, N, false);
	}

	// projectiles: draw body + trail, land
	for (int32 i = Projs.Num() - 1; i >= 0; --i)
	{
		FProj& P = Projs[i];
		const float T = FMath::Clamp((Now - P.Start) / P.Dur, 0.f, 1.f);
		FVector Pos = FMath::Lerp(P.From, P.To, T);
		Pos.Z += P.Arc * 4.f * T * (1.f - T);
		switch (P.Kind)
		{
		case ECBProjKind::Grenade:
		case ECBProjKind::Flask:
			Draw(LDebris, Pos, P.Kind == ECBProjKind::Grenade ? 7.f : 9.f, P.Kind == ECBProjKind::Grenade ? FLinearColor(0.08f, 0.1f, 0.06f) : FLinearColor(0.2f, 0.4f, 0.1f),
				FVector(1.f, 1.f, 1.4f), FQuat(FVector(1.f, 0.3f, 0.f).GetSafeNormal(), Now * 14.f), false);
			break;
		case ECBProjKind::Missile:
			Draw(LDebris, Pos, 14.f, FLinearColor(0.15f, 0.16f, 0.17f), FVector(4.f, 0.8f, 0.8f), FRotationMatrix::MakeFromX(P.To - P.From + FVector(0.f, 0.f, P.Arc * 4.f * (1.f - 2.f * T))).ToQuat(), false);
			Draw(LFire, Pos, 40.f, FLinearColor(1.f, 0.7f, 0.3f) * 3.f);
			break;
		case ECBProjKind::AcidGlob:
			Draw(LFire, Pos, 34.f, FLinearColor(0.45f, 1.f, 0.1f) * 2.f);
			break;
		case ECBProjKind::Bolt:
			Draw(LGlow, Pos, 30.f, FLinearColor(0.6f, 0.85f, 1.f) * 8.f);
			break;
		}
		if (Now >= P.NextTrail)
		{
			P.NextTrail = Now + (P.Kind == ECBProjKind::Missile ? 0.02f : 0.05f);
			FPart& S = Add(P.Kind == ECBProjKind::AcidGlob ? LFire : LSmoke);
			S.Pos = Pos;
			S.Vel = FMath::VRand() * 15.f;
			S.Size = P.Kind == ECBProjKind::Missile ? 45.f : 14.f;
			S.Growth = P.Kind == ECBProjKind::Missile ? 90.f : 25.f;
			S.Life = P.Kind == ECBProjKind::Missile ? 1.6f : 0.6f;
			S.Roll = Rand(0.f, 360.f);
			if (P.Kind == ECBProjKind::AcidGlob) { S.C0 = FLinearColor(0.4f, 0.9f, 0.05f); S.C1 = FLinearColor(0.1f, 0.3f, 0.f); S.Life = 0.35f; }
			else { S.C0 = FLinearColor(0.5f, 0.5f, 0.5f); S.C1 = FLinearColor(0.3f, 0.3f, 0.3f); S.Alpha = P.Kind == ECBProjKind::Missile ? 0.6f : 0.25f; }
		}
		if (T >= 1.f)
		{
			TFunction<void()> Cb = MoveTemp(P.OnLand);
			Projs.RemoveAtSwap(i);
			if (Cb) Cb();
		}
	}

	// particles
	for (int32 L = 0; L < LCount; ++L)
	{
		TArray<FPart>& A = Parts[L];
		for (int32 i = A.Num() - 1; i >= 0; --i)
		{
			FPart& P = A[i];
			P.Age += Dt;
			if (P.Age >= P.Life) { A.RemoveAtSwap(i); continue; }
			P.Vel *= FMath::Exp(-P.Drag * Dt);
			P.Vel.Z -= P.Gravity * Dt;
			P.Pos += P.Vel * Dt;
			if (P.Pos.Z < P.GroundZ)
			{
				P.Pos.Z = P.GroundZ;
				P.Vel = FVector(P.Vel.X * 0.4f, P.Vel.Y * 0.4f, -P.Vel.Z * 0.3f);
				P.Spin = FQuat::Identity;
			}
			P.Size = FMath::Max(1.f, P.Size + P.Growth * Dt);
			P.Roll += P.RollVel * Dt;
			const float T = P.Age / P.Life;
			FLinearColor C = Lerp(P.C0, P.C1, T);
			// quick fade in, long fade out
			const float Fade = FMath::Min(1.f, T * 8.f) * FMath::Clamp((1.f - T) * 1.6f, 0.f, 1.f);
			C.A = P.Alpha * Fade;
			if (L == LDebris)
			{
				const FQuat Rot = P.Spin * FQuat(FVector::UpVector, FMath::DegreesToRadians(P.Roll));
				P.Spin = P.Spin * FQuat(FVector(0.3f, 1.f, 0.2f).GetSafeNormal(), Dt * 8.f * (P.Vel.Size() > 30.f ? 1.f : 0.f));
				Draw(LDebris, P.Pos, P.Size, C, P.Stretch, Rot, false);
			}
			else if (P.Stretch.X < 0.99f && !P.Vel.IsNearlyZero(1.f) && (Cam - P.Pos).SizeSquared() > 1.f
				&& FMath::Abs(FVector::DotProduct(P.Vel.GetSafeNormal(), (Cam - P.Pos).GetSafeNormal())) < 0.97f)
			{
				// (a streak flying straight at / away from the camera has no stable frame: drawn as a sprite below)
				// streak: long axis along velocity, facing the camera
				const FVector Dir = P.Vel.GetSafeNormal();
				const FVector ToCam = (Cam - P.Pos).GetSafeNormal();
				FQuat Q = FRotationMatrix::MakeFromZY(ToCam, Dir).ToQuat();
				Q.Normalize();
				Draw((ELayer)L, P.Pos, P.Size, C, FVector(P.Stretch.X, 1.f + P.Vel.Size() * 0.004f, 1.f), Q, false);
			}
			else
			{
				Draw((ELayer)L, P.Pos, P.Size, C, FVector::OneVector, FQuat(FVector::UpVector, FMath::DegreesToRadians(P.Roll)), true);
			}
		}
	}

	SyncLayer(LSmoke, SmokeISM, Cam);
	SyncLayer(LFire, FireISM, Cam);
	SyncLayer(LGlow, GlowISM, Cam);
	SyncLayer(LDebris, DebrisISM, Cam);

	// flashes fade out
	for (int32 i = 0; i < Lights.Num(); ++i)
	{
		const FLight& S = LightState[i];
		if (S.End <= 0.f) continue;
		const float T = (Now - S.Start) / FMath::Max(0.01f, S.End - S.Start);
		if (T >= 1.f)
		{
			Lights[i]->SetVisibility(false);
			LightState[i].End = 0.f;
			continue;
		}
		Lights[i]->SetIntensity(S.Peak * CBData::LightGain(GetWorld()) * FMath::Square(1.f - T));
	}
}
