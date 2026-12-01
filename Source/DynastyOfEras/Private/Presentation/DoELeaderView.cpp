#include "Presentation/DoELeaderView.h"

#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/DoELeaderDefinition.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Game/DoEGameState.h"
#include "Game/DoEPlayerState.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Presentation/DoETerritoryBoard.h"
#include "Rules/DoEHex.h"

namespace
{
	/** The hex (X = Q, Y = R) holding fractional axial coordinates (Q, R). */
	FIntPoint RoundToHex(double Q, double R)
	{
		const double S = -Q - R;
		double RoundQ = FMath::RoundToDouble(Q);
		double RoundR = FMath::RoundToDouble(R);
		const double RoundS = FMath::RoundToDouble(S);
		const double DiffQ = FMath::Abs(RoundQ - Q);
		const double DiffR = FMath::Abs(RoundR - R);
		const double DiffS = FMath::Abs(RoundS - S);
		if (DiffQ > DiffR && DiffQ > DiffS)
		{
			RoundQ = -RoundR - RoundS;
		}
		else if (DiffR > DiffS)
		{
			RoundR = -RoundQ - RoundS;
		}
		return FIntPoint(FMath::RoundToInt(RoundQ), FMath::RoundToInt(RoundR));
	}

	/** The hex whose center is nearest to Location, in a board's space (pointy-top, as DoE::Presentation::HexToLocal). */
	FIntPoint LocalToHex(const FVector& Location, float HexSize)
	{
		const double R = Location.X / (1.5 * HexSize);
		return RoundToHex(Location.Y / (FMath::Sqrt(3.0) * HexSize) - R / 2.0, R);
	}

	/** The hexes on the straight (cube) line from From to To, From left out and To last. */
	TArray<FIntPoint> HexLine(const FIntPoint& From, const FIntPoint& To)
	{
		const int32 Steps = DoE::Rules::FHex::Distance(DoE::Rules::FHex(From.X, From.Y), DoE::Rules::FHex(To.X, To.Y));
		TArray<FIntPoint> Line;
		for (int32 Step = 1; Step <= Steps; ++Step)
		{
			const double Alpha = static_cast<double>(Step) / Steps;
			// Nudged off the hex edges, so a line along an edge always picks the same side.
			Line.Add(RoundToHex(FMath::Lerp<double>(From.X, To.X, Alpha) + 1e-6, FMath::Lerp<double>(From.Y, To.Y, Alpha) + 2e-6));
		}
		return Line;
	}
}

ADoELeaderView::ADoELeaderView()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bReplicates = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	// Character meshes face +Y; turned so the Leader faces the actor's forward (+X). Blueprint children can change it.
	Mesh->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Weapon = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Weapon"));
	Weapon->SetupAttachment(Mesh);
	Weapon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Weapon->SetVisibility(false);
}

void ADoELeaderView::ShowLeaderOf(ADoEPlayerState* Player, ADoETerritoryBoard* Board)
{
	// Only the Leader already shown walks: a first show, another Player or a late join stands it on its hex at once.
	const bool bSameLeader = Player && Player == ShownPlayer && Board == ShownBoard;
	if (Player != ShownPlayer)
	{
		// On a client the Seat and Player Color can arrive after the Player's Territory.
		if (ShownPlayer)
		{
			ShownPlayer->OnSeatChanged.RemoveDynamic(this, &ADoELeaderView::HandleSeatChanged);
		}
		if (Player)
		{
			Player->OnSeatChanged.AddDynamic(this, &ADoELeaderView::HandleSeatChanged);
		}
	}
	ShownPlayer = Player;
	ShownBoard = Board;
	ApplyPlayerColor();
	SetActorHiddenInGame(Player == nullptr || Board == nullptr);
	if (!Player || !Board)
	{
		Waypoints.Reset();
		SetActorTickEnabled(false);
		return;
	}

	if (!GameState)
	{
		// On a client the Leader look can arrive after the play order that made this board.
		GameState = GetWorld()->GetGameState<ADoEGameState>();
		if (GameState)
		{
			GameState->OnLeaderDefinitionChanged.AddDynamic(this, &ADoELeaderView::HandleLeaderDefinitionChanged);
			GameState->OnEraStarted.AddDynamic(this, &ADoELeaderView::HandleEraStarted);
		}
	}
	HandleLeaderDefinitionChanged();

	const FDoETerritoryState& Territory = Player->GetTerritoryState();
	const FIntPoint NewLeaderHex(Territory.LeaderQ, Territory.LeaderR);
	const bool bLeaderMoved = NewLeaderHex != LeaderHex;
	LeaderHex = NewLeaderHex;
	// On a client the board can show a Player before their Territory arrives: until then the Leader hex is only the
	// default, so the first real one is stood on, not walked to.
	const bool bHadLeaderHex = bHasLeaderHex;
	bHasLeaderHex = !Territory.Terrain.IsEmpty();
	if (!bSameLeader || !bHadLeaderHex)
	{
		StandOnLeaderHex();
	}
	else if (bLeaderMoved)
	{
		WalkToLeaderHex();
	}
}

