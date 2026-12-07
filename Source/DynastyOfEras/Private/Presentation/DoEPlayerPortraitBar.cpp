#include "Presentation/DoEPlayerPortraitBar.h"

#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "Game/DoEGameState.h"
#include "Game/DoEPlayerController.h"
#include "Game/DoEPlayerState.h"
#include "Presentation/DoEBoardLooks.h"
#include "Presentation/DoEBoardView.h"
#include "Presentation/DoEHudWidget.h"

namespace
{
	const FLinearColor PortraitColor(0.15f, 0.15f, 0.2f, 0.85f);
	const FLinearColor FocusedPortraitColor(0.85f, 0.65f, 0.15f, 1.f);
}

void UDoEPlayerPortraitButton::SetPlayer(ADoEPlayerState* InPlayer)
{
	Player = InPlayer;
	OnClicked.AddUniqueDynamic(this, &UDoEPlayerPortraitButton::HandleClicked);
}

void UDoEPlayerPortraitButton::HandleClicked()
{
	OnPortraitClicked.ExecuteIfBound(Player);
}

void UDoEPlayerPortraitBar::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (!PortraitBox && WidgetTree && !WidgetTree->RootWidget)
	{
		// No Widget Blueprint layout: a centered row at the top of the screen.
		UVerticalBox* Root = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;
		PortraitBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("PortraitBox"));
		UVerticalBoxSlot* BoxSlot = Root->AddChildToVerticalBox(PortraitBox);
		BoxSlot->SetHorizontalAlignment(HAlign_Center);
		BoxSlot->SetPadding(FMargin(0.f, 12.f));
	}
	// Built here as well as in NativeConstruct, so the bar shows the current state even before it is drawn.
	Rebuild();
}

void UDoEPlayerPortraitBar::NativeConstruct()
{
	Super::NativeConstruct();
	Rebuild();
}

void UDoEPlayerPortraitBar::NativeDestruct()
{
	if (GameState)
	{
		GameState->OnPlayOrderChanged.RemoveDynamic(this, &UDoEPlayerPortraitBar::Rebuild);
		GameState->OnTurnStarted.RemoveDynamic(this, &UDoEPlayerPortraitBar::HandleTurnStarted);
		GameState->OnRoundRolled.RemoveDynamic(this, &UDoEPlayerPortraitBar::MarkTurnPlayer);
		GameState->OnGameOver.RemoveDynamic(this, &UDoEPlayerPortraitBar::MarkTurnPlayer);
		// Cleared so a widget added again binds again.
		GameState = nullptr;
	}
	UnbindPortraitPlayers();
	if (BoardView)
	{
		BoardView->OnTerritoryFocused.RemoveDynamic(this, &UDoEPlayerPortraitBar::HighlightPortrait);
		BoardView = nullptr;
	}
	Super::NativeDestruct();
}

