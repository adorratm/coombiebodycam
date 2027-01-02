#include "CBCharacter.h"

#include "CBAbilityComponent.h"
#include "CBAnimInstance.h"
#include "CBAudio.h"
#include "Engine/GameInstance.h"
#include "CBFx.h"
#include "CBGameMode.h"
#include "CBOperatorKit.h"
#include "CBVfx.h"
#include "CBWeaponModels.h"
#include "CBSupport.h"
#include "CBDoor.h"
#include "CBInteractable.h"
#include "CBVehicleAssist.h"
#include "CBDroppedMag.h"
#include "CBPropActor.h"
#include "CBPlayerController.h"
#include "CBProfile.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"
#include "CBZombie.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
// sight point per character (WeaponRoot space); kept out of the header so Live Coding can patch it
static TMap<const ACBCharacter*, FVector> GAdsSightLocal;
static TAutoConsoleVariable<float> CVarAdsRelief(TEXT("cb.ads.EyeRelief"), 22.f, TEXT("cm the rear sight / eyepiece stays in front of the lens while aiming"));

/** A27: the ADS solver centred the sight but never asked how far away it is: on guns with the rear sight near the stock
 *  (Thompson, Uzi, nail gun) it ended up BEHIND the lens and only showed when the recoil threw the gun about.
 *  Returns the push along the view axis; smoothed, so the kick of a shot still comes through. */
static float CBAdsPush(const ACBCharacter* C, float SightAheadCm, float Aim, float Dt)
{
	static TMap<TWeakObjectPtr<const ACBCharacter>, float> Push;
	float& P = Push.FindOrAdd(C, 0.f);
	const float Want = FMath::Clamp(CVarAdsRelief.GetValueOnGameThread() - SightAheadCm, 0.f, 45.f);
	// A28: during the raise the push follows the gun at once (it used to arrive late: the gun jumped at the face and then
	// slid away again); smoothed only once the sights are up, where it would otherwise swallow the recoil.
	P = Aim < 0.97f ? Want : FMath::FInterpTo(P, Want, FMath::Max(Dt, 0.001f), 9.f);
	return P * Aim;
}
// no new grab until this time (after every grab, escaped or not) - keeps the latch rare
static TMap<const ACBCharacter*, float> GGrabImmuneUntil;
// A24.4: passive support on its own clock (CBSupport.cpp)
ACBSupport* CBCallPassiveSupport(ACBCharacter* InCaller, ECBSupportKind InKind, const FVector& InTarget);
static TMap<const ACBCharacter*, float> GNextPassiveSupport;
// A26: bodycam feel. The arms and gun lead, the chest camera follows; rounds go where the gun points.
static TAutoConsoleVariable<float> CVarFreeAim(TEXT("cb.cam.FreeAim"), 7.f, TEXT("degrees the gun may lead the chest camera (0 = off, camera and gun locked)"));
static TAutoConsoleVariable<float> CVarFreeAimLag(TEXT("cb.cam.FreeAimLag"), 8.5f, TEXT("how fast the chest camera catches up with the gun (higher = tighter)"));
static TAutoConsoleVariable<float> CVarLens(TEXT("cb.cam.Lens"), 0.2f, TEXT("wide-angle barrel distortion of the body camera, 0 = off"));
static TMap<const ACBCharacter*, FRotator> GGunLead;
static TWeakObjectPtr<UMaterialInstanceDynamic> GLensMID;
// A25.1: V is a buttstroke / pistol-whip or a front kick, picked when the strike starts
static TMap<const ACBCharacter*, bool> GShoveKick;
static void ViewBobOffsetForKick(ACBCharacter* C) { if (C) C->AddDashCameraKick(-6.f, 0.f); }
static bool CBTryStartSlide(ACBCharacter* C, bool bSprinting); // A25.2, defined with the parkour code
/** which strike comes in on its own for each operator and how often (0 = none: their aircraft already patrol) */
static bool CBPassiveSupportFor(ECBOperator Op, ECBSupportKind& OutKind, float& OutEvery)
{
	switch (Op)
	{
	case ECBOperator::Ironclad: OutKind = ECBSupportKind::Jet; OutEvery = 14.f; return true;       // jets bomb the crowd every few seconds
	case ECBOperator::Reis:     OutKind = ECBSupportKind::Siha; OutEvery = 16.f; return true;
	case ECBOperator::Havoc:    OutKind = ECBSupportKind::Artillery; OutEvery = 14.f; return true;
	case ECBOperator::Breaker:  OutKind = ECBSupportKind::Artillery; OutEvery = 16.f; return true;
	case ECBOperator::Kasap:    OutKind = ECBSupportKind::Heli; OutEvery = 26.f; return true;
	case ECBOperator::Spark:    OutKind = ECBSupportKind::Trafo; OutEvery = 16.f; return true;
	case ECBOperator::Tox:      OutKind = ECBSupportKind::Duster; OutEvery = 18.f; return true;
	case ECBOperator::Cadi:     OutKind = ECBSupportKind::Duster; OutEvery = 20.f; return true;
	case ECBOperator::Valkyrie: OutKind = ECBSupportKind::Supply; OutEvery = 40.f; return true;
	default: return false; // Warden (gunships), Ghost / Şahin (armed drone) keep their patrolling aircraft
	}
}
/** centre of the thickest zombie crowd 7-35 m from the operator; false if nobody worth a strike */
static bool CBPassiveStrikePoint(const ACBCharacter* C, FVector& Out)
{
	TArray<FVector> Pts;
	const FVector Me = C->GetActorLocation();
	for (TActorIterator<ACBZombie> It(C->GetWorld()); It; ++It)
	{
		if (It->IsDead()) continue;
		const float D = FVector::Dist2D(It->GetActorLocation(), Me);
		if (D > 700.f && D < 3500.f) Pts.Add(It->GetActorLocation());
	}
	int32 BestN = 0;
	for (const FVector& P : Pts)
	{
		int32 N = 0;
		FVector Sum = FVector::ZeroVector;
		for (const FVector& Q : Pts) if (FVector::Dist2D(P, Q) < 550.f) { ++N; Sum += Q; }
		if (N > BestN) { BestN = N; Out = Sum / N; }
	}
	return BestN >= 2;
}
// A23.2: recoil state per character (kept out of the header so Live Coding still works)
struct FCBRecoilState { int32 Burst = 0; float LastShot = -10.f; float Interval = 0.1f; FRotator Accum = FRotator::ZeroRotator; };
static TMap<const ACBCharacter*, FCBRecoilState> GRecoil;

// A23.5: optics. Model glass is opaque, so at full ADS the gun + arms are hidden and the HUD draws the sight picture
// instead (scope: black tube vignette + crosshair + real zoom; red-dot / reflex: dot + thin housing ring).
// 0 = iron sights (gun stays), 1 = red-dot / reflex / holo, 2 = magnified scope
static TMap<const ACBCharacter*, FString> GWeaponFile;
struct FCBOpticState { int32 Kind = 0; float Alpha = 0.f; bool bHidden = false; };
static TMap<const ACBCharacter*, FCBOpticState> GOptic;
static int32 CBOpticKindFor(const FString& File)
{
	static const TCHAR* Scopes[] = { TEXT("sfw_aug"), TEXT("sfw_g3"), TEXT("sfw_awm"), TEXT("sfw_sniper_hunting"), TEXT("sfw_lmg_m249"), TEXT("sfw_g36c") };
	static const TCHAR* Dots[] = { TEXT("sfw_ump"), TEXT("sfw_aa12"), TEXT("sfw_m32"), TEXT("sfw_vector"), TEXT("sfw_smg_mp7"), TEXT("sfw_p90") };
	for (const TCHAR* N : Scopes) if (File.Equals(N, ESearchCase::IgnoreCase)) return 2;
	for (const TCHAR* N : Dots) if (File.Equals(N, ESearchCase::IgnoreCase)) return 1;
	return 0;
}
/** read by the HUD (no header change): which sight picture to draw and how far in (0..1) */
int32 CBGetOpticOverlay(const ACBCharacter* C, float& OutAlpha)
{
	const FCBOpticState* O = GOptic.Find(C);
	OutAlpha = O ? O->Alpha : 0.f;
	return O && O->Alpha > 0.01f ? O->Kind : 0;
}

// A24.1: ADS stays in the bodycam - no sight picture, no hidden gun. The gun just comes up to the eye with a mild zoom.
// Optic models (opaque glass) are held a little under the eye line so the housing never fills the view.
static TAutoConsoleVariable<float> CVarAdsZoom(TEXT("cb.ads.Zoom"), 0.5f, TEXT("ADS zoom: 0 = none, 1 = full AimFOV (rifles; pistols less, bolt snipers more)"));
static TAutoConsoleVariable<float> CVarAdsDropDot(TEXT("cb.ads.DropDot"), 3.2f, TEXT("cm the red-dot/reflex sight sits under the eye line while aiming"));
static TAutoConsoleVariable<float> CVarAdsDropScope(TEXT("cb.ads.DropScope"), 5.5f, TEXT("cm the scope sits under the eye line while aiming"));
static float CBAdsDrop(const ACBCharacter* C)
{
	const FCBOpticState* O = GOptic.Find(C);
	const int32 K = O ? O->Kind : 0;
	return K == 2 ? CVarAdsDropScope.GetValueOnGameThread() : (K == 1 ? CVarAdsDropDot.GetValueOnGameThread() : 0.f);
}

static TAutoConsoleVariable<FString> CVarFPShoulder(TEXT("cb.fp.Shoulder"), TEXT(""), TEXT("camera-space shoulder line x,y,z (cm)"));
static TAutoConsoleVariable<float> CVarFPScale(TEXT("cb.fp.Scale"), 0.f, TEXT("first-person arms scale (0 = config)"));
static TAutoConsoleVariable<FString> CVarFPHold(TEXT("cb.fp.Hold"), TEXT(""), TEXT("extra hip-hold offset x,y,z (cm, camera space)"));
static TAutoConsoleVariable<FString> CVarFPHoldRot(TEXT("cb.fp.HoldRot"), TEXT(""), TEXT("extra hip-hold rotation pitch,yaw,roll"));
static TAutoConsoleVariable<FString> CVarFPAds(TEXT("cb.fp.Ads"), TEXT(""), TEXT("extra ADS offset x,y,z (cm)"));
static TAutoConsoleVariable<int32> CVarFPForceAim(TEXT("cb.fp.ForceAim"), 0, TEXT("hold ADS (for checking sights)"));
static TAutoConsoleVariable<int32> CVarFPDebug(TEXT("cb.fp.Debug"), 0, TEXT("draw IK targets"));
#include "AnimationRuntime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "CBZombie.h"

#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "TimerManager.h"
#include "DrawDebugHelpers.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/LocalPlayer.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Engine/DirectionalLight.h"
#include "Components/LightComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NavigationInvokerComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "UObject/ConstructorHelpers.h"

#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

static TAutoConsoleVariable<float> CVarDebugLean(TEXT("cb.debug.Lean"), 0.f, TEXT("force lean (-1..1) for testing"));
static TAutoConsoleVariable<int32> CVarMuzzleFx(TEXT("cb.fx.Muzzle"), 1, TEXT("muzzle bloom sprites"));
static TAutoConsoleVariable<int32> CVarDebugShots(TEXT("cb.debug.Shots"), 0, TEXT("draw bullet impacts"));

ACBCharacter::ACBCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(36.f, 90.f);
	bUseControllerRotationYaw = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->MaxWalkSpeed = WalkSpeed;
	Move->MaxWalkSpeedCrouched = 130.f;
	Move->GetNavAgentPropertiesRef().bCanCrouch = true;
	Move->BrakingDecelerationWalking = 1200.f; // A26: a loaded man takes a step to stop
	Move->GroundFriction = 7.f;
	Move->MaxAcceleration = 1050.f;
	Move->JumpZVelocity = 360.f;
	Move->AirControl = 0.12f;
	// A15.6: auto step onto clutter ≤45 cm; taller low cover uses TryVault on Space
	Move->MaxStepHeight = 45.f;
	Move->SetWalkableFloorAngle(50.f);

	GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -90.f));
	GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	BodycamRig = CreateDefaultSubobject<USceneComponent>(TEXT("BodycamRig"));
	BodycamRig->SetupAttachment(GetCapsuleComponent());
	BodycamRig->SetRelativeLocation(RigBaseOffset);

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("BodycamCamera"));
	Camera->SetupAttachment(BodycamRig);
	Camera->bUsePawnControlRotation = false;
	Camera->SetFieldOfView(BaseFOV);

	WeaponRoot = CreateDefaultSubobject<USceneComponent>(TEXT("WeaponRoot"));
	WeaponRoot->SetupAttachment(Camera);
	WeaponRoot->SetRelativeLocation(WeaponHipOffset);

	auto SetupFPMesh = [](UStaticMeshComponent* C)
	{
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->SetGenerateOverlapEvents(false);
	};

	WeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeaponMesh"));
	WeaponMesh->SetupAttachment(WeaponRoot);
	SetupFPMesh(WeaponMesh);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));

	FPArms = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FPArms"));
	FPArms->SetupAttachment(Camera);
	FPArms->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FPArms->SetGenerateOverlapEvents(false);
	FPArms->SetCastShadow(false);
	FPArms->bCastDynamicShadow = false;
	FPArms->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	FPArms->SetVisibility(false);

	FPKit = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FPKit"));
	FPKit->SetupAttachment(Camera);
	FPKit->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FPKit->SetGenerateOverlapEvents(false);
	FPKit->SetCastShadow(false);
	FPKit->bCastDynamicShadow = false;
	FPKit->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	FPKit->SetVisibility(false);
	FPKit->LightingChannels.bChannel1 = true;
	FPArms->LightingChannels.bChannel1 = true;
	WeaponMesh->LightingChannels.bChannel1 = true;
	ViewLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("ViewLight"));
	ViewLight->SetupAttachment(Camera);
	ViewLight->SetRelativeLocation(FVector(-10.f, -25.f, 25.f));
	ViewLight->SetIntensityUnits(ELightUnits::Candelas);
	ViewLight->SetIntensity(0.35f);
	ViewLight->SetAttenuationRadius(150.f);
	ViewLight->SetCastShadows(false);
	ViewLight->LightingChannels.bChannel0 = false;
	ViewLight->LightingChannels.bChannel1 = true;
	ViewLight->SetLightColor(FLinearColor(0.85f, 0.9f, 1.f));

	FPProp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FPProp"));
	FPProp->SetupAttachment(Camera);
	SetupFPMesh(FPProp);
	if (CubeMesh.Succeeded()) { FPProp->SetStaticMesh(CubeMesh.Object); PropCube = CubeMesh.Object; }
	FPProp->SetVisibility(false);
	HeldGear = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeldGear"));
	HeldGear->SetupAttachment(Camera);
	SetupFPMesh(HeldGear);
	HeldGear->LightingChannels.bChannel1 = true;
	HeldGear->SetVisibility(false);
	MagMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MagMesh"));
	MagMesh->SetupAttachment(WeaponMesh);
	SetupFPMesh(MagMesh);
	MagMesh->LightingChannels.bChannel1 = true;
	MagMesh->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	PlaceholderBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlaceholderBody"));
	PlaceholderBody->SetupAttachment(WeaponRoot);
	SetupFPMesh(PlaceholderBody);
	PlaceholderBarrel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlaceholderBarrel"));
	PlaceholderBarrel->SetupAttachment(WeaponRoot);
	SetupFPMesh(PlaceholderBarrel);
	if (CubeMesh.Succeeded())
	{
		PlaceholderBody->SetStaticMesh(CubeMesh.Object);
		PlaceholderBody->SetRelativeScale3D(FVector(0.42f, 0.045f, 0.085f));
		PlaceholderBody->SetRelativeLocation(FVector(4.f, 0.f, -1.f));
	}
	if (CylMesh.Succeeded())
	{
		PlaceholderBarrel->SetStaticMesh(CylMesh.Object);
		PlaceholderBarrel->SetRelativeScale3D(FVector(0.022f, 0.022f, 0.26f));
		PlaceholderBarrel->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
		PlaceholderBarrel->SetRelativeLocation(FVector(34.f, 0.f, 1.5f));
	}

	// Separate rotating barrel for minigun (loaded from _barrel part)
	BarrelMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BarrelMesh"));
	BarrelMesh->SetupAttachment(WeaponRoot);
	SetupFPMesh(BarrelMesh);
	BarrelMesh->LightingChannels.bChannel1 = true;
	BarrelMesh->SetVisibility(false);

	Muzzle = CreateDefaultSubobject<USceneComponent>(TEXT("Muzzle"));
	Muzzle->SetupAttachment(WeaponRoot);
	Muzzle->SetRelativeLocation(FVector(48.f, 0.f, 1.5f));

	MuzzleFlash = CreateDefaultSubobject<UPointLightComponent>(TEXT("MuzzleFlash"));
	MuzzleFlash->SetupAttachment(Muzzle);
	MuzzleFlash->SetIntensityUnits(ELightUnits::Candelas);
	MuzzleFlash->SetIntensity(120.f);
	MuzzleFlash->SetAttenuationRadius(900.f);
	MuzzleFlash->SetLightColor(FLinearColor(1.f, 0.62f, 0.3f));
	MuzzleFlash->SetCastShadows(false);
	MuzzleFlash->SetVolumetricScatteringIntensity(2.f);
	MuzzleFlash->SetVisibility(false);

	Flashlight = CreateDefaultSubobject<USpotLightComponent>(TEXT("Flashlight"));
	Flashlight->SetupAttachment(WeaponRoot);
	Flashlight->SetRelativeLocation(FVector(30.f, 4.f, -3.f));
	Flashlight->SetIntensityUnits(ELightUnits::Candelas);
	// A12.6: stronger / wider cone so night is playable when the key is pressed
	Flashlight->SetIntensity(230.f); // A26: 1600 cd burned the whole near field to white
	Flashlight->SetAttenuationRadius(4200.f);
	Flashlight->SetInnerConeAngle(14.f);
	Flashlight->SetOuterConeAngle(38.f);
	Flashlight->SetLightColor(FLinearColor(1.f, 0.95f, 0.86f));
	// visible beam when volumetric fog is on (graphics preset Dengeli and up)
	Flashlight->SetVolumetricScatteringIntensity(0.7f); // A26: the fog really is volumetric now
	Flashlight->SetCastShadows(true);

	NavInvoker = CreateDefaultSubobject<UNavigationInvokerComponent>(TEXT("NavInvoker"));
	NavInvoker->SetGenerationRadii(6000.f, 7500.f);

	Abilities = CreateDefaultSubobject<UCBAbilityComponent>(TEXT("Abilities"));

	Loadout = { TEXT(""), TEXT("pistol"), TEXT("knife") };
	ApplyBodycamPostProcess();
}

/** A43: feet under one of the water surfaces (actors tagged CBWater) of the new open maps */
static bool CBWading(const ACharacter* C)
{
	static TWeakObjectPtr<UWorld> In;
	static TArray<TWeakObjectPtr<AActor>> Waters;
	if (!C || !C->GetWorld()) return false;
	if (In.Get() != C->GetWorld())
	{
		In = C->GetWorld();
		Waters.Reset();
		TArray<AActor*> Found;
		UGameplayStatics::GetAllActorsWithTag(C, TEXT("CBWater"), Found);
		for (AActor* A : Found) Waters.Add(A);
	}
	const FVector Feet = C->GetActorLocation() - FVector(0.f, 0.f, C->GetSimpleCollisionHalfHeight());
	for (const TWeakObjectPtr<AActor>& W : Waters)
	{
		if (!W.IsValid() || Feet.Z > W->GetActorLocation().Z - 10.f) continue;
		const FVector L = W->GetActorTransform().InverseTransformPosition(Feet); // the engine plane is 100 x 100
		if (FMath::Abs(L.X) < 50.f && FMath::Abs(L.Y) < 50.f) return true;
	}
	return false;
}

void ACBCharacter::ApplyBodycamPostProcess()
{
	FPostProcessSettings& PP = Camera->PostProcessSettings;
	Camera->PostProcessBlendWeight = 1.f;
	PP.bOverride_FilmGrainIntensity = true;      PP.FilmGrainIntensity = 0.22f;
	PP.bOverride_SceneFringeIntensity = true;    PP.SceneFringeIntensity = 0.7f;
	PP.bOverride_ChromaticAberrationStartOffset = true; PP.ChromaticAberrationStartOffset = 0.2f;
	PP.bOverride_VignetteIntensity = true;       PP.VignetteIntensity = 0.45f;
	PP.bOverride_MotionBlurAmount = true;        PP.MotionBlurAmount = 0.25f;
	PP.bOverride_MotionBlurMax = true;           PP.MotionBlurMax = 3.f;
	PP.bOverride_BloomIntensity = true;          PP.BloomIntensity = 0.55f;
	PP.bOverride_AutoExposureSpeedUp = true;     PP.AutoExposureSpeedUp = 3.5f;
	PP.bOverride_AutoExposureSpeedDown = true;   PP.AutoExposureSpeedDown = 1.8f;
	PP.bOverride_AutoExposureMinBrightness = true; PP.AutoExposureMinBrightness = -3.f;
	PP.bOverride_AutoExposureMaxBrightness = true; PP.AutoExposureMaxBrightness = 10.f;
	PP.bOverride_AutoExposureBias = true;          PP.AutoExposureBias = 0.15f;
	PP.bOverride_ColorSaturation = true;         PP.ColorSaturation = FVector4(0.9f, 0.9f, 0.9f, 1.f);
	PP.bOverride_ColorContrast = true;           PP.ColorContrast = FVector4(1.12f, 1.12f, 1.12f, 1.f);
	PP.bOverride_SceneColorTint = true;          PP.SceneColorTint = FLinearColor::White;
}

void ACBCharacter::BeginPlay()
{
	Super::BeginPlay();
	ApplyMapExposure();
	// A26: wide-angle lens (SourceArt/cb_make_lens.py builds the material; without it the image stays rectilinear)
	if (UMaterialInterface* LensMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/CB/Materials/M_CB_BodycamLens.M_CB_BodycamLens"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		if (UMaterialInstanceDynamic* LensMID = UMaterialInstanceDynamic::Create(LensMat, this))
		{
			LensMID->SetScalarParameterValue(TEXT("Strength"), CVarLens.GetValueOnGameThread());
			Camera->PostProcessSettings.AddBlendable(LensMID, 1.f);
			GLensMID = LensMID;
		}
	}
	SetupBody();
	ApplyOperator();
}

void ACBCharacter::ApplyMapExposure()
{
	// A12.2: night maps used to lock EV to a tiny bright band so the eye could never open — pitch black.
	// Keep a night-ish ceiling so moonlight does not blow out to flat day, but allow the eye to open into
	// shadows (silhouettes / street lamps readable without the flashlight).
	if (CBData::IsIndoor(GetWorld()))
	{
		// A28: authored for EV 8-12; our night range burned every lit wall to white. One and a half stops more shadow for play.
		FPostProcessSettings& PI_ = Camera->PostProcessSettings;
		PI_.AutoExposureMinBrightness = 5.3f;
		PI_.AutoExposureMaxBrightness = 12.f;
		PI_.AutoExposureBias = 0.8f;
		if (MuzzleFlash) MuzzleFlash->SetIntensity(120.f * CBData::LightGain(GetWorld()));
		return;
	}
	if (CBData::IsAuthored(GetWorld()))
	{
		// A29: the packs come with a fixed (manual) exposure; the day / night clock needs the eye to adapt
		FPostProcessSettings& PA = Camera->PostProcessSettings;
		PA.bOverride_AutoExposureMethod = true;
		PA.AutoExposureMethod = AEM_Histogram;
	}
	float Sun = -1.f;
	for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
	{
		if (const ULightComponent* L = It->GetLightComponent()) Sun = FMath::Max(Sun, L->Intensity);
	}
	if (Sun < 0.f || (Sun > 4.f && !CBData::IsAuthored(GetWorld()))) return; // test arena / bright custom level: keep the wide range
	FPostProcessSettings& PP = Camera->PostProcessSettings;
	PP.bOverride_AutoExposureMinBrightness = true;
	PP.bOverride_AutoExposureMaxBrightness = true;
	PP.bOverride_AutoExposureBias = true;
	PP.AutoExposureMinBrightness = -1.4f;
	PP.AutoExposureMaxBrightness = 4.2f; // A27: room for real daylight (night never gets near it)
	PP.AutoExposureBias = 0.35f;
	PP.bOverride_AutoExposureSpeedUp = true;
	PP.bOverride_AutoExposureSpeedDown = true;
	PP.AutoExposureSpeedUp = 2.8f;
	PP.AutoExposureSpeedDown = 1.4f;
}

bool ACBCharacter::HasBody() const
{
	return GetMesh() && GetMesh()->GetSkeletalMeshAsset() != nullptr && BodyAnim != nullptr;
}

void ACBCharacter::SetupBody()
{
	// 1st choice: the operator's own web model with the web animation library (CBOperatorKit),
	// 2nd: a body configured in DefaultGame.ini (Mixamo)
	const FCBOperatorKit& Kit = CBOperatorKit::Get(CBData::OperatorId(Operator));
	USkeletalMesh* BodyAsset = Kit.IsValid() ? Kit.Mesh : BodyMesh.LoadSynchronous();
	if (!BodyAsset)
	{
		BodyAnim = nullptr;
		return;
	}
	bKitBody = Kit.IsValid();
	BodyOperator = Operator;
	if (bKitBody)
	{
		CameraBone = TEXT("upperChest");
		HandBone = TEXT("rightHand");
		HeadBone = TEXT("head");
		UpperBodyBone = TEXT("spine");
		auto Use = [&Kit](TSoftObjectPtr<UAnimSequence>& AnimSlot, const TCHAR* Clip) { if (UAnimSequence* S = Kit.Find(Clip)) AnimSlot = S; };
		Use(AnimIdle, TEXT("idle")); Use(AnimWalk, TEXT("walk")); Use(AnimWalkBack, TEXT("walkBack"));
		Use(AnimStrafeLeft, TEXT("strafeLeft")); Use(AnimStrafeRight, TEXT("strafeRight")); Use(AnimRun, TEXT("run"));
		Use(AnimCrouchIdle, TEXT("idle")); Use(AnimCrouchWalk, TEXT("walk"));
		Use(AnimFire, TEXT("fire")); Use(AnimReload, TEXT("reload")); Use(AnimThrow, TEXT("castThrow"));
		Use(AnimCast, TEXT("ability")); Use(AnimShout, TEXT("castShout")); Use(AnimDash, TEXT("castRoll"));
		Use(AnimMelee, TEXT("castMelee")); Use(AnimJump, TEXT("jump")); Use(AnimDeath, TEXT("deathA"));
		ShoveAnim = Kit.Find(TEXT("mx_elbow"));
		if (!ShoveAnim) ShoveAnim = Kit.Find(TEXT("castShove"));
		Use(AnimThrow, TEXT("mx_throw"));
		MeleeStyleAnims[0] = Kit.Find(TEXT("mx_stab"));
		MeleeStyleAnims[1] = Kit.Find(TEXT("mx_slash"));
		MeleeStyleAnims[2] = Kit.Find(TEXT("mx_bat_swing"));
		MeleeStyleAnims[3] = Kit.Find(TEXT("mx_down_slash"));
		MeleeStyleAnims[4] = Kit.Find(TEXT("mx_power_slash"));
	}

	GetMesh()->SetSkeletalMeshAsset(BodyAsset);
	if (bKitBody) CBOperatorKit::ApplySkin(GetMesh());
	GetMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	GetMesh()->SetAnimInstanceClass(UCBAnimInstance::StaticClass());
	GetMesh()->SetVisibility(true);
	BodyAnim = Cast<UCBAnimInstance>(GetMesh()->GetAnimInstance());
	if (!BodyAnim) return;
	BodyAnim->SetUpperBodyRoot(UpperBodyBone);
	if (bKitBody) CBOperatorKit::Align(GetMesh(), GetCapsuleComponent()->GetScaledCapsuleHalfHeight());

	// Bodycam sits in the chest: hide head/neck/arms so they never fill the lens as brown slabs.
	// The gun is a clean camera-space viewmodel instead of fighting Rocketbox hand axes.
	static const TCHAR* HideForBodycam[] = {
		TEXT("upperChest"), TEXT("chest"),
		TEXT("head"), TEXT("neck"),
		TEXT("leftShoulder"), TEXT("rightShoulder"),
		TEXT("leftUpperArm"), TEXT("rightUpperArm"),
		TEXT("leftLowerArm"), TEXT("rightLowerArm"),
		TEXT("leftHand"), TEXT("rightHand"),
		TEXT("leftEye"), TEXT("rightEye"), TEXT("jaw")
	};
	for (const TCHAR* Bone : HideForBodycam)
	{
		GetMesh()->UnHideBoneByName(FName(Bone));
		GetMesh()->HideBoneByName(FName(Bone), EPhysBodyOp::PBO_None);
	}
	if (HeadBone != NAME_None) GetMesh()->HideBoneByName(HeadBone, EPhysBodyOp::PBO_None);
	// operator kit bodies use other bone names (RightArm, mixamorig:RightForeArm, Spine2...): match by name so their
	// arms / torso never poke into the lens (the orange slab at the bottom-right of the pistol view)
	if (USkeletalMesh* BodySk = Cast<USkeletalMesh>(GetMesh()->GetSkinnedAsset()))
	{
		static const TCHAR* BodycamHideKeys[] = { TEXT("shoulder"), TEXT("clavicle"), TEXT("arm"), TEXT("hand"), TEXT("head"), TEXT("neck"),
			TEXT("eye"), TEXT("jaw"), TEXT("spine2"), TEXT("spine_03"), TEXT("chest") };
		const FReferenceSkeleton& BodyRef = BodySk->GetRefSkeleton();
		for (int32 b = 0; b < BodyRef.GetNum(); ++b)
		{
			const FName BoneName = BodyRef.GetBoneName(b);
			const FString Lower = BoneName.ToString().ToLower();
			for (const TCHAR* Key : BodycamHideKeys)
			{
				if (Lower.Contains(Key)) { GetMesh()->HideBoneByName(BoneName, EPhysBodyOp::PBO_None); break; }
			}
		}
	}
	GetMesh()->SetCastShadow(true);
	GetMesh()->bCastHiddenShadow = true;

	LoadedAnims.Reset();
	for (TSoftObjectPtr<UAnimSequence>* P : { &AnimIdle, &AnimWalk, &AnimWalkBack, &AnimStrafeLeft, &AnimStrafeRight, &AnimRun, &AnimCrouchIdle,
		&AnimCrouchWalk, &AnimFire, &AnimReload, &AnimThrow, &AnimCast, &AnimShout, &AnimDash, &AnimMelee, &AnimJump, &AnimDeath })
	{
		if (UAnimSequence* S = P->LoadSynchronous()) LoadedAnims.Add(S);
	}

	BodycamRig->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::KeepWorldTransform);
	// Viewmodel gun rides the camera \u2014 avoids Rocketbox hand-axis mess in FP.
	WeaponRoot->AttachToComponent(Camera, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	WeaponRoot->SetRelativeLocation(WeaponHipOffset);
	WeaponRoot->SetRelativeRotation(FRotator::ZeroRotator);
	BodyAnim->SetLoop(AnimIdle.Get(), 1.f, 0.f);
	SetCostume(CostumePrimary, CostumeSecondary);
	ApplyWeaponMesh();
	SetupFPArms(BodyAsset);

	if (IConsoleVariable* NearClip = IConsoleManager::Get().FindConsoleVariable(TEXT("r.SetNearClipPlane")))
	{
		// 12 cm sliced the back of the stock / receiver in the bodycam view; the torso round the lens is hidden instead
		NearClip->Set(2.f, ECVF_SetByCode);
	}
}

void ACBCharacter::CBOperator(int32 Index)
{
	Operator = static_cast<ECBOperator>(FMath::Clamp(Index, 0, static_cast<int32>(ECBOperator::Count) - 1));
	Loadout[0] = TEXT("");
	ApplyOperator();
}

void ACBCharacter::CBWeapon(const FString& Variant)
{
	Loadout[0] = Variant;
	ApplyOperator();
}

void ACBCharacter::ApplyLoadout(ECBOperator InOperator, const TArray<FString>& InLoadout, const int32 InAbilityLevels[3])
{
	Operator = InOperator;
	for (int32 i = 0; i < 3 && i < InLoadout.Num(); ++i) Loadout[i] = InLoadout[i];
	for (int32 i = 0; i < 3; ++i) AbilityLevels[i] = FMath::Clamp(InAbilityLevels[i], 1, 5);
	ApplyOperator();
}

