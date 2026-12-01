#include "Presentation/DoEBoardView.h"

#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "Game/DoEGameState.h"
#include "Game/DoEPlayerState.h"
#include "GameFramework/PlayerController.h"
#include "Presentation/DoEMarketBoard.h"
#include "Presentation/DoETerritoryBoard.h"

ADoEBoardView::ADoEBoardView()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	Camera->SetFieldOfView(60.f);

	TerritoryBoardClass = ADoETerritoryBoard::StaticClass();
	MarketBoardClass = ADoEMarketBoard::StaticClass();
}

void ADoEBoardView::BeginPlay()
{
	Super::BeginPlay();
	TryBindGameState();
	MoveTowardsFocus(-1.f);
}

void ADoEBoardView::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GameState)
	{
		GameState->OnPlayOrderChanged.RemoveDynamic(this, &ADoEBoardView::HandlePlayOrderChanged);
	}
	for (ADoETerritoryBoard* Board : TerritoryBoards)
	{
		if (Board)
		{
			Board->Destroy();
		}
	}
	if (MarketBoard)
	{
		MarketBoard->Destroy();
	}
	Super::EndPlay(EndPlayReason);
}

bool ADoEBoardView::TryBindGameState()
{
	if (GameState)
	{
		return true;
	}
	GameState = GetWorld()->GetGameState<ADoEGameState>();
	if (!GameState)
	{
		return false;
	}
	GameState->OnPlayOrderChanged.AddDynamic(this, &ADoEBoardView::HandlePlayOrderChanged);

	FActorSpawnParameters Spawn;
	Spawn.Owner = this;
	MarketBoard = GetWorld()->SpawnActor<ADoEMarketBoard>(MarketBoardClass ? MarketBoardClass.Get() : ADoEMarketBoard::StaticClass(), Spawn);
	MarketBoard->SetActorLocation(GetBoardCenter());
	MarketBoard->ShowMarketOf(GameState);
	RebuildTerritories();
	return true;
}

void ADoEBoardView::HandlePlayOrderChanged()
{
	RebuildTerritories();
}

void ADoEBoardView::RebuildTerritories()
{
	TArray<ADoEPlayerState*> Players;
	for (ADoEPlayerState* Player : GameState->GetPlayOrder())
	{
		// On a client a Player can arrive after the play order that names it; the play order then replicates again.
		if (Player)
		{
			Players.Add(Player);
		}
	}
	Players.StableSort([this](const ADoEPlayerState& A, const ADoEPlayerState& B) { return GetSeatOrPlaceOf(&A) < GetSeatOrPlaceOf(&B); });

	TArray<TObjectPtr<ADoETerritoryBoard>> Kept;
	for (ADoEPlayerState* Player : Players)
	{
		ADoETerritoryBoard* Board = GetTerritoryBoardOf(Player);
		if (!Board)
		{
			FActorSpawnParameters Spawn;
			Spawn.Owner = this;
			Board = GetWorld()->SpawnActor<ADoETerritoryBoard>(TerritoryBoardClass ? TerritoryBoardClass.Get() : ADoETerritoryBoard::StaticClass(), Spawn);
			// Stood in place before it shows the Territory, so its Leader is placed on the turned board from the start.
			StandInSeat(*Board, Player);
			Board->ShowTerritoryOf(Player);
		}
		Kept.Add(Board);
	}
	for (ADoETerritoryBoard* Board : TerritoryBoards)
	{
		if (Board && !Kept.Contains(Board))
		{
			Board->Destroy();
		}
	}
	TerritoryBoards = MoveTemp(Kept);
	LayOutTerritories();

	if (!GetTerritoryBoardOf(FocusedPlayer))
	{
		const bool bFirstFocus = FocusedPlayer == nullptr;
		ADoEPlayerState* Viewer = GetViewerPlayer();
		SetFocus(GetTerritoryBoardOf(Viewer) ? Viewer : (Players.IsEmpty() ? nullptr : Players[0]));
		if (bFirstFocus)
		{
			MoveTowardsFocus(-1.f);
		}
	}
}

void ADoEBoardView::LayOutTerritories()
{
	// Again every frame, as on a client a Seat can arrive after the board of its Player: until then it stands by play order.
	for (ADoETerritoryBoard* Board : TerritoryBoards)
	{
		if (Board)
		{
			StandInSeat(*Board, Board->GetShownPlayer());
		}
	}
}

void ADoEBoardView::StandInSeat(ADoETerritoryBoard& Board, const ADoEPlayerState* Player) const
{
	const FVector Direction = GetSeatDirectionOf(Player);
	Board.SetActorLocationAndRotation(GetBoardCenter() + Direction * TerritoryDistance, FRotator(0.f, (-Direction).Rotation().Yaw, 0.f));
}