void ADoELeaderView::StandOnLeaderHex()
{
	Waypoints.Reset();
	GetRootComponent()->SetRelativeLocationAndRotation(GetStandingLocation(LeaderHex), GetRestRotation());
	SetActorTickEnabled(false);
}

void ADoELeaderView::WalkToLeaderHex()
{
	// From where the Leader is now, even mid-walk, so a Leader that moves again turns straight to its latest hex.
	SegmentStart = GetRootComponent()->GetRelativeLocation();
	SegmentAlpha = 0.f;
	const FIntPoint Here = LocalToHex(SegmentStart, ShownBoard->HexSize);
	Waypoints = HexLine(Here, LeaderHex);
	if (Waypoints.IsEmpty())
	{
		// Back to the center of the hex it is on.
		Waypoints.Add(LeaderHex);
	}
	SetActorTickEnabled(true);
}

void ADoELeaderView::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	USceneComponent* Root = GetRootComponent();
	if (!ShownBoard)
	{
		SetActorTickEnabled(false);
		return;
	}

	FRotator Facing = GetRestRotation();
	float TurnSpeed = RestTurnSpeed;
	if (!Waypoints.IsEmpty())
	{
		// Tiles stand at different heights: the Leader keeps its pace across the board and climbs as it goes.
		const FVector SegmentEnd = GetStandingLocation(Waypoints[0]);
		const double Length = FVector::Dist2D(SegmentStart, SegmentEnd);
		const double HexSpacing = FMath::Sqrt(3.0) * ShownBoard->HexSize;
		SegmentAlpha = Length > UE_KINDA_SMALL_NUMBER
			? FMath::Min(1.f, SegmentAlpha + static_cast<float>(DeltaSeconds * HexSpacing / (SecondsPerHex * Length)))
			: 1.f;
		Root->SetRelativeLocation(FMath::Lerp(SegmentStart, SegmentEnd, static_cast<double>(SegmentAlpha)));
		Facing = Length > UE_KINDA_SMALL_NUMBER ? FRotator(0.f, (SegmentEnd - SegmentStart).Rotation().Yaw, 0.f) : Root->GetRelativeRotation();
		TurnSpeed = WalkTurnSpeed;
		if (SegmentAlpha >= 1.f)
		{
			// Through the center of each hex on the way.
			Waypoints.RemoveAt(0);
			SegmentStart = SegmentEnd;
			SegmentAlpha = 0.f;
		}
	}

	const FRotator Rotation = FMath::RInterpTo(Root->GetRelativeRotation(), Facing, DeltaSeconds, TurnSpeed);
	if (Waypoints.IsEmpty() && Rotation.Equals(GetRestRotation(), 0.1f))
	{
		Root->SetRelativeRotation(GetRestRotation());
		SetActorTickEnabled(false);
		return;
	}
	Root->SetRelativeRotation(Rotation);
}