void ACBCharacter::ApplyOperator()
{
	OperatorDef = CBData::GetOperator(Operator);
	MaxHealth = OperatorDef.Health;
	Armor = OperatorDef.Armor;
	WalkSpeed = OperatorDef.WalkSpeed;
	if (Operator == ECBOperator::Ironclad) Armor += 40.f;

	if (Loadout.Num() < 3) Loadout.SetNum(3);
	if (Loadout[0].IsEmpty()) Loadout[0] = OperatorDef.DefaultWeapon;
	if (Loadout[1].IsEmpty()) Loadout[1] = TEXT("pistol");
	if (Loadout[2].IsEmpty()) Loadout[2] = TEXT("knife");

	Weapons.Reset();
	Ammo.Reset();
	Reserve.Reset();
	for (int32 i = 0; i < 3; ++i)
	{
		FCBWeaponStats W = CBData::GetWeaponByVariant(Loadout[i]);
		if (i == 0 && Operator == ECBOperator::Breaker) W.MagSize = FMath::RoundToInt(W.MagSize * 1.3f);
		if (Operator == ECBOperator::Ghost) W.HeadshotMultiplier *= 1.5f;
		if (Operator == ECBOperator::Warden) W.RecoilPitch *= 0.8f;
		if (Operator == ECBOperator::Havoc) W.AoeRadius *= 1.15f;
		Weapons.Add(W);
		Ammo.Add(W.MagSize);
		Reserve.Add(W.ReserveAmmo);
	}

	Health = MaxHealth + BonusMaxHealth;
	if (Abilities) Abilities->RefreshForOperator(Operator, AbilityLevels);
	if (HasActorBegunPlay() && (!BodyAnim || BodyOperator != Operator)) SetupBody();
	GetCharacterMovement()->MaxWalkSpeedCrouched = WalkSpeed * 0.5f;
	EquipSlot(0);
}

void ACBCharacter::RefreshMaxHealth()
{
	const float Old = MaxHealth;
	MaxHealth = OperatorDef.Health + BonusMaxHealth;
	Health = FMath::Min(MaxHealth, Health + FMath::Max(0.f, MaxHealth - Old));
}

void ACBCharacter::EquipSlot(int32 NewSlot)
{
	Slot = FMath::Clamp(NewSlot, 0, Weapons.Num() - 1);
	if (!Weapons.IsValidIndex(Slot)) return;
	Weapon = Weapons[Slot];
	bReloading = false;
	bTubeReload = false;
	TubeReloadNeed = TubeReloadDone = 0;
	bFireAfterPump = false;
	SwitchEndTime = GetWorld() ? GetWorld()->GetTimeSeconds() + 0.35f : 0.f;
	SwitchAlpha = 1.f;
	MuzzleFlash->SetLightColor(Weapon.FlashColor);
	UpdateMovementSpeed();
	ApplyWeaponMesh();
	if (GetWorld() && GetWorld()->HasBegunPlay()) UCBAudio::Play2D(this, TEXT("weapons/switch"), 0.6f);
}

void ACBCharacter::GetViewHold(FVector& OutHipLoc, FRotator& OutHipRot, FVector& OutAdsLoc, FRotator& OutAdsRot, float& OutWeight) const
{
	// Camera space: +X forward, +Y right, +Z up. Weight 0=light pistol \u2026 1=heavy LMG.
	struct FHoldTweak
	{
		static FVector Parse(const FString& S, const FVector& D)
		{
			TArray<FString> P;
			S.ParseIntoArray(P, TEXT(","), true);
			return P.Num() == 3 ? FVector(FCString::Atof(*P[0]), FCString::Atof(*P[1]), FCString::Atof(*P[2])) : D;
		}
	};
	ON_SCOPE_EXIT
	{
		// CoD framing: long guns sit further out, a bit more central and higher so the firing hand on the grip is in frame
		const bool bLong = !(Weapon.bMelee || Weapon.Archetype == ECBWeaponArchetype::Melee || Weapon.Archetype == ECBWeaponArchetype::Pistol);
		// pulled back / right / down so the stock runs off the bottom-right edge instead of ending mid-frame
		if (bLong) OutHipLoc += FVector(-7.f, 3.f, -3.f);
		// pistol / blade were held so low the hands sat under the frame edge
		// bodycam on the chest: handgun sits low-centre in the frame (both hands visible, sights below the eye line)
		else if (Weapon.Archetype == ECBWeaponArchetype::Pistol && !Weapon.bMelee) OutHipLoc += FVector(-1.f, -1.5f, -3.f);
		else OutHipLoc += FVector(-4.f, -3.f, 8.f);
		OutHipLoc += FHoldTweak::Parse(CVarFPHold.GetValueOnGameThread(), FVector::ZeroVector);
		// ADS: sight top sits a hair under the eye line, gun centred, so the sights / optic are actually usable
		if (AdsSightHeight > 1.f && !(Weapon.bMelee || Weapon.Archetype == ECBWeaponArchetype::Melee))
		{
			OutAdsLoc.Y = 0.f;
			OutAdsLoc.Z = -(AdsSightHeight - 0.3f);
			OutAdsLoc.Y = -1.2f; // tuned in PIE: aperture + front post on the screen centre
			OutAdsRot.Roll = 0.f;
			OutAdsRot.Yaw = 0.f;
			OutAdsRot.Pitch = 0.f;
		}
		OutAdsLoc += FHoldTweak::Parse(CVarFPAds.GetValueOnGameThread(), FVector::ZeroVector);
		const FVector R = FHoldTweak::Parse(CVarFPHoldRot.GetValueOnGameThread(), FVector::ZeroVector);
		OutHipRot += FRotator(R.X, R.Y, R.Z);
	};
	OutHipLoc = WeaponHipOffset;
	OutHipRot = FRotator(-4.f, 6.f, -7.f);
	OutAdsLoc = WeaponAimOffset;
	OutAdsRot = FRotator(-1.f, 0.5f, -2.f);
	OutWeight = 0.62f;

	if (Weapon.bMelee || Weapon.Archetype == ECBWeaponArchetype::Melee)
	{
		OutHipLoc = FVector(26.f, 12.f, -14.f);
		OutHipRot = FRotator(18.f, 12.f, 22.f);
		OutAdsLoc = FVector(28.f, 6.f, -9.f);
		OutAdsRot = FRotator(10.f, 4.f, 12.f);
		if (Grips.bTwoHandMelee)
		{
			OutHipLoc = FVector(38.f, 9.f, -16.f);
			OutHipRot = FRotator(53.f, -10.f, -15.f);
			OutAdsLoc = FVector(38.f, 6.f, -14.f);
			OutAdsRot = FRotator(48.f, -10.f, -10.f);
		}
		else
		{
			// A35: blade up and forward, the fist low on the right: the forearm comes from below the picture and the blade is seen
			OutHipLoc = FVector(38.f, 14.f, -22.f);
			OutHipRot = FRotator(55.f, -14.f, -15.f);
			OutAdsLoc = FVector(38.f, 10.f, -18.f);
			OutAdsRot = FRotator(48.f, -14.f, -10.f);
		}
		OutWeight = 0.35f;
		return;
	}

	switch (Weapon.Archetype)
	{
	case ECBWeaponArchetype::Pistol:
		// Extended isosceles: centered, forward, slight cant \u2014 reads as a handgun.
		OutHipLoc = FVector(30.f, 6.5f, -10.f);
		OutHipRot = FRotator(-1.f, 2.f, -6.f);
		OutAdsLoc = FVector(23.f, 0.2f, -5.5f);
		OutAdsRot = FRotator(0.f, 0.f, -1.f);
		OutWeight = 0.22f;
		break;
	case ECBWeaponArchetype::SMG:
		OutHipLoc = FVector(31.f, 10.f, -13.f);
		OutHipRot = FRotator(-3.f, 4.f, -8.f);
		OutAdsLoc = FVector(24.f, 0.5f, -6.5f);
		OutAdsRot = FRotator(-0.5f, 0.f, -2.f);
		OutWeight = 0.4f;
		break;
	case ECBWeaponArchetype::Shotgun:
		OutHipLoc = FVector(29.f, 13.5f, -17.f);
		OutHipRot = FRotator(-5.f, 7.f, -9.f);
		OutAdsLoc = FVector(22.f, 1.f, -7.f);
		OutAdsRot = FRotator(-1.5f, 0.5f, -3.f);
		OutWeight = 0.72f;
		break;
	case ECBWeaponArchetype::Sniper:
		OutHipLoc = FVector(28.f, 12.f, -15.f);
		OutHipRot = FRotator(-3.f, 5.f, -5.f);
		OutAdsLoc = FVector(19.f, 0.f, -4.5f);
		OutAdsRot = FRotator(0.f, 0.f, 0.f);
		OutWeight = 0.7f;
		break;
	case ECBWeaponArchetype::LMG:
		OutHipLoc = FVector(27.f, 15.f, -18.f);
		OutHipRot = FRotator(-6.f, 8.f, -10.f);
		OutAdsLoc = FVector(23.f, 2.f, -8.f);
		OutAdsRot = FRotator(-2.f, 1.f, -4.f);
		OutWeight = 0.95f;
		break;
	default: // Rifle / Carbine
		// Stock toward right shoulder, receiver in view, barrel to crosshair.
		OutHipLoc = FVector(30.f, 13.5f, -15.5f);
		OutHipRot = FRotator(-4.f, 6.f, -8.f);
		OutAdsLoc = FVector(21.5f, 0.8f, -6.f);
		OutAdsRot = FRotator(-1.f, 0.2f, -2.f);
		OutWeight = 0.62f;
		break;
	}
}

void ACBCharacter::ApplyWeaponMesh()
{
	// 1st: the web gun model for this variant (CBWeaponModels), 2nd: ini meshes, 3rd: placeholder blocks
	const FCBGunModel* Model = CBWeaponModels::Find(Weapon.Variant, Weapon.bMelee, static_cast<int32>(Weapon.Archetype));
	UStaticMesh* GunMesh = Model ? CBWeaponModels::LoadMesh(Model->File) : nullptr;
	const bool bWebModel = GunMesh != nullptr;
	AdsSightHeight = 0.f;
	GAdsSightLocal.FindOrAdd(this) = FVector::ZeroVector;
	Grips = CBGunHold::Make(nullptr, Weapon, 1.f);
	HandAct = ECBHandAct::None;
	bJammed = false;
	if (!GunMesh)
	{
		if (Weapon.bMelee) GunMesh = MeleeMesh.LoadSynchronous();
		else GunMesh = (Weapon.Archetype == ECBWeaponArchetype::Pistol && !PistolMesh.IsNull()) ? PistolMesh.LoadSynchronous() : LongGunMesh.LoadSynchronous();
	}
	WeaponMesh->SetStaticMesh(GunMesh);
	WeaponMesh->EmptyOverrideMaterials();
	GWeaponFile.FindOrAdd(this) = Model ? FString(Model->File) : FString();
	// split gun (body + separate magazine): same origin as the whole model, so the layout code below is unchanged
	bHasMagPart = false;
	bMagDropped = false;
	MagMesh->SetStaticMesh(nullptr);
	MagMesh->EmptyOverrideMaterials();
	// minigun: separate rotating barrel part
	bool bHasBarrelPart = false;
	BarrelMesh->SetStaticMesh(nullptr);
	BarrelMesh->EmptyOverrideMaterials();
	BarrelMesh->SetVisibility(false);
	if (bWebModel && !(Weapon.bMelee || Weapon.Archetype == ECBWeaponArchetype::Melee))
	{
		UStaticMesh* Body = CBWeaponModels::LoadPart(Model->File, TEXT("_body"));
		UStaticMesh* MagPart = CBWeaponModels::LoadPart(Model->File, TEXT("_mag"));
		if (Body && MagPart)
		{
			WeaponMesh->SetStaticMesh(Body);
			MagMesh->SetStaticMesh(MagPart);
			bHasMagPart = true;
		}
		// minigun barrel part (rotates during spin-up)
		if (Weapon.bMinigunSpinUp)
		{
			UStaticMesh* BarrelPart = CBWeaponModels::LoadPart(Model->File, TEXT("_barrel"));
			if (BarrelPart && Body)
			{
				// A21.9: the body part has no barrel cluster; the cluster (origin on its own spin axis) rides on
				// the gun mesh and spins about the mesh's barrel axis (+Y after glTF import = Pitch)
				WeaponMesh->SetStaticMesh(Body);
				BarrelMesh->SetStaticMesh(BarrelPart);
				bHasBarrelPart = true;
			}
		}
	}
	SetPropMesh(false);
	WeaponMesh->SetCastShadow(false); // viewmodel: no self-shadow / VSM flicker on gun
	WeaponMesh->SetRenderCustomDepth(true);
	WeaponMesh->SetBoundsScale(2.f);
	WeaponMesh->bCastDynamicShadow = false;
	WeaponMesh->SetHiddenInGame(false);
	WeaponMesh->SetVisibility(true);
	MagMesh->SetRenderCustomDepth(true);
	MagMesh->SetBoundsScale(2.f);
	MagMesh->SetVisibility(bHasMagPart);
	// Set up minigun barrel mesh if available
	if (bHasBarrelPart && BarrelMesh)
	{
		BarrelMesh->AttachToComponent(WeaponMesh, FAttachmentTransformRules::KeepRelativeTransform);
		// spin axis in the source model: x 0.1 cm, up -5.05 cm (glTF Y-up -> UE Z)
		BarrelMesh->SetRelativeLocation(FVector(0.1f, 0.f, -5.05f));
		BarrelMesh->SetRelativeRotation(FRotator::ZeroRotator);
		BarrelMesh->SetRelativeScale3D(FVector(1.f));
		CBWeaponModels::PolishMesh(BarrelMesh, Model, false);
	}
	RefreshKit();

	if (GunMesh && bWebModel)
	{
		// origin = grip. Barrel/tip = long axis \u2192 align to +X (forward in WeaponRoot / aim space).
		const FBox B = GunMesh->GetBoundingBox();
		const FVector Size = B.GetSize();
		// A21.8: barrel lies along the longer horizontal axis (sfw_ models import barrel = UE +Y); the forced BarrelAxis=0 turned every gun 90 deg
		const int32 Axis = (Size.X >= Size.Y) ? 0 : 1;
		// real (sfw_) models are normalised muzzle-forward (+X); for others, guess from bounding box
		const bool bSfwModel = Model && FString(Model->File).StartsWith(TEXT("sfw_"));
		const bool bPositive = bSfwModel ? true : FMath::Abs(B.Max[Axis]) >= FMath::Abs(B.Min[Axis]);
		FRotator Align = FRotator::ZeroRotator;
		if (Axis == 0) Align.Yaw = bPositive ? 0.f : 180.f;
		else if (Axis == 1) Align.Yaw = bPositive ? -90.f : 90.f;
		else Align.Pitch = bPositive ? -90.f : 90.f;

		// Seat the grip on the viewmodel root: origin = grip, long axis \u2192 +X (aim forward).
		float TypeScale = 1.16f;
		FVector GripShift(-(Model->GripZ * 100.f), 0.f, 0.f);
		if (Weapon.bMelee || Weapon.Archetype == ECBWeaponArchetype::Melee)
		{
			// A35: tip forward, edge down, the hand in the middle of the handle (the roll here used to hang the knife upside down)
			TypeScale = 0.85f;
			GripShift = FVector::ZeroVector;
		}
		else if (Weapon.Archetype == ECBWeaponArchetype::Pistol)
		{
			TypeScale = 1.22f;
			// (no Align.Pitch tweak: with the barrel on the mesh's Y axis a pitch here rolls the pistol, canting the
			// sights ~2 deg so the front post sat beside the rear notch in ADS)
			GripShift += FVector(-1.5f, 0.4f, -0.8f);
		}
		else if (Weapon.Archetype == ECBWeaponArchetype::SMG)
		{
			TypeScale = 1.18f;
			GripShift += FVector(-2.5f, 0.8f, -1.5f);
		}
		else if (Weapon.Archetype == ECBWeaponArchetype::Shotgun || Weapon.Archetype == ECBWeaponArchetype::LMG)
		{
			TypeScale = 1.14f;
			GripShift += FVector(-3.5f, 1.2f, -2.2f);
		}
		else if (Weapon.Archetype == ECBWeaponArchetype::Sniper)
		{
			TypeScale = 1.12f;
			GripShift += FVector(-2.f, 0.6f, -1.2f);
		}
		else
		{
			TypeScale = 1.16f;
			GripShift += FVector(-3.f, 1.f, -1.8f);
		}

		const float S = TypeScale * Model->Scale;
		WeaponMesh->SetRelativeScale3D(FVector(S));
		WeaponMesh->SetRelativeRotation(Align);
		WeaponMesh->SetRelativeLocation(GripShift * S);
		const float LineY = CBWeaponModels::CentreLineFor(Model->File) * S; // A28: barrel and sights, not the model origin
		const FVector MuzzleLocal((Model->Muzzle.Z - Model->GripZ) * 100.f * S + 2.f, LineY, Model->Muzzle.Y * 100.f * S);
		Muzzle->SetRelativeLocation(MuzzleLocal);
		Flashlight->SetRelativeLocation(FVector(MuzzleLocal.X + 2.f, 3.f, MuzzleLocal.Z - 4.f));
		CBWeaponModels::PolishMesh(WeaponMesh, Model, Weapon.bMelee || Weapon.Archetype == ECBWeaponArchetype::Melee);
		if (bHasMagPart) CBWeaponModels::PolishMesh(MagMesh, Model, false);
		Grips = CBGunHold::Make(Model, Weapon, S);
		if (Weapon.Archetype == ECBWeaponArchetype::Pistol && FCString::Strcmp(Model->File, TEXT("sfw_pistol_m9")) != 0)
		{
			// A27: the hand pose was fitted to the M9, whose grip ends 5 cm under the bore line. The other pistols' grips end
			// 8-10 cm under it, so the fists sat over their slides and hid the sights: move both hands down with the grip.
			const float Down = FMath::Clamp((static_cast<float>(B.Min.Z) + 5.f) * S, -7.f, 0.f);
			Grips.RWrist = (Grips.bRWrist ? Grips.RWrist : FVector(-6.f, 1.5f, -8.f)) + FVector(0.f, 0.f, Down);
			Grips.bRWrist = true;
			Grips.Support.Z += Down;
		}
		// iron sight / optic top above the weapon root -> ADS puts it on the eye line
		AdsSightHeight = (B.Max.Z + GripShift.Z) * S;
		GAdsSightLocal.FindOrAdd(this) = FVector(8.f, GripShift.Y * S + LineY, AdsSightHeight);
		// real models: the eye goes through the optic / rear-sight centre, not over the top of the housing
		FVector2D Sight;
		if (CBWeaponModels::SightFor(Model->File, Sight))
		{
			AdsSightHeight = (Sight.Y * 100.f + GripShift.Z) * S;
			GAdsSightLocal.FindOrAdd(this) = FVector(Sight.X * 100.f * S + GripShift.X * S, GripShift.Y * S + LineY, AdsSightHeight);
		}
	}
	else if (GunMesh)
	{
		const FBox B = GunMesh->GetBoundingBox();
		const FVector Size = B.GetSize();
		FRotator Align = FRotator::ZeroRotator;
		if (Size.Y >= Size.X && Size.Y >= Size.Z) Align = FRotator(0.f, -90.f, 0.f);
		else if (Size.Z >= Size.X && Size.Z >= Size.Y) Align = FRotator(-90.f, 0.f, 0.f);
		const FRotator Final = (FQuat(WeaponMeshRotation) * FQuat(Align)).Rotator();
		const FVector CenterRotated = Final.RotateVector(B.GetCenter() * WeaponMeshScale);
		WeaponMesh->SetRelativeScale3D(FVector(WeaponMeshScale));
		WeaponMesh->SetRelativeRotation(Final);
		WeaponMesh->SetRelativeLocation(WeaponMeshOffset - CenterRotated);
		const float HalfLen = Size.GetMax() * 0.5f * WeaponMeshScale;
		Muzzle->SetRelativeLocation(WeaponMeshOffset + FVector(HalfLen, 0.f, 2.f));
		Flashlight->SetRelativeLocation(WeaponMeshOffset + FVector(HalfLen + 2.f, 3.f, -3.f));
	}
	// realistic melee (Poly Haven, real-world scale): handle at the bottom of the model, head / tip up.
	// Stand it along +X (forward) with the hand 10 cm up the handle.
	if (Weapon.bMelee || Weapon.Archetype == ECBWeaponArchetype::Melee)
	{
		const FString V = Weapon.Variant.ToLower();
		const TCHAR* Prop = V.Contains(TEXT("bat")) ? TEXT("baseball_bat")
			: V.Contains(TEXT("machete")) ? TEXT("machete")
			: V.Contains(TEXT("katana")) ? TEXT("antique_katana_01")
			: V.Contains(TEXT("balyoz")) || V.Contains(TEXT("sledge")) ? TEXT("sledgehammer_01")
			: V.Contains(TEXT("cleaver")) || V.Contains(TEXT("satir")) ? TEXT("hatchet")
			: V.Contains(TEXT("axe")) ? TEXT("wooden_axe") : nullptr;
		if (UStaticMesh* RM = Prop ? CBProps::Load(Prop) : nullptr)
		{
			const FBox B = RM->GetBoundingBox();
			const float S = 1.05f;
			Grips = CBGunHold::Make(nullptr, Weapon, 1.f, Prop);
			// A35: which way the edge looks, where the two hands are. The roll used to be applied before the pitch, so every
			// prop with a roll lay sideways across the picture instead of pointing forward.
			float EdgeYaw = -90.f; // edge (mesh +Y) down
			Grips.bTwoHandMelee = false;
			if (V.Contains(TEXT("katana"))) { Grips.bTwoHandMelee = true; Grips.GripFromEnd = 19.f; Grips.Support = FVector(-12.f, 0.f, 0.f); EdgeYaw = 180.f; }
			else if (V.Contains(TEXT("bat"))) { Grips.bTwoHandMelee = true; Grips.GripFromEnd = 20.f; Grips.Support = FVector(-11.f, 0.f, 0.f); }
			else if (V.Contains(TEXT("balyoz")) || V.Contains(TEXT("sledge"))) { Grips.bTwoHandMelee = true; Grips.GripFromEnd = 44.f; Grips.Support = FVector(-28.f, 0.f, 0.f); EdgeYaw = 0.f; }
			else if (FString(Prop).Equals(TEXT("wooden_axe"))) { Grips.bTwoHandMelee = true; Grips.GripFromEnd = 27.f; Grips.Support = FVector(-17.f, 0.f, 0.f); }
			else Grips.GripFromEnd = 9.f;
			const float GripFromEnd = Grips.GripFromEnd;
			WeaponMesh->SetStaticMesh(RM);
			WeaponMesh->EmptyOverrideMaterials();
			WeaponMesh->SetRelativeScale3D(FVector(S));
			WeaponMesh->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f).Quaternion() * FRotator(0.f, EdgeYaw, 0.f).Quaternion());
			WeaponMesh->SetRelativeLocation(FVector(-(B.Min.Z + GripFromEnd) * S, 0.f, 0.f));
			AdsSightHeight = 0.f;
			bHasMagPart = false;
			MagMesh->SetVisibility(false);
		}
	}
	const bool bShowPlaceholder = !GunMesh && !Weapon.bMelee;
	PlaceholderBody->SetVisibility(bShowPlaceholder);
	PlaceholderBarrel->SetVisibility(bShowPlaceholder);
	if (BarrelMesh) BarrelMesh->SetVisibility(bHasBarrelPart && WeaponMesh->IsVisible());
}

void ACBCharacter::AddAmmoFraction(float Fraction)
{
	for (int32 i = 0; i < Weapons.Num(); ++i)
	{
		if (Weapons[i].bMelee) continue;
		Reserve[i] = FMath::Min(Weapons[i].ReserveAmmo * 2, Reserve[i] + FMath::CeilToInt(Weapons[i].ReserveAmmo * Fraction));
	}
}

void ACBCharacter::Shove()
{
	// V: elbow strike (pistol / blade / empty) or buttstroke (long guns). Works mid-reload and does not cancel it.
	UWorld* World = GetWorld();
	const float Now = World->GetTimeSeconds();
	if (bDead || Now < NextShoveTime) return;
	// winded: the strike still happens but recovers slower
	NextShoveTime = Now + (SpendStamina(10.f) ? 0.7f : 1.15f);
	// A23.2: step into the strike - a short lunge at the nearest zombie in front so the hit actually lands
	{
		const FVector Fwd = (Camera ? Camera->GetForwardVector() : GetActorForwardVector()).GetSafeNormal2D();
		float BestD = 340.f;
		bool bTarget = false;
		for (TActorIterator<ACBZombie> It(World); It; ++It)
		{
			if (It->IsDead()) continue;
			const FVector To = It->GetActorLocation() - GetActorLocation();
			const float D = To.Size2D();
			if (D < BestD && D > 120.f && FVector::DotProduct(To.GetSafeNormal2D(), Fwd) > 0.6f) { BestD = D; bTarget = true; }
		}
		if (bTarget && GetCharacterMovement() && GetCharacterMovement()->IsMovingOnGround())
			LaunchCharacter(Fwd * FMath::Clamp((BestD - 110.f) * 3.2f, 200.f, 620.f), true, false);
	}
	// A25.1: kick a crawler on the ground, otherwise a kick about one strike in three; the rest are gun strikes
	{
		bool bKick = Weapon.bMelee || Weapon.Archetype == ECBWeaponArchetype::Melee || FMath::FRand() < 0.35f;
		const FVector KFwd = (Camera ? Camera->GetForwardVector() : GetActorForwardVector()).GetSafeNormal2D();
		for (TActorIterator<ACBZombie> It(World); It; ++It)
		{
			if (It->IsDead() || It->GetKind() != ECBZombieKind::Crawler) continue;
			const FVector To = It->GetActorLocation() - GetActorLocation();
			if (To.Size2D() < 300.f && FVector::DotProduct(To.GetSafeNormal2D(), KFwd) > 0.5f) { bKick = true; break; }
		}
		GShoveKick.FindOrAdd(this) = bKick;
		if (bKick)
		{
			// leg comes up: the view rocks back and drops a little before the boot lands
			RecoilKick += FRotator(2.5f, 0.f, -2.f);
			ViewBobOffsetForKick(this);
		}
	}
	UCBAudio::Play2D(this, UCBAudio::Variant(this, TEXT("weapons/melee"), 2), 0.55f, GShoveKick.FindOrAdd(this) ? 0.6f : 0.72f);
	if (BodyAnim && ShoveAnim) BodyAnim->PlayAction(ShoveAnim, 2.4f, true, 0.04f, 0.12f);
	if (HandAct == ECBHandAct::None || HandAct == ECBHandAct::Melee) StartHandAction(ECBHandAct::Elbow, 0.55f);
	// wind-up 0..0.2 of the motion, contact at ~0.24 s
	World->GetTimerManager().SetTimer(ShoveTimer, this, &ACBCharacter::ShoveHit, 0.17f, false);
}

void ACBCharacter::BeginHitStop(float Milliseconds)
{
	if (!GetWorld()) return;
	HitStopUntil = GetWorld()->GetTimeSeconds() + FMath::Clamp(Milliseconds, 40.f, 120.f) * 0.001f;
	CustomTimeDilation = 0.08f;
}

bool ACBCharacter::BeginGrab(ACBZombie* Z)
{
	if (!Z || bDead || bGrabbed || bLobbyDormant) return false;
	if (Abilities && Abilities->IsInvulnerable()) return false;
	if (GetWorld()->GetTimeSeconds() < GGrabImmuneUntil.FindOrAdd(this)) return false;
	bGrabbed = true;
	Grabber = Z;
	GrabEscape = 0.15f;
	GrabNextHurt = GetWorld()->GetTimeSeconds() + 0.45f;
	HitShake = 1.f;
	UCBAudio::Play2D(this, TEXT("player/hurt"), 0.9f, PlayerVoicePitch(0.75f, 0.9f));
	SetRadioSubtitle(TEXT("SEN"), TEXT("B\u0131rak lan! Space / F bas\u0131l\u0131 tut!"), 2.f);
	return true;
}

void ACBCharacter::MashGrabEscape()
{
	if (!bGrabbed) return;
	// stronger operators break free faster - increased significantly
	float Mash = 0.5f; // was 0.35 (0.17 original)
	switch (Operator)
	{
	case ECBOperator::Ironclad: case ECBOperator::Kasap: case ECBOperator::Breaker: Mash = 0.7f; break; // was 0.5 (0.26 original)
	case ECBOperator::Warden: case ECBOperator::Havoc: Mash = 0.6f; break; // was 0.4 (0.21 original)
	default: break;
	}
	GrabEscape = FMath::Min(1.f, GrabEscape + Mash);
	HitShake = FMath::Max(HitShake, 0.35f);
	UCBAudio::Play2D(this, TEXT("weapons/melee"), 0.35f, 1.4f);
}

// Called every tick while grab keys are held - auto-mash for accessibility
void ACBCharacter::TickGrabAutoMash(float Dt)
{
	if (!bGrabbed) return;
	// Auto-mash when Space or F held (accessibility: don't require rapid tapping)
	if (bGrabMashHeld)
	{
		// Scale by operator strength - much faster now
		float MashRate = 2.0f; // per second (was 0.8)
		switch (Operator)
		{
		case ECBOperator::Ironclad: case ECBOperator::Kasap: case ECBOperator::Breaker: MashRate = 3.0f; break; // was 1.2
		case ECBOperator::Warden: case ECBOperator::Havoc: MashRate = 2.5f; break; // was 1.0
		default: break;
		}
		GrabEscape = FMath::Min(1.f, GrabEscape + MashRate * Dt);
	}
}