void UDoEPlayerPortraitBar::Rebuild()
{
	if (!GameState)
	{
		GameState = GetWorld() ? GetWorld()->GetGameState<ADoEGameState>() : nullptr;
		if (!GameState)
		{
			return;
		}
		GameState->OnPlayOrderChanged.AddDynamic(this, &UDoEPlayerPortraitBar::Rebuild);
		// The turn mark follows a new turn, a Round rolled with nobody active yet, and the game's end.
		GameState->OnTurnStarted.AddDynamic(this, &UDoEPlayerPortraitBar::HandleTurnStarted);
		GameState->OnRoundRolled.AddDynamic(this, &UDoEPlayerPortraitBar::MarkTurnPlayer);
		GameState->OnGameOver.AddDynamic(this, &UDoEPlayerPortraitBar::MarkTurnPlayer);
	}
	if (!PortraitBox)
	{
		return;
	}
	PortraitBox->ClearChildren();
	UnbindPortraitPlayers();
	Portraits.Reset();
	for (ADoEPlayerState* Player : GameState->GetPlayOrder())
	{
		if (!Player)
		{
			continue;
		}
		UDoEPlayerPortraitButton* Portrait = WidgetTree->ConstructWidget<UDoEPlayerPortraitButton>(UDoEPlayerPortraitButton::StaticClass());
		Portrait->SetPlayer(Player);
		Player->OnTerritoryChanged.AddUniqueDynamic(this, &UDoEPlayerPortraitBar::HandleTerritoryChanged);
		Player->OnTechnologiesChanged.AddUniqueDynamic(this, &UDoEPlayerPortraitBar::HandleTechnologiesChanged);
		Portrait->OnPortraitClicked.BindUObject(this, &UDoEPlayerPortraitBar::SelectPlayer);
		Portrait->SetBackgroundColor(PortraitColor);

		// Its text is drawn by RefreshPortraitTexts.
		Portrait->AddChild(WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass()));

		UHorizontalBoxSlot* PortraitSlot = PortraitBox->AddChildToHorizontalBox(Portrait);
		PortraitSlot->SetPadding(FMargin(6.f, 0.f));
		Portraits.Add(Portrait);
	}

	if (!BoardView)
	{
		const ADoEPlayerController* Controller = Cast<ADoEPlayerController>(GetOwningPlayer());
		BoardView = Controller ? Controller->GetBoardView() : nullptr;
		if (BoardView)
		{
			BoardView->OnTerritoryFocused.AddDynamic(this, &UDoEPlayerPortraitBar::HighlightPortrait);
		}
	}
	HighlightPortrait(BoardView ? BoardView->GetFocusedPlayer() : nullptr);
	MarkTurnPlayer();
}

void UDoEPlayerPortraitBar::UnbindPortraitPlayers()
{
	for (const UDoEPlayerPortraitButton* Portrait : Portraits)
	{
		if (ADoEPlayerState* Player = Portrait->GetPlayer())
		{
			Player->OnTerritoryChanged.RemoveDynamic(this, &UDoEPlayerPortraitBar::HandleTerritoryChanged);
			Player->OnTechnologiesChanged.RemoveDynamic(this, &UDoEPlayerPortraitBar::HandleTechnologiesChanged);
		}
	}
}

void UDoEPlayerPortraitBar::HandleTerritoryChanged(ADoEPlayerState* Player)
{
	RefreshPortraitTexts();
}

void UDoEPlayerPortraitBar::HandleTechnologiesChanged(ADoEPlayerState* Player)
{
	RefreshPortraitTexts();
}

void UDoEPlayerPortraitBar::HandleTurnStarted(ADoEPlayerState* ActivePlayer)
{
	MarkTurnPlayer();
}

void UDoEPlayerPortraitBar::MarkTurnPlayer()
{
	ADoEPlayerState* Active = GameState && GameState->GetProgress().Phase == EDoEGamePhase::InProgress
		? GameState->GetProgress().ActivePlayer.Get() : nullptr;
	TurnPlayer = nullptr;
	for (const UDoEPlayerPortraitButton* Portrait : Portraits)
	{
		if (Active && Portrait->GetPlayer() == Active)
		{
			TurnPlayer = Active;
		}
	}
	RefreshPortraitTexts();
}

void UDoEPlayerPortraitBar::RefreshPortraitTexts()
{
	for (UDoEPlayerPortraitButton* Portrait : Portraits)
	{
		const ADoEPlayerState* Player = Portrait->GetPlayer();
		UTextBlock* Name = Cast<UTextBlock>(Portrait->GetChildAt(0));
		if (!Name || !Player)
		{
			continue;
		}
		FText Label = FText::FromString(Player->GetPlayerName());
		if (Player == TurnPlayer)
		{
			FFormatNamedArguments Arguments;
			Arguments.Add(TEXT("Name"), Label);
			Label = FText::Format(UDoEHudWidget::FromHudStringTable(TEXT("Portrait.Turn")), Arguments);
		}
		FFormatNamedArguments MilitaryArguments;
		MilitaryArguments.Add(TEXT("Label"), Label);
		MilitaryArguments.Add(TEXT("Military"), Player->GetMilitary());
		Label = FText::Format(UDoEHudWidget::FromHudStringTable(TEXT("Portrait.Military")), MilitaryArguments);
		// The Stockpile and the learned Technologies show when the portrait is hovered: every Player's are public.
		const FText ToolTip = FText::Join(FText::FromString(TEXT("\n")),
			TArray<FText>{ GetPortraitStockpileText(Portrait->GetPlayer()), GetPortraitTechnologiesText(Portrait->GetPlayer()) });
		if (!Portrait->GetToolTipText().ToString().Equals(ToolTip.ToString()))
		{
			Portrait->SetToolTipText(ToolTip);
		}
		// Set only on a change, since the bar calls this every frame.
		if (!Name->GetText().ToString().Equals(Label.ToString()))
		{
			Name->SetText(Label);
		}
	}
}

