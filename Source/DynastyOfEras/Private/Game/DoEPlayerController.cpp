#include "Game/DoEPlayerController.h"

#include "DynastyOfEras.h"
#include "Game/DoEPlayerState.h"
#include "Presentation/DoEActionComposer.h"
#include "Presentation/DoEActionDiceWidget.h"
#include "Presentation/DoEGoldenAgeChoiceWidget.h"
#include "Presentation/DoEGreatPersonChoiceWidget.h"
#include "Presentation/DoEFreeActionWidget.h"
#include "Presentation/DoEBoardView.h"
#include "Presentation/DoEHudWidget.h"
#include "Presentation/DoEMarketBoard.h"
#include "Presentation/DoEPlayerPortraitBar.h"
#include "Presentation/DoETerritoryBoard.h"
#include "Components/InputComponent.h"
#include "InputCoreTypes.h"

ADoEPlayerController::ADoEPlayerController()
{
	// The board camera is the view target, whatever pawn the controller has.
	bAutoManageActiveCameraTarget = false;
	bShowMouseCursor = true;
	// The boards take mouse clicks: Market tiles (#131) and hexes (#132) go to the action composer.
	bEnableClickEvents = true;
	BoardViewClass = ADoEBoardView::StaticClass();
	PortraitBarClass = UDoEPlayerPortraitBar::StaticClass();
	ActionDiceClass = UDoEActionDiceWidget::StaticClass();
	GreatPersonChoiceClass = UDoEGreatPersonChoiceWidget::StaticClass();
	GoldenAgeChoiceClass = UDoEGoldenAgeChoiceWidget::StaticClass();
	FreeActionClass = UDoEFreeActionWidget::StaticClass();
	HudClass = UDoEHudWidget::StaticClass();
}

void ADoEPlayerController::ReceivedPlayer()
{
	Super::ReceivedPlayer();
	if (!IsLocalController() || !GetLocalPlayer() || bBoardPresentationShown)
	{
		return;
	}
	bBoardPresentationShown = true;
	if (BoardViewClass)
	{
		FActorSpawnParameters Spawn;
		Spawn.Owner = this;
		BoardView = GetWorld()->SpawnActor<ADoEBoardView>(BoardViewClass, Spawn);
		SetViewTarget(BoardView);
	}
	if (PortraitBarClass)
	{
		PortraitBar = CreateWidget<UDoEPlayerPortraitBar>(this, PortraitBarClass);
		PortraitBar->AddToViewport();
		FInputModeGameAndUI InputMode;
		InputMode.SetHideCursorDuringCapture(false);
		SetInputMode(InputMode);
	}
	if (ActionDiceClass)
	{
		ActionDiceWidget = CreateWidget<UDoEActionDiceWidget>(this, ActionDiceClass);
		ActionDiceWidget->SetActionComposer(GetActionComposer());
		ActionDiceWidget->AddToViewport();
		// Hidden while the board's Roll Gathering plays, shown once it ends (#107).
		ActionDiceWidget->FollowRollGathering(BoardView);
	}
	if (GreatPersonChoiceClass)
	{
		// Shows itself only while a Great Person waits for the local Player's choice.
		GreatPersonChoiceWidget = CreateWidget<UDoEGreatPersonChoiceWidget>(this, GreatPersonChoiceClass);
		GreatPersonChoiceWidget->SetActionComposer(GetActionComposer());
		GreatPersonChoiceWidget->AddToViewport();
	}
	if (GoldenAgeChoiceClass)
	{
		// Shows itself only while a Golden Age waits for the local Player's choice of reward.
		GoldenAgeChoiceWidget = CreateWidget<UDoEGoldenAgeChoiceWidget>(this, GoldenAgeChoiceClass);
		GoldenAgeChoiceWidget->SetActionComposer(GetActionComposer());
		GoldenAgeChoiceWidget->AddToViewport();
	}
	if (FreeActionClass)
	{
		// Shows itself only while the local Player has a Free Action to use or decline.
		FreeActionWidget = CreateWidget<UDoEFreeActionWidget>(this, FreeActionClass);
		FreeActionWidget->SetActionComposer(GetActionComposer());
		FreeActionWidget->AddToViewport();
	}
	if (HudClass)
	{
		HudWidget = CreateWidget<UDoEHudWidget>(this, HudClass);
		HudWidget->AddToViewport();
	}
	ConnectActionComposer();
}