FVector ADoEBoardView::GetSeatDirection(int32 Seat, int32 NumSeats)
{
	// Clockwise as seen from above, the camera of Seat 0 looking north (+X) with east (+Y) on its right.
	static const FVector Sides[] = { FVector(-1.0, 0.0, 0.0), FVector(0.0, -1.0, 0.0), FVector(1.0, 0.0, 0.0), FVector(0.0, 1.0, 0.0) };
	if (Seat < 0)
	{
		return FVector::ZeroVector;
	}
	// Two Players sit across from each other.
	return Sides[(NumSeats == 2 ? Seat * 2 : Seat) % UE_ARRAY_COUNT(Sides)];
}

FVector ADoEBoardView::GetSeatDirectionOf(const ADoEPlayerState* Player) const
{
	return GameState ? GetSeatDirection(GetSeatOrPlaceOf(Player), GameState->GetPlayOrder().Num()) : FVector::ZeroVector;
}

int32 ADoEBoardView::GetSeatOrPlaceOf(const ADoEPlayerState* Player) const
{
	if (!Player || !GameState || !GameState->GetPlayOrder().Contains(Player))
	{
		return INDEX_NONE;
	}
	return Player->GetSeat() != INDEX_NONE ? Player->GetSeat() : GameState->GetPlayOrder().IndexOfByKey(Player);
}

FRotator ADoEBoardView::GetViewTurn() const
{
	const FVector Direction = GetSeatDirectionOf(GetViewerPlayer());
	return Direction.IsZero() ? FRotator::ZeroRotator : FRotator(0.f, (-Direction).Rotation().Yaw, 0.f);
}

ADoEPlayerState* ADoEBoardView::GetViewerPlayer() const
{
	const APlayerController* Viewer = Cast<APlayerController>(GetOwner());
	return Viewer ? Viewer->GetPlayerState<ADoEPlayerState>() : nullptr;
}

void ADoEBoardView::FocusTerritory(ADoEPlayerState* Player)
{
	if (SetFocus(Player))
	{
		bViewerChoseFocus = true;
	}
}

bool ADoEBoardView::SetFocus(ADoEPlayerState* Player)
{
	if (!Player || !GetTerritoryBoardOf(Player))
	{
		return false;
	}
	if (Player != FocusedPlayer)
	{
		FocusedPlayer = Player;
		OnTerritoryFocused.Broadcast(Player);
	}
	return true;
}

TArray<ADoETerritoryBoard*> ADoEBoardView::GetTerritoryBoards() const
{
	return TArray<ADoETerritoryBoard*>(TerritoryBoards);
}

ADoETerritoryBoard* ADoEBoardView::GetTerritoryBoardOf(const ADoEPlayerState* Player) const
{
	if (!Player)
	{
		return nullptr;
	}
	for (ADoETerritoryBoard* Board : TerritoryBoards)
	{
		if (Board && Board->GetShownPlayer() == Player)
		{
			return Board;
		}
	}
	return nullptr;
}

FVector ADoEBoardView::GetCameraLocation() const
{
	return Camera->GetComponentLocation();
}

FRotator ADoEBoardView::GetCameraRotation() const
{
	return Camera->GetComponentRotation();
}

FVector ADoEBoardView::GetFocusPoint() const
{
	const ADoETerritoryBoard* Board = GetTerritoryBoardOf(FocusedPlayer);
	return Board ? Board->GetActorLocation() : GetActorLocation();
}

void ADoEBoardView::MoveTowardsFocus(float DeltaSeconds)
{
	const FVector Goal = GetFocusPoint();
	CurrentFocusPoint = DeltaSeconds < 0.f ? Goal : FMath::VInterpTo(CurrentFocusPoint, Goal, DeltaSeconds, CameraMoveSpeed);

	// The same turn whichever Territory is focused: peeking at another only slides the camera across the table.
	const FRotator ViewTurn = GetViewTurn();
	const FVector CameraLocation = CurrentFocusPoint + ViewTurn.RotateVector(CameraOffset);
	const FVector LookAt = CurrentFocusPoint + ViewTurn.RotateVector(CameraLookAtOffset);
	Camera->SetWorldLocationAndRotation(CameraLocation, (LookAt - CameraLocation).Rotation());
}

void ADoEBoardView::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!TryBindGameState())
	{
		return;
	}
	LayOutTerritories();
	// On a client the viewer's own PlayerState can arrive after the boards: move to it unless the viewer chose already.
	if (!bViewerChoseFocus && FocusedPlayer != GetViewerPlayer())
	{
		SetFocus(GetViewerPlayer());
	}
	MoveTowardsFocus(DeltaSeconds);
}
