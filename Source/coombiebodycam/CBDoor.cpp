#include "CBDoor.h"

#include "CBAudio.h"
#include "CBCharacter.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/DamageType.h"
#include "Materials/MaterialInstanceDynamic.h"

ACBDoor::ACBDoor()
{
	PrimaryActorTick.bCanEverTick = true;
	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	RootComponent = Hinge;

	Leaf = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Leaf"));
	Leaf->SetupAttachment(Hinge);
	Leaf->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Leaf->SetCollisionObjectType(ECC_WorldDynamic);
	Leaf->SetCollisionResponseToAllChannels(ECR_Block);
	Leaf->SetCanEverAffectNavigation(true);
	Leaf->bNavigationRelevant = true;

	InteractBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractBox"));
	InteractBox->SetupAttachment(Hinge);
	InteractBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	InteractBox->SetGenerateOverlapEvents(false);
}

void ACBDoor::BeginPlay()
{
	Super::BeginPlay();
	if (Leaf && !Leaf->GetStaticMesh()) Configure(Width, Height, bLocked);
}

ACBDoor* ACBDoor::SpawnAt(UWorld* World, const FVector& HingeWorld, float FaceYawDeg, float WidthCm, float HeightCm, bool bStartLocked)
{
	if (!World) return nullptr;
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACBDoor* Door = World->SpawnActor<ACBDoor>(ACBDoor::StaticClass(), FTransform(FRotator(0.f, FaceYawDeg, 0.f), HingeWorld), P);
	if (Door) Door->Configure(WidthCm, HeightCm, bStartLocked);
	return Door;
}

void ACBDoor::Configure(float WidthCm, float HeightCm, bool bLockedIn)
{
	Width = FMath::Clamp(WidthCm, 80.f, 200.f);
	Height = FMath::Clamp(HeightCm, 160.f, 280.f);
	bLocked = bLockedIn;
	Health = MaxHealth = bLocked ? 180.f : 120.f;

	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (Cube && Leaf)
	{
		Leaf->SetStaticMesh(Cube);
		// hinge on -Y edge of leaf; leaf extends +Y into opening, thickness along local X (outward)
		const float Thick = 6.f;
		Leaf->SetRelativeLocation(FVector(0.f, Width * 0.5f, Height * 0.5f));
		Leaf->SetRelativeScale3D(FVector(Thick / 100.f, Width / 100.f, Height / 100.f));
		if (UMaterialInstanceDynamic* Mid = Leaf->CreateAndSetMaterialInstanceDynamic(0))
		{
			Mid->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.18f, 0.12f, 0.08f));
			Mid->SetScalarParameterValue(TEXT("Roughness"), 0.85f);
			Mid->SetScalarParameterValue(TEXT("Metallic"), 0.05f);
		}
	}
	if (InteractBox)
	{
		InteractBox->SetBoxExtent(FVector(40.f, Width * 0.55f, Height * 0.55f));
		InteractBox->SetRelativeLocation(FVector(0.f, Width * 0.5f, Height * 0.5f));
	}
	ApplyCollisionForState();
}

void ACBDoor::ApplyCollisionForState()
{
	if (!Leaf) return;
	const bool bBlock = BlocksPassage();
	Leaf->SetCollisionEnabled(bBlock ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	Leaf->SetCanEverAffectNavigation(bBlock);
	Leaf->bNavigationRelevant = bBlock;
	SetActorEnableCollision(true);
}

void ACBDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Want = bBroken ? 95.f : (bOpen ? 95.f : 0.f);
	TargetYaw = Want;
	CurrentYaw = FMath::FInterpTo(CurrentYaw, TargetYaw, DeltaSeconds, bBroken ? 6.f : 5.f);
	Hinge->SetRelativeRotation(FRotator(0.f, CurrentYaw, 0.f));
	if (SlamShake > 0.f)
	{
		SlamShake = FMath::Max(0.f, SlamShake - DeltaSeconds * 4.f);
		const float Wobble = FMath::Sin(GetWorld()->GetTimeSeconds() * 40.f) * SlamShake * 2.5f;
		Hinge->SetRelativeRotation(FRotator(0.f, CurrentYaw + Wobble, 0.f));
	}
}

bool ACBDoor::CanUse(const ACBCharacter* By) const
{
	return By && !bBroken;
}

FString ACBDoor::GetPrompt() const
{
	if (bBroken) return FString();
	if (bLocked && !bOpen) return TEXT("[F] Kilitli kapıyı zorla");
	return bOpen ? TEXT("[F] Kapıyı kapat") : TEXT("[F] Kapıyı aç");
}

void ACBDoor::PlayDoorSound(bool bOpening)
{
	UCBAudio::Play(this, bOpening ? TEXT("weapons/switch") : TEXT("weapons/rifle_bolt"), GetActorLocation(), 0.55f, bOpening ? 0.7f : 0.55f);
}

void ACBDoor::Use(ACBCharacter* By)
{
	if (!CanUse(By)) return;
	if (bLocked && !bOpen)
	{
		// locked: short struggle then open (still breakable by zombies via HP)
		Health = FMath::Max(10.f, Health - 25.f);
		SlamShake = 1.f;
		UCBAudio::Play(this, TEXT("weapons/empty"), GetActorLocation(), 0.7f, 0.6f);
		if (Health > 40.f) return;
		bLocked = false;
	}
	bOpen = !bOpen;
	ApplyCollisionForState();
	PlayDoorSound(bOpen);
}

float ACBDoor::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (bBroken) return 0.f;
	const float Raw = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	Health -= Raw;
	SlamShake = 1.f;
	UCBAudio::Play(this, TEXT("weapons/empty"), GetActorLocation(), 0.65f, 0.5f);
	if (Health <= 0.f)
	{
		bBroken = true;
		bOpen = true;
		bLocked = false;
		ApplyCollisionForState();
		UCBAudio::Play(this, TEXT("weapons/reload"), GetActorLocation(), 0.8f, 0.45f);
	}
	return Raw;
}
