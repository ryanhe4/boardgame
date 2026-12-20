#include "Presentation/DoEResultWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/GridPanel.h"
#include "Components/GridSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/ScaleBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "Game/DoEGameState.h"
#include "Presentation/DoEComposerPanelWidget.h"

FText UDoEResultWidget::GetResultText(const TCHAR* Key)
{
	return DoE::Presentation::FromStringTableFile(TEXT("DoEResult"), TEXT("Localization/StringTables/Result.csv"), Key);
}

void UDoEResultWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (!ResultGrid && WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	const TPair<UButton*, FName> Clicks[] = { { QuitButton, GET_FUNCTION_NAME_CHECKED(UDoEResultWidget, ClickQuit) } };
	DoE::Presentation::BindClicks(*this, Clicks);
	// Only the root is hidden: the widget itself must stay visible to keep ticking until there is a GameState to follow.
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	BindGameState();
	Refresh();
}

void UDoEResultWidget::NativeConstruct()
{
	Super::NativeConstruct();
	BindGameState();
}

void UDoEResultWidget::NativeDestruct()
{
	if (GameState)
	{
		GameState->OnGameOver.RemoveDynamic(this, &UDoEResultWidget::Refresh);
		// Cleared so a widget added again binds again.
		GameState = nullptr;
	}
	Super::NativeDestruct();
}

void UDoEResultWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// On a client the GameState can arrive after the widget.
	BindGameState();
}

void UDoEResultWidget::BuildDefaultLayout()
{
	UVerticalBox* Column = DoE::Presentation::BuildFrame(*WidgetTree, true);
	WinnerText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Column->AddChildToVerticalBox(WinnerText)->SetHorizontalAlignment(HAlign_Center);
	ResultGrid = WidgetTree->ConstructWidget<UGridPanel>(UGridPanel::StaticClass());
	// The table shrinks rather than run off a narrow screen, such as with long Player names.
	UScaleBox* Fit = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass());
	Fit->SetStretch(EStretch::ScaleToFitX);
	Fit->SetStretchDirection(EStretchDirection::DownOnly);
	Fit->AddChild(ResultGrid);
	Column->AddChildToVerticalBox(Fit)->SetPadding(FMargin(0.f, 16.f));
	UHorizontalBox* Buttons = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Column->AddChildToVerticalBox(Buttons)->SetHorizontalAlignment(HAlign_Center);
	QuitButton = DoE::Presentation::AddTextButton(*WidgetTree, *Buttons, GetResultText(TEXT("Button.Quit")));
}

void UDoEResultWidget::BindGameState()
{
	if (GameState)
	{
		return;
	}
	GameState = GetWorld() ? GetWorld()->GetGameState<ADoEGameState>() : nullptr;
	if (GameState)
	{
		GameState->OnGameOver.AddUniqueDynamic(this, &UDoEResultWidget::Refresh);
		Refresh();
	}
}

void UDoEResultWidget::Refresh()
{
	// The final results replicate together with the phase, so they are here whenever the game is over.
	const bool bGameOver = GameState && GameState->GetProgress().Phase == EDoEGamePhase::GameOver;
	if (UWidget* Root = WidgetTree ? WidgetTree->RootWidget.Get() : nullptr)
	{
		Root->SetVisibility(bGameOver ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (!bGameOver)
	{
		return;
	}

	TArray<FText> Winners;
	for (const FDoEFinalResult& Result : GameState->GetFinalResults())
	{
		if (Result.IsWinner())
		{
			Winners.Add(FText::FromString(Result.PlayerName));
		}
	}
	if (WinnerText)
	{
		FFormatNamedArguments Arguments;
		Arguments.Add(TEXT("Names"), FText::Join(FText::FromString(TEXT(", ")), Winners));
		WinnerText->SetText(FText::Format(GetResultText(Winners.Num() > 1 ? TEXT("Winner.Shared") : TEXT("Winner.One")), Arguments));
	}
	if (!ResultGrid)
	{
		return;
	}

	ResultGrid->ClearChildren();
	TArray<FText> Header = { GetResultText(TEXT("Column.Place")), GetResultText(TEXT("Column.Player")), GetResultText(TEXT("Column.VictoryPoints")) };
	for (int32 Source = 0; Source < FDoEVictoryPointBreakdown::NumSources; ++Source)
	{
		Header.Add(GetResultText(*(TEXT("Column.") + StaticEnum<EDoEVictoryPointSource>()->GetNameStringByValue(Source))));
	}
	Header.Append({ GetResultText(TEXT("Column.CityCompletions")), GetResultText(TEXT("Column.Gold")) });
	AddRow(0, Header);

	int32 Row = 0;
	for (const FDoEFinalResult& Result : GameState->GetFinalResults())
	{
		FFormatNamedArguments Arguments;
		Arguments.Add(TEXT("Place"), Result.Place);
		TArray<FText> Cells = { FText::Format(GetResultText(TEXT("Place")), Arguments), FText::FromString(Result.PlayerName),
			FText::AsNumber(Result.VictoryPoints) };
		for (int32 Source = 0; Source < FDoEVictoryPointBreakdown::NumSources; ++Source)
		{
			Cells.Add(FText::AsNumber(Result.Breakdown.Get(static_cast<EDoEVictoryPointSource>(Source))));
		}
		Cells.Append({ FText::AsNumber(Result.CityCompletions), FText::AsNumber(Result.Gold) });
		AddRow(++Row, Cells);
	}
}

void UDoEResultWidget::AddRow(int32 Row, TConstArrayView<FText> Cells)
{
	for (int32 Column = 0; Column < Cells.Num(); ++Column)
	{
		UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Text->SetText(Cells[Column]);
		FSlateFontInfo Font = Text->GetFont();
		Font.Size = 16.f;
		Text->SetFont(Font);
		UGridSlot* CellSlot = ResultGrid->AddChildToGrid(Text, Row, Column);
		CellSlot->SetPadding(FMargin(8.f, 4.f));
		CellSlot->SetHorizontalAlignment(HAlign_Center);
	}
}

bool UDoEResultWidget::IsResultShown() const
{
	const UWidget* Root = WidgetTree ? WidgetTree->RootWidget.Get() : nullptr;
	return Root && Root->GetVisibility() != ESlateVisibility::Collapsed;
}

FText UDoEResultWidget::GetWinnerText() const
{
	return WinnerText ? WinnerText->GetText() : FText::GetEmpty();
}

TArray<FText> UDoEResultWidget::GetShownRow(int32 Row) const
{
	TArray<FText> Cells;
	if (ResultGrid)
	{
		// Cells were added left to right.
		for (const UWidget* Child : ResultGrid->GetAllChildren())
		{
			const UTextBlock* Text = Cast<UTextBlock>(Child);
			const UGridSlot* CellSlot = Cast<UGridSlot>(Child->Slot);
			if (Text && CellSlot && CellSlot->GetRow() == Row)
			{
				Cells.Add(Text->GetText());
			}
		}
	}
	return Cells;
}

void UDoEResultWidget::ClickQuit()
{
	OnQuitRequested.Broadcast();
}