void ACBCharacter::TickGrab(float Dt)
{
	if (!bGrabbed) return;
	ACBZombie* Z = Grabber.Get();
	if (!Z || Z->IsDead() || bDead)
	{
		bGrabbed = false;
		Grabber.Reset();
		GGrabImmuneUntil.FindOrAdd(this) = GetWorld()->GetTimeSeconds() + 10.f;
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	// tug toward the zombie, look at it
	const FVector ToZ = (Z->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	AddMovementInput(ToZ, 0.35f);
	if (Controller)
	{
		const FRotator Want = ToZ.Rotation();
		FRotator Cur = Controller->GetControlRotation();
		const float YawDelta = FMath::FindDeltaAngleDegrees(Cur.Yaw, Want.Yaw);
		Cur.Yaw += FMath::Clamp(YawDelta, -240.f * Dt, 240.f * Dt);
		Cur.Pitch = FMath::FInterpTo(Cur.Pitch, -8.f, Dt, 4.f);
		Controller->SetControlRotation(Cur);
	}
	if (Now >= GrabNextHurt)
	{
		GrabNextHurt = Now + 0.55f;
		TakeDamage(8.f, FDamageEvent(), Z->GetController(), Z);
		HitShake = 1.f;
		ACBVfx::BloodFromHit(this, GetActorLocation() + FVector(0.f, 0.f, 60.f), -ToZ, this, 0.7f);
	}
	// A21.8: test the full bar BEFORE the slow decay - decaying first left a full bar at 0.9998 forever
	if (GrabEscape >= 0.995f)
	{
		bGrabbed = false;
		bGrabMashHeld = false;
		GrabEscape = 0.f;
		Grabber.Reset();
		GGrabImmuneUntil.FindOrAdd(this) = Now + 12.f;
		Z->Stagger(1.1f);
		Z->ApplyKnock(-ToZ * 500.f + FVector(0.f, 0.f, 180.f));
		BeginHitStop(50.f);
		HitShake = 0.7f;
		UCBAudio::Play2D(this, TEXT("weapons/melee"), 0.8f, 0.75f);
		return;
	}
	GrabEscape = FMath::Max(0.f, GrabEscape - Dt * 0.01f); // slow decay while still held
}

void ACBCharacter::ShoveHit()
{
	UWorld* World = GetWorld();
	if (!World || bDead) return;
	WeaponKick += 6.f;
	RecoilKick += FRotator(-2.2f, 0.f, 3.5f);
	HitShake = FMath::Max(HitShake, 0.35f);

	const FVector Origin = GetActorLocation();
	const FVector Fwd = (Camera ? Camera->GetForwardVector() : GetActorForwardVector()).GetSafeNormal2D();
	// A23.2: pistol in hand = pistol-whip (sharper, more damage), long gun = buttstroke (more shove)
	const bool bWhip = Weapon.Archetype == ECBWeaponArchetype::Pistol;
	const bool bButt = !bWhip && !Weapon.bMelee && Weapon.Archetype != ECBWeaponArchetype::Melee;
	const float Dmg = (Weapons.IsValidIndex(2) ? Weapons[2].Damage : 20.f) * 0.55f * BonusDamage * (bWhip ? 1.3f : 1.f);
	const bool bKick = GShoveKick.FindOrAdd(this);
	bool bHit = false;
	TArray<ACBZombie*> HitList;
	// A25.1: the first zombie in front takes the real blow - 80 % it goes down for good, 20 % it loses a third of
	// its health and reels. Heavies (boss / tank / giant / charger) never drop to one strike: they only stagger.
	ACBZombie* Prime = nullptr;
	{
		float BestD = 1e9f;
		for (TActorIterator<ACBZombie> It(World); It; ++It)
		{
			if (It->IsDead()) continue;
			const FVector To = It->GetActorLocation() - Origin;
			const float Reach = 220.f + 35.f * It->GetActorScale3D().X;
			if (To.Size2D() > Reach || FVector::DotProduct(To.GetSafeNormal2D(), Fwd) < 0.35f) continue;
			if (To.Size2D() < BestD) { BestD = To.Size2D(); Prime = *It; }
		}
	}
	if (Prime)
	{
		const FVector To = Prime->GetActorLocation() - Origin;
		const bool bKill = !Prime->IsHeavy() && FMath::FRand() < 0.8f;
		const float Amount = bKill ? Prime->Stats.Health * 3.f : Prime->Stats.Health * (Prime->IsHeavy() ? 0.12f : 0.34f);
		UGameplayStatics::ApplyDamage(Prime, Amount, GetController(), this, UDamageType::StaticClass());
		ACBVfx::BloodFromHit(this, Prime->GetActorLocation() + FVector(0.f, 0.f, bKick ? 50.f : 65.f), Fwd, Prime, bKill ? 1.7f : 1.f);
		UCBAudio::Play(this, TEXT("combat/hit_melee"), Prime->GetActorLocation(), 1.f, bKill ? 0.62f : 0.8f);
		if (bKill) UCBAudio::Play(this, TEXT("combat/hit_crit"), Prime->GetActorLocation(), 0.7f, 0.7f);
		if (!Prime->IsDead())
		{
			const float H = Prime->IsHeavy() ? 0.35f : 1.f;
			Prime->ApplyKnock(To.GetSafeNormal2D() * 1100.f * H * (bKick ? 1.5f : (bButt ? 1.25f : 1.f)) + FVector(0.f, 0.f, 240.f * H));
			Prime->Stagger(Prime->IsHeavy() ? 0.6f : 1.4f);
		}
		else if (bKick)
		{
			// the body flies back off the boot
			Prime->ApplyKnock(To.GetSafeNormal2D() * 1300.f + FVector(0.f, 0.f, 300.f));
		}
		HitList.Add(Prime);
		bHit = true;
	}
	for (TActorIterator<ACBZombie> It(World); It; ++It)
	{
		if (It->IsDead() || *It == Prime) continue;
		const FVector To = It->GetActorLocation() - Origin;
		// A18.4: longer reach so the elbow / buttstock actually lands
		const float Reach = 220.f + 35.f * It->GetActorScale3D().X;
		if (To.Size2D() > Reach || FVector::DotProduct(To.GetSafeNormal2D(), Fwd) < 0.35f) continue;
		// same relative bite on every difficulty / wave: scale by how much this zombie's health was raised from base
		const float Base = CBData::GetZombieStats(It->GetKind()).Health;
		const float HpScale = Base > 1.f ? FMath::Clamp(It->Stats.Health / Base, 1.f, 10.f) : 1.f;
		// finisher: a weakened ordinary zombie goes down for good
		const bool bFinisher = !It->IsHeavy() && It->GetHealthFraction() < 0.35f;
		UGameplayStatics::ApplyDamage(*It, bFinisher ? It->Stats.Health * 2.f : Dmg * HpScale, GetController(), this, UDamageType::StaticClass());
		if (bFinisher)
		{
			ACBVfx::BloodFromHit(this, It->GetActorLocation() + FVector(0.f, 0.f, 60.f), Fwd, *It, 1.6f);
			UCBAudio::Play(this, TEXT("combat/hit_melee"), It->GetActorLocation(), 1.f, 0.7f);
		}
		const float Heavy = It->IsBoss() || It->GetKind() == ECBZombieKind::Tank ? 0.35f : 1.f;
		It->ApplyKnock(To.GetSafeNormal2D() * 900.f * Heavy * (bButt ? 1.25f : 1.f) + FVector(0.f, 0.f, 220.f * Heavy));
		It->Stagger(Heavy < 1.f ? 0.45f : 0.85f);
		UCBAudio::Play(this, UCBAudio::Variant(this, TEXT("combat/hit_flesh"), 2), It->GetActorLocation(), 0.95f, 0.8f);
		ACBVfx::Impact(this, It->GetActorLocation() + FVector(0.f, 0.f, 40.f), -To.GetSafeNormal2D(), true);
		ACBVfx::BloodFromHit(this, It->GetActorLocation() + FVector(0.f, 0.f, 45.f), Fwd, *It, 0.9f);
		HitList.Add(*It);
		bHit = true;
	}
	// knock the ones stacked behind the first contact
	if (HitList.Num() > 0)
	{
		ACBZombie* Front = HitList[0];
		for (TActorIterator<ACBZombie> It(World); It; ++It)
		{
			if (It->IsDead() || HitList.Contains(*It)) continue;
			const FVector To = It->GetActorLocation() - Front->GetActorLocation();
			if (To.Size2D() < 140.f && FVector::DotProduct(To.GetSafeNormal2D(), Fwd) > 0.2f)
			{
				It->ApplyKnock(Fwd * 500.f + FVector(0.f, 0.f, 140.f));
				It->Stagger(0.4f);
			}
		}
		BeginHitStop(70.f);
	}
	HitShake = FMath::Max(HitShake, bHit ? 0.85f : 0.25f);
	if (bHit) RecoilKick += FRotator(-2.5f, FMath::FRandRange(-2.f, 2.f), FMath::FRandRange(-1.f, 1.f));
}

// ------------------------------------------------------------------ input

void ACBCharacter::EnsureInputAssets()
{
	if (MappingContext) return;

	auto MakeAction = [this](const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* A = NewObject<UInputAction>(this, FName(Name));
		A->ValueType = Type;
		return A;
	};
	IA_MoveForward = MakeAction(TEXT("IA_MoveForward"), EInputActionValueType::Axis1D);
	IA_MoveRight   = MakeAction(TEXT("IA_MoveRight"), EInputActionValueType::Axis1D);
	IA_Look        = MakeAction(TEXT("IA_Look"), EInputActionValueType::Axis2D);
	IA_LookPad     = MakeAction(TEXT("IA_LookPad"), EInputActionValueType::Axis2D);
	IA_Fire        = MakeAction(TEXT("IA_Fire"), EInputActionValueType::Boolean);
	IA_Aim         = MakeAction(TEXT("IA_Aim"), EInputActionValueType::Boolean);
	IA_Sprint      = MakeAction(TEXT("IA_Sprint"), EInputActionValueType::Boolean);
	IA_Jump        = MakeAction(TEXT("IA_Jump"), EInputActionValueType::Boolean);
	IA_Crouch      = MakeAction(TEXT("IA_Crouch"), EInputActionValueType::Boolean);
	IA_Reload      = MakeAction(TEXT("IA_Reload"), EInputActionValueType::Boolean);
	IA_LeanLeft    = MakeAction(TEXT("IA_LeanLeft"), EInputActionValueType::Boolean);
	IA_LeanRight   = MakeAction(TEXT("IA_LeanRight"), EInputActionValueType::Boolean);
	IA_Flashlight  = MakeAction(TEXT("IA_Flashlight"), EInputActionValueType::Boolean);
	IA_Restart     = MakeAction(TEXT("IA_Restart"), EInputActionValueType::Boolean);
	IA_Ability1    = MakeAction(TEXT("IA_Ability1"), EInputActionValueType::Boolean);
	IA_Ability2    = MakeAction(TEXT("IA_Ability2"), EInputActionValueType::Boolean);
	IA_Ability3    = MakeAction(TEXT("IA_Ability3"), EInputActionValueType::Boolean);
	IA_Shout       = MakeAction(TEXT("IA_Shout"), EInputActionValueType::Boolean);
	IA_Switch      = MakeAction(TEXT("IA_Switch"), EInputActionValueType::Axis1D);
	IA_WeaponWheel = MakeAction(TEXT("IA_WeaponWheel"), EInputActionValueType::Boolean);
	IA_Melee       = MakeAction(TEXT("IA_Melee"), EInputActionValueType::Boolean);
	IA_Support     = MakeAction(TEXT("IA_Support"), EInputActionValueType::Boolean);
	IA_Interact    = MakeAction(TEXT("IA_Interact"), EInputActionValueType::Boolean);
	IA_Pause       = MakeAction(TEXT("IA_Pause"), EInputActionValueType::Boolean);
	IA_Pause->bTriggerWhenPaused = true;
	IA_GrabMash    = MakeAction(TEXT("IA_GrabMash"), EInputActionValueType::Boolean);

	MappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Bodycam"));
	UInputMappingContext* C = MappingContext;
	auto MapNegated = [this, C](UInputAction* Action, const FKey& Key)
	{
		FEnhancedActionKeyMapping& M = C->MapKey(Action, Key);
		M.Modifiers.Add(NewObject<UInputModifierNegate>(this));
	};

	C->MapKey(IA_MoveForward, EKeys::W);
	MapNegated(IA_MoveForward, EKeys::S);
	C->MapKey(IA_MoveRight, EKeys::D);
	MapNegated(IA_MoveRight, EKeys::A);
	C->MapKey(IA_Look, EKeys::Mouse2D);
	C->MapKey(IA_Fire, EKeys::LeftMouseButton);
	C->MapKey(IA_Aim, EKeys::RightMouseButton);
	C->MapKey(IA_Sprint, EKeys::LeftShift);
	C->MapKey(IA_Jump, EKeys::SpaceBar);
	C->MapKey(IA_Crouch, EKeys::C);
	C->MapKey(IA_Crouch, EKeys::LeftControl);
	C->MapKey(IA_Reload, EKeys::R);
	C->MapKey(IA_LeanLeft, EKeys::Q);
	C->MapKey(IA_LeanRight, EKeys::E);
	// F = interact (hold), flashlight moved to L
	C->MapKey(IA_Flashlight, EKeys::L);
	C->MapKey(IA_Interact, EKeys::F);
	C->MapKey(IA_Interact, EKeys::Gamepad_DPad_Down);
	C->MapKey(IA_Restart, EKeys::Enter);
	C->MapKey(IA_Ability1, EKeys::One);
	C->MapKey(IA_Ability2, EKeys::Two);
	C->MapKey(IA_Ability3, EKeys::Three);
	C->MapKey(IA_Shout, EKeys::H);
	C->MapKey(IA_Switch, EKeys::MouseWheelAxis);
	C->MapKey(IA_WeaponWheel, EKeys::Tab);
	C->MapKey(IA_WeaponWheel, EKeys::Gamepad_Special_Left);
	C->MapKey(IA_Melee, EKeys::V);
	C->MapKey(IA_Support, EKeys::B);
	C->MapKey(IA_Pause, EKeys::Escape);
	C->MapKey(IA_Pause, EKeys::P);
	// Grab mash: Space + F (same as jump/interact, but tracked separately for hold)
	C->MapKey(IA_GrabMash, EKeys::SpaceBar);
	C->MapKey(IA_GrabMash, EKeys::F);

	C->MapKey(IA_MoveForward, EKeys::Gamepad_LeftY);
	C->MapKey(IA_MoveRight, EKeys::Gamepad_LeftX);
	C->MapKey(IA_LookPad, EKeys::Gamepad_Right2D);
	C->MapKey(IA_Fire, EKeys::Gamepad_RightTrigger);
	C->MapKey(IA_Aim, EKeys::Gamepad_LeftTrigger);
	C->MapKey(IA_Sprint, EKeys::Gamepad_LeftThumbstick);
	C->MapKey(IA_Jump, EKeys::Gamepad_FaceButton_Bottom);
	C->MapKey(IA_Crouch, EKeys::Gamepad_FaceButton_Right);
	C->MapKey(IA_Reload, EKeys::Gamepad_FaceButton_Left);
	C->MapKey(IA_LeanLeft, EKeys::Gamepad_LeftShoulder);
	C->MapKey(IA_LeanRight, EKeys::Gamepad_RightShoulder);
	C->MapKey(IA_Flashlight, EKeys::Gamepad_DPad_Up);
	C->MapKey(IA_Ability1, EKeys::Gamepad_DPad_Left);
	C->MapKey(IA_Ability2, EKeys::Gamepad_DPad_Right);
	C->MapKey(IA_Ability3, EKeys::Gamepad_FaceButton_Top);
	C->MapKey(IA_Shout, EKeys::Gamepad_DPad_Down);
	C->MapKey(IA_Melee, EKeys::Gamepad_RightThumbstick);
	C->MapKey(IA_Pause, EKeys::Gamepad_Special_Right);
	// Grab mash gamepad: A button (bottom face) + X button (right face)
	C->MapKey(IA_GrabMash, EKeys::Gamepad_FaceButton_Bottom);
	C->MapKey(IA_GrabMash, EKeys::Gamepad_FaceButton_Right);
}

void ACBCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();
	EnsureInputAssets();
	if (APlayerController* PC = Cast<APlayerController>(Controller))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Sub->AddMappingContext(MappingContext, 0);
		}
		PC->ConsoleCommand(TEXT("r.Upscale.Panini.D 0.3"));
		PC->ConsoleCommand(TEXT("r.Upscale.Panini.S 0.05"));
		PC->ConsoleCommand(TEXT("r.Tonemapper.Sharpen 0.6"));
	}
}

void ACBCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	EnsureInputAssets();
	UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!EIC) return;

	EIC->BindAction(IA_MoveForward, ETriggerEvent::Triggered, this, &ACBCharacter::OnMoveForward);
	EIC->BindAction(IA_MoveForward, ETriggerEvent::Completed, this, &ACBCharacter::OnMoveStop);
	EIC->BindAction(IA_MoveRight, ETriggerEvent::Triggered, this, &ACBCharacter::OnMoveRight);
	EIC->BindAction(IA_MoveRight, ETriggerEvent::Completed, this, &ACBCharacter::OnStrafeStop);
	EIC->BindAction(IA_Look, ETriggerEvent::Triggered, this, &ACBCharacter::OnLook);
	EIC->BindAction(IA_LookPad, ETriggerEvent::Triggered, this, &ACBCharacter::OnLookPad);
	EIC->BindAction(IA_Fire, ETriggerEvent::Started, this, &ACBCharacter::OnFirePressed);
	EIC->BindAction(IA_Fire, ETriggerEvent::Completed, this, &ACBCharacter::OnFireReleased);
	EIC->BindAction(IA_Aim, ETriggerEvent::Started, this, &ACBCharacter::OnAimPressed);
	EIC->BindAction(IA_Aim, ETriggerEvent::Completed, this, &ACBCharacter::OnAimReleased);
	EIC->BindAction(IA_Sprint, ETriggerEvent::Started, this, &ACBCharacter::OnSprintPressed);
	EIC->BindAction(IA_Sprint, ETriggerEvent::Completed, this, &ACBCharacter::OnSprintReleased);
	EIC->BindAction(IA_Jump, ETriggerEvent::Started, this, &ACBCharacter::OnJumpPressed);
	EIC->BindAction(IA_Jump, ETriggerEvent::Completed, this, &ACBCharacter::OnJumpReleased);
	EIC->BindAction(IA_Crouch, ETriggerEvent::Started, this, &ACBCharacter::OnCrouchToggle);
	EIC->BindAction(IA_Reload, ETriggerEvent::Started, this, &ACBCharacter::OnReload);
	EIC->BindAction(IA_LeanLeft, ETriggerEvent::Started, this, &ACBCharacter::OnLeanLeftPressed);
	EIC->BindAction(IA_LeanLeft, ETriggerEvent::Completed, this, &ACBCharacter::OnLeanLeftReleased);
	EIC->BindAction(IA_LeanRight, ETriggerEvent::Started, this, &ACBCharacter::OnLeanRightPressed);
	EIC->BindAction(IA_LeanRight, ETriggerEvent::Completed, this, &ACBCharacter::OnLeanRightReleased);
	EIC->BindAction(IA_Flashlight, ETriggerEvent::Started, this, &ACBCharacter::OnFlashlight);
	EIC->BindAction(IA_Restart, ETriggerEvent::Started, this, &ACBCharacter::OnRestart);
	EIC->BindAction(IA_Ability1, ETriggerEvent::Started, this, &ACBCharacter::OnAbility1Pressed);
	EIC->BindAction(IA_Ability2, ETriggerEvent::Started, this, &ACBCharacter::OnAbility2Pressed);
	EIC->BindAction(IA_Ability3, ETriggerEvent::Started, this, &ACBCharacter::OnAbility3Pressed);
	EIC->BindAction(IA_Ability1, ETriggerEvent::Completed, this, &ACBCharacter::OnAbility1Released);
	EIC->BindAction(IA_Ability2, ETriggerEvent::Completed, this, &ACBCharacter::OnAbility2Released);
	EIC->BindAction(IA_Ability3, ETriggerEvent::Completed, this, &ACBCharacter::OnAbility3Released);
	EIC->BindAction(IA_Shout, ETriggerEvent::Started, this, &ACBCharacter::OnShout);
	EIC->BindAction(IA_Switch, ETriggerEvent::Triggered, this, &ACBCharacter::OnSwitchWeapon);
	EIC->BindAction(IA_WeaponWheel, ETriggerEvent::Started, this, &ACBCharacter::OnWeaponWheelPressed);
	EIC->BindAction(IA_WeaponWheel, ETriggerEvent::Completed, this, &ACBCharacter::OnWeaponWheelReleased);
	EIC->BindAction(IA_Melee, ETriggerEvent::Started, this, &ACBCharacter::OnMelee);
	EIC->BindAction(IA_Support, ETriggerEvent::Started, this, &ACBCharacter::OnSupport);
	EIC->BindAction(IA_Interact, ETriggerEvent::Started, this, &ACBCharacter::OnInteractPressed);
	EIC->BindAction(IA_Interact, ETriggerEvent::Completed, this, &ACBCharacter::OnInteractReleased);
	EIC->BindAction(IA_Pause, ETriggerEvent::Started, this, &ACBCharacter::OnPause);
	EIC->BindAction(IA_GrabMash, ETriggerEvent::Started, this, &ACBCharacter::OnGrabMashPressed);
	EIC->BindAction(IA_GrabMash, ETriggerEvent::Completed, this, &ACBCharacter::OnGrabMashReleased);
}

void ACBCharacter::OnMoveForward(const FInputActionValue& Value)
{
	if (bDead) return;
	ForwardInput = Value.Get<float>();
	AddMovementInput(GetActorForwardVector(), ForwardInput);
}

void ACBCharacter::OnMoveRight(const FInputActionValue& Value)
{
	if (bDead) return;
	RightInput = Value.Get<float>();
	AddMovementInput(GetActorRightVector(), RightInput);
}

void ACBCharacter::OnMoveStop(const FInputActionValue& Value) { ForwardInput = 0.f; }
void ACBCharacter::OnStrafeStop(const FInputActionValue& Value) { RightInput = 0.f; }

void ACBCharacter::OnLook(const FInputActionValue& Value)
{
	if (bDead) return;
	const FVector2D V = Value.Get<FVector2D>();
	const float Sens = MouseSensitivity * (bAiming ? 0.6f : 1.f);
	AddControllerYawInput(V.X * Sens);
	AddControllerPitchInput(-V.Y * Sens);
}

void ACBCharacter::OnLookPad(const FInputActionValue& Value)
{
	if (bDead) return;
	const FVector2D V = Value.Get<FVector2D>();
	const float Rate = GamepadLookRate * (bAiming ? 0.55f : 1.f) * GetWorld()->GetDeltaSeconds();
	AddControllerYawInput(V.X * Rate);
	AddControllerPitchInput(-V.Y * Rate);
}

void ACBCharacter::SetLobbyDormant(bool bDormant)
{
	bLobbyDormant = bDormant;
	bTriggerHeld = false;
	bAiming = false;
	SetActorHiddenInGame(bDormant);
	SetActorEnableCollision(!bDormant);
	if (WeaponRoot) WeaponRoot->SetHiddenInGame(bDormant, true);
	if (WeaponMesh) WeaponMesh->SetVisibility(!bDormant);
	if (MagMesh) MagMesh->SetVisibility(!bDormant && bHasMagPart);
	if (PlaceholderBody) PlaceholderBody->SetVisibility(false);
	if (PlaceholderBarrel) PlaceholderBarrel->SetVisibility(false);
	if (BarrelMesh) BarrelMesh->SetVisibility(!bDormant && BarrelMesh->GetStaticMesh() != nullptr);
	if (MuzzleFlash) MuzzleFlash->SetVisibility(false);
	if (Flashlight) Flashlight->SetVisibility(false);
	if (GetMesh()) GetMesh()->SetVisibility(!bDormant);
	if (FPArms) FPArms->SetVisibility(!bDormant && FPAnim != nullptr);
	if (FPProp) FPProp->SetVisibility(false);
	if (Camera) Camera->SetActive(!bDormant);
	if (bDormant) DisableInput(Cast<APlayerController>(GetController()));
	else EnableInput(Cast<APlayerController>(GetController()));
}

void ACBCharacter::OnFirePressed(const FInputActionValue& Value)
{
	if (bLobbyDormant || bDead) return;
	// menus / pause / lobby: a click on UI must never pull the trigger
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (PC->bShowMouseCursor) return;
	}
	// A17: a click picks the highlighted weapon and closes the wheel
	if (bWeaponWheel)
	{
		bTriggerHeld = false;
		CloseWeaponWheel(true);
		return;
	}
	bTriggerHeld = true;
	if (Abilities && Abilities->IsAiming())
	{
		Abilities->ConfirmAim();
		bTriggerHeld = false;
		return;
	}
	if (bJammed && HandAct != ECBHandAct::Jam && !bReloading)
	{
		// dead trigger -> tap, rack, bang (malfunction drill)
		UCBAudio::Play2D(this, TEXT("weapons/empty"), 0.8f, 0.8f);
		StartHandAction(ECBHandAct::Jam, 1.25f);
		bTriggerHeld = false;
		return;
	}
	// A13.2: fire interrupts tube loading — keep whatever shells are in, pump if needed, shoot
	if (bReloading && IsTubeFedShotgun())
	{
		InterruptTubeReload(true);
		return;
	}
	if (Weapon.bMelee || Weapon.Archetype == ECBWeaponArchetype::Melee)
	{
		MeleeHoldStart = GetWorld()->GetTimeSeconds();
		return;
	}
	if (CanFire()) FireOnce();
}

void ACBCharacter::OnFireReleased(const FInputActionValue& Value)
{
	bTriggerHeld = false;
	if (MeleeHoldStart >= 0.f && (Weapon.bMelee || Weapon.Archetype == ECBWeaponArchetype::Melee) && !bDead)
	{
		const float Held = GetWorld()->GetTimeSeconds() - MeleeHoldStart;
		MeleeHoldStart = -1.f;
		MeleeAttack(Weapon, Held >= 0.3f);
	}
	MeleeHoldStart = -1.f;
}

float ACBCharacter::GetMeleeCharge() const
{
	if (MeleeHoldStart < 0.f || !GetWorld()) return 0.f;
	return FMath::Clamp((GetWorld()->GetTimeSeconds() - MeleeHoldStart - 0.12f) / 0.5f, 0.f, 1.f);
}

bool ACBCharacter::SpendStamina(float Cost)
{
	const bool bEnough = Stamina >= Cost;
	Stamina = FMath::Max(0.f, Stamina - Cost);
	if (GetWorld()) StaminaRegenAt = GetWorld()->GetTimeSeconds() + 0.8f;
	return bEnough;
}

void ACBCharacter::OnAimPressed(const FInputActionValue& Value)
{
	if (Abilities && Abilities->IsAiming())
	{
		Abilities->CancelAim();
		return;
	}
	// Minigun: start spin-up when aiming (no ADS zoom for minigun)
	if (Weapon.bMinigunSpinUp)
	{
		bMinigunSpinUp = true;
		MinigunSpinStartTime = GetWorld()->GetTimeSeconds();
		UCBAudio::Play2D(this, TEXT("weapons/switch"), 0.5f, 0.8f); // spin-up start sound
	}
	else
	{
		bAiming = !bDead;
		UpdateMovementSpeed();
	}
}

void ACBCharacter::OnAimReleased(const FInputActionValue& Value)
{
	// Minigun: start spin-down when aim released
	if (Weapon.bMinigunSpinUp)
	{
		bMinigunSpinUp = false;
		UCBAudio::Play2D(this, TEXT("weapons/switch"), 0.5f, 1.2f); // spin-down sound
	}
	else
	{
		bAiming = false;
		UpdateMovementSpeed();
	}
}
void ACBCharacter::OnSprintPressed(const FInputActionValue& Value) { bSprintHeld = true; UpdateMovementSpeed(); }
void ACBCharacter::OnSprintReleased(const FInputActionValue& Value) { bSprintHeld = false; UpdateMovementSpeed(); }

void ACBCharacter::OnJumpPressed(const FInputActionValue& Value)
{
	if (bDead) return;
	if (bGrabbed) { MashGrabEscape(); bGrabMashHeld = true; return; }
	if (TryVault()) return;
	Jump();
	if (BodyAnim && AnimJump.Get() && GetCharacterMovement()->IsMovingOnGround()) BodyAnim->PlayAction(AnimJump.Get(), 1.2f, false, 0.08f, 0.25f);
}

void ACBCharacter::OnJumpReleased(const FInputActionValue& Value)
{
	StopJumping();
	if (bGrabbed) bGrabMashHeld = false;
}

void ACBCharacter::OnGrabMashPressed(const FInputActionValue& Value)
{
	if (bGrabbed) bGrabMashHeld = true;
}

void ACBCharacter::OnGrabMashReleased(const FInputActionValue& Value)
{
	bGrabMashHeld = false;
}

void ACBCharacter::OnCrouchToggle(const FInputActionValue& Value)
{
	if (bDead) return;
	if (!bIsCrouched) CBTryStartSlide(this, IsSprinting());
	if (bIsCrouched) UnCrouch(); else Crouch();
}

void ACBCharacter::OnInteractPressed(const FInputActionValue& Value)
{
	if (bGrabbed) { MashGrabEscape(); bGrabMashHeld = true; return; }
	bInteractHeld = true;
}

void ACBCharacter::OnInteractReleased(const FInputActionValue& Value)
{
	bInteractHeld = false;
	InteractHold = 0.f;
	if (bGrabbed) bGrabMashHeld = false;
}

void ACBCharacter::OnReload(const FInputActionValue& Value) { StartReload(); }
void ACBCharacter::OnLeanLeftPressed(const FInputActionValue& Value) { LeanTarget = -1.f; }
void ACBCharacter::OnLeanLeftReleased(const FInputActionValue& Value) { if (LeanTarget < 0.f) LeanTarget = 0.f; }
void ACBCharacter::OnLeanRightPressed(const FInputActionValue& Value) { LeanTarget = 1.f; }
void ACBCharacter::OnLeanRightReleased(const FInputActionValue& Value) { if (LeanTarget > 0.f) LeanTarget = 0.f; }

void ACBCharacter::OnFlashlight(const FInputActionValue& Value)
{
	Flashlight->ToggleVisibility();
	UCBAudio::Play2D(this, TEXT("weapons/switch"), 0.35f, 1.6f);
}

void ACBCharacter::OnRestart(const FInputActionValue& Value)
{
	if (bDead)
	{
		ACBGameMode* GM = GetWorld()->GetAuthGameMode<ACBGameMode>();
		if (GM && GM->IsRunOver()) GM->RestartRun();
	}
}

void ACBCharacter::OnAbility1Pressed(const FInputActionValue& Value) { if (!bDead && Abilities) Abilities->Press(0); }
void ACBCharacter::OnAbility2Pressed(const FInputActionValue& Value) { if (!bDead && Abilities) Abilities->Press(1); }
void ACBCharacter::OnAbility3Pressed(const FInputActionValue& Value) { if (!bDead && Abilities) Abilities->Press(2); }
void ACBCharacter::OnAbility1Released(const FInputActionValue& Value) { if (!bDead && Abilities) Abilities->Release(0); }
void ACBCharacter::OnAbility2Released(const FInputActionValue& Value) { if (!bDead && Abilities) Abilities->Release(1); }
void ACBCharacter::OnAbility3Released(const FInputActionValue& Value) { if (!bDead && Abilities) Abilities->Release(2); }
void ACBCharacter::OnShout(const FInputActionValue& Value) { if (!bDead && Abilities) { Abilities->Press(3); Abilities->Release(3); } }

void ACBCharacter::OnSwitchWeapon(const FInputActionValue& Value)
{
	if (bDead || Weapons.Num() < 2) return;
	// A17.4 / A22.9: while wheel open, scroll changes hover; free-scroll if profile/cvar on
	static TAutoConsoleVariable<int32> CVarScrollSwitch(TEXT("cb.wheel.ScrollSwitch"), -1, TEXT("1=on 0=off -1=use profile bWheelScrollSwitch"));
	const float V = Value.Get<float>();
	if (FMath::Abs(V) < 0.1f) return;
	const int32 Dir = V > 0.f ? -1 : 1;
	if (bWeaponWheel)
	{
		WheelHover = (WheelHover + Dir + Weapons.Num()) % Weapons.Num();
		WheelCursor = FVector2D::ZeroVector;
		return;
	}
	bool bScrollOk = false;
	const int32 CVar = CVarScrollSwitch.GetValueOnGameThread();
	if (CVar >= 0) bScrollOk = CVar != 0;
	else if (const ACBPlayerController* PC = Cast<ACBPlayerController>(Controller))
	{
		if (const UCBProfile* P = PC->GetProfile()) bScrollOk = P->bWheelScrollSwitch;
	}
	if (!bScrollOk) return;
	if (GetWorld()->GetTimeSeconds() < SwitchEndTime - 0.2f) return;
	EquipSlot((Slot + Dir + Weapons.Num()) % Weapons.Num());
}

void ACBCharacter::OnWeaponWheelPressed(const FInputActionValue& Value)
{
	if (bDead || bLobbyDormant || bWeaponWheel || Weapons.Num() < 1) return;
	bWeaponWheel = true;
	WheelHover = Slot;
	WheelCursor = FVector2D::ZeroVector;
	WheelAlpha = 0.f;
	bTriggerHeld = false;
	// the mouse steers the wheel, not the camera (cursor stays hidden in game-only input mode)
	if (Controller) Controller->SetIgnoreLookInput(true);
	// A17.3: solo slow-mo while choosing
	if (UWorld* W = GetWorld())
	{
		SavedTimeDilation = W->GetWorldSettings()->TimeDilation;
		if (W->GetAuthGameMode() && GetNetMode() == NM_Standalone)
			W->GetWorldSettings()->SetTimeDilation(0.22f);
	}
}

void ACBCharacter::CloseWeaponWheel(bool bEquip)
{
	if (!bWeaponWheel) return;
	const int32 Pick = FMath::Clamp(WheelHover, 0, Weapons.Num() - 1);
	bWeaponWheel = false;
	if (Controller) Controller->SetIgnoreLookInput(false);
	if (UWorld* W = GetWorld())
		W->GetWorldSettings()->SetTimeDilation(SavedTimeDilation > 0.01f ? SavedTimeDilation : 1.f);
	if (bEquip && !bDead && Pick != Slot) EquipSlot(Pick);
}

void ACBCharacter::OnWeaponWheelReleased(const FInputActionValue& Value)
{
	CloseWeaponWheel(true);
}

void ACBCharacter::UpdateWeaponWheelHover()
{
	if (!bWeaponWheel || Weapons.Num() < 1) return;
	APlayerController* PC = Cast<APlayerController>(Controller);
	if (!PC) return;
	// Accumulate raw mouse motion into a virtual stick (the OS cursor is captured and hidden in game).
	float DX = 0.f, DY = 0.f;
	PC->GetInputMouseDelta(DX, DY);
	WheelCursor += FVector2D(DX, -DY) * 0.06f;
	const float StickX = PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX);
	const float StickY = PC->GetInputAnalogKeyState(EKeys::Gamepad_RightY);
	if (FMath::Abs(StickX) + FMath::Abs(StickY) > 0.35f) WheelCursor = FVector2D(StickX, -StickY);
	if (WheelCursor.Size() > 1.f) WheelCursor = WheelCursor.GetSafeNormal();
	if (WheelCursor.Size() < 0.35f) return; // centre dead zone: keep the current / scrolled choice
	float Ang = FMath::RadiansToDegrees(FMath::Atan2(WheelCursor.Y, WheelCursor.X)); // screen space, +Y down
	Ang = FMath::Fmod(Ang + 360.f + 90.f, 360.f); // 0 at top, clockwise
	const float Slice = 360.f / float(Weapons.Num());
	WheelHover = FMath::Clamp(FMath::FloorToInt(Ang / Slice), 0, Weapons.Num() - 1);
}

void ACBCharacter::OnMelee(const FInputActionValue& Value)
{
	Shove();
}

void ACBCharacter::OnPause(const FInputActionValue& Value)
{
	if (ACBGameMode* GM = GetWorld()->GetAuthGameMode<ACBGameMode>()) GM->TogglePause();
}

// ------------------------------------------------------------------ gameplay

bool ACBCharacter::IsSprinting() const
{
	return bSprintHeld && !bAiming && !bIsCrouched && !bTriggerHeld && !bDead && ForwardInput > 0.3f && GetVelocity().Size2D() > 50.f;
}

void ACBCharacter::UpdateMovementSpeed()
{
	float Speed = WalkSpeed;
	if (bSprintHeld && !bAiming) Speed *= 1.75f;
	if (bAiming) Speed *= 0.55f;
	if (Weapon.Archetype == ECBWeaponArchetype::LMG) Speed *= 0.9f;
	Speed *= SlowMultiplier * BonusMove;
	if (Abilities) Speed *= Abilities->GetMoveMult();
	// A20.4: under 35% HP limp — up to ~32% slower, sprint harder to hold
	LimpAlpha = 0.f;
	if (!bDead && MaxHealth > 1.f)
	{
		const float Frac = Health / MaxHealth;
		if (Frac < 0.35f) LimpAlpha = FMath::Clamp((0.35f - Frac) / 0.35f, 0.f, 1.f);
	}
	if (LimpAlpha > 0.f)
	{
		Speed *= FMath::Lerp(1.f, 0.68f, LimpAlpha);
		if (bSprintHeld) Speed *= FMath::Lerp(1.f, 0.88f, LimpAlpha);
	}
	if (CBWading(this)) Speed *= 0.72f; // A43: knee-deep
	GetCharacterMovement()->MaxWalkSpeed = Speed;
}