FVector ADoELeaderView::GetStandingLocation(const FIntPoint& Hex) const
{
	return ShownBoard->GetActorTransform().InverseTransformPosition(ShownBoard->GetStandingWorldLocation(Hex.X, Hex.Y));
}

FRotator ADoELeaderView::GetRestRotation() const
{
	// Faces the board's camera side (-X) until Seats give each Territory its owner's side (#94).
	return FRotator(0.f, 180.f, 0.f);
}

void ADoELeaderView::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GameState)
	{
		GameState->OnLeaderDefinitionChanged.RemoveDynamic(this, &ADoELeaderView::HandleLeaderDefinitionChanged);
		GameState->OnEraStarted.RemoveDynamic(this, &ADoELeaderView::HandleEraStarted);
	}
	if (ShownPlayer)
	{
		ShownPlayer->OnSeatChanged.RemoveDynamic(this, &ADoELeaderView::HandleSeatChanged);
	}
	Super::EndPlay(EndPlayReason);
}

void ADoELeaderView::HandleLeaderDefinitionChanged()
{
	UDoELeaderDefinition* Definition = GameState ? GameState->GetLeaderDefinition() : nullptr;
	if (Definition == AppliedDefinition)
	{
		return;
	}
	AppliedDefinition = Definition;
	// A look whose assets are missing (a clone without the third-party folder) leaves the Leader with no mesh.
	Mesh->SetSkeletalMeshAsset(Definition ? Definition->Mesh.LoadSynchronous() : nullptr);
	if (LinkedAnimLayerClass)
	{
		Mesh->UnlinkAnimClassLayers(LinkedAnimLayerClass);
	}
	Mesh->SetAnimInstanceClass(Definition ? Definition->AnimClass.LoadSynchronous() : nullptr);
	// The look's layer gives the main animation its sequences. Without a mesh there is no animation to link it into yet.
	LinkedAnimLayerClass = Definition ? Definition->AnimLayerClass.LoadSynchronous() : nullptr;
	if (LinkedAnimLayerClass)
	{
		Mesh->LinkAnimClassLayers(LinkedAnimLayerClass);
	}
	SetActorRelativeScale3D(FVector(Definition ? Definition->Scale : 1.f));
	ApplyPlayerColor();
	UpdateWeapon();
}

void ADoELeaderView::HandleSeatChanged(ADoEPlayerState* Player)
{
	ApplyPlayerColor();
}

void ADoELeaderView::ApplyPlayerColor()
{
	PlayerColor = ShownPlayer ? ShownPlayer->GetPlayerColor() : FLinearColor::White;
	if (!AppliedDefinition || AppliedDefinition->TintParameter.IsNone())
	{
		return;
	}
	// Tints each slot's material: a Blueprint child's override material if it sets one (the committed tint material,
	// since the third-party mesh is not committed), otherwise the mesh's own. With no mesh there is nothing to tint;
	// the Leader still records its Player Color.
	for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
	{
		if (UMaterialInstanceDynamic* Tint = Mesh->CreateAndSetMaterialInstanceDynamic(Slot))
		{
			Tint->SetVectorParameterValue(AppliedDefinition->TintParameter, PlayerColor);
		}
	}
}

void ADoELeaderView::HandleEraStarted(EDoEEra Era)
{
	UpdateWeapon();
}

void ADoELeaderView::UpdateWeapon()
{
	// Every Leader reads the one replicated Era, so all of them change weapons together when a new Era starts.
	UStaticMesh* WeaponMesh = AppliedDefinition && GameState
		? AppliedDefinition->GetWeaponMeshFor(GameState->GetProgress().Era).LoadSynchronous()
		: nullptr;
	Weapon->SetStaticMesh(WeaponMesh);
	Weapon->SetVisibility(WeaponMesh != nullptr);
	// Without the socket on Mesh (a clone without the third-party assets) the weapon sits at the mesh's origin.
	Weapon->AttachToComponent(Mesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale,
		AppliedDefinition ? AppliedDefinition->WeaponSocket : NAME_None);
}
