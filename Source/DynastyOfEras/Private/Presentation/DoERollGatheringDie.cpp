#include "Presentation/DoERollGatheringDie.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

ADoERollGatheringDie::ADoERollGatheringDie()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(true);

	DieMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Assets/Dice/SM_Dice.SM_Dice")));
	// SM_Dice's faces, read off the mesh in PIE with each axis turned up in turn.
	FaceDirections = {
		FVector(0.0, -1.0, 0.0),
		FVector(-1.0, 0.0, 0.0),
		FVector(0.0, 0.0, 1.0),
		FVector(0.0, 0.0, -1.0),
		FVector(1.0, 0.0, 0.0),
		FVector(0.0, 1.0, 0.0),
	};
}

void ADoERollGatheringDie::BeginPlay()
{
	Super::BeginPlay();
	// A clone without the third-party folder has no SM_Dice: the die then draws nothing but still rolls.
	if (!Mesh->GetStaticMesh() && !DieMesh.IsNull())
	{
		Mesh->SetStaticMesh(DieMesh.LoadSynchronous());
	}
	if (const UStaticMesh* Shape = Mesh->GetStaticMesh())
	{
		// Scaled so its largest side is DieSize, and centered on the actor whatever the mesh's pivot.
		const FBox Bounds = Shape->GetBoundingBox();
		const double Largest = Bounds.GetSize().GetMax();
		const double Scale = Largest > UE_KINDA_SMALL_NUMBER ? DieSize / Largest : 1.0;
		Mesh->SetRelativeScale3D(FVector(Scale));
		Mesh->SetRelativeLocation(-Bounds.GetCenter() * Scale);
	}
}

void ADoERollGatheringDie::SetRollPath(const FVector& Start, const FVector& Landing)
{
	RollStart = Start;
	RollLanding = Landing;
	SetRollAlpha(0.f);
}

void ADoERollGatheringDie::SetValue(int32 Value)
{
	TargetValue = FMath::Clamp(Value, 1, 6);
	SetRollAlpha(RollAlpha);
}

FVector ADoERollGatheringDie::GetRestLocation() const
{
	return RollLanding + FVector(0.0, 0.0, DieSize * 0.5);
}

FQuat ADoERollGatheringDie::GetRestRotation() const
{
	// First the value's face up, then turned about the vertical to face along the roll.
	const FVector Face = FaceDirections.IsValidIndex(TargetValue - 1) ? FaceDirections[TargetValue - 1].GetSafeNormal() : FVector::UpVector;
	const FQuat FaceUp = FQuat::FindBetweenNormals(Face, FVector::UpVector);
	const FVector Heading = (RollLanding - RollStart).GetSafeNormal2D();
	const FQuat Turn(FVector::UpVector, Heading.IsNearlyZero() ? 0.0 : FMath::Atan2(Heading.Y, Heading.X));
	return Turn * FaceUp;
}

void ADoERollGatheringDie::SetRollAlpha(float Alpha)
{
	RollAlpha = FMath::Clamp(Alpha, 0.f, 1.f);
	const FVector Rest = GetRestLocation();
	const FVector From = RollStart + FVector(0.0, 0.0, DieSize * 0.5);

	// Eases out along the ground, bouncing lower each time, and stops dead on Landing.
	const float Travel = 1.f - FMath::Square(1.f - RollAlpha);
	FVector Location = FMath::Lerp(From, Rest, static_cast<double>(Travel));
	if (Bounces > 0)
	{
		const float Phase = RollAlpha * Bounces;
		const float Fade = 1.f - RollAlpha;
		Location.Z += BounceHeight * Fade * FMath::Abs(FMath::Sin(PI * Phase));
	}

	// Tumbles forward, about the horizontal axis across its path, unwinding to the rest rotation.
	const FVector Heading = (RollLanding - RollStart).GetSafeNormal2D();
	const FVector Across = Heading.IsNearlyZero() ? FVector::RightVector : FVector::CrossProduct(FVector::UpVector, Heading);
	const double Angle = -2.0 * PI * RollTurns * (1.0 - Travel);
	const FQuat Rotation = FQuat(Across, Angle) * GetRestRotation();
	SetActorLocationAndRotation(Location, Rotation);
}

int32 ADoERollGatheringDie::GetTopValue() const
{
	int32 Top = 0;
	double Highest = -2.0;
	for (int32 Index = 0; Index < FaceDirections.Num(); ++Index)
	{
		const double Up = GetActorQuat().RotateVector(FaceDirections[Index].GetSafeNormal()).Z;
		if (Up > Highest)
		{
			Highest = Up;
			Top = Index + 1;
		}
	}
	return Top;
}

void ADoERollGatheringDie::SetDissolve(float Amount)
{
	Dissolve = FMath::Clamp(Amount, 0.f, 1.f);
	if (DissolveParameter.IsNone())
	{
		return;
	}
	for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
	{
		// A slot with no material draws the engine default, which has no dissolve.
		if (UMaterialInstanceDynamic* Instance = Mesh->GetMaterial(Slot) ? Mesh->CreateAndSetMaterialInstanceDynamic(Slot) : nullptr)
		{
			Instance->SetScalarParameterValue(DissolveParameter, Dissolve);
		}
	}
}
