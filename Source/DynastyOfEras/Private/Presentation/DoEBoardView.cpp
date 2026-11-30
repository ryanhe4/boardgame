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

	TArray<TObjectPtr<ADoETerritoryBoard>> Kept;
	for (int32 Index = 0; Index < Players.Num(); ++Index)
	{
		ADoETerritoryBoard* Board = GetTerritoryBoardOf(Players[Index]);
		if (!Board)
		{
			FActorSpawnParameters Spawn;
			Spawn.Owner = this;
			Board = GetWorld()->SpawnActor<ADoETerritoryBoard>(TerritoryBoardClass ? TerritoryBoardClass.Get() : ADoETerritoryBoard::StaticClass(), Spawn);
			Board->ShowTerritoryOf(Players[Index]);
		}
		Board->SetActorLocation(FVector(0.0, (Index - (Players.Num() - 1) / 2.0) * TerritorySpacing, 0.0));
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

	const FVector CameraLocation = CurrentFocusPoint + CameraOffset;
	const FVector LookAt = CurrentFocusPoint + CameraLookAtOffset;
	Camera->SetWorldLocationAndRotation(CameraLocation, (LookAt - CameraLocation).Rotation());
	if (MarketBoard)
	{
		MarketBoard->SetActorLocation(CurrentFocusPoint + MarketOffset);
	}
}

void ADoEBoardView::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!TryBindGameState())
	{
		return;
	}
	// On a client the viewer's own PlayerState can arrive after the boards: move to it unless the viewer chose already.
	if (!bViewerChoseFocus && FocusedPlayer != GetViewerPlayer())
	{
		SetFocus(GetViewerPlayer());
	}
	MoveTowardsFocus(DeltaSeconds);
}
