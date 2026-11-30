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
#include "Presentation/DoEBoardView.h"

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
	if (PortraitBox || !WidgetTree || WidgetTree->RootWidget)
	{
		return;
	}
	// No Widget Blueprint layout: a centered row at the top of the screen.
	UVerticalBox* Root = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;
	PortraitBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("PortraitBox"));
	UVerticalBoxSlot* BoxSlot = Root->AddChildToVerticalBox(PortraitBox);
	BoxSlot->SetHorizontalAlignment(HAlign_Center);
	BoxSlot->SetPadding(FMargin(0.f, 12.f));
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
		// Cleared so a widget added again binds again.
		GameState = nullptr;
	}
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
	}
	if (!PortraitBox)
	{
		return;
	}
	PortraitBox->ClearChildren();
	Portraits.Reset();
	for (ADoEPlayerState* Player : GameState->GetPlayOrder())
	{
		if (!Player)
		{
			continue;
		}
		UDoEPlayerPortraitButton* Portrait = WidgetTree->ConstructWidget<UDoEPlayerPortraitButton>(UDoEPlayerPortraitButton::StaticClass());
		Portrait->SetPlayer(Player);
		Portrait->OnPortraitClicked.BindUObject(this, &UDoEPlayerPortraitBar::SelectPlayer);
		Portrait->SetBackgroundColor(PortraitColor);

		UTextBlock* Name = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Name->SetText(FText::FromString(Player->GetPlayerName()));
		Portrait->AddChild(Name);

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
	for (UDoEPlayerPortraitButton* Portrait : Portraits)
	{
		// Player names can arrive after the play order on a client, with no event to say so.
		if (UTextBlock* Name = Cast<UTextBlock>(Portrait->GetChildAt(0)); Name && Portrait->GetPlayer())
		{
			const FString PlayerName = Portrait->GetPlayer()->GetPlayerName();
			if (Name->GetText().ToString() != PlayerName)
			{
				Name->SetText(FText::FromString(PlayerName));
			}
		}
	}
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