void ACBCharacter::ApplyDarkness(float Amount, float Duration)
{
	const float Now = GetWorld()->GetTimeSeconds();
	DarknessAmt = FMath::Max(Now < DarknessEnd ? DarknessAmt : 0.f, FMath::Clamp(Amount, 0.f, 1.f));
	DarknessEnd = FMath::Max(DarknessEnd, Now + Duration);
}

void ACBCharacter::ApplySlow(float Multiplier, float Duration)
{
	SlowMultiplier = FMath::Clamp(Multiplier, 0.2f, 1.f);
	SlowEndTime = GetWorld()->GetTimeSeconds() + Duration;
	HitShake = FMath::Max(HitShake, 0.6f);
}

void ACBCharacter::Resupply(float HealFraction)
{
	if (bDead) return;
	for (int32 i = 0; i < Weapons.Num(); ++i) Reserve[i] = FMath::Max(Reserve[i], Weapons[i].ReserveAmmo);
	Health = FMath::Min(MaxHealth, Health + MaxHealth * HealFraction);
}

void ACBCharacter::SetCostume(const FLinearColor& Primary, const FLinearColor& Secondary)
{
	CostumePrimary = Primary;
	CostumeSecondary = Secondary;
	if (!GetMesh() || !GetMesh()->GetSkeletalMeshAsset()) return;
	for (int32 i = 0; i < GetMesh()->GetNumMaterials(); ++i)
	{
		if (UMaterialInstanceDynamic* MID = GetMesh()->CreateAndSetMaterialInstanceDynamic(i))
		{
			// CB body materials expose Tint / Tint2 (see cb_build_world.py); other materials ignore these
			MID->SetVectorParameterValue(TEXT("Tint"), Primary);
			MID->SetVectorParameterValue(TEXT("Tint2"), Secondary);
		}
	}
}

void ACBCharacter::Drain(float Amount)
{
	if (bDead || Amount <= 0.f) return;
	Health -= Amount;
	if (Health <= 0.f)
	{
		Health = 0.f;
		Die();
	}
}

void ACBCharacter::HealFraction(float Fraction)
{
	if (bDead) return;
	Health = FMath::Min(MaxHealth, Health + MaxHealth * Fraction);
}

void ACBCharacter::PlayAbilityAnim(ECBAbilityAnim Anim)
{
	if (!BodyAnim) return;
	UAnimSequence* S = nullptr;
	switch (Anim)
	{
	case ECBAbilityAnim::Throw: S = AnimThrow.Get(); break;
	case ECBAbilityAnim::Dash:  S = AnimDash.Get(); break;
	case ECBAbilityAnim::Shout: S = AnimShout.Get(); break;
	default:                    S = AnimCast.Get(); break;
	}
	if (S) BodyAnim->PlayAction(S, 1.4f, Anim != ECBAbilityAnim::Dash, 0.1f, 0.2f);
	if (bReloading) return;
	switch (Anim)
	{
	case ECBAbilityAnim::Throw: StartHandAction(ECBHandAct::Throw, 0.7f); break;
	case ECBAbilityAnim::Shout: StartHandAction(ECBHandAct::Shout, 0.9f); break;
	case ECBAbilityAnim::Cast:  StartHandAction(ECBHandAct::Cast, 0.65f); break;
	default: break;
	}
}

bool ACBCharacter::CanFire() const
{
	if (bLobbyDormant || bDead || bGrabbed || bReloading || IsSprinting() || Weapon.bMelee) return false;
	if (GetWorld()->GetTimeSeconds() < SwitchEndTime) return false;
	if (bJammed || HandAct == ECBHandAct::Jam || HandAct == ECBHandAct::Radio || HandAct == ECBHandAct::Throw
		|| HandAct == ECBHandAct::Bolt || HandAct == ECBHandAct::Pump || HandAct == ECBHandAct::Shout) return false;
	// Minigun: can only fire when spun up
	if (Weapon.bMinigunSpinUp && MinigunSpinAlpha < 0.6f) return false; // A24.6: rounds start at 60 % spin (~0.35 s)
	const float RateMult = (Abilities ? Abilities->GetFireRateMult() : 1.f) * BonusFireRate;
	return GetWorld()->GetTimeSeconds() - LastFireTime >= 60.f / FMath::Max(1.f, Weapon.RPM * RateMult);
}

FVector ACBCharacter::BurstMuzzleLocation() const
{
	// the kit rifle's muzzle scene component can sit on the lens (it follows the hidden own-gun mesh);
	// flash sprites placed there have no facing and blow up the renderer, so fall back to a point down the bore
	const FVector M = Muzzle->GetComponentLocation();
	const FVector C = Camera->GetComponentLocation();
	if (FVector::DistSquared(M, C) > 30.f * 30.f) return M;
	return C + Camera->GetForwardVector() * 75.f - Camera->GetUpVector() * 6.f + Camera->GetRightVector() * 4.f;
}

void ACBCharacter::FireOnce()
{
	if (Weapon.bMelee)
	{
		MeleeAttack(Weapon);
		return;
	}
	UWorld* World = GetWorld();
	const float Now = World->GetTimeSeconds();
	if (Ammo[Slot] <= 0)
	{
		LastFireTime = Now;
		UCBAudio::Play2D(this, TEXT("weapons/empty"), 0.7f);
		StartReload();
		return;
	}
	--Ammo[Slot];
	LastFireTime = Now;

	const FVector Start = Camera->GetComponentLocation();
	// A26: free aim - the shot leaves along the gun, which may lead the camera by a few degrees
	const FVector Forward = Camera->GetComponentTransform().TransformVectorNoScale(GGunLead.FindOrAdd(this).Vector());
	float Spread = FMath::Lerp(Weapon.SpreadHip, Weapon.SpreadADS, AimAlpha);
	Spread += (GetVelocity().Size2D() / 600.f) * (bAiming ? 0.4f : 1.5f);
	if (!GetCharacterMovement()->IsMovingOnGround()) Spread += 3.f;
	if (bIsCrouched) Spread *= 0.8f;

	const bool bCrit = Abilities && FMath::FRand() < Abilities->GetCritChance();
	const float DmgMul = (bCrit ? 2.f : 1.f) * (Abilities ? Abilities->GetDamageMult() : 1.f) * BonusDamage;
	for (int32 i = 0; i < Weapon.Pellets; ++i)
	{
		const FVector Dir = FMath::VRandCone(Forward, FMath::DegreesToRadians(Spread));
		TArray<AActor*> Ignore;
		Ignore.Add(this);
		HitScan(Start, Dir, Weapon.Range, Weapon.Damage * DmgMul, Weapon.Pierce, Ignore);
	}

	// A23.2: recoil with a shape. First shot lighter, sustained fire climbs harder (capped), sideways drift follows a
	// per-weapon wave instead of pure noise so a spray reads as a pattern the player can learn and pull against.
	FCBRecoilState& RS = GRecoil.FindOrAdd(this);
	RS.Interval = 60.f / FMath::Max(60.f, Weapon.RPM);
	RS.Burst = (Now - RS.LastShot < RS.Interval * 1.8f + 0.06f) ? RS.Burst + 1 : 0;
	RS.LastShot = Now;
	const bool bPistolArch = Weapon.Archetype == ECBWeaponArchetype::Pistol;
	const float FirstShot = RS.Burst == 0 ? (bPistolArch ? 0.85f : 0.7f) : 1.f;
	const float Climb = 1.f + FMath::Min(RS.Burst, 14) * (Weapon.Archetype == ECBWeaponArchetype::LMG ? 0.025f : 0.045f);
	const float RecoilMul = (bAiming ? 0.65f : 1.f) * (bIsCrouched ? 0.8f : 1.f) * FirstShot;
	const float P = Weapon.RecoilPitch * RecoilMul * Climb * FMath::FRandRange(0.9f, 1.1f);
	const float RecoilSeed = (float)(GetTypeHash(Weapon.Variant) % 1000) * 0.0137f;
	const float Wave = FMath::Sin(RS.Burst * 0.85f + RecoilSeed) * 0.65f + FMath::FRandRange(-0.35f, 0.35f);
	const float Y = Weapon.RecoilYaw * RecoilMul * Wave * (RS.Burst == 0 ? 0.5f : 1.f);
	// recoil climbs toward the top of the screen even when the camera is canted (leaning): rotate the kick by the roll
	if (Controller)
	{
		const float Roll = FMath::DegreesToRadians(LeanAlpha * LeanRoll);
		const float CP = P * FMath::Cos(Roll) + Y * FMath::Sin(Roll);
		const float CY = Y * FMath::Cos(Roll) - P * FMath::Sin(Roll);
		Controller->SetControlRotation(Controller->GetControlRotation() + FRotator(CP, CY, 0.f));
		RS.Accum += FRotator(CP, CY, 0.f);
	}
	// Pistols: snappy torque. Long guns: heavier muzzle climb + roll.
	const float Mass = (Weapon.Archetype == ECBWeaponArchetype::Pistol) ? 0.7f
		: ((Weapon.Archetype == ECBWeaponArchetype::LMG || Weapon.Archetype == ECBWeaponArchetype::Shotgun) ? 1.25f : 1.f);
	RecoilKick += FRotator(P * 0.9f * Mass, Y * 0.6f, FMath::FRandRange(-1.f, 1.f) * P * (0.55f + 0.35f * Mass));
	// visual kick per shot, capped: automatic bursts used to stack it until the gun slammed into the lens
	WeaponKick = FMath::Min(WeaponKick + (1.6f + P * 0.6f) * Mass, 6.f);
	// muzzle flip: pistols snap hard and settle fast (slide cycling), long guns buck into the shoulder
	ShotFlip = FMath::Min(ShotFlip + (Weapon.Archetype == ECBWeaponArchetype::Pistol ? 9.f : (Weapon.Archetype == ECBWeaponArchetype::Shotgun ? 8.f : 3.f + P)), 14.f);
	ShotPunch = 1.f;
	HitShake = FMath::Max(HitShake, Weapon.Archetype == ECBWeaponArchetype::Shotgun ? 0.35f : (Weapon.Archetype == ECBWeaponArchetype::Pistol ? 0.16f : 0.1f));

	MuzzleFlash->SetVisibility(true);
	MuzzleFlashEndTime = Now + 0.045f;
	if (CVarMuzzleFx.GetValueOnGameThread() != 0)
		ACBVfx::MuzzleBurst(this, BurstMuzzleLocation(), Camera->GetForwardVector(), Weapon.FlashColor,
			Weapon.Archetype == ECBWeaponArchetype::Pistol ? 0.7f : (Weapon.Archetype == ECBWeaponArchetype::Shotgun || Weapon.Archetype == ECBWeaponArchetype::LMG ? 1.35f : 1.f));
	if (FMath::FRand() < 0.6f) ACBVfx::MuzzleSmoke(this, Muzzle->GetComponentLocation(), Camera->GetForwardVector());
	{
		// A11.3: class bank + per-variant pitch/voice so AK ≠ M4 ≠ Magnum within shared pools
		FString Bank = Weapon.Sfx.IsEmpty() ? FString(TEXT("rifle")) : Weapon.Sfx;
		float Pitch = 1.f;
		float Vol = 0.95f;
		const FString& V = Weapon.Variant;
		if (V.Equals(TEXT("ak_ravager")) || V.Equals(TEXT("cehennem_m60")) || V.Equals(TEXT("kara_tufek"))) { Bank = TEXT("rifle"); Pitch = 0.86f; Vol = 1.05f; }
		else if (V.Equals(TEXT("carbine_m4")) || V.Equals(TEXT("sahin_karabina")) || V.Equals(TEXT("rifle"))) { Bank = TEXT("rifle"); Pitch = 1.02f; }
		else if (V.Equals(TEXT("bullpup_f2")) || V.Equals(TEXT("buzul_bullpup"))) { Bank = TEXT("rifle"); Pitch = 1.08f; }
		else if (V.Equals(TEXT("dmr_burst")) || V.Equals(TEXT("g3_avci"))) { Bank = TEXT("sniper"); Pitch = 1.05f; Vol = 1.0f; }
		else if (V.Equals(TEXT("magnum44")) || V.Equals(TEXT("altin_kartal"))) { Bank = TEXT("sniper"); Pitch = 1.18f; Vol = 1.05f; }
		else if (V.Equals(TEXT("viper9")) || V.Equals(TEXT("arc_pistol"))) { Bank = TEXT("pistol"); Pitch = 1.12f; }
		else if (V.Equals(TEXT("flare"))) { Bank = TEXT("shotgun"); Pitch = 1.15f; Vol = 0.9f; }
		else if (V.Equals(TEXT("vector")) || V.Equals(TEXT("toxin_smg")) || V.Equals(TEXT("sok_pdw"))) { Bank = TEXT("smg"); Pitch = 1.1f; }
		else if (V.Equals(TEXT("compact_mp")) || V.Equals(TEXT("sirt_pompasi"))) { Bank = TEXT("smg"); Pitch = 0.95f; }
		else if (V.Equals(TEXT("mezbaha")) || V.Equals(TEXT("double_barrel"))) { Bank = TEXT("shotgun"); Pitch = 0.9f; Vol = 1.08f; }
		else if (V.Equals(TEXT("saiga_auto")) || V.Equals(TEXT("frag12"))) { Bank = TEXT("shotgun"); Pitch = 1.05f; }
		else if (V.Equals(TEXT("dragons_breath"))) { Bank = TEXT("shotgun"); Pitch = 0.92f; }
		else if (V.Equals(TEXT("hunter_bolt"))) { Bank = TEXT("sniper"); Pitch = 0.92f; Vol = 1.1f; }
		else if (V.Equals(TEXT("anti_materiel")) || V.Equals(TEXT("rail_tufegi"))) { Bank = TEXT("sniper"); Pitch = 0.82f; Vol = 1.15f; }
		else if (V.Equals(TEXT("shredder")) || V.Equals(TEXT("lmg"))) { Bank = TEXT("lmg"); Pitch = 0.95f; }
		else if (Weapon.Archetype == ECBWeaponArchetype::Pistol) Pitch = 1.05f;
		else if (Weapon.Archetype == ECBWeaponArchetype::SMG) Pitch = 1.06f;
		else if (Weapon.Archetype == ECBWeaponArchetype::Shotgun) Pitch = 0.96f;
		else if (Weapon.Archetype == ECBWeaponArchetype::Sniper) Pitch = 0.94f;
		else if (Weapon.Archetype == ECBWeaponArchetype::LMG) Pitch = 0.9f;
		FString Cls = FString(TEXT("weapons/")) + Bank;
		int32 MaxVar = 8, MaxFar = 4;
		// A11.3: every gun has its own recording (SourceArt/Audio/cb_make_weapon_voices.py) - use it when imported
		const FString Own = FString(TEXT("weapons/g/")) + V;
		if (UCBAudio* AudioSys = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCBAudio>() : nullptr)
		{
			if (AudioSys->Get(Own)) { Cls = Own; Pitch = 1.f; MaxVar = 3; MaxFar = 2; }
		}
		const int32 Seed = GetTypeHash(V) + ShotCount;
		UCBAudio::Play2D(this, UCBAudio::VariantSeeded(this, Cls, MaxVar, Seed), Vol, Pitch);
		UCBAudio::Play2D(this, UCBAudio::VariantSeeded(this, Cls + TEXT("_far"), MaxFar, Seed + 17), 0.22f, Pitch * 0.98f);
		++ShotCount;
		if (bKitActive) KitPlay(TEXT("M4Fire"), 1.f, false);
		const bool bShell = Weapon.Archetype == ECBWeaponArchetype::Shotgun || Bank == TEXT("shotgun");
		const float CasePitch = bShell ? 0.85f : (Weapon.Archetype == ECBWeaponArchetype::Pistol || Bank == TEXT("pistol") ? 1.15f : (Weapon.Archetype == ECBWeaponArchetype::Sniper ? 0.9f : 1.f));
		if (!Grips.bPump && !Grips.bBolt && (!Weapon.bAutomatic || (ShotCount % 2) == 0))
		{
			FTimerHandle H;
			TWeakObjectPtr<ACBCharacter> Self(this);
			const FVector Drop = GetActorLocation() + GetActorRightVector() * 45.f - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 5.f);
			GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([Self, Drop, bShell, CasePitch]()
			{
				if (!Self.IsValid()) return;
				// A11.4: detect surface type for casing/hull sound
				const FVector TraceStart = Drop + FVector(0.f, 0.f, 20.f);
				const FVector TraceEnd = Drop - FVector(0.f, 0.f, 100.f);
				FHitResult Hit;
				FCollisionQueryParams Params(SCENE_QUERY_STAT(CBCasing), true);
				Params.AddIgnoredActor(Self.Get());
				const bool bHit = Self->GetWorld()->LineTraceSingleByChannel(Hit, TraceStart, TraceEnd, ECC_Visibility, Params);
				FName SurfaceType = NAME_None;
				if (bHit && Hit.PhysMaterial.IsValid())
				{
					SurfaceType = Hit.PhysMaterial->GetFName();
				}
				FString SoundName;
				if (bShell)
				{
					SoundName = UCBAudio::SelectCasingSound(Self.Get(), TEXT("hull"), SurfaceType);
				}
				else
				{
					SoundName = UCBAudio::SelectCasingSound(Self.Get(), TEXT("casing"), SurfaceType);
				}
				UCBAudio::Play(Self.Get(), SoundName, Drop, 0.35f, CasePitch * FMath::FRandRange(0.92f, 1.08f));
			}), FMath::FRandRange(0.38f, 0.6f), false);
		}
	}
	MakeNoise(1.f, this, GetActorLocation());
	if (BodyAnim && AnimFire.Get() && !BodyAnim->IsActionPlaying()) BodyAnim->PlayAction(AnimFire.Get(), 1.6f, true, 0.03f, 0.12f);

	if (Ammo[Slot] <= 0 && Reserve[Slot] > 0) { StartReload(); return; }
	// stoppages: cheap / hot automatics jam a little more often
	// rare: roughly once every 500-1000 rounds, and never on a fresh magazine
	const float JamChance = Weapon.Archetype == ECBWeaponArchetype::Pistol ? 0.001f : (Weapon.bAutomatic ? 0.0015f : 0.001f);
	const bool bFreshMag = Ammo[Slot] > Weapon.MagSize - 5;
	if (Ammo[Slot] > 0 && !bFreshMag && FMath::FRand() < JamChance)
	{
		bJammed = true;
		bTriggerHeld = false;
		return;
	}
	if (Grips.bPump) StartHandAction(ECBHandAct::Pump, FMath::Clamp(60.f / FMath::Max(1.f, Weapon.RPM) * 0.75f, 0.3f, 0.5f));
	else if (Grips.bBolt) StartHandAction(ECBHandAct::Bolt, FMath::Clamp(60.f / FMath::Max(1.f, Weapon.RPM) * 0.85f, 0.55f, 0.9f));
}

void ACBCharacter::HitScan(const FVector& Start, const FVector& Dir, float Range, float Damage, int32 PierceLeft, TArray<AActor*>& Ignore)
{
	UWorld* World = GetWorld();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(CBFire), true);
	Params.AddIgnoredActors(Ignore);
	FHitResult Hit;
	const FVector End = Start + Dir * Range;
	const bool bHit = World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params);
	const FVector TracerEnd = bHit ? Hit.ImpactPoint : End;
	if (CVarDebugShots.GetValueOnGameThread() != 0)
	{
		DrawDebugPoint(World, TracerEnd, 14.f, FColor::Red, false, 4.f);
		DebugImpacts.Add(TracerEnd);
		if (DebugImpacts.Num() > 12) DebugImpacts.RemoveAt(0);
	}
	if (FMath::FRand() < 0.45f)
	{
		ACBFx::SpawnBeam(World, Muzzle->GetComponentLocation(), TracerEnd, 0.6f, Weapon.TracerColor, 0.035f);
	}
	if (!bHit) return;

	ACBZombie* Zombie = Cast<ACBZombie>(Hit.GetActor());
	const bool bHead = Zombie && Zombie->IsHeadshot(Hit);
	const float Falloff = (float)FMath::GetMappedRangeValueClamped(FVector2D(Weapon.FalloffStart, Range), FVector2D(1.0, 0.55), (double)Hit.Distance);
	if (Zombie)
	{
		const bool bPowerful = Weapon.Archetype == ECBWeaponArchetype::Shotgun || Weapon.Archetype == ECBWeaponArchetype::Sniper
			|| Weapon.Archetype == ECBWeaponArchetype::LMG || Weapon.Damage >= 45.f;
		Zombie->NoteHit(Hit, bHead, Dir, bPowerful && Hit.Distance < 2500.f);
	}
	ApplyImpact(Hit, Dir, Damage * Falloff * (bHead ? Weapon.HeadshotMultiplier : 1.f), bHead);
	if (Zombie) ACBVfx::BloodFromHit(this, Hit.ImpactPoint, Dir, Zombie, bHead ? 1.6f : (Weapon.Archetype == ECBWeaponArchetype::Shotgun ? 1.3f : 1.f));

	if (Zombie && PierceLeft > 0)
	{
		Ignore.Add(Zombie);
		HitScan(Hit.ImpactPoint + Dir * 5.f, Dir, Range - Hit.Distance, Damage * 0.8f, PierceLeft - 1, Ignore);
	}
}

void ACBCharacter::ApplyImpact(const FHitResult& Hit, const FVector& Dir, float Damage, bool bHead)
{
	UWorld* World = GetWorld();
	ACBZombie* Zombie = Cast<ACBZombie>(Hit.GetActor());
	if (Zombie)
	{
		UGameplayStatics::ApplyPointDamage(Zombie, Damage, Dir, Hit, GetController(), this, UDamageType::StaticClass());
		// CoD-style hit confirm: white tick, bigger on headshots, red + kill sound on the killing round
		const bool bKill = Zombie->IsDead();
		HitMarkerTime = World->GetTimeSeconds();
		HitMarkerKind = bKill ? 2 : (bHead ? 1 : 0);
		if (bKill) UCBAudio::Play2D(this, TEXT("combat/kill"), 0.55f, FMath::FRandRange(0.95f, 1.05f));
		else UCBAudio::Play2D(this, TEXT("combat/hit_crit"), bHead ? 0.5f : 0.22f, bHead ? 1.0f : 1.6f);
		UCBAudio::Play(this, bHead ? FString(TEXT("combat/hit_crit")) : UCBAudio::Variant(this, TEXT("combat/hit_flesh"), 2), Hit.ImpactPoint, bHead ? 0.9f : 0.6f);
		if (BloodFX) UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, BloodFX, Hit.ImpactPoint, Hit.ImpactNormal.Rotation());
		ACBVfx::Impact(this, Hit.ImpactPoint, Hit.ImpactNormal, true);
		if (FMath::FRand() < FMath::Max(Weapon.StatusChance, 0.18f))
		{
			switch (Weapon.Impact)
			{
			case ECBImpact::Incendiary: Zombie->ApplyStatus(ECBStatus::Burn, 2.f, 4.f); break;
			case ECBImpact::Cryo:       Zombie->ApplyStatus(ECBStatus::Chill, 2.5f, 3.f); break;
			case ECBImpact::Toxic:      Zombie->ApplyStatus(ECBStatus::Toxin, 2.f, 4.f); break;
			default: break;
			}
		}
		if (Weapon.Impact == ECBImpact::Heavy) Zombie->ApplyKnock(Dir.GetSafeNormal2D() * 140.f);
	}
	else
	{
		ACBVfx::Impact(this, Hit.ImpactPoint, Hit.ImpactNormal, false);
		if (ImpactFX) UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, ImpactFX, Hit.ImpactPoint, Hit.ImpactNormal.Rotation());
		if (BulletHoleDecal) UGameplayStatics::SpawnDecalAtLocation(this, BulletHoleDecal, FVector(4.f, 5.f, 5.f), Hit.ImpactPoint, (-Hit.ImpactNormal).Rotation(), 25.f);
		// explosive props
		if (Hit.GetActor() && Hit.GetActor()->CanBeDamaged() && !Hit.GetActor()->IsA<ACBCharacter>())
		{
			UGameplayStatics::ApplyPointDamage(Hit.GetActor(), Damage, Dir, Hit, GetController(), this, UDamageType::StaticClass());
		}
	}

	// shock: chain to nearby zombies
	if (Weapon.Impact == ECBImpact::Shock && Weapon.Chain > 0 && Zombie)
	{
		TArray<ACBZombie*> Done = { Zombie };
		FVector From = Hit.ImpactPoint;
		for (int32 c = 0; c < Weapon.Chain; ++c)
		{
			ACBZombie* Best = nullptr;
			float BestD = 700.f * 700.f;
			for (TActorIterator<ACBZombie> It(World); It; ++It)
			{
				if (It->IsDead() || Done.Contains(*It)) continue;
				const float D = FVector::DistSquared(It->GetActorLocation(), From);
				if (D < BestD) { BestD = D; Best = *It; }
			}
			if (!Best) break;
			const FVector To = Best->GetActorLocation() + FVector(0.f, 0.f, 30.f);
			ACBVfx::Lightning(this, From, To, Weapon.TracerColor, 2.f);
			UGameplayStatics::ApplyDamage(Best, Damage * 0.6f, GetController(), this, UDamageType::StaticClass());
			Done.Add(Best);
			From = To;
		}
	}

	// explosive rounds
	if (Weapon.Impact == ECBImpact::Explosive || Weapon.AoeRadius > 0.f)
	{
		const float R = FMath::Max(Weapon.AoeRadius, 220.f);
		ACBVfx::Explosion(this, Hit.ImpactPoint, R, FLinearColor(1.f, 0.45f, 0.12f), false, false);
		UCBAudio::Play(this, TEXT("support/explosion"), Hit.ImpactPoint, 0.8f);
		for (TActorIterator<ACBZombie> It(World); It; ++It)
		{
			if (*It == Zombie || It->IsDead()) continue;
			if (FVector::Dist(It->GetActorLocation(), Hit.ImpactPoint) < R)
			{
				UGameplayStatics::ApplyDamage(*It, Damage * 0.7f, GetController(), this, UDamageType::StaticClass());
				if (Weapon.Impact == ECBImpact::Incendiary) It->ApplyStatus(ECBStatus::Burn, 2.f, 4.f);
			}
		}
	}
}

void ACBCharacter::MeleeAttack(const FCBWeaponStats& W, bool bHeavy)
{
	UWorld* World = GetWorld();
	const float Now = World->GetTimeSeconds();
	if (Now < NextMeleeTime || bDead) return;

	const FString V = W.Variant.ToLower();
	MeleeStyle = V.Contains(TEXT("knife")) ? 0 : (V.Contains(TEXT("bat")) ? 2 : ((V.Contains(TEXT("axe")) || V.Contains(TEXT("balyoz")) || V.Contains(TEXT("sledge"))) ? 3 : 1));
	// out of breath: slower, weaker swings (a real swing still happens)
	const bool bFresh = SpendStamina(bHeavy ? 28.f : (MeleeStyle >= 2 ? 16.f : 11.f));
	MeleeCombo = (Now - LastMeleeTime < 0.75f && !bHeavy) ? MeleeCombo + 1 : 0;
	LastMeleeTime = Now;
	bMeleeHeavy = bHeavy;

	const float Base = FMath::Clamp(60.f / FMath::Max(1.f, W.RPM) * 0.9f, 0.34f, 0.62f);
	MeleeSwingDur = Base * (bHeavy ? 1.45f : 1.f) * (bFresh ? 1.f : 1.4f);
	NextMeleeTime = Now + MeleeSwingDur * 0.92f;
	MeleeSwingStart = Now;
	MeleeSwingKind = MeleeCombo % 2;

	{
		// A11.6: whoosh pitch by weapon weight (bat/sledge heavier)
		const float WhooshPitch = bHeavy ? (MeleeStyle >= 2 ? 0.7f : 0.82f) : (MeleeStyle == 0 ? 1.15f : (MeleeStyle >= 2 ? 0.88f : 1.f));
		UCBAudio::Play2D(this, UCBAudio::Variant(this, TEXT("weapons/melee"), 2), bHeavy ? 0.95f : 0.75f, WhooshPitch);
	}
	{
		UAnimSequence* Clip = bHeavy && MeleeStyleAnims[4] ? MeleeStyleAnims[4].Get() : MeleeStyleAnims[FMath::Clamp(MeleeStyle, 0, 3)].Get();
		if (!Clip) Clip = AnimMelee.Get();
		// clip squeezed into the swing time
		if (BodyAnim && Clip) BodyAnim->PlayAction(Clip, Clip->GetPlayLength() / FMath::Max(0.2f, MeleeSwingDur * 1.4f), true, 0.05f, 0.15f);
	}
	HitShake = FMath::Max(HitShake, 0.15f);

	PendingMelee = W;
	PendingMelee.Damage = W.Damage * (bHeavy ? 1.9f : 1.f) * (bFresh ? 1.f : 0.6f);
	// damage lands in the cut phase of the swing (T ~0.36), not on the click
	World->GetTimerManager().SetTimer(MeleeTimer, this, &ACBCharacter::MeleeHit, FMath::Max(0.05f, MeleeSwingDur * 0.36f), false);
}

void ACBCharacter::MeleeHit()
{
	UWorld* World = GetWorld();
	if (!World || bDead) return;
	const FCBWeaponStats& W = PendingMelee;
	const FVector Origin = GetActorLocation();
	const FVector Fwd = Camera->GetForwardVector().GetSafeNormal2D();
	const float Reach = FMath::Max(W.Range, 200.f) + 40.f + (MeleeStyle == 0 ? -20.f : 0.f);
	// arc by motion: thrust narrow, chop narrow, slash wide, bat widest
	const float ArcDeg = MeleeStyle == 0 ? 22.f : (MeleeStyle == 3 ? 30.f : (MeleeStyle == 2 ? 70.f : 52.f));
	const float CosArc = FMath::Cos(FMath::DegreesToRadians(FMath::Max(ArcDeg, W.MeleeArcDeg * (MeleeStyle == 0 ? 0.4f : 1.f))));
	const int32 MaxTargets = MeleeStyle == 0 || MeleeStyle == 3 ? (bMeleeHeavy ? 2 : 1) : (MeleeStyle == 2 ? 4 : 3);

	TArray<TPair<float, ACBZombie*>> Hits;
	for (TActorIterator<ACBZombie> It(World); It; ++It)
	{
		if (It->IsDead()) continue;
		const FVector To = It->GetActorLocation() - Origin;
		if (To.Size2D() > Reach + 40.f * It->GetActorScale3D().X) continue;
		const float Dot = FVector::DotProduct(To.GetSafeNormal2D(), Fwd);
		if (Dot < CosArc) continue;
		Hits.Add(TPair<float, ACBZombie*>(To.Size2D() * (2.f - Dot), *It));
	}
	Hits.Sort([](const TPair<float, ACBZombie*>& A, const TPair<float, ACBZombie*>& B) { return A.Key < B.Key; });
	bool bHitAny = false;
	for (int32 i = 0; i < FMath::Min(MaxTargets, Hits.Num()); ++i)
	{
		ACBZombie* Z = Hits[i].Value;
		const FVector To = Z->GetActorLocation() - Origin;
		const float Dmg = W.Damage * BonusDamage * (Abilities ? Abilities->GetDamageMult() : 1.f) * (i == 0 ? 1.f : 0.65f);
		UGameplayStatics::ApplyDamage(Z, Dmg, GetController(), this, UDamageType::StaticClass());
		const float Push = (W.Impact == ECBImpact::Heavy || MeleeStyle >= 2 ? 520.f : 240.f) * (bMeleeHeavy ? 1.65f : 1.f);
		const FVector SideBias = FVector::CrossProduct(Fwd, FVector::UpVector) * (MeleeSwingKind == 0 ? -80.f : 80.f);
		Z->ApplyKnock(To.GetSafeNormal2D() * Push + SideBias + FVector(0.f, 0.f, bMeleeHeavy ? 200.f : 120.f));
		// A18.2: heavy / bat / sledge = longer stagger (near knockdown feel)
		if (bMeleeHeavy || MeleeStyle >= 2) Z->Stagger(Z->IsBoss() ? 0.35f : (bMeleeHeavy ? 1.15f : 0.85f));
		else Z->Stagger(0.35f);
		{
			const float HitPitch = MeleeStyle >= 3 ? 0.72f : (MeleeStyle >= 2 ? 0.82f : (MeleeStyle == 0 ? 1.12f : 1.f));
			const FString HitSfx = (MeleeStyle == 0)
				? UCBAudio::Variant(this, TEXT("combat/hit_flesh"), 2)
				: FString((MeleeStyle >= 2 || bMeleeHeavy) ? TEXT("combat/hit_melee") : TEXT("combat/hit_flesh"));
			UCBAudio::Play(this, HitSfx, Z->GetActorLocation(), 0.9f, HitPitch);
		}
		const FVector HitPt = Z->GetActorLocation() + FVector(0.f, 0.f, 50.f);
		ACBVfx::Impact(this, HitPt, -To.GetSafeNormal2D(), true);
		// A18.3: directional blood + slash decal on edged weapons
		ACBVfx::BloodFromHit(this, HitPt, To.GetSafeNormal(), Z, bMeleeHeavy ? 1.4f : 1.f);
		if (MeleeStyle == 0 || MeleeStyle == 1)
			ACBVfx::BloodSplat(this, HitPt, -To.GetSafeNormal2D(), bMeleeHeavy ? 90.f : 55.f, 40.f);
		bHitAny = true;
	}
	if (bHitAny)
	{
		// A18.1: local hit-stop + camera bite; swing sticks in the flesh a beat
		HitShake = FMath::Max(HitShake, bMeleeHeavy ? 0.85f : 0.55f);
		BeginHitStop(bMeleeHeavy ? 85.f : 65.f);
		MeleeSwingDur += bMeleeHeavy ? 0.12f : 0.07f;
		MeleeSwingStart += 0.05f;
		WeaponKick += bMeleeHeavy ? 8.f : 4.5f;
	}
}

