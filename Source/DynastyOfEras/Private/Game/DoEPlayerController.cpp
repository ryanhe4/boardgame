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
	// Each shows itself only while the composer's task is its own: a Great Person or Golden Age choice, a Free Action.
	GreatPersonChoiceWidget = PutUpComposerPanel(GreatPersonChoiceClass);
	GoldenAgeChoiceWidget = PutUpComposerPanel(GoldenAgeChoiceClass);
	FreeActionWidget = PutUpComposerPanel(FreeActionClass);
	if (HudClass)
	{
		HudWidget = CreateWidget<UDoEHudWidget>(this, HudClass);
		HudWidget->AddToViewport();
	}
	ConnectActionComposer();
}

template<typename PanelType>
PanelType* ADoEPlayerController::PutUpComposerPanel(TSubclassOf<PanelType> PanelClass)
{
	if (!PanelClass)
	{
		return nullptr;
	}
	PanelType* Panel = CreateWidget<PanelType>(this, PanelClass);
	Panel->SetActionComposer(GetActionComposer());
	Panel->AddToViewport();
	return Panel;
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
	// Market tile and hex clicks reach the composer through HandleBoardClicked, which finds the boards on each click:
	// the board view spawns its Market board only once it finds the GameState, often after this runs.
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
	if (!ActionComposer)
	{
		return;
	}
	// A Market Sector tile under the cursor (#131): the tile meshes block the Visibility channel.
	if (const ADoEMarketBoard* MarketBoard = BoardView ? BoardView->GetMarketBoard() : nullptr)
	{
		FHitResult Hit;
		int32 Sector = 0;
		FName TileId;
		if (GetHitResultUnderCursor(ECC_Visibility, false, Hit) && MarketBoard->FindTileOfComponent(Hit.GetComponent(), Sector, TileId))
		{
			ActionComposer->ChooseMarketTile(Sector, TileId);
			return;
		}
	}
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
	UUserWidget* const Widgets[] = { PortraitBar, ActionDiceWidget, GreatPersonChoiceWidget, GoldenAgeChoiceWidget, FreeActionWidget, HudWidget };
	for (UUserWidget* Widget : Widgets)
	{
		if (Widget)
		{
			Widget->RemoveFromParent();
		}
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
