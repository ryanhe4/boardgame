#include "Presentation/DoERollGatheringDie.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Presentation/DoEBoardLooks.h"

ADoERollGatheringDie::ADoERollGatheringDie()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(true);

	// A plain die, 1 up and opposite faces adding up to 7. A Blueprint child names its own mesh's faces (ADR-0002).
	FaceDirections = {
		FVector::ZAxisVector,
		FVector::XAxisVector,
		FVector::YAxisVector,
		-FVector::YAxisVector,
		-FVector::XAxisVector,
		-FVector::ZAxisVector,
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

FVector ADoERollGatheringDie::GetHeading() const
{
	const FVector Heading = (RollLanding - RollStart).GetSafeNormal2D();
	return Heading.IsNearlyZero() ? FVector::ForwardVector : Heading;
}

FQuat ADoERollGatheringDie::GetRestRotation() const
{
	// First the value's face up, then turned about the vertical to face along the roll.
	const FVector Face = FaceDirections.IsValidIndex(TargetValue - 1) ? FaceDirections[TargetValue - 1].GetSafeNormal() : FVector::UpVector;
	const FQuat FaceUp = FQuat::FindBetweenNormals(Face, FVector::UpVector);
	const FVector Heading = GetHeading();
	return FQuat(FVector::UpVector, FMath::Atan2(Heading.Y, Heading.X)) * FaceUp;
}

double ADoERollGatheringDie::GetBounceHeight(float Tumble) const
{
	if (Bounces <= 0 || BouncingShare <= 0.f || Tumble >= BouncingShare)
	{
		return 0.0;
	}
	// Each bounce lower than the last, and shorter: a bounce's time goes with the square root of its height, as in a fall.
	double TotalTime = 0.0;
	for (int32 Bounce = 0; Bounce < Bounces; ++Bounce)
	{
		TotalTime += FMath::Sqrt(FMath::Pow(static_cast<double>(BounceFalloff), Bounce));
	}
	double Time = Tumble / BouncingShare * TotalTime;
	for (int32 Bounce = 0; Bounce < Bounces; ++Bounce)
	{
		const double Height = FMath::Pow(static_cast<double>(BounceFalloff), Bounce);
		const double Length = FMath::Sqrt(Height);
		if (Time < Length)
		{
			const double X = Time / Length;
			return BounceHeight * Height * 4.0 * X * (1.0 - X);
		}
		Time -= Length;
	}
	return 0.0;
}

void ADoERollGatheringDie::SetRollAlpha(float Alpha)
{
	RollAlpha = FMath::Clamp(Alpha, 0.f, 1.f);
	const double Half = DieSize * 0.5;
	const FVector Heading = GetHeading();
	// Turning about Up x Heading by a positive angle tips the die's top towards Heading: it tumbles forward.
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Heading);
	const FQuat Rest = GetRestRotation();
	// The last edge the die turns over: the back bottom edge of where it rests.
	const FVector Pivot = RollLanding - Heading * Half;

	constexpr double EdgeDegrees = 45.0;
	const double TotalDegrees = FMath::Max(360.0 * RollTurns, 2.0 * EdgeDegrees);
	const double Tip = FMath::Clamp(TipShare, 0.f, 1.f);
	const double TumbleEnd = 1.0 - Tip;
	const double EdgeSpeed = FMath::Clamp(EdgeSpeedShare, 0.f, 1.f);

	if (RollAlpha < TumbleEnd)
	{
		// Fast at first, then slower and slower, until it stands on its last edge, still turning a little.
		const double Tumble = RollAlpha / TumbleEnd;
		const double Eased = (1.0 - EdgeSpeed) * (1.0 - FMath::Square(1.0 - Tumble)) + EdgeSpeed * Tumble;
		const double Behind = EdgeDegrees + (TotalDegrees - EdgeDegrees) * (1.0 - Eased);
		const FQuat Rotation = FQuat(Right, FMath::DegreesToRadians(-Behind)) * Rest;
		// Its center rides as high as its lowest corner needs to stay on the table, plus the bounce.
		const double Lift = Half * (FMath::Abs(Rotation.GetAxisX().Z) + FMath::Abs(Rotation.GetAxisY().Z) + FMath::Abs(Rotation.GetAxisZ().Z));
		FVector Location = FMath::Lerp(RollStart, Pivot, Eased);
		Location.Z = RollLanding.Z + Lift + GetBounceHeight(Tumble);
		SetActorLocationAndRotation(Location, Rotation);
		return;
	}

	// Falls over the edge onto its face, from the speed it came up onto the edge with, faster and faster.
	const double Falling = Tip > 0.0 ? (RollAlpha - TumbleEnd) / Tip : 1.0;
	const double EdgeRate = TumbleEnd > 0.0 ? (TotalDegrees - EdgeDegrees) * EdgeSpeed / TumbleEnd : 0.0;
	const double Start = FMath::Clamp(EdgeRate * Tip / EdgeDegrees, 0.0, 1.0);
	const double Fallen = Start * Falling + (1.0 - Start) * FMath::Square(Falling);
	// Turned about the edge it stands on, which stays put on the table.
	const FQuat Turn(Right, FMath::DegreesToRadians(-EdgeDegrees * (1.0 - Fallen)));
	const FVector Location = Pivot + Turn.RotateVector((Heading + FVector::UpVector) * Half);
	SetActorLocationAndRotation(Location, Turn * Rest);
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
	DoE::Presentation::SetScalarOnEveryMaterial(*Mesh, DissolveParameter, Dissolve);
}