// A25.2: parkour. Space at an obstacle: vault over thin low cover (45-130 cm), mantle onto anything up to 230 cm
// (walls, containers, car roofs, low roofs); in the air a ledge within reach is grabbed and climbed. The move is
// scripted (capsule rides a two-leg path: up, then over), so it never launches you off a roof.
struct FCBParkour
{
	bool bActive = false;
	FVector Start = FVector::ZeroVector, Mid = FVector::ZeroVector, End = FVector::ZeroVector;
	float T = 0.f, Dur = 0.4f;
	float SlideEnd = -1.f;
	float SavedFriction = 8.f, SavedBraking = 2048.f;
};
static TMap<const ACBCharacter*, FCBParkour> GParkour;
static TAutoConsoleVariable<float> CVarMantleMax(TEXT("cb.parkour.MantleMax"), 230.f, TEXT("highest ledge (cm above the feet) the operator can climb onto"));

/** top of whatever stands DistAhead in front, traced down from Feet+From to Feet+To; false if nothing / not walkable */
static bool CBParkourTop(const ACBCharacter* C, const FVector& Feet, const FVector& Fwd, float DistAhead, float From, float To, FHitResult& Out)
{
	const FVector P = Feet + Fwd * DistAhead;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CBParkour), false, C);
	if (!C->GetWorld()->LineTraceSingleByChannel(Out, P + FVector(0.f, 0.f, From), P + FVector(0.f, 0.f, To), ECC_Visibility, Q)) return false;
	if (Cast<APawn>(Out.GetActor())) return false;
	return Out.ImpactNormal.Z > 0.6f && !Out.bStartPenetrating;
}

bool ACBCharacter::TryVault()
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (!Move || bDead || bGrabbed) return false;
	FCBParkour& PK = GParkour.FindOrAdd(this);
	if (PK.bActive) return true;

	FVector Fwd = GetActorForwardVector().GetSafeNormal2D();
	// in the air, prefer the direction we are flying
	if (!Move->IsMovingOnGround() && Move->Velocity.Size2D() > 150.f) Fwd = Move->Velocity.GetSafeNormal2D();
	if (Fwd.IsNearlyZero()) return false;

	const float Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float Radius = GetCapsuleComponent()->GetScaledCapsuleRadius();
	const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, Half);
	const bool bAir = !Move->IsMovingOnGround();
	const float MaxH = bAir ? 200.f : CVarMantleMax.GetValueOnGameThread();
	const float MinH = bAir ? 20.f : 45.f;

	// find the obstacle's front top edge (first walkable top within reach)
	FHitResult Top;
	bool bFound = false;
	for (float D = Radius + 25.f; D <= Radius + 85.f && !bFound; D += 20.f)
		bFound = CBParkourTop(this, Feet, Fwd, D, MaxH + 30.f, MinH - 5.f, Top);
	if (!bFound) return false;
	const float H = Top.ImpactPoint.Z - Feet.Z;
	if (H < MinH || H > MaxH) return false;

	FCollisionQueryParams Q(SCENE_QUERY_STAT(CBParkourFit), false, this);
	const FCollisionShape Cap = FCollisionShape::MakeCapsule(Radius * 0.9f, Half * 0.92f);
	// head room straight above us at ledge height (no mantling through a ceiling)
	const FVector Up = FVector(GetActorLocation().X, GetActorLocation().Y, Top.ImpactPoint.Z + Half + 6.f);
	if (GetWorld()->OverlapBlockingTestByChannel(Up, FQuat::Identity, ECC_Pawn, Cap, Q)) return false;

	// thin cover (no top a little further on) and low enough -> vault over; otherwise mantle onto the top
	FHitResult Far;
	const bool bThick = CBParkourTop(this, Feet, Fwd, Radius + 150.f, H + 25.f, H - 25.f, Far);
	FVector End = FVector::ZeroVector;
	bool bVaultOver = false;
	if (!bThick && H <= 130.f && !bAir)
	{
		FHitResult Ground;
		const FVector Beyond = Feet + Fwd * (Radius + 170.f);
		if (GetWorld()->LineTraceSingleByChannel(Ground, Beyond + FVector(0.f, 0.f, H + 40.f), Beyond - FVector(0.f, 0.f, 300.f), ECC_Visibility, Q))
		{
			End = Ground.ImpactPoint + FVector(0.f, 0.f, Half + 4.f);
			bVaultOver = !GetWorld()->OverlapBlockingTestByChannel(End, FQuat::Identity, ECC_Pawn, Cap, Q);
		}
	}
	if (!bVaultOver)
	{
		End = FVector(Top.ImpactPoint.X, Top.ImpactPoint.Y, Top.ImpactPoint.Z) + Fwd * (Radius + 18.f) + FVector(0.f, 0.f, Half + 4.f);
		if (GetWorld()->OverlapBlockingTestByChannel(End, FQuat::Identity, ECC_Pawn, Cap, Q))
		{
			End = Top.ImpactPoint + Fwd * 8.f + FVector(0.f, 0.f, Half + 4.f);
			if (GetWorld()->OverlapBlockingTestByChannel(End, FQuat::Identity, ECC_Pawn, Cap, Q)) return false;
		}
	}

	PK.bActive = true;
	PK.T = 0.f;
	PK.Start = GetActorLocation();
	PK.Mid = FVector(PK.Start.X, PK.Start.Y, Top.ImpactPoint.Z + Half + (bVaultOver ? 14.f : 6.f)) + Fwd * (bVaultOver ? 25.f : 0.f);
	PK.End = End;
	PK.Dur = bVaultOver ? 0.42f : FMath::Clamp(0.32f + H * 0.0022f, 0.38f, 0.85f);
	Move->StopMovementImmediately();
	Move->SetMovementMode(MOVE_Flying);
	if (BodyAnim && AnimJump.Get()) BodyAnim->PlayAction(AnimJump.Get(), bVaultOver ? 1.35f : 1.1f, false, 0.06f, 0.2f);
	// body cam: the view dips as the hands go onto the edge, rolls a little on a vault
	AddDashCameraKick(bVaultOver ? 4.f : 2.f, bVaultOver ? (FMath::RandBool() ? 7.f : -7.f) : 0.f);
	RecoilKick += FRotator(bVaultOver ? -1.5f : 3.5f, 0.f, 0.f);
	HitShake = FMath::Max(HitShake, 0.25f);
	UCBAudio::Play(this, UCBAudio::Variant(this, TEXT("player/footstep"), 2), GetActorLocation(), 0.8f, bVaultOver ? 1.2f : 0.9f);
	return true;
}

/** drives an active vault / mantle and the slide; called every frame from Tick */
static void CBTickParkour(ACBCharacter* C, float Dt)
{
	FCBParkour* PK = GParkour.Find(C);
	if (!PK) return;
	UCharacterMovementComponent* Move = C->GetCharacterMovement();
	if (!Move) return;
	const float Now = C->GetWorld()->GetTimeSeconds();
	if (PK->bActive)
	{
		PK->T += Dt / FMath::Max(0.1f, PK->Dur);
		const float A = FMath::Clamp(PK->T, 0.f, 1.f);
		// first 55 %: up (hands on the edge, body pulled), then over / onto the top
		FVector P;
		if (A < 0.55f) P = FMath::Lerp(PK->Start, PK->Mid, FMath::InterpEaseOut(0.f, 1.f, A / 0.55f, 2.f));
		else P = FMath::Lerp(PK->Mid, PK->End, FMath::InterpEaseInOut(0.f, 1.f, (A - 0.55f) / 0.45f, 2.f));
		C->SetActorLocation(P, false, nullptr, ETeleportType::None);
		if (A >= 1.f || C->IsDead())
		{
			PK->bActive = false;
			Move->SetMovementMode(MOVE_Walking);
			// carry a bit of run out of it
			Move->Velocity = (PK->End - PK->Mid).GetSafeNormal2D() * 260.f;
		}
	}
	if (PK->SlideEnd > 0.f && (Now >= PK->SlideEnd || !Move->IsMovingOnGround() || Move->Velocity.Size2D() < 180.f))
	{
		PK->SlideEnd = -1.f;
		Move->GroundFriction = PK->SavedFriction;
		Move->BrakingDecelerationWalking = PK->SavedBraking;
	}
}

/** A25.2: crouch while sprinting = a short slide under the momentum */
static bool CBTryStartSlide(ACBCharacter* C, bool bSprinting)
{
	UCharacterMovementComponent* Move = C->GetCharacterMovement();
	if (!Move || !bSprinting || !Move->IsMovingOnGround() || Move->Velocity.Size2D() < 420.f) return false;
	FCBParkour& PK = GParkour.FindOrAdd(C);
	if (PK.bActive || PK.SlideEnd > 0.f) return false;
	PK.SavedFriction = Move->GroundFriction;
	PK.SavedBraking = Move->BrakingDecelerationWalking;
	Move->GroundFriction = 0.6f;
	Move->BrakingDecelerationWalking = 380.f;
	Move->Velocity += Move->Velocity.GetSafeNormal2D() * 260.f;
	PK.SlideEnd = C->GetWorld()->GetTimeSeconds() + 0.85f;
	C->AddDashCameraKick(5.f, FMath::RandBool() ? 4.f : -4.f);
	UCBAudio::Play(C, TEXT("player/footstep"), C->GetActorLocation(), 0.7f, 0.6f);
	return true;
}

void ACBCharacter::StartReload()
{
	if (bJammed && !bDead && HandAct != ECBHandAct::Jam && !Weapon.bMelee) { StartHandAction(ECBHandAct::Jam, 1.25f); return; }
	if (bDead || bReloading || Weapon.bMelee || !Ammo.IsValidIndex(Slot) || Ammo[Slot] >= Weapon.MagSize || Reserve[Slot] <= 0) return;
	bReloading = true;
	bTacReload = Ammo[Slot] > 0;
	bMagDropped = false;
	bFireAfterPump = false;
	bTubeReload = IsTubeFedShotgun();
	float Time;
	if (bTubeReload)
	{
		// A13.1 / 13.3: tube-fed pump only — each shell is +1 live ammo; box-mag autos use FinishReload
		TubeReloadNeed = FMath::Min(Weapon.MagSize - Ammo[Slot], Reserve[Slot]);
		TubeReloadDone = 0;
		TubeShellPeriod = FMath::Clamp(Weapon.ReloadTime * BonusReload / FMath::Max(1, Weapon.MagSize), 0.28f, 0.55f);
		const float PumpTail = bTacReload ? 0.12f : 0.38f;
		Time = TubeShellPeriod * TubeReloadNeed + PumpTail;
	}
	else
	{
		TubeReloadNeed = TubeReloadDone = 0;
		// empty reload is slower (release the slide / charging handle), a tactical one keeps the round in the chamber
		Time = Weapon.ReloadTime * BonusReload * (bTacReload ? 0.92f : 1.08f);
	}
	ReloadEndTime = GetWorld()->GetTimeSeconds() + Time;
	StartHandAction(ECBHandAct::Reload, Time);
	if (bKitActive && !bTubeReload) KitPlay(Ammo[Slot] <= 0 ? TEXT("M4Reload_Empty") : TEXT("M4Reload"), -Time, false);
	if (BodyAnim && AnimReload.Get())
	{
		BodyAnim->PlayAction(AnimReload.Get(), AnimReload.Get()->GetPlayLength() / FMath::Max(0.3f, Time), true, 0.12f, 0.2f);
	}
}

void ACBCharacter::FinishReload()
{
	bReloading = false;
	if (bTubeReload)
	{
		// shells already counted in TickTubeReload; empty start needs a pump to chamber the first
		bTubeReload = false;
		if (!bTacReload && Ammo.IsValidIndex(Slot) && Ammo[Slot] > 0)
		{
			StartHandAction(ECBHandAct::Pump, 0.38f);
		}
		return;
	}
	const int32 Need = Weapon.MagSize - Ammo[Slot];
	const int32 Take = FMath::Min(Need, Reserve[Slot]);
	Ammo[Slot] += Take;
	Reserve[Slot] -= Take;
}

void ACBCharacter::TickTubeReload(float Now)
{
	if (!bReloading || !bTubeReload || !Ammo.IsValidIndex(Slot)) return;
	const float Elapsed = Now - HandActStart;
	// first shell seats ~0.12s in, then one every TubeShellPeriod
	const int32 Should = (Elapsed < 0.12f) ? 0
		: FMath::Clamp(1 + FMath::FloorToInt((Elapsed - 0.12f) / FMath::Max(0.05f, TubeShellPeriod)), 0, TubeReloadNeed);
	while (TubeReloadDone < Should && TubeReloadDone < TubeReloadNeed
		&& Ammo[Slot] < Weapon.MagSize && Reserve[Slot] > 0)
	{
		++Ammo[Slot];
		--Reserve[Slot];
		++TubeReloadDone;
		UCBAudio::Play2D(this, TEXT("weapons/reload"), 0.55f, 1.3f);
	}
	if (TubeReloadDone >= TubeReloadNeed || Reserve[Slot] <= 0 || Ammo[Slot] >= Weapon.MagSize)
	{
		if (Now >= ReloadEndTime || TubeReloadDone >= TubeReloadNeed || Reserve[Slot] <= 0)
		{
			FinishReload();
		}
	}
}

void ACBCharacter::InterruptTubeReload(bool bWantFire)
{
	if (!bReloading || !bTubeReload) return;
	const bool bNeedPump = !bTacReload && Ammo.IsValidIndex(Slot) && Ammo[Slot] > 0;
	bReloading = false;
	bTubeReload = false;
	ReloadEndTime = 0.f;
	HandAct = ECBHandAct::None;
	HandGunOffset = FVector::ZeroVector;
	HandGunRot = FRotator::ZeroRotator;
	if (bNeedPump)
	{
		StartHandAction(ECBHandAct::Pump, 0.32f);
		bFireAfterPump = bWantFire;
	}
	else if (bWantFire && CanFire())
	{
		FireOnce();
	}
}

float ACBCharacter::PlayerVoicePitch(float Lo, float Hi) const
{
	const float Base = OperatorDef.bFemale ? FMath::FRandRange(1.08f, 1.22f) : FMath::FRandRange(0.84f, 0.98f);
	return FMath::Clamp(Base * FMath::FRandRange(Lo, Hi), 0.7f, 1.35f);
}

float ACBCharacter::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (bDead) return 0.f;
	if (Abilities && Abilities->IsInvulnerable()) return 0.f;
	const float Raw = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	const float Final = Raw * (150.f / (150.f + Armor + BonusArmor)) * (1.f - (Abilities ? Abilities->GetArmorBonus() : 0.f));
	Health -= Final;
	DamageFlash = 1.f;
	HitShake = 1.f;
	// A20.5 / A11.7: gender-pitched hurt — variant by damage severity
	const float DmgFrac = Final / FMath::Max(1.f, MaxHealth);
	FString HurtSound;
	float HurtVol, HurtPitch;
	if (DmgFrac >= 0.3f)
	{
		// Heavy hit — deep grunt
		HurtSound = TEXT("player/hurt_heavy");
		HurtVol = 1.0f;
		HurtPitch = PlayerVoicePitch(0.8f, 0.9f);
	}
	else if (DmgFrac >= 0.15f)
	{
		// Medium hit
		HurtSound = TEXT("player/hurt");
		HurtVol = 0.85f;
		HurtPitch = PlayerVoicePitch(0.9f, 1.05f);
	}
	else
	{
		// Light hit — sharp intake
		HurtSound = TEXT("player/hurt_light");
		HurtVol = 0.6f;
		HurtPitch = PlayerVoicePitch(1.0f, 1.15f);
	}
	UCBAudio::Play2D(this, HurtSound, HurtVol, HurtPitch);
	if (Health <= 0.f)
	{
		Health = 0.f;
		Die();
	}
	return Final;
}

void ACBCharacter::Die()
{
	bDead = true;
	bTriggerHeld = false;
	bAiming = false;
	bReloading = false;
	bGrabbed = false;
	CloseWeaponWheel(false);
	DeathTime = GetWorld()->GetTimeSeconds();
	// A11.7: distinct death moan (not just hurt at lower pitch)
	UCBAudio::Play2D(this, TEXT("player/death"), 1.f, PlayerVoicePitch(0.6f, 0.75f));
	GetCharacterMovement()->DisableMovement();
	if (Controller) Controller->SetIgnoreLookInput(true);
	if (Abilities) Abilities->CancelAim();
	if (BodyAnim && AnimDeath.Get()) BodyAnim->PlayAction(AnimDeath.Get(), 1.f, false, 0.1f, 0.01f);
	if (ACBGameMode* GM = GetWorld()->GetAuthGameMode<ACBGameMode>()) GM->NotifyPlayerDied(this);
}

void ACBCharacter::Revive()
{
	bDead = false;
	Health = MaxHealth * 0.6f;
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	if (Controller) Controller->SetIgnoreLookInput(false);
	if (BodyAnim) BodyAnim->StopAction();
	if (Abilities) Abilities->GrantInvulnerability(2.5f);
	for (int32 i = 0; i < Weapons.Num(); ++i) Ammo[i] = Weapons[i].MagSize;
}

void ACBCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	const float FallSpeed = FMath::Abs(GetCharacterMovement()->Velocity.Z);
	LandDip = -FMath::Clamp(FallSpeed / 70.f, 2.f, 12.f);
	HitShake = FMath::Max(HitShake, FMath::Clamp(FallSpeed / 1500.f, 0.f, 0.6f));
	UCBAudio::Play(this, TEXT("player/footstep"), GetActorLocation() - FVector(0.f, 0.f, 80.f), 0.9f, 0.8f);
}

// ------------------------------------------------------------------ tick

static TAutoConsoleVariable<int32> CVarTestReload(TEXT("cb.test.Reload"), 0, TEXT("1 = one reload with rounds left (pictures of the hands)"));
void ACBCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Now = GetWorld()->GetTimeSeconds();
	if (CVarTestReload.GetValueOnGameThread() > 0 && Weapon.bMelee)
	{
		const bool bHeavy = CVarTestReload.GetValueOnGameThread() == 2;
		CVarTestReload->Set(0, ECVF_SetByConsole);
		MeleeAttack(Weapon, bHeavy);
	}
	if (CVarTestReload.GetValueOnGameThread() == 1 && Ammo.IsValidIndex(Slot) && Reserve.IsValidIndex(Slot))
	{
		CVarTestReload->Set(0, ECVF_SetByConsole);
		Ammo[Slot] = FMath::Min(Ammo[Slot], 2);
		Reserve[Slot] = FMath::Max(Reserve[Slot], Weapon.MagSize);
		StartReload();
	}

	// A26: the camera's exposure cannot follow a close flashlight hotspot - dim the lamp on near surfaces
	if (Flashlight && Flashlight->IsVisible())
	{
		FHitResult LampHit;
		FCollisionQueryParams LampQ(SCENE_QUERY_STAT(CBLampDim), false, this);
		// A27: the lamp sits at the muzzle (at 60 % of the barrel it burned the front sight white); pulled back when the
		// muzzle is inside a wall
		static TMap<TWeakObjectPtr<ACBCharacter>, TPair<FVector, FVector>> LampSpot; // wanted, last applied
		TPair<FVector, FVector>& Spot = LampSpot.FindOrAdd(this, TPair<FVector, FVector>(Flashlight->GetRelativeLocation(), Flashlight->GetRelativeLocation()));
		if (!Spot.Value.Equals(Flashlight->GetRelativeLocation(), 0.05f)) Spot.Key = Flashlight->GetRelativeLocation(); // a new gun moved it
		FVector Applied = Spot.Key;
		if (Camera && WeaponRoot)
		{
			const FVector From = Camera->GetComponentLocation(), WantAt = WeaponRoot->GetComponentTransform().TransformPosition(Spot.Key);
			FHitResult WallHit;
			if (GetWorld()->LineTraceSingleByChannel(WallHit, From, WantAt + (WantAt - From).GetSafeNormal() * 12.f, ECC_Visibility, LampQ))
				Applied = WeaponRoot->GetComponentTransform().InverseTransformPosition(From + (WantAt - From).GetSafeNormal() * FMath::Max(5.f, WallHit.Distance - 12.f));
		}
		Flashlight->SetRelativeLocation(Applied);
		Spot.Value = Applied;
		const FVector LampAt = Flashlight->GetComponentLocation();
		const bool bNear = GetWorld()->SweepSingleByChannel(LampHit, LampAt, LampAt + Flashlight->GetForwardVector() * 900.f, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(18.f), LampQ);
		const float LampDist = bNear ? LampHit.Distance : 900.f;
		const float LampWant = 150.f * CBData::LightGain(GetWorld()) * FMath::Clamp(FMath::Pow(LampDist / 900.f, 1.75f), 0.01f, 1.f);
		Flashlight->SetIntensity(FMath::FInterpTo(Flashlight->Intensity, LampWant, DeltaSeconds, 7.f));
	}

	// Grab escape auto-mash (Space/F hold)
	if (bGrabbed) TickGrabAutoMash(DeltaSeconds);
	CBTickParkour(this, DeltaSeconds);

	if (bReloading && bTubeReload) TickTubeReload(Now);
	else if (bReloading && Now >= ReloadEndTime) FinishReload();
	if (bWeaponWheel)
	{
		WheelAlpha = FMath::FInterpTo(WheelAlpha, 1.f, DeltaSeconds / FMath::Max(0.05f, GetWorld()->GetWorldSettings()->TimeDilation), 12.f);
		UpdateWeaponWheelHover();
	}
	else
	{
		WheelAlpha = FMath::FInterpTo(WheelAlpha, 0.f, DeltaSeconds, 14.f);
	}
	if (HitStopUntil > 0.f && Now >= HitStopUntil)
	{
		HitStopUntil = -1.f;
		CustomTimeDilation = 1.f;
	}
	TickGrab(DeltaSeconds);
	// A16.2: passive vehicle flyby / road help on a per-operator interval
	if (!bDead && !bLobbyDormant && Now >= NextPassiveAssist)
	{
		NextPassiveAssist = Now + ACBVehicleAssist::PassiveInterval(Operator);
		ACBVehicleAssist::SpawnFor(this, false);
	}
	// A24.4: per-operator passive strike (Ironclad's jets, Havoc's guns, Spark's trafo ...) on its own interval
	{
		ECBSupportKind PK;
		float Every = 0.f;
		if (!bDead && !bLobbyDormant && CBPassiveSupportFor(Operator, PK, Every))
		{
			float& NextP = GNextPassiveSupport.FindOrAdd(this);
			if (NextP <= 0.f) NextP = Now + 20.f;
			if (Now >= NextP)
			{
				FVector At;
				if (PK == ECBSupportKind::Supply)
				{
					At = GetActorLocation() + GetActorForwardVector().GetSafeNormal2D() * 500.f;
					CBCallPassiveSupport(this, PK, At);
					NextP = Now + Every;
				}
				else if (CBPassiveStrikePoint(this, At))
				{
					CBCallPassiveSupport(this, PK, At);
					NextP = Now + Every;
				}
				else NextP = Now + 3.f; // nothing worth hitting yet - look again shortly
			}
		}
	}
	if (bFireAfterPump && HandAct == ECBHandAct::None)
	{
		bFireAfterPump = false;
		if (CanFire()) FireOnce();
	}
	if (bTriggerHeld && Weapon.bAutomatic && !Weapon.bMelee && CanFire()) FireOnce();
	if (Now >= StaminaRegenAt) Stamina = FMath::Min(100.f, Stamina + 24.f * DeltaSeconds);
	if (MuzzleFlash->IsVisible() && Now >= MuzzleFlashEndTime) MuzzleFlash->SetVisibility(false);
	if (SlowMultiplier < 1.f && Now >= SlowEndTime) SlowMultiplier = 1.f;
	// Sprint follows the real key state. The Started/Completed events could drop (focus change, a
	// Completed while another chord fired, input mode flips when menus/level-up open in a crowd) and
	// leave bSprintHeld false while Shift is physically held, so sprint never came back.
	if (const APlayerController* SPC = Cast<APlayerController>(Controller))
	{
		const bool bShift = SPC->IsInputKeyDown(EKeys::LeftShift) || SPC->IsInputKeyDown(EKeys::RightShift);
		if (bShift) bSprintHeld = true;
		else if (!SPC->IsInputKeyDown(EKeys::Gamepad_LeftThumbstick)) bSprintHeld = false;
	}
	UpdateMovementSpeed();

	// Minigun spin-up / spin-down interpolation
	if (Weapon.bMinigunSpinUp)
	{
		const float SpinUpTime = Weapon.SpinUpTime > 0.f ? Weapon.SpinUpTime : 0.7f;
		const float SpinDownTime = Weapon.SpinDownTime > 0.f ? Weapon.SpinDownTime : 0.5f;
		// A21.9: holding the trigger spins the barrels up too (fires once at full speed), like a real M134
		if (bMinigunSpinUp || (bTriggerHeld && !bDead))
		{
			// A24.6: linear spin-up capped at 0.6 s (the exponential ease took ~3x SpinUpTime to reach full speed)
			MinigunSpinAlpha = FMath::Min(1.f, MinigunSpinAlpha + DeltaSeconds / FMath::Clamp(SpinUpTime, 0.2f, 0.6f));
		}
		else
		{
			MinigunSpinAlpha = FMath::FInterpTo(MinigunSpinAlpha, 0.f, DeltaSeconds, 1.f / SpinDownTime);
			if (MinigunSpinAlpha < 0.05f) MinigunSpinAlpha = 0.f;
		}
	}
	else
	{
		MinigunSpinAlpha = 0.f;
		bMinigunSpinUp = false;
	}

	UpdateTrail();
	UpdateFootsteps(DeltaSeconds);
	UpdateVitalAudio(DeltaSeconds);
	UpdateBodyAnimation(DeltaSeconds);
	UpdateBodycam(DeltaSeconds);
	// hand actions must finish even when the procedural arms are hidden (authored rifle kit, weapon swap):
	// a jam used to stay forever because only UpdateFPArms cleared it
	if (HandAct != ECBHandAct::None && GetWorld() && GetWorld()->GetTimeSeconds() - HandActStart >= HandActDur
		&& (bKitActive || !FPArms || !FPArms->IsVisible()))
	{
		if (HandAct == ECBHandAct::Jam) bJammed = false;
		HandAct = ECBHandAct::None;
	}
	UpdateHandActionAudio(); // kit or procedural: reload/pump/bolt/jam cues (A11.1)
	UpdateFPArms(DeltaSeconds);
	UpdateHeldGear(Now); // after arm IK so gear seats on the current hand pose
	UpdateInteract(DeltaSeconds);
	// Minigun barrel spin (runs for both kit and procedural arms)
	if (Weapon.bMinigunSpinUp) UpdateMinigunBarrel(DeltaSeconds, Now);
	UpdateKit(DeltaSeconds);
	// A27: realistic bare arms over both first-person rigs (women keep their own arms until there is a female model)
	{
		const FString OpId = CBData::OperatorId(Operator);
		CBSoldier::Wear(FPArms, CBSoldier::EPart::Arms, OpId, !OperatorDef.bFemale);
		CBSoldier::Wear(FPKit, CBSoldier::EPart::Arms, OpId, !OperatorDef.bFemale);
		if (bKitBody) CBSoldier::Wear(GetMesh(), CBSoldier::EPart::Legs, OpId, !OperatorDef.bFemale);
	}
}

void ACBCharacter::UpdateTrail()
{
	if (bDead || !GetCharacterMovement()->IsMovingOnGround()) return;
	const FVector P = GetActorLocation();
	if (Trail.Num() == 0 || FVector::Dist(Trail.Last(), P) > 140.f)
	{
		Trail.Add(P);
		if (Trail.Num() > 48) Trail.RemoveAt(0);
	}
}

/** what the boot is standing on: material / mesh name first, then what the map is made of */
static const TCHAR* CBStepGround(const UWorld* World, const FString& Surface, const UPrimitiveComponent* Floor)
{
	FString N = Surface;
	if (const UStaticMeshComponent* SM = Cast<UStaticMeshComponent>(Floor)) if (SM->GetStaticMesh()) N += TEXT("|") + SM->GetStaticMesh()->GetName();
	auto Has = [&N](std::initializer_list<const TCHAR*> L) { for (const TCHAR* K : L) if (N.Contains(K)) return true; return false; };
	const FString Map = World ? World->GetMapName() : FString();
	if (CBData::IsIndoor(World)) return FMath::FRand() < 0.35f ? TEXT("rubble") : TEXT("concrete"); // a floor full of grit
	if (Has({ TEXT("Snow"), TEXT("Ice") })) return TEXT("snow");
	if (Has({ TEXT("Water"), TEXT("Puddle"), TEXT("Mud"), TEXT("Wet") })) return TEXT("water");
	if (Has({ TEXT("Metal"), TEXT("Steel"), TEXT("Iron"), TEXT("Grate"), TEXT("Container"), TEXT("Truck") })) return TEXT("metal");
	if (Has({ TEXT("Wood"), TEXT("Plank"), TEXT("Parquet"), TEXT("Timber") })) return TEXT("wood");
	if (Has({ TEXT("Grass"), TEXT("Leaves"), TEXT("Forest"), TEXT("Moss") })) return TEXT("grass");
	if (Has({ TEXT("Gravel"), TEXT("Rubble"), TEXT("Dirt"), TEXT("Sand"), TEXT("Soil"), TEXT("Rock"), TEXT("Ash") }) && !N.Contains(TEXT("Asphalt"))) return TEXT("rubble");
	if (Has({ TEXT("Asphalt"), TEXT("Concrete"), TEXT("Tile"), TEXT("Brick"), TEXT("Paving"), TEXT("Road"), TEXT("Step") })) return TEXT("concrete");
	if (Map.Contains(TEXT("Snow"))) return TEXT("snow");
	if (Map.Contains(TEXT("Forest")) || Map.Contains(TEXT("Maze")) || Map.Contains(TEXT("WildRiver"))) return TEXT("grass");
	if (Map.Contains(TEXT("Desert")) || Map.Contains(TEXT("Canyon")) || Map.Contains(TEXT("Volcano"))) return TEXT("rubble");
	return TEXT("concrete");
}

void ACBCharacter::UpdateFootsteps(float Dt)
{
	if (bDead || !GetCharacterMovement()->IsMovingOnGround()) return;
	const float Speed = GetVelocity().Size2D();
	if (Speed < 60.f) return;
	FootstepDistance += Speed * Dt;
	float Stride = IsSprinting() ? 210.f : (bIsCrouched ? 110.f : 150.f);
	// A20.4: limp = shorter / uneven stride
	if (LimpAlpha > 0.05f)
	{
		const float Uneven = 1.f + FMath::Sin(BobPhase * 1.7f) * 0.22f * LimpAlpha;
		Stride *= FMath::Lerp(1.f, 0.78f, LimpAlpha) * Uneven;
	}
	if (FootstepDistance >= Stride)
	{
		FootstepDistance = 0.f;
		float Vol = bIsCrouched ? 0.25f : (IsSprinting() ? 0.7f : 0.45f);
		float Pitch = LimpAlpha > 0.05f ? FMath::FRandRange(0.82f, 1.12f) : 1.f;

		// A22.8: surface from floor hit → use surface-specific footstep sounds
		FHitResult FloorHit;
		const FVector TraceStart = GetActorLocation();
		FCollisionQueryParams Q(SCENE_QUERY_STAT(CBFootstep), false, this);
		FName SurfaceType = NAME_None;
		if (GetWorld()->LineTraceSingleByChannel(FloorHit, TraceStart, TraceStart - FVector(0.f, 0.f, 120.f), ECC_Visibility, Q))
		{
			if (FloorHit.PhysMaterial.IsValid())
			{
				SurfaceType = FloorHit.PhysMaterial->GetFName();
			}
			else if (FloorHit.Component.IsValid())
			{
				if (UMaterialInterface* Mat = FloorHit.Component->GetMaterial(0))
				{
					SurfaceType = Mat->GetFName();
				}
			}
			if (SurfaceType == NAME_None && FloorHit.GetActor())
			{
				SurfaceType = FloorHit.GetActor()->GetFName();
			}
		}

		// A28: recorded boots per ground, walk and run apart (was one generic "hit" sample)
		const TCHAR* Ground = CBWading(this) ? TEXT("water") : CBStepGround(GetWorld(), SurfaceType.ToString(), FloorHit.GetComponent());
		static TMap<TWeakObjectPtr<const ACBCharacter>, int32> LastStep;
		int32& Last = LastStep.FindOrAdd(this, 0);
		Last = (Last + FMath::RandRange(1, 5)) % 6; // never the same take twice in a row
		const FString Step = FString::Printf(TEXT("player/step_%s_%s_%d"), Ground, IsSprinting() ? TEXT("run") : TEXT("walk"), Last + 1);
		Vol *= 1.f + LimpAlpha * 0.15f;
		// the player's own feet are not a point under the floor: played there they came through the wall-occlusion filter
		if (IsLocallyControlled()) UCBAudio::Play2D(this, Step, Vol, Pitch);
		else UCBAudio::Play(this, Step, GetActorLocation() - FVector(0.f, 0.f, 60.f), Vol, Pitch);
	}
}

