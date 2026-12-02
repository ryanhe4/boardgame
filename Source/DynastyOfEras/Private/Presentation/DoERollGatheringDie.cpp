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

void ADoERollGatheringDie::SetRollPath(const FVector& Start, const FVector& Landing, double TipSide)
{
	RollStart = Start;
	RollLanding = Landing;
	RollTipSide = TipSide < 0.0 ? -1.0 : 1.0;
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
	// Turning about Up x D by a positive angle tips the die's top towards D: about Right, it tumbles forward.
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Heading);
	const FVector Fall = Right * RollTipSide;
	const FVector Sideways = FVector::CrossProduct(FVector::UpVector, Fall);
	const FQuat Rest = GetRestRotation();
	// The bottom edge the die balances on before it tips over onto its face: the edge of where it rests away from Fall.
	const FVector Pivot = RollLanding - Fall * Half;

	const double Balance = FMath::Clamp(EdgeBalanceShare, 0.f, 1.f);
	const double Tip = FMath::Clamp(TipShare, 0.f, 1.0 - Balance);
	const double TumbleEnd = 1.0 - Balance - Tip;
	const double BalanceEnd = TumbleEnd + Balance;
	const double EdgeDegrees = -45.0;

	if (RollAlpha < TumbleEnd)
	{
		// Fast at first, then slower and slower, tumbling forward; over its last stretch it veers up onto a side edge.
		const double Tumble = RollAlpha / TumbleEnd;
		const double Eased = 1.0 - FMath::Square(1.0 - Tumble);
		constexpr double VeerStart = 0.55;
		const double Veer = FMath::SmoothStep(VeerStart, 1.0, Tumble);
		const FQuat Rotation = FQuat(Right, FMath::DegreesToRadians(-360.0 * RollTurns * (1.0 - Eased)))
			* FQuat(Sideways, FMath::DegreesToRadians(EdgeDegrees * Veer)) * Rest;
		// Its center rides as high as its lowest corner needs to stay on the table, plus the bounce.
		const double Lift = Half * (FMath::Abs(Rotation.GetAxisX().Z) + FMath::Abs(Rotation.GetAxisY().Z) + FMath::Abs(Rotation.GetAxisZ().Z));
		FVector Location = FMath::Lerp(RollStart, Pivot, Eased);
		Location.Z = RollLanding.Z + Lift + GetBounceHeight(Tumble);
		SetActorLocationAndRotation(Location, Rotation);
		return;
	}

	double Degrees = 0.0;
	if (RollAlpha < BalanceEnd)
	{
		// Rocks on its edge, a little further over first, and ends leaning over, about to fall.
		const double Rock = Balance > 0.0 ? (RollAlpha - TumbleEnd) / Balance : 1.0;
		Degrees = EdgeDegrees + WobbleDegrees * FMath::Sin(2.0 * PI * (Wobbles + 0.25) * Rock);
	}
	else
	{
		// Falls over faster and faster onto its face, then rocks back up a little and settles.
		const double Falling = Tip > 0.0 ? (RollAlpha - BalanceEnd) / Tip : 1.0;
		constexpr double Lands = 0.75;
		Degrees = Falling < Lands ? (EdgeDegrees + WobbleDegrees) * (1.0 - FMath::Square(Falling / Lands))
			: -SettleDegrees * FMath::Sin(PI * (Falling - Lands) / (1.0 - Lands));
	}
	// Turned about the edge it stands on, which stays put on the table.
	const FQuat Turn(Sideways, FMath::DegreesToRadians(Degrees));
	const FVector Location = Pivot + Turn.RotateVector((Fall + FVector::UpVector) * Half);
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
