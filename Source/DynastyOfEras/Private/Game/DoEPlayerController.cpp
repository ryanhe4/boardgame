#include "Game/DoEPlayerController.h"

#include "DynastyOfEras.h"
#include "Game/DoEPlayerState.h"
#include "Presentation/DoEActionComposer.h"
#include "Presentation/DoEActionDiceWidget.h"
#include "Presentation/DoEBoardView.h"
#include "Presentation/DoEHudWidget.h"
#include "Presentation/DoEPlayerPortraitBar.h"
#include "Presentation/DoETerritoryBoard.h"
#include "Components/InputComponent.h"
#include "InputCoreTypes.h"

ADoEPlayerController::ADoEPlayerController()
{
	// The board camera is the view target, whatever pawn the controller has.
	bAutoManageActiveCameraTarget = false;
	bShowMouseCursor = true;
	// The boards take mouse clicks: hexes and Market tiles go to the action composer (#126).
	bEnableClickEvents = true;
	BoardViewClass = ADoEBoardView::StaticClass();
	PortraitBarClass = UDoEPlayerPortraitBar::StaticClass();
	ActionDiceClass = UDoEActionDiceWidget::StaticClass();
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
	if (HudClass)
	{
		HudWidget = CreateWidget<UDoEHudWidget>(this, HudClass);
		HudWidget->AddToViewport();
		// A Holding Area slot click picks the slot in the action composer (#131, #132).
		if (UDoEActionComposer* Composer = GetActionComposer())
		{
			HudWidget->OnHoldingAreaSlotPicked.AddWeakLambda(Composer, [Composer](int32 SlotIndex) { Composer->ChooseHoldingAreaSlot(SlotIndex); });
		}
	}
	if (UDoEActionComposer* Composer = GetActionComposer())
	{
		// The composer's highlighted hexes are drawn on the viewer's own Territory board (#132).
		Composer->OnChanged.AddUniqueDynamic(this, &ADoEPlayerController::ShowComposerHighlights);
		ShowComposerHighlights();
	}
}

void ADoEPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ADoEPlayerController::HandleBoardClicked);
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

void ADoEPlayerController::ShowComposerHighlights()
{
	ADoETerritoryBoard* Board = BoardView ? BoardView->GetTerritoryBoardOf(GetPlayerState<ADoEPlayerState>()) : nullptr;
	if (Board && ActionComposer)
	{
		Board->SetHighlightedHexes(ActionComposer->GetHighlightedHexes());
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