void ACBCharacter::UpdateVitalAudio(float Dt)
{
	(void)Dt;
	if (bDead || bLobbyDormant || !GetWorld()) return;
	const float Now = GetWorld()->GetTimeSeconds();
	const float Frac = GetHealthFraction();
	if (Frac >= 0.35f)
	{
		NextHurtBreath = 0.f;
		NextHeartbeat = 0.f;
		HeartbeatPhase = 0;
		return;
	}
	const float Urgency = FMath::Clamp((0.35f - Frac) / 0.35f, 0.f, 1.f);
	// A11.7: heavy breathing at low HP — use dedicated breath sounds
	if (NextHurtBreath <= 0.f) NextHurtBreath = Now + FMath::Lerp(3.0f, 1.5f, Urgency);
	if (Now >= NextHurtBreath)
	{
		NextHurtBreath = Now + FMath::Lerp(3.5f, 1.8f, Urgency) + FMath::FRandRange(-0.3f, 0.3f);
		// Breathing: "player/breath" with gender pitch, volume scales with urgency
		const float BreathVol = 0.25f + Urgency * 0.35f;
		const float BreathPitch = PlayerVoicePitch(0.5f, 0.7f);
		UCBAudio::Play2D(this, TEXT("player/breath"), BreathVol, BreathPitch);
	}
	// A11.7: lub-dub heartbeat — use dedicated heartbeat sound
	if (NextHeartbeat <= 0.f) NextHeartbeat = Now + 0.4f;
	if (Now >= NextHeartbeat)
	{
		const bool bLub = (HeartbeatPhase % 2) == 0;
		NextHeartbeat = Now + (bLub ? FMath::Lerp(0.25f, 0.15f, Urgency) : FMath::Lerp(0.6f, 0.35f, Urgency));
		++HeartbeatPhase;
		const float HeartVol = bLub ? (0.15f + Urgency * 0.25f) : (0.1f + Urgency * 0.15f);
		const float HeartPitch = bLub ? 0.45f : 0.55f;
		UCBAudio::Play2D(this, TEXT("player/heartbeat"), HeartVol, HeartPitch);
	}
}

void ACBCharacter::UpdateBodyAnimation(float Dt)
{
	if (!BodyAnim) return;

	// spine follows the aim pitch so the gun points where the camera looks
	const float Pitch = FRotator::NormalizeAxis(Controller ? Controller->GetControlRotation().Pitch : 0.f);
	const FVector AxisCS = GetMesh()->GetComponentTransform().InverseTransformVectorNoScale(GetActorRightVector());
	BodyAnim->SetAim(FMath::Clamp(Pitch, -70.f, 70.f) * AimPitchSign, AxisCS);

	if (bDead) return;
	const FVector Vel = GetVelocity();
	const float Speed = Vel.Size2D();
	const float Fwd = FVector::DotProduct(Vel, GetActorForwardVector());
	const float Right = FVector::DotProduct(Vel, GetActorRightVector());
	UAnimSequence* Loop = AnimIdle.Get();
	float Rate = 1.f;

	if (bIsCrouched)
	{
		Loop = (Speed > 30.f && AnimCrouchWalk.Get()) ? AnimCrouchWalk.Get() : (AnimCrouchIdle.Get() ? AnimCrouchIdle.Get() : Loop);
		Rate = Speed > 30.f ? FMath::Clamp(Speed / 120.f, 0.6f, 1.6f) : 1.f;
	}
	else if (Speed > 40.f)
	{
		if (IsSprinting() && AnimRun.Get())
		{
			Loop = AnimRun.Get();
			Rate = FMath::Clamp(Speed / RunAnimSpeed, 0.7f, 1.5f);
		}
		else if (FMath::Abs(Right) > FMath::Abs(Fwd) * 1.2f)
		{
			Loop = Right > 0.f ? (AnimStrafeRight.Get() ? AnimStrafeRight.Get() : AnimWalk.Get()) : (AnimStrafeLeft.Get() ? AnimStrafeLeft.Get() : AnimWalk.Get());
			Rate = FMath::Clamp(Speed / WalkAnimSpeed, 0.6f, 1.8f);
		}
		else if (Fwd < -20.f && AnimWalkBack.Get())
		{
			Loop = AnimWalkBack.Get();
			Rate = FMath::Clamp(Speed / WalkAnimSpeed, 0.6f, 1.8f);
		}
		else
		{
			Loop = AnimWalk.Get() ? AnimWalk.Get() : Loop;
			Rate = FMath::Clamp(Speed / WalkAnimSpeed, 0.6f, 1.8f);
		}
	}
	if (Loop) BodyAnim->SetLoop(Loop, Rate, 0.22f);
}

void ACBCharacter::UpdateBodycam(float Dt)
{
	if (Dt <= 0.f) return;
	const float Now = GetWorld()->GetTimeSeconds();
	const FRotator Ctrl = Controller ? Controller->GetControlRotation() : GetActorRotation();
	const bool bBody = HasBody();

	if (!bBodycamInit)
	{
		SmoothedView = Ctrl;
		bBodycamInit = true;
	}
	const double FreeMax = FMath::Max(0.f, CVarFreeAim.GetValueOnGameThread());
	const bool bFreeAim = FreeMax > 0.1 && !Weapon.bMelee && Weapon.Archetype != ECBWeaponArchetype::Melee;
	SmoothedView = FMath::RInterpTo(SmoothedView, Ctrl, Dt, bAiming ? AimLagSpeed : (bFreeAim ? CVarFreeAimLag.GetValueOnGameThread() : CameraLagSpeed));
	FRotator LagDelta = (Ctrl - SmoothedView).GetNormalized();
	if (bFreeAim)
	{
		// never let the camera trail further than the arms can lead
		LagDelta.Yaw = FMath::Clamp(LagDelta.Yaw, -FreeMax, FreeMax);
		LagDelta.Pitch = FMath::Clamp(LagDelta.Pitch, -FreeMax * 0.7, FreeMax * 0.7);
		LagDelta.Roll = 0.0;
		SmoothedView = (Ctrl - LagDelta).GetNormalized();
	}
	GGunLead.FindOrAdd(this) = bFreeAim ? LagDelta * (1.f - AimAlpha) : FRotator::ZeroRotator;
	if (GLensMID.IsValid()) GLensMID->SetScalarParameterValue(TEXT("Strength"), CVarLens.GetValueOnGameThread());

	const bool bGrounded = GetCharacterMovement()->IsMovingOnGround();
	const float Speed2D = GetVelocity().Size2D();
	const float MoveAlpha = bGrounded ? FMath::Clamp(Speed2D / 500.f, 0.f, 1.f) : 0.f;
	// with a real body the chest already bounces; keep only a little procedural bob
	const float BobScale = bBody ? 0.35f : 1.f;
	// A20.4: limp slows bob cadence and adds a heavy limp dip on one "leg"
	const float BobRate = 3.5f + Speed2D * 0.013f - LimpAlpha * 0.9f;
	BobPhase += Dt * BobRate;
	BobAmount = FMath::FInterpTo(BobAmount, MoveAlpha * (bAiming ? 0.35f : 1.f) * BobScale * (1.f + LimpAlpha * 0.45f), Dt, 6.f);
	const float BobZ = FMath::Sin(BobPhase * 2.f) * 1.9f * BobAmount
		+ FMath::Max(0.f, FMath::Sin(BobPhase)) * LimpAlpha * 2.2f;
	const float BobY = FMath::Sin(BobPhase) * 1.5f * BobAmount;
	const float BobRoll = FMath::Sin(BobPhase) * 1.3f * BobAmount + FMath::Sin(BobPhase * 0.5f) * LimpAlpha * 2.8f;
	const float BreathRate = FMath::Lerp(1.6f, 2.8f, LimpAlpha);
	const float Breath = FMath::Sin(Now * BreathRate) * (bAiming ? 0.12f : 0.3f) * (1.f + LimpAlpha * 1.4f);

	const float DebugLean = CVarDebugLean.GetValueOnGameThread();
	LeanAlpha = FMath::FInterpTo(LeanAlpha, bDead ? 0.f : (DebugLean != 0.f ? DebugLean : LeanTarget), Dt, 8.f);
	RecoilKick = FMath::RInterpTo(RecoilKick, FRotator::ZeroRotator, Dt, 9.f);
	// A23.2: once the trigger rests, the sights settle back part of the way (pistols fast, heavy guns slower)
	if (FCBRecoilState* RS = GRecoil.Find(this))
	{
		if (Controller && Now - RS->LastShot > RS->Interval + 0.08f && !RS->Accum.IsNearlyZero(0.01f))
		{
			const float Rate = Weapon.Archetype == ECBWeaponArchetype::Pistol ? 13.f : (Weapon.Archetype == ECBWeaponArchetype::LMG ? 6.f : 8.f);
			const FRotator Step = RS->Accum * (1.f - FMath::Exp(-Dt * Rate));
			RS->Accum -= Step;
			Controller->SetControlRotation(Controller->GetControlRotation() - Step * 0.6f);
		}
		else if (Now - RS->LastShot <= RS->Interval + 0.08f) { /* still firing */ }
		if (Now - RS->LastShot > 1.5f) RS->Accum = FRotator::ZeroRotator;
	}
	LandDip = FMath::FInterpTo(LandDip, 0.f, Dt, 7.f);
	HitShake = FMath::FInterpTo(HitShake, 0.f, Dt, 4.f);
	DamageFlash = FMath::FInterpTo(DamageFlash, 0.f, Dt, 2.2f);

	const float Jit = (bAiming ? 0.08f : 0.18f) + LimpAlpha * 0.35f;
	FRotator Shake(FMath::PerlinNoise1D(Now * 1.1f) * Jit, FMath::PerlinNoise1D(Now * 0.9f + 17.f) * Jit, FMath::PerlinNoise1D(Now * 0.7f + 41.f) * Jit);
	if (HitShake > 0.01f)
	{
		Shake += FRotator(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f)) * HitShake * 2.2f;
	}

	FRotator Final = SmoothedView + RecoilKick + Shake;
	Final.Pitch += BobZ * 0.35f + Breath * 0.4f;
	Final.Yaw += BobY * 0.25f;
	Final.Roll += BobRoll + LeanAlpha * LeanRoll + DashRollPunch;

	if (bBody)
	{
		// bodycam clipped to the chest: follows the animated chest bone, offset in actor space, plus lean
		const FVector Chest = GetMesh()->GetSocketLocation(CameraBone);
		const FVector Fwd = GetActorForwardVector(), Rt = GetActorRightVector();
		BodycamRig->SetWorldLocation(Chest + Fwd * CameraBoneOffset.X + Rt * (CameraBoneOffset.Y + LeanAlpha * LeanDistance) + FVector(0.f, 0.f, CameraBoneOffset.Z + LandDip));
	}
	else
	{
		FVector Loc = RigBaseOffset + FVector(0.f, LeanAlpha * LeanDistance + BobY, BobZ + LandDip + Breath * 0.5f);
		if (bDead)
		{
			const float A = FMath::InterpEaseIn(0.f, 1.f, FMath::Clamp((Now - DeathTime) / 0.9f, 0.f, 1.f), 2.f);
			Loc = FMath::Lerp(Loc, FVector(25.f, 10.f, -72.f), A);
		}
		BodycamRig->SetRelativeLocation(Loc);
	}
	if (bDead)
	{
		const float A = FMath::InterpEaseIn(0.f, 1.f, FMath::Clamp((Now - DeathTime) / 0.9f, 0.f, 1.f), 2.f);
		Final.Roll = FMath::Lerp(Final.Roll, 78.0, (double)A);
		Final.Pitch = FMath::Lerp(Final.Pitch, -12.0, (double)A);
	}
	BodycamRig->SetWorldRotation(Final);

	// Viewmodel rides the camera \u2014 archetype hold + weight drives realistic hip/ADS feel.
	FVector HipLoc, AdsLoc;
	FRotator HipRot, AdsRot;
	float HoldWeight = 0.6f;
	GetViewHold(HipLoc, HipRot, AdsLoc, AdsRot, HoldWeight);

	const float AimSpeed = FMath::Lerp(16.f, 8.5f, HoldWeight);
	AimAlpha = FMath::FInterpTo(AimAlpha, ((bAiming || CVarFPForceAim.GetValueOnGameThread() != 0) && !bReloading && !bDead) ? 1.f : 0.f, Dt, AimSpeed);
	SprintAlpha = FMath::FInterpTo(SprintAlpha, IsSprinting() ? 1.f : 0.f, Dt, 8.f);
	{
		// wall block: muzzle would clip into a wall in front -> pull the gun back and point it down (low ready)
		float WallTarget = 0.f;
		if (Camera && !(Weapon.bMelee || Weapon.Archetype == ECBWeaponArchetype::Melee))
		{
			const float Reach = Weapon.Archetype == ECBWeaponArchetype::Pistol ? 55.f : 85.f;
			FHitResult WallHit;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(CBWallBlock), false, this);
			const FVector From = Camera->GetComponentLocation();
			if (GetWorld()->LineTraceSingleByChannel(WallHit, From, From + Camera->GetForwardVector() * Reach, ECC_Visibility, Q)
				&& !Cast<APawn>(WallHit.GetActor()))
			{
				WallTarget = FMath::Clamp(1.f - (WallHit.Distance - 18.f) / (Reach - 18.f), 0.f, 1.f);
			}
		}
		WallAlpha = FMath::FInterpTo(WallAlpha, WallTarget, Dt, 10.f);
	}
	ReloadAlpha = FMath::FInterpTo(ReloadAlpha, (bReloading || bDead) ? 1.f : 0.f, Dt, 9.f);
	WeaponKick = FMath::FInterpTo(WeaponKick, 0.f, Dt, FMath::Lerp(18.f, 9.f, HoldWeight));
	ShotFlip = FMath::FInterpTo(ShotFlip, 0.f, Dt, Weapon.Archetype == ECBWeaponArchetype::Pistol ? 16.f : 12.f);
	ShotPunch = FMath::FInterpTo(ShotPunch, 0.f, Dt, 20.f);
	DashFovPunch = FMath::FInterpTo(DashFovPunch, 0.f, Dt, 8.f);
	DashRollPunch = FMath::FInterpTo(DashRollPunch, 0.f, Dt, 7.f);
	SwitchAlpha = FMath::FInterpTo(SwitchAlpha, 0.f, Dt, 7.f);

	{
		FVector WLoc = FMath::Lerp(HipLoc, AdsLoc, AimAlpha);
		FRotator WRot = FMath::Lerp(HipRot, AdsRot, AimAlpha);

		// Idle / breath sway \u2014 light guns wander more; ADS clamps it hard.
		const float SwayAmp = FMath::Lerp(1.15f, 0.4f, HoldWeight) * FMath::Lerp(1.f, 0.12f, AimAlpha);
		WLoc += FVector(
			FMath::Sin(Now * 1.25f) * 0.12f,
			FMath::Sin(Now * 1.05f + 2.1f) * 0.55f,
			FMath::Cos(Now * 1.55f) * 0.38f) * SwayAmp;
		WRot.Pitch += FMath::Sin(Now * 1.35f) * 0.4f * SwayAmp;
		WRot.Yaw += FMath::Cos(Now * 1.1f + 0.7f) * 0.5f * SwayAmp;
		WRot.Roll += FMath::Sin(Now * 0.85f + 1.3f) * 0.55f * SwayAmp;

		// Look inertia \u2014 heavier weapons lag the camera more (stock mass).
		const float LagMul = 0.28f + HoldWeight * 0.4f;
		const float KickMul = 0.55f + HoldWeight * 0.45f;
		WLoc += FVector(-WeaponKick * KickMul, LagDelta.Yaw * (bFreeAim ? 0.35f : -LagMul), LagDelta.Pitch * (bFreeAim ? 0.3f : -LagMul)) * (1.f - AimAlpha * 0.55f);
		WLoc += FVector(0.f, BobY * 0.5f, BobZ * 0.5f) * (1.f - AimAlpha * 0.75f) * FMath::Lerp(1.f, 0.55f, HoldWeight);

		const float Rl = ReloadAlpha;
		const float Mag = bReloading ? FMath::Sin(FMath::Clamp(1.f - (ReloadEndTime - Now) / FMath::Max(0.1f, Weapon.ReloadTime), 0.f, 1.f) * PI) : 0.f;
		// Sprint: long guns across the chest; pistols drop lower/side.
		const FVector SprintOff = (Weapon.Archetype == ECBWeaponArchetype::Pistol)
			? FVector(-2.f, 8.f, -9.f)
			: FVector(-5.f, 7.f, -8.f);
		WLoc += FVector(-12.f, 2.f, -9.f) * WallAlpha * (1.f - AimAlpha * 0.5f);
		WRot.Pitch -= 38.f * WallAlpha * (1.f - AimAlpha * 0.5f);
		WLoc += SprintOff * SprintAlpha + (Grips.bPistol ? FVector(3.f, -5.f, 7.f) * Rl + FVector(0.f, 0.f, 2.f) * Mag : FVector(2.f, -4.f, -3.f) * Rl + FVector(0.f, 0.f, -2.5f) * Mag) + FVector(-8.f, 0.f, -18.f) * SwitchAlpha;

		WRot.Pitch += LagDelta.Pitch * (bFreeAim ? 1.f - AimAlpha : -(0.35f + HoldWeight * 0.35f)) + WeaponKick * KickMul
			- SprintAlpha * (Weapon.Archetype == ECBWeaponArchetype::Pistol ? 8.f : 16.f)
			+ (Grips.bPistol && !Weapon.bMelee ? Rl * 20.f + Mag * 6.f : Rl * 6.f + Mag * 3.f); // A42: a pistol comes up in front of the eyes, else the magazine is changed below the picture
		WRot.Yaw += LagDelta.Yaw * (bFreeAim ? 1.f - AimAlpha : -(0.35f + HoldWeight * 0.3f))
			+ SprintAlpha * (Weapon.Archetype == ECBWeaponArchetype::Pistol ? 18.f : 30.f)
			+ Rl * 3.f;
		// CoD-style reload cant: ~20 deg roll toward the support hand, small lift while seating the mag
		WRot.Roll += Rl * 24.f - Mag * 6.f + SprintAlpha * (Weapon.Archetype == ECBWeaponArchetype::Pistol ? 6.f : 4.f);

		// shot flip: muzzle rises, gun drives back into the hands
		WRot.Pitch += ShotFlip * (1.f - AimAlpha * 0.45f);
		WRot.Roll += ShotFlip * 0.15f * FMath::Sin(ShotCount * 1.7f);
		WLoc.X -= ShotFlip * 0.18f;
		WLoc.Z += ShotFlip * 0.06f;

		// melee: wind-up -> fast cut across the screen -> follow-through -> recover
		if ((Weapon.bMelee || Weapon.Archetype == ECBWeaponArchetype::Melee) && Now - MeleeSwingStart < MeleeSwingDur)
		{
			const float T = (Now - MeleeSwingStart) / MeleeSwingDur;
			const float Side = MeleeSwingKind == 1 ? -1.f : 1.f;
			const float H = bMeleeHeavy ? 1.3f : 1.f;
			FVector WindL, CutL; FRotator WindR, CutR;
			switch (MeleeStyle)
			{
			case 0: // knife: forward thrust; combo alternates with a backhand slash, heavy = overhand stab down
				if (bMeleeHeavy) { WindL = FVector(-8.f, 2.f, 14.f); WindR = FRotator(60.f, 0.f, 0.f); CutL = FVector(20.f, -4.f, -12.f); CutR = FRotator(-45.f, 0.f, 0.f); }
				else if (MeleeSwingKind == 0) { WindL = FVector(-9.f, 3.f, -2.f); WindR = FRotator(-5.f, 8.f, 0.f); CutL = FVector(24.f, -7.f, 3.f); CutR = FRotator(-12.f, -6.f, 0.f); }
				else { WindL = FVector(-4.f, -10.f, 6.f); WindR = FRotator(20.f, -30.f, -40.f); CutL = FVector(12.f, 18.f, -6.f); CutR = FRotator(-20.f, 45.f, 25.f); }
				break;
			case 2: // bat: wide horizontal two-hand swing right -> left, backswing on the combo
				WindL = FVector(-6.f, 26.f * Side, 10.f) * H; WindR = FRotator(12.f, 70.f * Side, 25.f * Side) * H;
				CutL = FVector(12.f, -32.f * Side, -3.f) * H; CutR = FRotator(-8.f, -85.f * Side, -20.f * Side) * H;
				break;
			case 3: // axe / sledge: high overhead chop, heavy winds further back
				WindL = FVector(-8.f, -2.f, 20.f) * H; WindR = FRotator(65.f, 5.f, 10.f) * H;
				CutL = FVector(16.f, -6.f, -20.f) * H; CutR = FRotator(-70.f, -5.f, -5.f) * H;
				break;
			default: // machete / katana / cleaver: diagonal slashes alternating forehand / backhand
				WindL = FVector(-5.f, 14.f * Side, 10.f) * H; WindR = FRotator(30.f, 35.f * Side, 45.f * Side) * H;
				CutL = FVector(14.f, -22.f * Side, -10.f) * H; CutR = FRotator(-35.f, -55.f * Side, -25.f * Side) * H;
				break;
			}
			WindR.Pitch -= 25.f; CutR.Pitch += MeleeStyle == 3 ? 20.f : Grips.bTwoHandMelee ? -12.f : MeleeStyle == 0 ? -40.f : -25.f; // A35: the blade now rests pointing up, so the cut has further to come down
			if (MeleeStyle != 0) CutL.Z = FMath::Max(CutL.Z, -4.f);
			if (Grips.bTwoHandMelee) { WindL.Y *= 0.6f; CutL.Y *= 0.45f; CutL.Z = FMath::Max(CutL.Z, -6.f); } // further out the open end of the forearms came into view
			auto Ease = [](float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X * (3.f - 2.f * X); };
			FVector SL; FRotator SR;
			if (T < 0.28f) { const float A = Ease(T / 0.28f); SL = WindL * A; SR = WindR * A; }
			else if (T < 0.46f) { const float A = FMath::Pow(FMath::Clamp((T - 0.28f) / 0.18f, 0.f, 1.f), 0.6f); SL = FMath::Lerp(WindL, CutL, A); SR = FMath::Lerp(WindR, CutR, A); }
			else { const float A = Ease((T - 0.46f) / 0.54f); SL = FMath::Lerp(CutL, FVector::ZeroVector, A); SR = FMath::Lerp(CutR, FRotator::ZeroRotator, A); }
			WLoc += SL;
			WRot += SR;
		}

		if (const float Charge = GetMeleeCharge(); Charge > 0.f)
		{
			// heavy attack wound up and trembling while held
			const float Tremble = FMath::Sin(Now * 38.f) * 0.25f * Charge;
			WLoc += FVector(-8.f, 6.f, 12.f) * Charge + FVector(0.f, Tremble, Tremble);
			WRot += FRotator(45.f, 15.f, 20.f) * Charge;
		}
		WLoc += HandGunOffset;
		WRot += HandGunRot;
		WeaponRoot->SetRelativeLocationAndRotation(WLoc, WRot);
		// A10B: procedural ADS sight line — same AimAlpha curve as FOV, nudge sight onto the camera axis
		if (!bKitActive && AimAlpha > 0.01f && AdsSightHeight > 1.f && Camera
			&& !(Weapon.bMelee || Weapon.Archetype == ECBWeaponArchetype::Melee))
		{
			const FTransform CamT = Camera->GetComponentTransform();
			{
				const FVector Sight = GAdsSightLocal.FindOrAdd(this).IsNearlyZero() ? FVector(8.f, 0.f, AdsSightHeight) : GAdsSightLocal.FindOrAdd(this);
				WLoc.X += CBAdsPush(this, CamT.InverseTransformPosition(WeaponRoot->GetComponentTransform().TransformPosition(Sight)).X, AimAlpha, GetWorld()->GetDeltaSeconds());
				WeaponRoot->SetRelativeLocation(WLoc);
			}
			for (int32 Pass = 0; Pass < 2; ++Pass)
			{
				const FVector CS = CamT.InverseTransformPosition(WeaponRoot->GetComponentTransform().TransformPosition(GAdsSightLocal.FindOrAdd(this).IsNearlyZero() ? FVector(8.f, 0.f, AdsSightHeight) : GAdsSightLocal.FindOrAdd(this)));
				WLoc.Y -= CS.Y * AimAlpha;
				WLoc.Z -= (CS.Z + CBAdsDrop(this)) * AimAlpha;
				WeaponRoot->SetRelativeLocation(WLoc);
			}
		}
		// procedural part only (sway, kick, lag, sprint) for the authored kit
		ViewDeltaLoc = WLoc - FMath::Lerp(HipLoc, AdsLoc, AimAlpha) - HandGunOffset;
		ViewDeltaRot = WRot - FMath::Lerp(HipRot, AdsRot, AimAlpha) - HandGunRot;
	}

	const float ZoomK = FMath::Clamp(CVarAdsZoom.GetValueOnGameThread(), 0.f, 1.5f);
	float AdsFov = FMath::Lerp(BaseFOV, AimFOV, ZoomK * ((Weapon.Archetype == ECBWeaponArchetype::Sniper) ? 1.5f
		: ((Weapon.Archetype == ECBWeaponArchetype::Pistol) ? 0.6f : 1.f)));
	{
		// A23.5: switch to the sight picture over the last stretch of the ADS raise
		FCBOpticState& OS = GOptic.FindOrAdd(this);
		const FString* WF = GWeaponFile.Find(this);
		// kit operators too: the kit arms hold the same model, so the same sight picture applies (was skipped -> eye stayed on the low rear aperture)
		OS.Kind = (!bDead && WF) ? CBOpticKindFor(*WF) : 0;
		OS.Alpha = OS.Kind > 0 ? FMath::Clamp((AimAlpha - 0.8f) / 0.18f, 0.f, 1.f) : 0.f;
		const bool bHide = false; // A24.1: the gun never disappears into a sight picture any more
		if (bHide != OS.bHidden)
		{
			OS.bHidden = bHide;
			if (WeaponRoot) WeaponRoot->SetHiddenInGame(bHide || bLobbyDormant, true);
			if (FPArms) FPArms->SetHiddenInGame(bHide);
			if (FPKit) FPKit->SetHiddenInGame(bHide);
		}
		if (OS.Kind == 2) AdsFov = FMath::Lerp(AdsFov, AdsFov * 0.9f, OS.Alpha); // scoped: only a touch more
	}
	// AimAlpha already drives both gun pose and FOV — keep them on the same interp curve (A10B.1)
	Camera->SetFieldOfView(FMath::Lerp(BaseFOV, AdsFov, AimAlpha) + SprintAlpha * 4.f + DashFovPunch
		- ShotPunch * (Weapon.Archetype == ECBWeaponArchetype::Shotgun ? 2.2f : 1.1f));

	FPostProcessSettings& PP = Camera->PostProcessSettings;
	const float LowHP = FMath::Clamp(1.f - Health / FMath::Max(1.f, MaxHealth * 0.5f), 0.f, 1.f);
	float Sat = 0.82f - LowHP * 0.5f;
	if (bDead) Sat = 0.1f;
	PP.ColorSaturation = FVector4(Sat, Sat, Sat, 1.f);
	PP.VignetteIntensity = 0.6f + DamageFlash * 0.5f + LowHP * 0.3f;
	PP.SceneColorTint = FMath::Lerp(FLinearColor::White, FLinearColor(1.f, 0.5f, 0.5f), FMath::Clamp(DamageFlash * 0.7f, 0.f, 1.f));
	// A23.4: Karartıcı - the world dims and closes in while one is near
	{
		const float NowD = GetWorld()->GetTimeSeconds();
		if (NowD >= DarknessEnd) DarknessAmt = FMath::Max(0.f, DarknessAmt - 0.05f);
		if (DarknessAmt > 0.01f)
		{
			PP.VignetteIntensity += 1.6f * DarknessAmt;
			PP.SceneColorTint = PP.SceneColorTint * (1.f - 0.7f * DarknessAmt);
			PP.SceneColorTint.A = 1.f;
			const float SatD = Sat * (1.f - 0.6f * DarknessAmt);
			PP.ColorSaturation = FVector4(SatD, SatD, SatD, 1.f);
		}
	}
}

// ------------------------------------------------------------------ first-person arms (CoD-style viewmodel)

void ACBCharacter::SetupFPArms(USkeletalMesh* Asset)
{
	FPAnim = nullptr;
	if (!FPArms) return;
	if (!Asset || !bKitBody)
	{
		FPArms->SetVisibility(false);
		return;
	}
	// A35: the women's arms are the soldier's arms made slimmer; they need the man's rig underneath, their old one opens the pistol grip
	UAnimSequence* ManHold = nullptr;
	if (OperatorDef.bFemale)
	{
		const FCBOperatorKit& Man = CBOperatorKit::Get(TEXT("ironclad"));
		if (Man.IsValid() && Man.Find(TEXT("fire")))
		{
			Asset = Man.Mesh;
			ManHold = Man.Find(TEXT("fire"));
		}
	}
	FPArms->SetSkeletalMeshAsset(Asset);
	FPArms->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	FPArms->SetAnimInstanceClass(UCBAnimInstance::StaticClass());
	FPAnim = Cast<UCBAnimInstance>(FPArms->GetAnimInstance());
	if (!FPAnim)
	{
		FPArms->SetVisibility(false);
		return;
	}
	FPAnim->SetFPArmsOnly(true);
	// a frozen 'fire' frame gives closed trigger fingers / gripping hands; IK places wrists and elbows
	UAnimSequence* Hold = ManHold ? ManHold : AnimFire.Get() ? AnimFire.Get() : AnimIdle.Get();
	FPAnim->SetLoop(Hold, 0.f, 0.f);

	CBOperatorKit::Align(FPArms, 0.f);
	FPArms->SetRelativeScale3D(FPArms->GetRelativeScale3D() * FPArmsScale);
	const FReferenceSkeleton& Ref = Asset->GetRefSkeleton();
	const int32 LI = Ref.FindBoneIndex(TEXT("leftUpperArm"));
	const int32 RI = Ref.FindBoneIndex(TEXT("rightUpperArm"));
	if (LI != INDEX_NONE && RI != INDEX_NONE)
	{
		const FVector Mid = (FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, LI).GetLocation()
			+ FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, RI).GetLocation()) * 0.5f;
		const FVector Rel = FPArms->GetRelativeRotation().RotateVector(Mid * FPArms->GetRelativeScale3D());
		FPArms->SetRelativeLocation(FPShoulderOffset - Rel);
	}
	FPArms->SetBoundsScale(4.f);
	FPArms->bUseAttachParentBound = false;
	FPArms->SetRenderCustomDepth(true);
	// share the operator's sleeves / gloves tint
	if (!ManHold) for (int32 i = 0; i < GetMesh()->GetNumMaterials(); ++i) FPArms->SetMaterial(i, GetMesh()->GetMaterial(i));
	FPArms->SetVisibility(!bLobbyDormant && !bDead);
}

void ACBCharacter::StartHandAction(ECBHandAct Act, float Duration)
{
	if (!GetWorld()) return;
	// authored kit: tap-rack reads as a quick draw cycle
	if (bKitActive && Act == ECBHandAct::Jam) KitPlay(TEXT("M4Draw"), -Duration, false);
	HandAct = Act;
	HandActStart = GetWorld()->GetTimeSeconds();
	HandActDur = FMath::Max(0.1f, Duration);
	HandSoundStage = 0;
}

void ACBCharacter::UpdateHandActionAudio()
{
	// Kit hides FPArms and used to skip all reload SFX — keep the timeline here (A11.1).
	if (!GetWorld() || HandAct == ECBHandAct::None) return;
	const float Now = GetWorld()->GetTimeSeconds();
	const float t = (Now - HandActStart) / HandActDur;
	// A11.3: each gun's mechanism sounds a little different: heavier actions lower, small ones higher,
	// plus a fixed per-weapon offset so two rifles of the same class never share the exact same clack
	float MechPitch = 1.f;
	switch (Weapon.Archetype)
	{
	case ECBWeaponArchetype::Pistol: MechPitch = 1.04f; break;
	case ECBWeaponArchetype::SMG: MechPitch = 1.1f; break;
	case ECBWeaponArchetype::LMG: MechPitch = 0.8f; break;
	case ECBWeaponArchetype::Sniper: MechPitch = 0.9f; break;
	case ECBWeaponArchetype::Shotgun: MechPitch = 0.92f; break;
	default: break;
	}
	MechPitch *= 0.95f + 0.1f * static_cast<float>(GetTypeHash(Weapon.Variant) % 11u) / 10.f;
	auto Sound = [this, MechPitch](int32 Stage, const TCHAR* Name, float Vol, float Pitch)
	{
		if (HandSoundStage < Stage) { HandSoundStage = Stage; UCBAudio::Play2D(this, Name, Vol, Pitch * MechPitch); }
	};
	switch (HandAct)
	{
	case ECBHandAct::Reload:
		// tube pump shells play in TickTubeReload (+1 ammo); box-mag path keeps stage cues here
		if (!bTubeReload)
		{
			const bool bBelt = Weapon.Archetype == ECBWeaponArchetype::LMG;
			if (t >= 0.12f) Sound(1, Grips.bPistol ? TEXT("weapons/mag_out") : TEXT("weapons/rifle_mag_out"), 0.8f, 1.f);
			if (bBelt && t >= 0.4f) Sound(2, TEXT("weapons/reload"), 0.55f, 0.85f); // belt-fed: feed-tray cover + belt rattle
			if (t >= 0.62f) Sound(3, Grips.bPistol ? TEXT("weapons/mag_in") : TEXT("weapons/rifle_mag_in"), 0.9f, 1.f);
			if (!bTacReload && t >= 0.78f) Sound(4, Grips.bPistol ? TEXT("weapons/slide") : TEXT("weapons/rifle_bolt"), 0.85f, 1.f);
		}
		break;
	case ECBHandAct::Jam:
		if (t >= 0.2f) Sound(1, TEXT("weapons/empty"), 0.9f, 0.6f);
		if (t >= 0.45f) Sound(2, TEXT("weapons/switch"), 0.85f, 0.85f);
		break;
	case ECBHandAct::Pump:
		if (t > 0.35f) Sound(1, TEXT("weapons/switch"), 0.7f, 0.75f);
		break;
	case ECBHandAct::Bolt:
		if (t >= 0.22f) Sound(1, TEXT("weapons/switch"), 0.7f, 0.7f);
		if (t >= 0.45f) Sound(2, TEXT("weapons/reload"), 0.35f, 1.4f);
		break;
	default: break;
	}
}