void ADoEPlayerController::ConnectActionComposer()
{
	UDoEActionComposer* Composer = GetActionComposer();
	if (!Composer)
	{
		return;
	}
	// A Holding Area slot click picks the slot: a discard for an Acquire (#131), the tile to Build (#132).
	if (HudWidget)
	{
		HudWidget->OnHoldingAreaSlotPicked.AddWeakLambda(Composer, [Composer](int32 SlotIndex) { Composer->ChooseHoldingAreaSlot(SlotIndex); });
	}
	if (ADoEMarketBoard* MarketBoard = BoardView ? BoardView->GetMarketBoard() : nullptr)
	{
		MarketBoard->OnMarketTilePicked.AddWeakLambda(Composer, [Composer](int32 Sector, FName TileId) { Composer->ChooseMarketTile(Sector, TileId); });
	}
	Composer->OnChanged.AddUniqueDynamic(this, &ADoEPlayerController::RefreshBoardHighlight);
	RefreshBoardHighlight();
}

void ADoEPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	// Click events (the Market tiles' OnClicked, #131) are dispatched before input bindings; this binding also leaves
	// the key to any other binding.
	FInputKeyBinding& Binding = InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ADoEPlayerController::HandleBoardClicked);
	Binding.bConsumeInput = false;
}

void ADoEPlayerController::HandleBoardClicked()
{
	ADoETerritoryBoard* Board = BoardView ? BoardView->GetTerritoryBoardOf(GetPlayerState<ADoEPlayerState>()) : nullptr;
	if (!Board || !ActionComposer)
	{
		return;
	}
	FVector Origin;
	FVector Direction;
	FIntPoint Hex;
	if (DeprojectMousePositionToWorld(Origin, Direction) && Board->FindHexUnderRay(Origin, Direction, Hex))
	{
		ActionComposer->ChooseHex(Hex.X, Hex.Y);
	}
}

void ADoEPlayerController::RefreshBoardHighlight()
{
	if (ADoEMarketBoard* MarketBoard = BoardView ? BoardView->GetMarketBoard() : nullptr)
	{
		MarketBoard->SetHighlightedSectors(ActionComposer ? ActionComposer->GetHighlightedMarketSectors() : TArray<int32>());
	}
	if (ADoETerritoryBoard* Board = BoardView ? BoardView->GetTerritoryBoardOf(GetPlayerState<ADoEPlayerState>()) : nullptr)
	{
		Board->SetHighlightedHexes(ActionComposer ? ActionComposer->GetHighlightedHexes() : TArray<FIntPoint>());
	}
}

void ADoEPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (PortraitBar)
	{
		PortraitBar->RemoveFromParent();
	}
	if (ActionDiceWidget)
	{
		ActionDiceWidget->RemoveFromParent();
	}
	if (GreatPersonChoiceWidget)
	{
		GreatPersonChoiceWidget->RemoveFromParent();
	}
	if (GoldenAgeChoiceWidget)
	{
		GoldenAgeChoiceWidget->RemoveFromParent();
	}
	if (FreeActionWidget)
	{
		FreeActionWidget->RemoveFromParent();
	}
	if (HudWidget)
	{
		HudWidget->RemoveFromParent();
	}
	if (BoardView)
	{
		BoardView->Destroy();
	}
	Super::EndPlay(EndPlayReason);
}

UDoEActionComposer* ADoEPlayerController::GetActionComposer()
{
	if (!ActionComposer && IsLocalController() && GetLocalPlayer())
	{
		ActionComposer = NewObject<UDoEActionComposer>(this);
		ActionComposer->Init(this);
	}
	return ActionComposer;
}

void ADoEPlayerController::ViewTerritoryOf(ADoEPlayerState* ShownPlayer)
{
	if (BoardView)
	{
		BoardView->FocusTerritory(ShownPlayer);
	}
}

void ADoEPlayerController::ServerRequestAction_Implementation(FGameplayTag EventTag, const FGameplayAbilityTargetDataHandle& TargetData)
{
	ADoEPlayerState* DoEPlayerState = GetPlayerState<ADoEPlayerState>();
	if (!DoEPlayerState)
	{
		UE_LOG(LogDynastyOfEras, Warning, TEXT("%s requested %s without an ADoEPlayerState"), *GetName(), *EventTag.ToString());
		return;
	}

	const FDoEActionResult Result = DoEPlayerState->HandleActionOnServer(EventTag, TargetData);
	UE_LOG(LogDynastyOfEras, Log, TEXT("%s requested %s: %s"), *DoEPlayerState->GetPlayerName(), *EventTag.ToString(),
		Result.IsActivated() ? TEXT("activated") : *UEnum::GetValueAsString(Result.Rejection));
	if (!Result.IsActivated())
	{
		ClientActionRejected(EventTag, Result.Rejection);
	}
}

void ADoEPlayerController::ClientActionRejected_Implementation(FGameplayTag EventTag, EDoEActionRejection Rejection)
{
	LastActionRejection = Rejection;
	OnActionRejected.Broadcast(EventTag, Rejection);
}