FText UDoEPlayerPortraitBar::GetPortraitStockpileText(ADoEPlayerState* Player) const
{
	if (!Player || !GetPortraitPlayers().Contains(Player))
	{
		return FText::GetEmpty();
	}
	TArray<FText> Lines;
	const TArray<FDoEStockpileSlot>& Slots = Player->GetStockpileSlots();
	for (int32 SlotIndex = 1; SlotIndex <= Slots.Num(); ++SlotIndex)
	{
		Lines.Add(UDoEHudWidget::FormatStockpileSlot(this, SlotIndex, Slots[SlotIndex - 1]));
	}
	return FText::Join(FText::FromString(TEXT("\n")), Lines);
}

FText UDoEPlayerPortraitBar::GetPortraitTechnologiesText(ADoEPlayerState* Player) const
{
	if (!Player || !GetPortraitPlayers().Contains(Player))
	{
		return FText::GetEmpty();
	}
	TArray<FText> Names;
	for (const FName TechnologyId : Player->GetLearnedTechnologies())
	{
		Names.Add(DoE::Presentation::GetTechnologyDisplayName(this, Player, TechnologyId));
	}
	if (Names.IsEmpty())
	{
		return UDoEHudWidget::FromHudStringTable(TEXT("Technologies.None"));
	}
	FFormatNamedArguments Arguments;
	Arguments.Add(TEXT("Names"), FText::Join(FText::FromString(TEXT(", ")), Names));
	return FText::Format(UDoEHudWidget::FromHudStringTable(TEXT("Technologies.Learned")), Arguments);
}

FText UDoEPlayerPortraitBar::GetPortraitToolTipText(ADoEPlayerState* Player) const
{
	for (const UDoEPlayerPortraitButton* Portrait : Portraits)
	{
		if (Portrait->GetPlayer() == Player)
		{
			return Portrait->GetToolTipText();
		}
	}
	return FText::GetEmpty();
}

FText UDoEPlayerPortraitBar::GetPortraitText(ADoEPlayerState* Player) const
{
	for (const UDoEPlayerPortraitButton* Portrait : Portraits)
	{
		if (Portrait->GetPlayer() == Player)
		{
			const UTextBlock* Name = Cast<UTextBlock>(Portrait->GetChildAt(0));
			return Name ? Name->GetText() : FText::GetEmpty();
		}
	}
	return FText::GetEmpty();
}

void UDoEPlayerPortraitBar::HighlightPortrait(ADoEPlayerState* FocusedPlayer)
{
	for (UDoEPlayerPortraitButton* Portrait : Portraits)
	{
		Portrait->SetBackgroundColor(Portrait->GetPlayer() == FocusedPlayer ? FocusedPortraitColor : PortraitColor);
	}
}

void UDoEPlayerPortraitBar::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!GameState)
	{
		// On a client the GameState can arrive after the widget.
		Rebuild();
		return;
	}
	// Player names can arrive after the play order on a client, with no event to say so.
	RefreshPortraitTexts();
}

TArray<ADoEPlayerState*> UDoEPlayerPortraitBar::GetPortraitPlayers() const
{
	TArray<ADoEPlayerState*> Players;
	for (const UDoEPlayerPortraitButton* Portrait : Portraits)
	{
		Players.Add(Portrait->GetPlayer());
	}
	return Players;
}

void UDoEPlayerPortraitBar::SelectPlayer(ADoEPlayerState* Player)
{
	if (ADoEPlayerController* Controller = Cast<ADoEPlayerController>(GetOwningPlayer()))
	{
		Controller->ViewTerritoryOf(Player);
	}
}