void ACBCharacter::StartRadioCall(float Duration)
{
	if (bReloading || bDead) return;
	StartHandAction(ECBHandAct::Radio, Duration);
	UCBAudio::Play2D(this, TEXT("weapons/switch"), 0.35f, 1.6f);
}

void ACBCharacter::SetRadioSubtitle(const FString& Speaker, const FString& Text, float Duration)
{
	RadioSpeaker = Speaker;
	RadioText = Text;
	RadioSubtitleStart = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	RadioSubtitleDur = Duration;
}

float ACBCharacter::GetRadioSubtitleAlpha() const
{
	if (!GetWorld() || RadioText.IsEmpty()) return 0.f;
	const float Age = GetWorld()->GetTimeSeconds() - RadioSubtitleStart;
	return FMath::Clamp(FMath::Min(Age / 0.15f, (RadioSubtitleDur - Age) / 0.4f), 0.f, 1.f);
}

float ACBCharacter::GetSupportCooldownLeft() const
{
	return GetWorld() ? FMath::Max(0.f, NextSupportTime - GetWorld()->GetTimeSeconds()) : 0.f;
}

FString ACBCharacter::GetSupportName() const
{
	return CBSupport::Name(CBSupport::ForOperator(Operator));
}

void ACBCharacter::OnSupport(const FInputActionValue& Value) { CallSupport(); }

void ACBCharacter::CallSupport()
{
	UWorld* World = GetWorld();
	if (!World || bDead || bLobbyDormant) return;
	const float Now = World->GetTimeSeconds();
	if (Now < NextSupportTime)
	{
		SetRadioSubtitle(TEXT("TELS\u0130Z"), FString::Printf(TEXT("Hat me\u015Fgul... %d sn"), FMath::CeilToInt(NextSupportTime - Now)), 1.6f);
		UCBAudio::Play2D(this, TEXT("weapons/empty"), 0.5f, 1.4f);
		return;
	}
	const ECBSupportKind Kind = CBSupport::ForOperator(Operator);
	FVector Target;
	if (Kind == ECBSupportKind::Supply)
	{
		Target = GetActorLocation() + GetActorForwardVector().GetSafeNormal2D() * 650.f;
	}
	else
	{
		const FVector From = Camera->GetComponentLocation();
		const FVector To = From + Camera->GetForwardVector() * 7000.f;
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(CBSupportAim), false, this);
		if (World->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Q)) Target = Hit.ImpactPoint;
		else Target = GetActorLocation() + GetActorForwardVector().GetSafeNormal2D() * 2500.f;
		// keep the danger-close stuff off the caller
		const FVector Flat = Target - GetActorLocation();
		if (Flat.Size2D() < 900.f) Target = GetActorLocation() + Flat.GetSafeNormal2D() * 900.f;
	}
	int32 Sum = 3;
	if (Abilities) Sum = Abilities->GetLevel(0) + Abilities->GetLevel(1) + Abilities->GetLevel(2);
	SupportCooldownTotal = CBSupport::Cooldown(Kind) * FMath::Max(0.72f, 1.f - 0.014f * (Sum - 3));
	NextSupportTime = Now + SupportCooldownTotal;
	// A16: Warden's twin gunships replace the generic heli call; other operators keep their radio support.
	// SİHA operators already get a real drone strike from ACBSupport, so no extra drone on top.
	const ECBVehicleAssistKind VK = ACBVehicleAssist::KindFor(Operator);
	if (VK == ECBVehicleAssistKind::PatrolHeli && ACBVehicleAssist::SpawnFor(this, true))
	{
		SetRadioSubtitle(TEXT("KARTAL 1-2"), TEXT("İki helikopter geliyor, çift şerit tarama! Başını eğ!"), 3.f);
		UCBAudio::Play2D(this, TEXT("weapons/switch"), 0.6f, 0.6f);
		return;
	}
	if (VK == ECBVehicleAssistKind::MedHeli) ACBVehicleAssist::SpawnFor(this, true);
	ACBSupport::Call(this, Kind, Target);
}

void ACBCharacter::UpdateMinigunBarrel(float Dt, float Now)
{
	if (!Weapon.bMinigunSpinUp) return;

	// A21.9: only the real barrel cluster spins - the placeholder cylinder fallback spun a white pole in mid-air
	if (PlaceholderBarrel && PlaceholderBarrel->IsVisible() && WeaponMesh && WeaponMesh->GetStaticMesh()) PlaceholderBarrel->SetVisibility(false);
	UStaticMeshComponent* SpinBarrel = BarrelMesh && BarrelMesh->GetStaticMesh() ? BarrelMesh : nullptr;
	if (!SpinBarrel) return;
	const bool bGunVis = WeaponMesh && WeaponMesh->IsVisible();
	if (SpinBarrel->IsVisible() != bGunVis) SpinBarrel->SetVisibility(bGunVis);

	if (MinigunSpinAlpha > 0.01f)
	{
		// A21.9: 7200 deg/s is 120 deg a frame at 60 fps = two whole barrel spacings (6 barrels, 60 deg apart),
		// so the cluster strobed into looking frozen. Cap the per-frame step well under half a spacing.
		const float Step = FMath::Min(1800.f * MinigunSpinAlpha * Dt, 22.f);
		SpinBarrel->AddLocalRotation(FRotator(Step, 0.f, 0.f)); // Pitch = about local Y = the barrel axis
		// Spin-up audio: increasing pitch hum
		static double MinigunHumNext = 0.0;
		if (Now >= MinigunHumNext)
		{
			MinigunHumNext = Now + 0.1f / FMath::Max(0.1f, MinigunSpinAlpha);
			const float Pitch = 0.4f + 1.2f * MinigunSpinAlpha;
			UCBAudio::Play(this, TEXT("weapons/lmg"), SpinBarrel->GetComponentLocation(), 0.15f * MinigunSpinAlpha, Pitch);
		}
		// Muzzle flash preview while spinning (faint)
		if (MinigunSpinAlpha > 0.3f && FMath::FRand() < 0.05f * MinigunSpinAlpha)
		{
			ACBVfx::MuzzleBurst(this, Muzzle->GetComponentLocation(), Camera->GetForwardVector(), FLinearColor(1.f, 0.9f, 0.5f), 0.4f * MinigunSpinAlpha);
		}
	}
}

static FVector KitVec(const TAutoConsoleVariable<FString>& V, const FVector& Default);
static FVector CBKitPoint(const UStaticMeshComponent* Mesh, const FVector2D& P, const TCHAR* File);
static TAutoConsoleVariable<int32> CVarFist(TEXT("cb.hand.Fist"), 1, TEXT("1 = pistols and blades lie in the closed hand (A35)"));
static TAutoConsoleVariable<FString> CVarFistR(TEXT("cb.hand.RFist"), TEXT(""), TEXT("handle in the right hand: cm from the wrist to it, cm in front of the palm bones, cm to the thumb side"));
static TAutoConsoleVariable<FString> CVarFistL(TEXT("cb.hand.LFist"), TEXT(""), TEXT("the same for the left hand"));
static TAutoConsoleVariable<FString> CVarFistRF(TEXT("cb.hand.RFistF"), TEXT(""), TEXT("right hand: wrist to knuckle direction (gun space)"));
static TAutoConsoleVariable<FString> CVarFistLF(TEXT("cb.hand.LFistF"), TEXT(""), TEXT("left hand: wrist to knuckle direction (gun space)"));
static TAutoConsoleVariable<FString> CVarFistRT(TEXT("cb.hand.RFistT"), TEXT(""), TEXT("right hand: thumb side direction (gun space)"));
static TAutoConsoleVariable<FString> CVarFistLT(TEXT("cb.hand.LFistT"), TEXT(""), TEXT("left hand: thumb side direction (gun space)"));
static TAutoConsoleVariable<FString> CVarCurlR(TEXT("cb.hand.RCurl"), TEXT(""), TEXT("right fingers closed: index, others, thumb (1 = fist)"));
static TAutoConsoleVariable<FString> CVarCurlL(TEXT("cb.hand.LCurl"), TEXT(""), TEXT("left fingers closed: index, others, thumb (1 = fist)"));

/** A35: where the middle finger crosses the pistol's grip (cm along, cm up in the model) */
static bool CBPistolGrip(const FString& File, FVector2D& Out)
{
	static const struct { const TCHAR* File; double X, Z; } PistolGrips[] = {
		{ TEXT("sfw_pistol_m9"), 0.0, -0.2 }, { TEXT("sfw_usp"), 0.3, -4.3 }, { TEXT("sfw_magnum"), -5.0, -3.8 },
		{ TEXT("sfw_flare"), -0.4, -4.7 }, { TEXT("sfw_m1911"), -0.1, -4.3 }, { TEXT("sfw_deagle"), 0.4, -3.7 } };
	for (const auto& G : PistolGrips) if (File == G.File) { Out = FVector2D(G.X, G.Z); return true; }
	return false;
}

/** A35: wrist and directions of a hand that holds a handle at At (gun space). Hold = (along the palm, out of the palm, to the thumb side) */
static FCBHandPose CBFistPose(const FTransform& Gun, const FVector& At, const FVector& Finger, const FVector& Thumb, const FVector& Hold, bool bLeft)
{
	const FVector F = Finger.GetSafeNormal();
	const FVector T = (Thumb - F * (Thumb | F)).GetSafeNormal();
	const FVector Palm = bLeft ? (T ^ F) : (F ^ T);
	FCBHandPose P;
	P.Wrist = Gun.TransformPosition(At - F * Hold.X - Palm * Hold.Y - T * Hold.Z);
	P.Finger = Gun.TransformVectorNoScale(F);
	P.Thumb = Gun.TransformVectorNoScale(T);
	P.Weight = 1.f;
	return P;
}

void ACBCharacter::UpdateFPArms(float Dt)
{
	if (!FPArms || !FPAnim) return;
	// hidden while the gun is dropped out of view for a weapon swap: the IK'd arms would sweep through the lens
	const bool bShow = !bDead && !bLobbyDormant && SwitchAlpha < 0.45f && !bKitActive;
	if (FPArms->IsVisible() != bShow) FPArms->SetVisibility(bShow);
	if (!bShow)
	{
		FPProp->SetVisibility(false);
		HandGunOffset = FVector::ZeroVector;
		HandGunRot = FRotator::ZeroRotator;
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	{
		// live tuning: cb.fp.Shoulder "x,y,z" / cb.fp.Scale
		const FString SS = CVarFPShoulder.GetValueOnGameThread();
		const float SC = CVarFPScale.GetValueOnGameThread();
		if ((!SS.IsEmpty() || SC > 0.f) && FPArms->GetSkeletalMeshAsset())
		{
			FVector Sh = FPShoulderOffset;
			TArray<FString> P;
			SS.ParseIntoArray(P, TEXT(","), true);
			if (P.Num() == 3) Sh = FVector(FCString::Atof(*P[0]), FCString::Atof(*P[1]), FCString::Atof(*P[2]));
			const FReferenceSkeleton& Ref = FPArms->GetSkeletalMeshAsset()->GetRefSkeleton();
			const int32 LI = Ref.FindBoneIndex(TEXT("leftUpperArm")), RI = Ref.FindBoneIndex(TEXT("rightUpperArm"));
			if (SC > 0.f) FPArms->SetRelativeScale3D(FVector(SC));
			if (LI != INDEX_NONE && RI != INDEX_NONE)
			{
				const FVector Mid = (FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, LI).GetLocation()
					+ FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, RI).GetLocation()) * 0.5f;
				FPArms->SetRelativeLocation(Sh - FPArms->GetRelativeRotation().RotateVector(Mid * FPArms->GetRelativeScale3D()));
			}
		}
	}
	const FTransform Gun = WeaponRoot->GetComponentTransform();
	const FTransform Cam = Camera->GetComponentTransform();
	auto CP = [&](float X, float Y, float Z) { return Cam.TransformPosition(FVector(X, Y, Z)); };
	auto CD = [&](float X, float Y, float Z) { return Cam.TransformVectorNoScale(FVector(X, Y, Z)).GetSafeNormal(); };
	auto GP = [&](const FVector& L) { return Gun.TransformPosition(L); };
	auto GD = [&](float X, float Y, float Z) { return Gun.TransformVectorNoScale(FVector(X, Y, Z)).GetSafeNormal(); };
	auto Pose = [](const FVector& W, const FVector& F, const FVector& T) { FCBHandPose P; P.Wrist = W; P.Finger = F; P.Thumb = T; P.Weight = 1.f; return P; };
	auto Seg = [](float t, float A, float B) { return FMath::Clamp((t - A) / FMath::Max(0.001f, B - A), 0.f, 1.f); };
	// reload/pump/bolt/jam SFX live in UpdateHandActionAudio (also runs with M4 kit)

	FCBHandPose R = CBGunHold::RightOnGun(Gun, Grips);
	FCBHandPose LGun = CBGunHold::LeftOnGun(Gun, Grips);
	FVector CurlR = FVector::OneVector, CurlL = FVector::OneVector;
	if (CVarFist.GetValueOnGameThread() != 0 && WeaponMesh)
	{
		FVector2D GripAt;
		if (Grips.bPistol && CBPistolGrip(Grips.Key, GripAt))
		{
			const FVector At = CBKitPoint(WeaponMesh, GripAt, *Grips.Key);
			R = CBFistPose(Gun, At, KitVec(CVarFistRF, FVector(0.8f, -0.55f, -0.2f)), KitVec(CVarFistRT, FVector(0.22f, 0.f, 1.f)), KitVec(CVarFistR, FVector(5.5f, 2.4f, 0.f)), false);
			LGun = CBFistPose(Gun, At, KitVec(CVarFistLF, FVector(0.85f, 0.45f, -0.3f)), KitVec(CVarFistLT, FVector(0.3f, 0.f, 0.95f)), KitVec(CVarFistL, FVector(6.f, 4.6f, 1.f)), true);
			CurlR = KitVec(CVarCurlR, FVector(0.5f, 0.95f, 0.8f));
			CurlL = KitVec(CVarCurlL, FVector(0.6f, 0.6f, 0.5f));
		}
		else if (Grips.bMelee)
		{
			R = CBFistPose(Gun, Grips.Grip, KitVec(CVarFistRF, FVector(0.6f, -0.3f, -0.75f)), KitVec(CVarFistRT, FVector(1.f, 0.f, 0.f)), KitVec(CVarFistR, FVector(8.f, 2.8f, -1.f)), false);
			CurlR = KitVec(CVarCurlR, FVector(0.95f, 0.95f, 0.9f));
			if (Grips.bTwoHandMelee)
			{
				LGun = CBFistPose(Gun, Grips.Support, KitVec(CVarFistLF, FVector(0.6f, 0.3f, -0.75f)), KitVec(CVarFistLT, FVector(1.f, 0.f, 0.f)), KitVec(CVarFistL, FVector(8.f, 2.8f, -1.f)), true);
				CurlL = KitVec(CVarCurlL, FVector(2.95f, 2.95f, 2.9f));
			}
		}
	}
	FCBHandPose L = LGun;
	// one-hand blades: left hand idle at the chest; two-hand melee keeps LeftOnGun on the handle
	if (Grips.bMelee && !Grips.bTwoHandMelee) L = Pose(CP(12.f, -26.f, -44.f), CD(0.6f, 0.f, 0.8f), CD(0.f, 1.f, 0.f));

	FVector GunOff = FVector::ZeroVector;
	FRotator GunRot = FRotator::ZeroRotator;
	FVector ElbowPoleBias = FVector::ZeroVector;
	bool bProp = false;
	FVector PropScale(0.03f, 0.075f, 0.19f);
	FLinearColor PropColor(0.05f, 0.05f, 0.055f);

	float t = HandAct != ECBHandAct::None ? (Now - HandActStart) / HandActDur : 0.f;
	if (HandAct != ECBHandAct::None && t >= 1.f)
	{
		if (HandAct == ECBHandAct::Jam) bJammed = false;
		HandAct = ECBHandAct::None;
		t = 0.f;
	}
	if (HandAct == ECBHandAct::Reload && !bReloading) HandAct = ECBHandAct::None;

	// shared poses
	const FCBHandPose Magwell = Pose(GP(Grips.Magwell + FVector(1.f, -3.f, -16.f)), GD(0.15f, 0.25f, 1.f), GD(1.f, 0.f, 0.f));
	const FCBHandPose Pouch = Pose(CP(20.f, -22.f, -52.f), CD(0.3f, 0.2f, 1.f), CD(1.f, 0.f, 0.f));
	const FVector ChargeAt = Grips.Charge + (Grips.bPistol ? FVector(-2.f, -6.f, 0.f) : FVector(-3.f, -9.f, 1.f));
	const FCBHandPose Charge = Pose(GP(ChargeAt), GD(0.1f, 1.f, Grips.bPistol ? 0.2f : 0.f), GD(0.f, 0.f, 1.f));
	FCBHandPose ChargeBack = Charge;
	ChargeBack.Wrist -= GD(1.f, 0.f, 0.f) * (Grips.bPistol ? 6.f : 8.f);

	switch (HandAct)
	{
	case ECBHandAct::Reload:
	{
		if (Grips.bShotgun || bTubeReload)
		{
			// tube-fed: one insert cycle per shell; TubeReloadDone + period phase drive progress
			const FCBHandPose Port = Pose(GP(Grips.Magwell + FVector(-4.f, -4.f, -9.f)), GD(0.3f, 0.4f, 0.9f), GD(1.f, 0.f, 0.f));
			const int32 Shells = FMath::Max(1, bTubeReload ? TubeReloadNeed : FMath::Clamp(Weapon.MagSize - (Ammo.IsValidIndex(Slot) ? Ammo[Slot] : 0), 1, 6));
			float ShellPhase = 0.f;
			if (bTubeReload && TubeReloadNeed > 0)
			{
				const float Elapsed = FMath::Max(0.f, GetWorld()->GetTimeSeconds() - HandActStart);
				const float Into = FMath::Max(0.f, Elapsed - 0.12f);
				const float Frac = (TubeReloadDone < TubeReloadNeed)
					? FMath::Frac(Into / FMath::Max(0.05f, TubeShellPeriod))
					: 1.f;
				ShellPhase = (float(TubeReloadDone) + (TubeReloadDone < TubeReloadNeed ? Frac : 0.f)) / float(Shells);
			}
			else
			{
				ShellPhase = Seg(t, 0.08f, 0.85f);
			}
			PropScale = FVector(0.022f, 0.022f, 0.07f);
			PropColor = FLinearColor(0.55f, 0.06f, 0.04f);
			if (!bTubeReload && t < 0.08f) L = CBGunHold::Lerp(LGun, Pouch, Seg(t, 0.f, 0.08f));
			else if (ShellPhase < 1.f - KINDA_SMALL_NUMBER || (bTubeReload && TubeReloadDone < TubeReloadNeed))
			{
				const float K = ShellPhase * Shells;
				const float Ph = FMath::Frac(K);
				if (Ph < 0.45f) { L = CBGunHold::Lerp(Pouch, Port, Ph / 0.45f); bProp = true; }
				else if (Ph < 0.6f) { L = Port; L.Wrist += GD(1.f, 0.f, 0.f) * 4.f * FMath::Sin((Ph - 0.45f) / 0.15f * PI); bProp = Ph < 0.52f; }
				else L = CBGunHold::Lerp(Port, Pouch, (Ph - 0.6f) / 0.4f);
			}
			else
			{
				const float P = bTubeReload ? 1.f : Seg(t, 0.85f, 1.f);
				L = CBGunHold::Lerp(Pouch, LGun, FMath::Min(1.f, P * 3.f));
				L.Wrist -= GD(1.f, 0.f, 0.f) * 10.f * FMath::Sin(FMath::Clamp(P * 1.5f - 0.3f, 0.f, 1.f) * PI);
			}
			GunRot = FRotator(4.f, 6.f, 22.f);
			break;
		}
		// box mag: release -> (empty: mag falls, tactical: stow it) -> pouch -> insert -> seat -> charge -> handguard
		const bool bPart = bHasMagPart && MagMesh && MagMesh->GetStaticMesh();
		if (t < 0.12f) L = CBGunHold::Lerp(LGun, Magwell, Seg(t, 0.f, 0.12f));
		else if (t < 0.30f)
		{
			L = CBGunHold::Lerp(Magwell, Pouch, Seg(t, 0.12f, 0.30f));
			if (bPart && !bTacReload)
			{
				// mag release: the empty one drops out of the gun, the hand goes to the pouch empty
				if (!bMagDropped)
				{
					bMagDropped = true;
					MagMesh->SetVisibility(true);
					ACBDroppedMag::Drop(GetWorld(), MagMesh, GetVelocity() * 0.6f - Gun.GetUnitAxis(EAxis::Z) * 120.f + Gun.GetUnitAxis(EAxis::Y) * 40.f);
				}
			}
			else bProp = true;
		}
		else if (t < 0.42f) { L = Pouch; bProp = bPart ? t > 0.34f || bTacReload : true; }
		else if (t < 0.62f) { L = CBGunHold::Lerp(Pouch, Magwell, Seg(t, 0.42f, 0.62f)); bProp = true; }
		else if (t < 0.70f)
		{
			L = Magwell;
			L.Wrist += GD(0.f, 0.f, 1.f) * 3.f * FMath::Sin(Seg(t, 0.62f, 0.70f) * PI);
			bProp = t < 0.66f;
		}
		else if (t < 0.78f)
		{
			L = CBGunHold::Lerp(Magwell, Charge, Seg(t, 0.70f, 0.78f));
			// tactical reload: round still chambered, the support hand goes straight back to the gun
			if (bTacReload) L = CBGunHold::Lerp(Magwell, LGun, Seg(t, 0.70f, 0.86f));
		}
		else if (bTacReload) L = CBGunHold::Lerp(Magwell, LGun, Seg(t, 0.70f, 0.86f));
		else if (t < 0.84f) L = CBGunHold::Lerp(Charge, ChargeBack, Seg(t, 0.78f, 0.84f));
		else if (t < 0.88f) L = CBGunHold::Lerp(ChargeBack, Charge, Seg(t, 0.84f, 0.88f));
		else L = CBGunHold::Lerp(Charge, LGun, Seg(t, 0.88f, 1.f));
		if (Grips.bPistol) PropScale = FVector(0.025f, 0.03f, 0.12f);
		break;
	}
	case ECBHandAct::Jam:
	{
		// tap (slap the mag) - rack - ready, gun rolled to look at the ejection port
		const float Roll = FMath::Sin(FMath::Clamp(t * 1.2f, 0.f, 1.f) * PI);
		GunRot = FRotator(6.f * Roll, 10.f * Roll, 42.f * Roll);
		GunOff = FVector(-3.f, -4.f, -3.f) * Roll;
		if (t < 0.2f) L = CBGunHold::Lerp(LGun, Magwell, Seg(t, 0.f, 0.2f));
		else if (t < 0.28f) { L = Magwell; L.Wrist += GD(0.f, 0.f, 1.f) * 5.f * FMath::Sin(Seg(t, 0.2f, 0.28f) * PI); }
		else if (t < 0.45f) L = CBGunHold::Lerp(Magwell, Charge, Seg(t, 0.28f, 0.45f));
		else if (t < 0.58f) L = CBGunHold::Lerp(Charge, ChargeBack, Seg(t, 0.45f, 0.58f));
		else if (t < 0.66f) L = CBGunHold::Lerp(ChargeBack, Charge, Seg(t, 0.58f, 0.66f));
		else L = CBGunHold::Lerp(Charge, LGun, Seg(t, 0.66f, 0.9f));
		if (t > 0.5f && HandSoundStage == 2)
		{
			HandSoundStage = 3;
			// the dud round flies out of the port
			ACBVfx::Burst(this, Muzzle->GetComponentLocation() - Gun.GetUnitAxis(EAxis::X) * 25.f, ECBVfxKind::Smoke, 12.f, 2);
		}
		break;
	}
	case ECBHandAct::Pump:
	{
		const float S = FMath::Sin(FMath::Clamp(t * 1.15f, 0.f, 1.f) * PI);
		L.Wrist -= GD(1.f, 0.f, 0.f) * 10.f * S;
		GunRot.Pitch += 3.f * S;
		break;
	}
	case ECBHandAct::Bolt:
	{
		// right hand leaves the grip: lift, pull, push, lock
		const FVector BoltAt = Grips.Charge + FVector(-1.f, 7.f, -1.f);
		const FCBHandPose B0 = Pose(GP(BoltAt + FVector(-5.f, 4.f, -3.f)), GD(0.1f, -0.7f, -0.7f), GD(1.f, 0.f, 0.f));
		FCBHandPose B1 = B0;
		B1.Wrist -= GD(1.f, 0.f, 0.f) * 9.f;
		if (t < 0.22f) R = CBGunHold::Lerp(R, B0, Seg(t, 0.f, 0.22f));
		else if (t < 0.45f) R = CBGunHold::Lerp(B0, B1, Seg(t, 0.22f, 0.45f));
		else if (t < 0.68f) R = CBGunHold::Lerp(B1, B0, Seg(t, 0.45f, 0.68f));
		else R = CBGunHold::Lerp(B0, R, Seg(t, 0.68f, 1.f));
		GunRot = FRotator(2.f, 0.f, 12.f) * FMath::Sin(t * PI);
		break;
	}
	case ECBHandAct::Radio:
	{
		const float A = FMath::Clamp(FMath::Min(t / 0.14f, (1.f - t) / 0.14f), 0.f, 1.f);
		const float S = A * A * (3.f - 2.f * A);
		GunOff = FVector(-6.f, 7.f, -13.f) * S;
		GunRot = FRotator(-24.f, 14.f, 10.f) * S;
		const FCBHandPose Radio = Pose(CP(17.f, -8.f, -16.f) + CD(0.f, 0.f, 1.f) * FMath::Sin(Now * 3.f) * 0.4f, CD(-0.25f, 0.35f, 1.f), CD(-1.f, 0.2f, 0.1f));
		L = CBGunHold::Lerp(LGun, Radio, S);
		bProp = S > 0.4f;
		PropScale = FVector(0.035f, 0.06f, 0.15f);
		PropColor = FLinearColor(0.03f, 0.035f, 0.03f);
		break;
	}
	case ECBHandAct::Shout:
	{
		const float S = FMath::Sin(t * PI);
		GunOff = FVector(-3.f, 4.f, -8.f) * S;
		GunRot = FRotator(-12.f, 8.f, 0.f) * S;
		L = CBGunHold::Lerp(LGun, Pose(CP(15.f, -5.f, -7.f), CD(0.f, 0.45f, 1.f), CD(1.f, 0.f, 0.f)), FMath::Min(1.f, S * 1.6f));
		break;
	}
	case ECBHandAct::Elbow:
	{
		// 0..0.3 wind-up, 0.3..0.45 strike, hold, 0.6..1 recover
		const float Wind = Seg(t, 0.f, 0.3f) * (1.f - Seg(t, 0.3f, 0.42f));
		const float Hit = Seg(t, 0.28f, 0.45f) * (1.f - Seg(t, 0.6f, 1.f));
		if (Grips.bPistol || Grips.bMelee)
		{
			// gun / blade pulled into retention at the chest, left elbow drives forward across the body
			const float Ret = FMath::Max(Wind, Hit);
			GunOff = FVector(-10.f, 3.f, -7.f) * Ret;
			GunRot = FRotator(-22.f, 14.f, 8.f) * Ret;
			const FCBHandPose Cocked = Pose(CP(4.f, -30.f, -18.f), CD(0.3f, 0.6f, 0.7f), CD(1.f, 0.f, 0.f));
			const FCBHandPose Strike = Pose(CP(14.f, 10.f, -13.f), CD(-0.1f, 1.f, 0.15f), CD(0.f, 0.f, 1.f));
			if (t < 0.3f) L = CBGunHold::Lerp(L, Cocked, Seg(t, 0.f, 0.25f));
			else if (t < 0.6f) L = CBGunHold::Lerp(Cocked, Strike, Seg(t, 0.3f, 0.42f));
			else L = CBGunHold::Lerp(Strike, LGun, Seg(t, 0.6f, 1.f));
			ElbowPoleBias = Cam.GetUnitAxis(EAxis::X) * 45.f * Hit - Cam.GetUnitAxis(EAxis::Y) * 20.f * Hit;
		}
		else
		{
			// buttstroke: muzzle swings left and up, the stock drives forward into the target, both hands stay on
			GunOff = FVector(-6.f, 4.f, -4.f) * Wind + FVector(16.f, -8.f, 7.f) * Hit;
			GunRot = FRotator(10.f, -12.f, 20.f) * Wind + FRotator(28.f, -42.f, 35.f) * Hit;
		}
		break;
	}
	case ECBHandAct::Throw:
	{
		const float S = FMath::Sin(t * PI);
		GunOff = FVector(-2.f, 6.f, -12.f) * S;
		GunRot = FRotator(-15.f, 12.f, 0.f) * S;
		const FCBHandPose Back = Pose(CP(4.f, -30.f, 6.f), CD(0.2f, 0.2f, 1.f), CD(1.f, 0.f, 0.f));
		const FCBHandPose Out = Pose(CP(58.f, -8.f, 4.f), CD(1.f, 0.f, -0.2f), CD(0.f, 1.f, 0.2f));
		if (t < 0.3f) { L = CBGunHold::Lerp(LGun, Back, Seg(t, 0.f, 0.3f)); bProp = true; }
		else if (t < 0.5f) { L = CBGunHold::Lerp(Back, Out, Seg(t, 0.3f, 0.5f)); bProp = t < 0.44f; }
		else L = CBGunHold::Lerp(Out, LGun, Seg(t, 0.55f, 1.f));
		PropScale = FVector(0.055f, 0.055f, 0.08f);
		PropColor = FLinearColor(0.12f, 0.15f, 0.08f);
		break;
	}
	case ECBHandAct::Cast:
	{
		const float S = FMath::Sin(t * PI);
		GunOff = FVector(-2.f, 5.f, -9.f) * S;
		GunRot = FRotator(-10.f, 10.f, 0.f) * S;
		L = CBGunHold::Lerp(LGun, Pose(CP(44.f, -10.f, -2.f), CD(0.15f, 0.f, 1.f), CD(0.f, 1.f, 0.f)), FMath::Min(1.f, S * 1.5f));
		break;
	}
	case ECBHandAct::Melee:
	{
		const float S = FMath::Sin(t * PI);
		GunOff = FVector(4.f, -3.f, 2.f) * S;
		GunRot = FRotator(6.f, -14.f, -18.f) * S;
		L = CBGunHold::Lerp(LGun, Pose(CP(48.f, -7.f, -8.f), CD(1.f, 0.1f, 0.f), CD(0.f, 0.f, 1.f)), FMath::Min(1.f, S * 1.4f));
		break;
	}
	default: break;
	}

	const float HandRate = HandAct == ECBHandAct::Elbow ? 32.f : 14.f;
	HandGunOffset = FMath::VInterpTo(HandGunOffset, GunOff, Dt, HandRate);
	HandGunRot = FMath::RInterpTo(HandGunRot, GunRot, Dt, HandRate);

	CBSoldier::CloseHands(FPArms, CurlR, HandAct == ECBHandAct::None ? CurlL : FVector::OneVector);
	CBGunHold::Apply(FPArms, FPAnim, R, L, 1.f, 1.f, -Cam.GetUnitAxis(EAxis::Z), Cam.GetUnitAxis(EAxis::Y), ElbowPoleBias);

	// After IK: if the arm fell short of the grip, carry the gun with the palm (lobby SnapLobbyGunToHand).
	// Skipped while the right hand leaves the grip (bolt / heavy melee wind-up) or when M4 kit owns the gun.
	if (CBGunHold::SnapEnabled() && WeaponRoot && HandAct != ECBHandAct::Bolt
		&& FPArms->GetBoneIndex(TEXT("rightHand")) != INDEX_NONE)
	{
		FPArms->RefreshBoneTransforms();
		const FVector Actual = FPArms->GetBoneLocation(TEXT("rightHand"), EBoneSpaces::WorldSpace);
		// never while aiming: the ADS solve already put the sight on the camera axis, a palm snap would knock it off
		FVector Delta = (Actual - R.Wrist) * (1.f - FMath::Clamp(AimAlpha, 0.f, 1.f));
		if (Delta.Size() > 6.f) Delta = Delta.GetSafeNormal() * 6.f;
		if (!Delta.IsNearlyZero(0.05f))
		{
			WeaponRoot->AddWorldOffset(Delta, false);
			R.Wrist += Delta;
			L.Wrist += Delta;
		}
	}

	if (CVarFPDebug.GetValueOnGameThread() != 0)
	{
		UE_LOG(LogTemp, Log, TEXT("COOMBIE FP: key=%s root loc=%s rot=%s act=%d t=%.2f vis=%d rl=%.2f sw=%.2f kick=%.2f"),
			*Grips.Key, *WeaponRoot->GetRelativeLocation().ToCompactString(), *WeaponRoot->GetRelativeRotation().ToCompactString(),
			(int32)HandAct, HandAct != ECBHandAct::None ? (Now - HandActStart) / HandActDur : 0.f, FPArms->IsVisible() ? 1 : 0, ReloadAlpha, SwitchAlpha, WeaponKick);
		UE_LOG(LogTemp, Log, TEXT("COOMBIE FP: armsScale=%s rel=%s | R wrist(cam)=%s  L wrist(cam)=%s | grip(cam)=%s support(gun)=%s"),
			*FPArms->GetRelativeScale3D().ToCompactString(), *FPArms->GetRelativeLocation().ToCompactString(),
			*Cam.InverseTransformPosition(R.Wrist).ToCompactString(), *Cam.InverseTransformPosition(L.Wrist).ToCompactString(),
			*Cam.InverseTransformPosition(WeaponRoot->GetComponentLocation()).ToCompactString(), *Grips.Support.ToCompactString());
		for (const FName B : { FName(TEXT("rightHand")), FName(TEXT("leftHand")), FName(TEXT("rightUpperArm")), FName(TEXT("leftUpperArm")) })
			UE_LOG(LogTemp, Log, TEXT("COOMBIE FP:   %s at cam %s"), *B.ToString(), *Cam.InverseTransformPosition(FPArms->GetBoneLocation(B)).ToCompactString());
		// once a second: every visible piece of this character in front of the lens (finds stray meshes in view)
		static double GFPDbgNext = 0.0;
		if (Now >= GFPDbgNext)
		{
			GFPDbgNext = Now + 1.0;
			TArray<UPrimitiveComponent*> Prims;
			GetComponents<UPrimitiveComponent>(Prims);
			for (UPrimitiveComponent* P : Prims)
			{
				if (!P || !P->IsVisible() || P->bHiddenInGame) continue;
				const FVector C = Cam.InverseTransformPosition(P->Bounds.Origin);
				if (C.X < -10.f || C.X > 200.f) continue;
				FString Asset;
				if (const UStaticMeshComponent* SM = Cast<UStaticMeshComponent>(P)) Asset = GetNameSafe(SM->GetStaticMesh());
				else if (const USkinnedMeshComponent* SK = Cast<USkinnedMeshComponent>(P)) Asset = GetNameSafe(SK->GetSkinnedAsset());
				UE_LOG(LogTemp, Log, TEXT("COOMBIE FP VIS: %s [%s] cam=%s ext=%s"), *P->GetName(), *Asset, *C.ToCompactString(), *P->Bounds.BoxExtent.ToCompactString());
			}
		}
	}

	const bool bMagPartProp = bHasMagPart && MagMesh && MagMesh->GetStaticMesh() && HandAct == ECBHandAct::Reload && !Grips.bShotgun;
	if (MagMesh && bHasMagPart)
	{
		// the magazine is out of the gun from the release (t 0.12) until it is seated (t 0.66)
		const bool bOut = HandAct == ECBHandAct::Reload && !Grips.bShotgun && t >= 0.12f && t < 0.66f;
		const bool bShowMag = WeaponMesh->IsVisible() && !bOut;
		if (MagMesh->IsVisible() != bShowMag) MagMesh->SetVisibility(bShowMag);
	}
	if (bProp && bMagPartProp)
	{
		SetPropMesh(true);
		// the magazine rides the hand rigidly: seated transform shifted by how far the hand is from the magwell pose
		FTransform Xf = MagMesh->GetComponentTransform();
		Xf.AddToTranslation(L.Wrist - Magwell.Wrist);
		FPProp->SetWorldTransform(Xf);
	}
	else if (bProp)
	{
		SetPropMesh(false);
		if (!FPPropMID)
		{
			FPPropMID = UMaterialInstanceDynamic::Create(FPProp->GetMaterial(0), this);
			FPProp->SetMaterial(0, FPPropMID);
		}
		if (FPPropMID) FPPropMID->SetVectorParameterValue(TEXT("Color"), PropColor);
		const FVector At = L.Wrist + L.Finger * 8.f + FVector::CrossProduct(L.Finger, L.Thumb).GetSafeNormal() * 2.f;
		FPProp->SetWorldLocationAndRotation(At, FRotationMatrix::MakeFromZX(L.Finger, L.Thumb).Rotator());
		FPProp->SetWorldScale3D(PropScale);
	}
	if (FPProp->IsVisible() != bProp) FPProp->SetVisibility(bProp);
}

void ACBCharacter::SetPropMesh(bool bMag)
{
	if (!FPProp || bPropIsMag == bMag) return;
	bPropIsMag = bMag;
	FPProp->EmptyOverrideMaterials();
	if (bMag && MagMesh && MagMesh->GetStaticMesh())
	{
		FPProp->SetStaticMesh(MagMesh->GetStaticMesh());
		for (int32 i = 0; i < MagMesh->GetNumMaterials(); ++i) FPProp->SetMaterial(i, MagMesh->GetMaterial(i));
	}
	else
	{
		FPProp->SetStaticMesh(PropCube);
		if (FPPropMID) FPProp->SetMaterial(0, FPPropMID);
	}
}

void ACBCharacter::ShowHeldGear(const TCHAR* Prop, float Duration, int32 Mode, float SizeCm)
{
	const TArray<UStaticMesh*>& Parts = CBProps::LoadAll(Prop);
	if (Parts.Num() == 0 || !HeldGear || !GetWorld()) return;
	HeldGear->SetStaticMesh(Parts[0]);
	HeldGear->EmptyOverrideMaterials();
	// extra parts of multi-part props ride along as children
	TArray<USceneComponent*> Old;
	HeldGear->GetChildrenComponents(false, Old);
	for (USceneComponent* C : Old) if (C) C->DestroyComponent();
	CBProps::AddParts(HeldGear, Prop);
	TArray<USceneComponent*> Kids;
	HeldGear->GetChildrenComponents(false, Kids);
	for (USceneComponent* C : Kids) if (UPrimitiveComponent* PC = Cast<UPrimitiveComponent>(C)) { PC->SetCastShadow(false); PC->SetVisibility(true); }
	// longest side of the model -> forward (held tools) or up (shield); centre of the bounds on the hold point
	const FBox B = CBProps::Bounds(Prop);
	const FVector Size = B.GetSize();
	const int32 Ax = Size.X >= Size.Y && Size.X >= Size.Z ? 0 : (Size.Y >= Size.Z ? 1 : 2);
	const int32 Thin = Size.X <= Size.Y && Size.X <= Size.Z ? 0 : (Size.Y <= Size.Z ? 1 : 2);
	FVector Local = FVector::ZeroVector; Local[Ax] = 1.f;
	FVector LocalThin = FVector::ZeroVector; LocalThin[Thin] = 1.f;
	FQuat Q;
	if (Mode == 1 && Thin != Ax)
	{
		// shield: plate faces forward (thinnest axis -> view X), long edge upright (longest axis -> Z)
		Q = FRotationMatrix::MakeFromXZ(LocalThin, Local).ToQuat().Inverse();
	}
	else if (Mode == 0 && Thin != Ax)
	{
		// held tool: long axis forward, flat side to the side (no rolled chainsaw / flamethrower)
		Q = FRotationMatrix::MakeFromXY(Local, LocalThin).ToQuat().Inverse();
	}
	else
	{
		Q = FQuat::FindBetweenNormals(Local, Mode == 1 ? FVector::UpVector : FVector::ForwardVector);
		if (Mode == 2) Q = FQuat::FindBetweenNormals(Local, FVector::RightVector);
	}
	const float S = SizeCm / FMath::Max(1.f, Size.GetMax());
	HeldGearKey = Prop;
	HeldGearMode = Mode;
	// Camera-relative seat (the bone-attached seat from A10.4 used camera-space orientation in bone space and
	// came out twisted). Re-enable per gear only after it is checked in PIE: cb.gear.Bone 1.
	static TAutoConsoleVariable<int32> CVarGearBone(TEXT("cb.gear.Bone"), 0, TEXT("1 = seat held ability gear on the FP hand bone (experimental)"));
	HeldGearBone = (CVarGearBone.GetValueOnGameThread() != 0 && Mode != 2) ? (Mode == 0 ? FName(TEXT("rightHand")) : FName(TEXT("leftLowerArm"))) : NAME_None;
	{
		// shield rides low on the left forearm: its inner edge just reaches the screen centre, top below the eye line
		const FVector Hold = Mode == 0 ? FVector(40.f, 9.f, -21.f) : (Mode == 1 ? FVector(62.f, -42.f, -38.f) : FVector(10.f, 0.f, -2.f));
		HeldGearRest = FTransform(Q, Hold - Q.RotateVector(B.GetCenter() * S), FVector(S));
	}
	HeldGearStart = GetWorld()->GetTimeSeconds();
	HeldGearEnd = HeldGearStart + Duration;
	HeldGearNextLoop = HeldGearStart + 0.15f;
	HeldGear->SetVisibility(true, true);
	// A11.5 start cues
	if (HeldGearKey.Contains(TEXT("chainsaw"))) UCBAudio::Play2D(this, TEXT("weapons/melee"), 0.95f, 0.62f);
	else if (HeldGearKey.Contains(TEXT("flamethrower"))) UCBAudio::Play2D(this, TEXT("support/explosion"), 0.45f, 1.4f);
	else if (HeldGearKey.Contains(TEXT("taser"))) UCBAudio::Play2D(this, TEXT("weapons/empty"), 0.85f, 1.55f);
	else UCBAudio::Play2D(this, TEXT("weapons/switch"), 0.6f, Mode == 0 ? 0.7f : 0.9f);
}

void ACBCharacter::UpdateHeldGear(float Now)
{
	if (!HeldGear || !HeldGear->IsVisible()) return;
	const bool bOver = Now >= HeldGearEnd || bDead;
	// held tools replace the gun in view while they are up
	const bool bHideGun = HeldGearMode == 0 && !bOver;
	if (WeaponMesh) WeaponMesh->SetHiddenInGame(bHideGun);
	if (MagMesh) MagMesh->SetHiddenInGame(bHideGun);
	if (bOver)
	{
		HeldGear->SetVisibility(false, true);
		HeldGearBone = NAME_None;
		HeldGearNextLoop = -1.f;
		return;
	}
	// A11.5 loop beds while the gear is up (existing banks, pitched)
	if (Now >= HeldGearNextLoop && HeldGearNextLoop > 0.f)
	{
		if (HeldGearKey.Contains(TEXT("chainsaw")))
		{
			UCBAudio::Play2D(this, TEXT("weapons/melee"), 0.55f, FMath::FRandRange(0.55f, 0.68f));
			HeldGearNextLoop = Now + 0.28f;
		}
		else if (HeldGearKey.Contains(TEXT("flamethrower")))
		{
			UCBAudio::Play2D(this, TEXT("support/explosion"), 0.22f, FMath::FRandRange(1.35f, 1.55f));
			HeldGearNextLoop = Now + 0.22f;
		}
		else if (HeldGearKey.Contains(TEXT("taser")))
		{
			UCBAudio::Play2D(this, TEXT("weapons/empty"), 0.4f, FMath::FRandRange(1.4f, 1.7f));
			HeldGearNextLoop = Now + 0.18f;
		}
		else HeldGearNextLoop = Now + 99.f;
	}
	// raise in, lower out, a little sway / engine shake
	const float In = FMath::Clamp((Now - HeldGearStart) / 0.25f, 0.f, 1.f);
	const float Out = FMath::Clamp((HeldGearEnd - Now) / 0.25f, 0.f, 1.f);
	const float A = FMath::Min(In, Out);
	FTransform T = HeldGearRest;
	FVector Off = FVector(0.f, 0.f, -12.f) * (1.f - A);
	if (HeldGearMode == 2) Off = FVector(20.f, 0.f, -35.f) * (1.f - A);
	Off += FVector(0.f, FMath::Sin(Now * 1.3f) * 0.4f, FMath::Cos(Now * 1.7f) * 0.3f);
	T.AddToTranslation(Off);

	if (HeldGearBone != NAME_None && FPArms && FPArms->IsVisible() && FPArms->GetBoneIndex(HeldGearBone) != INDEX_NONE)
	{
		FPArms->RefreshBoneTransforms();
		FTransform Hand = FPArms->GetSocketTransform(HeldGearBone, RTS_World);
		Hand.SetScale3D(FVector::OneVector); // FP arms are scaled to the camera; the gear keeps its own size
		HeldGear->SetWorldTransform(T * Hand);
	}
	else
	{
		HeldGear->SetRelativeTransform(T);
	}
}

// ------------------------------------------------------------------ map interactables (hold F)

void ACBCharacter::GiveWeapon(int32 SlotIdx, const FCBWeaponStats& W)
{
	if (!Weapons.IsValidIndex(SlotIdx)) return;
	Weapons[SlotIdx] = W;
	if (Ammo.IsValidIndex(SlotIdx)) Ammo[SlotIdx] = W.MagSize;
	if (Reserve.IsValidIndex(SlotIdx)) Reserve[SlotIdx] = W.ReserveAmmo;
	bReloading = false;
	EquipSlot(SlotIdx);
}

FString ACBCharacter::GetInteractPrompt() const
{
	if (FocusDoor.IsValid()) return FocusDoor->GetPrompt();
	return FocusInteract.IsValid() ? FocusInteract->GetPrompt() : FString();
}

void ACBCharacter::UpdateInteract(float Dt)
{
	ACBInteractable* BestPickup = nullptr;
	ACBDoor* BestDoor = nullptr;
	float BestPickupScore = -1.f;
	float BestDoorScore = -1.f;
	if (!bDead && !bLobbyDormant && GetWorld())
	{
		const FVector Eye = Camera->GetComponentLocation();
		const FVector Fwd = Camera->GetForwardVector();
		auto ScoreActor = [&](const FVector& Loc, float MaxD) -> float
		{
			const FVector To = Loc - Eye;
			const float D = To.Size();
			if (D > MaxD) return -1.f;
			const float Facing = FVector::DotProduct(To.GetSafeNormal(), Fwd);
			if (Facing < 0.35f) return -1.f;
			return Facing * 2.f - D / MaxD;
		};
		for (TActorIterator<ACBInteractable> It(GetWorld()); It; ++It)
		{
			const float Score = ScoreActor(It->GetActorLocation() + FVector(0.f, 0.f, 50.f), 260.f);
			if (Score > BestPickupScore) { BestPickup = *It; BestPickupScore = Score; }
		}
		for (TActorIterator<ACBDoor> It(GetWorld()); It; ++It)
		{
			if (It->IsBroken()) continue;
			const FVector DoorMid = It->GetActorLocation() + It->GetActorRightVector() * 65.f + FVector(0.f, 0.f, 100.f);
			const float Score = ScoreActor(DoorMid, 220.f);
			if (Score > BestDoorScore) { BestDoor = *It; BestDoorScore = Score; }
		}
	}
	const bool bPreferDoor = BestDoor && BestDoorScore >= BestPickupScore;
	if (bPreferDoor)
	{
		if (BestDoor != FocusDoor.Get()) InteractHold = 0.f;
		FocusDoor = BestDoor;
		FocusInteract = nullptr;
		if (bInteractHeld && BestDoor->CanUse(this) && !bReloading)
		{
			InteractHold += Dt / FMath::Max(0.15f, BestDoor->GetHoldTime());
			if (InteractHold >= 1.f)
			{
				BestDoor->Use(this);
				InteractHold = 0.f;
				bInteractHeld = false;
			}
		}
		else if (!bInteractHeld) InteractHold = 0.f;
	}
	else
	{
		if (BestPickup != FocusInteract.Get()) InteractHold = 0.f;
		FocusInteract = BestPickup;
		FocusDoor = nullptr;
		if (BestPickup && bInteractHeld && BestPickup->CanUse(this) && !bReloading)
		{
			InteractHold += Dt / FMath::Max(0.2f, BestPickup->GetHoldTime());
			if (InteractHold >= 1.f)
			{
				BestPickup->Use(this);
				InteractHold = 0.f;
				bInteractHeld = false;
			}
		}
		else if (!bInteractHeld) InteractHold = 0.f;
	}
}

// ------------------------------------------------------------------ authored FP kit (arms + rifle + anims)

static TAutoConsoleVariable<int32> CVarKitOn(TEXT("cb.kit.On"), 1, TEXT("use the authored first-person rifle kit when available"));
static TAutoConsoleVariable<FString> CVarKitLoc(TEXT("cb.kit.Loc"), TEXT(""), TEXT("kit offset from the camera (x fwd, y right, z up)"));
static TAutoConsoleVariable<FString> CVarKitRot(TEXT("cb.kit.Rot"), TEXT(""), TEXT("kit rotation pitch,yaw,roll"));
static TAutoConsoleVariable<FString> CVarKitAds(TEXT("cb.kit.Ads"), TEXT(""), TEXT("kit ADS offset (added at full aim)"));
static TAutoConsoleVariable<float> CVarViewLight(TEXT("cb.view.Light"), 0.35f, TEXT("viewmodel fill light, candelas"));
static TAutoConsoleVariable<float> CVarKitM4Sight(TEXT("cb.kit.M4Sight"), 13.0f, TEXT("M4 sight height over the grip-top"));
static TAutoConsoleVariable<float> CVarKitBorePitch(TEXT("cb.kit.BorePitch"), 5.f, TEXT("kit gun bore pitch vs the M4 bone frame"));
static TAutoConsoleVariable<float> CVarKitBoreYaw(TEXT("cb.kit.BoreYaw"), 0.f, TEXT("kit gun bore yaw vs the M4 bone frame"));
static TAutoConsoleVariable<float> CVarKitScale(TEXT("cb.kit.Scale"), 0.f, TEXT("kit scale (0 = default)"));

static FVector KitVec(const TAutoConsoleVariable<FString>& V, const FVector& D)
{
	TArray<FString> P;
	V.GetValueOnGameThread().ParseIntoArray(P, TEXT(","), true);
	return P.Num() == 3 ? FVector(FCString::Atof(*P[0]), FCString::Atof(*P[1]), FCString::Atof(*P[2])) : D;
}

static TAutoConsoleVariable<FString> CVarKitHold(TEXT("cb.kit.Hold"), TEXT(""), TEXT("where the kit's left palm sits under its own M4, gun frame cm"));
static TAutoConsoleVariable<int32> CVarKitFit(TEXT("cb.kit.Fit"), 1, TEXT("1 = grip and handguard of every gun are brought into the kit's hands (A32)"));

/** A32: a measured point (cm along, cm up) of the gun in the gun-root frame */
static FVector CBKitPoint(const UStaticMeshComponent* Mesh, const FVector2D& P, const TCHAR* File)
{
	const FVector Size = Mesh->GetStaticMesh() ? Mesh->GetStaticMesh()->GetBoundingBox().GetSize() : FVector::ZeroVector;
	FVector R = Mesh->GetRelativeTransform().TransformPosition(Size.X >= Size.Y ? FVector(P.X, 0.0, P.Y) : FVector(0.0, P.X, P.Y));
	R.Y += CBWeaponModels::CentreLineFor(File) * Mesh->GetRelativeScale3D().X;
	return R;
}

void ACBCharacter::RefreshKit()
{
	bKitActive = false;
	if (!FPKit) return;
	bool bRifle = !Weapon.bMelee && Weapon.Archetype != ECBWeaponArchetype::Pistol && Weapon.Archetype != ECBWeaponArchetype::Melee;
	// A23.6: machine pistols are far shorter than the kit's M4 - the kit's support hand reaches for an M4 handguard in
	// thin air and the gun sits back behind the hands. They take the IK arms (grip-row) path like pistols instead.
	if (const FCBGunModel* KM = CBWeaponModels::Find(Weapon.Variant, Weapon.bMelee, static_cast<int32>(Weapon.Archetype)))
	{
		static const TCHAR* Compact[] = { TEXT("sfw_mac10"), TEXT("sfw_skorpion") };
		for (const TCHAR* C : Compact) if (FCString::Stricmp(KM->File, C) == 0) bRifle = false;
	}
	// The kit's own M4 is shown only for the M4-family rifles; every other long gun (AK Ravager, Kara Tufek, LMG,
	// shotguns, snipers...) keeps the kit's arms/animations but holds ITS OWN model, so the pick matches the hands.
	// (bullpups stay on the M4 until a real bullpup model exists)
	static const TCHAR* M4Family[] = { TEXT("rifle") }; // every other rifle holds its own real model (A21.6)
	bool bIsM4 = false;
	for (const TCHAR* V : M4Family) bIsM4 |= Weapon.Variant.Equals(V, ESearchCase::IgnoreCase);
	bKitOwnGun = bRifle && !bIsM4;
	static TWeakObjectPtr<USkeletalMesh> KitMesh;
	if (!KitMesh.IsValid()) KitMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/CB/FPKit/M4/M4.M4"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!bRifle || !KitMesh.IsValid() || CVarKitOn.GetValueOnGameThread() == 0 || !bKitBody)
	{
		FPKit->SetVisibility(false);
		return;
	}
	if (FPKit->GetSkeletalMeshAsset() != KitMesh.Get())
	{
		FPKit->SetSkeletalMeshAsset(KitMesh.Get());
		// textured kit materials (the FBX import left plain white instances on the slots)
		const TArray<FName> Slots = FPKit->GetMaterialSlotNames();
		for (int32 i = 0; i < Slots.Num(); ++i)
		{
			const FString N = Slots[i].ToString();
			const TCHAR* Key = N.Contains(TEXT("Glove")) ? TEXT("Glove") : N.Contains(TEXT("Hand")) ? TEXT("Hand") : N.Contains(TEXT("Bullet")) ? TEXT("Bullet5_56x45mm") : TEXT("M4");
			if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/CB/FPKit/M4/MI_FP_%s.MI_FP_%s"), Key, Key), nullptr, LOAD_NoWarn | LOAD_Quiet))
				FPKit->SetMaterial(i, M);
		}
	}
	FPKit->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	FPKit->SetVisibility(!bLobbyDormant);
	// show / hide the kit's own M4 (and its rounds) by material slot
	{
		const TArray<FName> Slots = FPKit->GetMaterialSlotNames();
		for (int32 i = 0; i < Slots.Num(); ++i)
		{
			const FString N = Slots[i].ToString();
			if (N.Contains(TEXT("M4")) || N.Contains(TEXT("Bullet"))) FPKit->ShowMaterialSection(i, 0, !bKitOwnGun, 0);
		}
	}
	// our gun's grip-top (WeaponRoot origin) placed where the M4's grip is, barrel along the kit's forward (+Y)
	{
		const FReferenceSkeleton& KRef = KitMesh->GetRefSkeleton();
		const int32 MainJ = KRef.FindBoneIndex(TEXT("Main_j"));
		if (MainJ != INDEX_NONE)
		{
			const FTransform MainCS = FAnimationRuntime::GetComponentSpaceTransformRefPose(KRef, MainJ);
			const FTransform GripCS(FRotationMatrix::MakeFromXZ(FVector(0.f, 1.f, 0.f), FVector::UpVector).ToQuat(), FVector(-5.7f, 9.5f, 140.5f));
			KitGunOffset = GripCS.GetRelativeTransform(MainCS);
		}
	}
	bKitActive = true;
	bKitIdle = false;
	KitPlay(TEXT("M4Draw"), 1.3f, false);
}

void ACBCharacter::KitPlay(const TCHAR* Anim, float Rate, bool bLoop)
{
	if (!FPKit) return;
	UAnimSequence* A = LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/CB/FPKit/M4/%s.%s"), Anim, Anim), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!A) return;
	// negative rate = "fit this duration"
	const float R = Rate < 0.f ? A->GetPlayLength() / FMath::Max(0.2f, -Rate) : Rate;
	FPKit->PlayAnimation(A, bLoop);
	FPKit->SetPlayRate(R);
	bKitIdle = bLoop;
	KitAnimUntil = bLoop ? 0.f : GetWorld()->GetTimeSeconds() + A->GetPlayLength() / FMath::Max(0.05f, R) - 0.02f;
}

void ACBCharacter::UpdateKit(float Dt)
{
	if (!FPKit) return;
	if (bKitActive && (CVarKitOn.GetValueOnGameThread() == 0)) { RefreshKit(); }
	if (!bKitActive) { if (ViewLight) ViewLight->SetIntensity(CVarViewLight.GetValueOnGameThread() * CBData::LightGain(GetWorld())); if (FPKit->IsVisible()) FPKit->SetVisibility(false); return; }
	const bool bShow = !bDead && !bLobbyDormant && SwitchAlpha < 0.6f;
	if (FPKit->IsVisible() != bShow) FPKit->SetVisibility(bShow);
	if (WeaponMesh && WeaponMesh->IsVisible() != (bKitOwnGun && bShow)) WeaponMesh->SetVisibility(bKitOwnGun && bShow);
	if (MagMesh && MagMesh->IsVisible() != (bHasMagPart && WeaponMesh && WeaponMesh->IsVisible())) MagMesh->SetVisibility(bHasMagPart && WeaponMesh && WeaponMesh->IsVisible());
	// Minigun barrel visibility when using kit with own gun model
	if (Weapon.bMinigunSpinUp && BarrelMesh)
	{
		const bool bBarrelVis = bKitOwnGun && bShow && BarrelMesh->GetStaticMesh() != nullptr;
		if (BarrelMesh->IsVisible() != bBarrelVis) BarrelMesh->SetVisibility(bBarrelVis);
	}
	if (FPArms && FPArms->IsVisible()) FPArms->SetVisibility(false);
	if (FPProp && FPProp->IsVisible()) FPProp->SetVisibility(false);

	if (ViewLight) ViewLight->SetIntensity(CVarViewLight.GetValueOnGameThread() * CBData::LightGain(GetWorld()));
	const float Now = GetWorld()->GetTimeSeconds();
	if (!bKitIdle && Now >= KitAnimUntil && !bReloading) KitPlay(TEXT("M4Idle"), 1.f, true);

	const float S = CVarKitScale.GetValueOnGameThread() > 0.f ? CVarKitScale.GetValueOnGameThread() : 1.f;
	const FVector Base = KitVec(CVarKitLoc, FVector(2.f, 7.f, -161.f));
	const FVector Rv = KitVec(CVarKitRot, FVector(0.f, -90.f, 0.f));
	FRotator R(Rv.X, Rv.Y, Rv.Z);
	const float Proc = 0.8f * (1.f - ReloadAlpha);
	// ADS sway is kept small; the sight line itself is solved below
	FVector L = Base + KitVec(CVarKitAds, FVector(0.f, -10.6f, 5.6f)) * AimAlpha + ViewDeltaLoc * Proc * (1.f - AimAlpha * 0.6f);
	R += ViewDeltaRot * Proc * (1.f - AimAlpha * 0.6f);
	FPKit->SetRelativeLocationAndRotation(L, R);
	FPKit->SetRelativeScale3D(FVector(S));

	// A32: this gun's own grip goes where the M4's grip was (many models have their origin elsewhere)
	const FCBGunModel* FitModel = bKitOwnGun && CVarKitFit.GetValueOnGameThread() != 0 && WeaponMesh ? CBWeaponModels::Find(Weapon.Variant, Weapon.bMelee, static_cast<int32>(Weapon.Archetype)) : nullptr;
	const FCBGunPoints* Fit = FitModel ? CBGunHold::Points(FitModel->File) : nullptr;
	FVector KitShift = FVector::ZeroVector;
	if (Fit)
	{
		static const FVector2D M4Grip(-1.0, -5.0);
		KitShift = CBKitPoint(WeaponMesh, M4Grip, FitModel->File) - CBKitPoint(WeaponMesh, Fit->Grip, FitModel->File);
		KitShift.X = FMath::Clamp(KitShift.X, -12.0, 12.0);
		KitShift.Y = 0.0;
		KitShift.Z = FMath::Clamp(KitShift.Z, -5.0, 5.0) * (1.f - AimAlpha); // aiming lifts the arms by the same amount: the open end of the sleeve came into view
	}
	auto GunFrame = [this, KitShift]() -> FTransform
	{
		FPKit->RefreshBoneTransforms();
		const FTransform Bore(FRotator(CVarKitBorePitch.GetValueOnGameThread(), CVarKitBoreYaw.GetValueOnGameThread(), 0.f));
		FTransform G = Bore * KitGunOffset * FPKit->GetSocketTransform(TEXT("Main_j"), RTS_World);
		G.SetScale3D(FVector::OneVector);
		G.AddToTranslation(G.TransformVectorNoScale(KitShift));
		return G;
	};
	if (FPKit->GetBoneIndex(TEXT("Main_j")) == INDEX_NONE) return;
	// Sight line: put the gun's sight point exactly on the camera axis while aiming, whatever the gun
	// (M4 or our own model on the kit) and whatever the camera roll (leaning). Bullets leave along that axis.
	if (AimAlpha > 0.01f && Camera)
	{
		const float H = bKitOwnGun && AdsSightHeight > 1.f ? AdsSightHeight : CVarKitM4Sight.GetValueOnGameThread();
		const FTransform CamT = Camera->GetComponentTransform();
		// 1) bore parallel to the camera axis (the clip's idle tilts the rifle a few degrees)
		const FVector F = CamT.InverseTransformVectorNoScale(GunFrame().GetUnitAxis(EAxis::X));
		if (F.X > 0.5f)
		{
			const FQuat Fix = FQuat::FindBetweenNormals(F.GetSafeNormal(), FVector::ForwardVector);
			const FQuat Part = FQuat::Slerp(FQuat::Identity, Fix, AimAlpha);
			FPKit->SetRelativeRotation(Part * FPKit->GetRelativeRotation().Quaternion());
		}
		// 2) sight point far enough in front of the lens
		{
			const FVector Sight = (bKitOwnGun && !GAdsSightLocal.FindOrAdd(this).IsNearlyZero()) ? GAdsSightLocal.FindOrAdd(this) : FVector(8.f, 0.f, H);
			L.X += CBAdsPush(this, CamT.InverseTransformPosition(GunFrame().TransformPosition(Sight)).X, AimAlpha, GetWorld()->GetDeltaSeconds());
			FPKit->SetRelativeLocation(L);
		}
		// 3) sight point onto the axis
		for (int32 Pass = 0; Pass < 2; ++Pass)
		{
			const FVector CS = CamT.InverseTransformPosition(GunFrame().TransformPosition((bKitOwnGun && !GAdsSightLocal.FindOrAdd(this).IsNearlyZero()) ? GAdsSightLocal.FindOrAdd(this) : FVector(8.f, 0.f, H)));
			L += FVector(0.f, -CS.Y, -(CS.Z + CBAdsDrop(this))) * AimAlpha;
			FPKit->SetRelativeLocation(L);
		}
	}
	if (bKitOwnGun && WeaponRoot) WeaponRoot->SetWorldTransform(GunFrame());
	// A32: the left palm goes under this gun's handguard (or onto its front grip); reload and other clips keep their own hand
	{
		static TMap<TWeakObjectPtr<ACBCharacter>, float> HoldWeights;
		float& HoldW = HoldWeights.FindOrAdd(this);
		HoldW = FMath::FInterpTo(HoldW, Fit && !bReloading && ReloadAlpha < 0.05f && HandAct == ECBHandAct::None ? 1.f : 0.f, Dt, 9.f);
		FVector Nudge = FVector::ZeroVector;
		const int32 HandB = FPKit->GetBoneIndex(TEXT("LeftHand"));
		if (Fit && HandB != INDEX_NONE)
		{
			FTransform Frame = GunFrame();
			const FVector PalmRef = KitVec(CVarKitHold, FVector(24.f, 0.f, 1.f));
			const FVector HoldAt = CBKitPoint(WeaponMesh, Fit->Hold, FitModel->File);
			const FVector Base0 = PalmRef - KitShift; // the M4 did not move with our gun
			FVector D = HoldAt - Base0;
			D.X = FMath::Clamp(D.X, -20.0, 8.0);
			D.Y = FMath::Clamp(D.Y, -4.0, 4.0);
			D.Z = FMath::Clamp(D.Z, -9.0, 9.0);
			Nudge = Frame.TransformVectorNoScale(D) * HoldW;
			if (CVarFPDebug.GetValueOnGameThread() != 0)
				UE_LOG(LogTemp, Log, TEXT("COOMBIE kit: %s shift %s hand(gun) %s hold %s nudge %s"), FitModel->File, *KitShift.ToCompactString(),
					*Frame.InverseTransformPosition(FPKit->GetBoneLocation(TEXT("LeftHand"))).ToCompactString(), *HoldAt.ToCompactString(), *D.ToCompactString());
		}
		CBSoldier::NudgeLeftHand(FPKit, Nudge);
	}
}
