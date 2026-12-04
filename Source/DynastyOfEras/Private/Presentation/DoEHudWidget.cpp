#include "Presentation/DoEHudWidget.h"

#include "AbilitySystemComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "Game/DoEGameState.h"
#include "Game/DoEPlayerState.h"
#include "GameFramework/PlayerController.h"
#include "GAS/DoEAttributeSet.h"
#include "Internationalization/StringTable.h"
#include "Internationalization/StringTableRegistry.h"
#include "Data/DoEBarbarianDefinition.h"
#include "Data/DoETechnologyDefinition.h"
#include "Data/DoETileDefinition.h"
#include "Rules/DoETechnologies.h"
#include "Presentation/DoEBoardLooks.h"

namespace
{
	constexpr EDoEHudStat AllStats[] = { EDoEHudStat::Food, EDoEHudStat::Materials, EDoEHudStat::Luxuries, EDoEHudStat::Gold,
		EDoEHudStat::Population, EDoEHudStat::VictoryPoints };

	const FLinearColor HoldingSlotColor(0.15f, 0.15f, 0.2f, 0.85f);
	/** The action composer's chosen slot: the gold of the turn marker on the portrait bar. */
	const FLinearColor ChosenHoldingSlotColor(0.85f, 0.65f, 0.15f, 0.95f);
}

FText UDoEHudWidget::FromHudStringTable(const TCHAR* Key)
{
	static const FName HudStringTable(TEXT("DoEHud"));
	if (!FStringTableRegistry::Get().FindStringTable(HudStringTable).IsValid())
	{
		LOCTABLE_FROMFILE_GAME("DoEHud", "DoEHud", "Localization/StringTables/Hud.csv");
	}
	return FText::FromStringTable(HudStringTable, Key);
}

void UDoEHoldingSlotButton::SetSlot(int32 InSlotIndex)
{
	SlotIndex = InSlotIndex;
	OnClicked.AddUniqueDynamic(this, &UDoEHoldingSlotButton::HandleClicked);
}

void UDoEHoldingSlotButton::HandleClicked()
{
	OnSlotClicked.ExecuteIfBound(SlotIndex);
}

FGameplayAttribute UDoEHudWidget::GetStatAttribute(EDoEHudStat Stat)
{
	switch (Stat)
	{
	case EDoEHudStat::Food: return UDoEAttributeSet::GetFoodAttribute();
	case EDoEHudStat::Materials: return UDoEAttributeSet::GetMaterialsAttribute();
	case EDoEHudStat::Luxuries: return UDoEAttributeSet::GetLuxuriesAttribute();
	case EDoEHudStat::Gold: return UDoEAttributeSet::GetGoldAttribute();
	case EDoEHudStat::Population: return UDoEAttributeSet::GetPopulationAttribute();
	case EDoEHudStat::VictoryPoints: return UDoEAttributeSet::GetVictoryPointsAttribute();
	}
	return FGameplayAttribute();
}

FText UDoEHudWidget::GetStatFormat(EDoEHudStat Stat)
{
	switch (Stat)
	{
	case EDoEHudStat::Food: return FromHudStringTable(TEXT("Stat.Food"));
	case EDoEHudStat::Materials: return FromHudStringTable(TEXT("Stat.Materials"));
	case EDoEHudStat::Luxuries: return FromHudStringTable(TEXT("Stat.Luxuries"));
	case EDoEHudStat::Gold: return FromHudStringTable(TEXT("Stat.Gold"));
	case EDoEHudStat::Population: return FromHudStringTable(TEXT("Stat.Population"));
	case EDoEHudStat::VictoryPoints: return FromHudStringTable(TEXT("Stat.VictoryPoints"));
	}
	return FText::GetEmpty();
}

void UDoEHudWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (!TurnTimerText && !FoodText && !HoldingAreaBox && WidgetTree && !WidgetTree->RootWidget)
	{
		// No Widget Blueprint layout: a column at the top right of the screen, below the portrait bar.
		UVerticalBox* Root = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;
		const auto AddRow = [Root](UWidget* Row, float Top)
		{
			UVerticalBoxSlot* RowSlot = Root->AddChildToVerticalBox(Row);
			RowSlot->SetHorizontalAlignment(HAlign_Right);
			RowSlot->SetPadding(FMargin(24.f, Top, 24.f, 4.f));
		};
		TurnTimerText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TurnTimerText"));
		AddRow(TurnTimerText, 64.f);
		for (const EDoEHudStat Stat : AllStats)
		{
			UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			switch (Stat)
			{
			case EDoEHudStat::Food: FoodText = Text; break;
			case EDoEHudStat::Materials: MaterialsText = Text; break;
			case EDoEHudStat::Luxuries: LuxuriesText = Text; break;
			case EDoEHudStat::Gold: GoldText = Text; break;
			case EDoEHudStat::Population: PopulationText = Text; break;
			case EDoEHudStat::VictoryPoints: VictoryPointsText = Text; break;
			}
			AddRow(Text, 0.f);
		}
		MilitaryText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("MilitaryText"));
		AddRow(MilitaryText, 0.f);
		BarbarianCardText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("BarbarianCardText"));
		AddRow(BarbarianCardText, 8.f);
		BarbarianStrikeText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("BarbarianStrikeText"));
		BarbarianStrikeText->SetAutoWrapText(true);
		AddRow(BarbarianStrikeText, 0.f);
		ScienceText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ScienceText"));
		AddRow(ScienceText, 0.f);
		TechnologiesText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TechnologiesText"));
		AddRow(TechnologiesText, 0.f);
		HoldingAreaBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("HoldingAreaBox"));
		AddRow(HoldingAreaBox, 8.f);
		StockpileBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("StockpileBox"));
		AddRow(StockpileBox, 4.f);
	}
	// Bound here as well as in NativeConstruct, so the HUD reads the values even before it is drawn.
	TryBindViewer();
	TryBindGameState();
	RefreshTurnTimer();
}

void UDoEHudWidget::NativeConstruct()
{
	Super::NativeConstruct();
	TryBindViewer();
	TryBindGameState();
}

void UDoEHudWidget::NativeDestruct()
{
	UnbindViewer();
	if (BoundGameState)
	{
		BoundGameState->OnProgressChanged.RemoveDynamic(this, &UDoEHudWidget::HandleProgressChanged);
		BoundGameState->OnBarbariansStruck.RemoveDynamic(this, &UDoEHudWidget::HandleBarbariansStruck);
		BoundGameState = nullptr;
	}
	Super::NativeDestruct();
}

void UDoEHudWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!Viewer)
	{
		// On a client the viewer's PlayerState can arrive after the widget.
		TryBindViewer();
	}
	if (!BoundGameState)
	{
		TryBindGameState();
	}
	RefreshTurnTimer();
}

bool UDoEHudWidget::TryBindViewer()
{
	if (Viewer)
	{
		return true;
	}
	const APlayerController* Controller = GetOwningPlayer();
	ADoEPlayerState* Player = Controller ? Controller->GetPlayerState<ADoEPlayerState>() : nullptr;
	UAbilitySystemComponent* Asc = Player ? Player->GetAbilitySystemComponent() : nullptr;
	if (!Asc)
	{
		return false;
	}
	Viewer = Player;
	for (const EDoEHudStat Stat : AllStats)
	{
		const FGameplayAttribute Attribute = GetStatAttribute(Stat);
		StatHandles.Emplace(Attribute, Asc->GetGameplayAttributeValueChangeDelegate(Attribute).AddWeakLambda(this,
			[this](const FOnAttributeChangeData&) { RefreshStats(); }));
	}
	Viewer->OnHoldingAreaChanged.AddDynamic(this, &UDoEHudWidget::HandleHoldingAreaChanged);
	Viewer->OnStockpileChanged.AddDynamic(this, &UDoEHudWidget::HandleStockpileChanged);
	Viewer->OnTerritoryChanged.AddDynamic(this, &UDoEHudWidget::HandleTerritoryChanged);
	Viewer->OnTechnologiesChanged.AddDynamic(this, &UDoEHudWidget::HandleTechnologiesChanged);
	RefreshStats();
	RefreshMilitary();
	RefreshTechnologies();
	RefreshHoldingArea();
	RefreshStockpile();
	return true;
}

void UDoEHudWidget::UnbindViewer()
{
	if (UAbilitySystemComponent* Asc = Viewer ? Viewer->GetAbilitySystemComponent() : nullptr)
	{
		for (const TPair<FGameplayAttribute, FDelegateHandle>& Handle : StatHandles)
		{
			Asc->GetGameplayAttributeValueChangeDelegate(Handle.Key).Remove(Handle.Value);
		}
	}
	if (Viewer)
	{
		Viewer->OnHoldingAreaChanged.RemoveDynamic(this, &UDoEHudWidget::HandleHoldingAreaChanged);
		Viewer->OnStockpileChanged.RemoveDynamic(this, &UDoEHudWidget::HandleStockpileChanged);
		Viewer->OnTerritoryChanged.RemoveDynamic(this, &UDoEHudWidget::HandleTerritoryChanged);
		Viewer->OnTechnologiesChanged.RemoveDynamic(this, &UDoEHudWidget::HandleTechnologiesChanged);
	}
	StatHandles.Reset();
	// Cleared so a widget added again binds again.
	Viewer = nullptr;
}

void UDoEHudWidget::RefreshStats()
{
	const UAbilitySystemComponent* Asc = Viewer ? Viewer->GetAbilitySystemComponent() : nullptr;
	if (!Asc)
	{
		return;
	}
	for (const EDoEHudStat Stat : AllStats)
	{
		int32& Shown = ShownStats[static_cast<int32>(Stat)];
		Shown = FMath::RoundToInt32(Asc->GetNumericAttribute(GetStatAttribute(Stat)));
		if (UTextBlock* Text = GetStatTextBlock(Stat))
		{
			FFormatNamedArguments Arguments;
			Arguments.Add(TEXT("Value"), Shown);
			Text->SetText(FText::Format(GetStatFormat(Stat), Arguments));
		}
	}
}

void UDoEHudWidget::HandleHoldingAreaChanged(ADoEPlayerState* Player)
{
	RefreshHoldingArea();
}

void UDoEHudWidget::HandleTerritoryChanged(ADoEPlayerState* Player)
{
	RefreshMilitary();
	// The Science comes with the Territory.
	RefreshTechnologies();
}

void UDoEHudWidget::HandleTechnologiesChanged(ADoEPlayerState* Player)
{
	RefreshTechnologies();
}

void UDoEHudWidget::RefreshTechnologies()
{
	if (!Viewer)
	{
		return;
	}
	ShownTechnologies = Viewer->GetLearnedTechnologies();
	const TOptional<int32> ToNext = DoE::Rules::ScienceToNextThreshold(Viewer->GetScience());
	ShownScienceToNext = ToNext.Get(0);
	if (ScienceText)
	{
		// Science earns Technologies, not Victory Points (ADR-0009): the line says so.
		FFormatNamedArguments Arguments;
		Arguments.Add(TEXT("Science"), Viewer->GetScience());
		Arguments.Add(TEXT("Left"), ShownScienceToNext);
		ScienceText->SetText(FText::Format(FromHudStringTable(ToNext.IsSet() ? TEXT("Stat.Science") : TEXT("Stat.ScienceAllReached")), Arguments));
	}
	if (TechnologiesText)
	{
		TArray<FString> Names;
		for (const FName TechnologyId : ShownTechnologies)
		{
			const UDoETechnologyDefinition* Definition = DoE::Presentation::FindTechnologyDefinition(this, TechnologyId);
			if (!Definition)
			{
				if (const IDoEActionHost* Host = Viewer->GetActionHost())
				{
					Definition = Host->FindTechnologyDefinition(TechnologyId);
				}
			}
			Names.Add(Definition && !Definition->DisplayName.IsEmpty() ? Definition->DisplayName.ToString() : TechnologyId.ToString());
		}
		FFormatNamedArguments Arguments;
		Arguments.Add(TEXT("Names"), FText::FromString(FString::Join(Names, TEXT(", "))));
		TechnologiesText->SetText(Names.IsEmpty() ? FromHudStringTable(TEXT("Technologies.None"))
			: FText::Format(FromHudStringTable(TEXT("Technologies.Learned")), Arguments));
	}
}

FText UDoEHudWidget::GetTechnologiesText() const
{
	return TechnologiesText ? TechnologiesText->GetText() : FText::GetEmpty();
}

FText UDoEHudWidget::GetScienceText() const
{
	return ScienceText ? ScienceText->GetText() : FText::GetEmpty();
}

void UDoEHudWidget::RefreshMilitary()
{
	if (!Viewer)
	{
		return;
	}
	ShownMilitary = Viewer->GetMilitary();
	if (MilitaryText)
	{
		FFormatNamedArguments Arguments;
		Arguments.Add(TEXT("Value"), ShownMilitary);
		MilitaryText->SetText(FText::Format(FromHudStringTable(TEXT("Stat.Military")), Arguments));
	}
}

FText UDoEHudWidget::GetMilitaryText() const
{
	return MilitaryText ? MilitaryText->GetText() : FText::GetEmpty();
}

bool UDoEHudWidget::TryBindGameState()
{
	if (BoundGameState)
	{
		return true;
	}
	const UWorld* World = GetWorld();
	ADoEGameState* GameState = World ? World->GetGameState<ADoEGameState>() : nullptr;
	if (!GameState)
	{
		return false;
	}
	BoundGameState = GameState;
	BoundGameState->OnProgressChanged.AddDynamic(this, &UDoEHudWidget::HandleProgressChanged);
	BoundGameState->OnBarbariansStruck.AddDynamic(this, &UDoEHudWidget::HandleBarbariansStruck);
	RefreshBarbarians();
	return true;
}

void UDoEHudWidget::HandleProgressChanged()
{
	RefreshBarbarians();
}

void UDoEHudWidget::HandleBarbariansStruck()
{
	RefreshBarbarians();
}

FText UDoEHudWidget::GetBarbarianDisplayName(const UDoEBarbarianDefinition& Card)
{
	return Card.DisplayName.IsEmpty() ? FText::FromName(Card.GetBarbarianId()) : Card.DisplayName;
}

FText UDoEHudWidget::FormatBarbarianLoss(int32 Gold, int32 Food, int32 Materials, int32 Luxuries, int32 VictoryPoints)
{
	const TPair<const TCHAR*, int32> Parts[] = {
		{ TEXT("Stat.Gold"), Gold },
		{ TEXT("Stat.Food"), Food },
		{ TEXT("Stat.Materials"), Materials },
		{ TEXT("Stat.Luxuries"), Luxuries },
		{ TEXT("Stat.VictoryPoints"), VictoryPoints },
	};
	TArray<FText> Shown;
	for (const TPair<const TCHAR*, int32>& Part : Parts)
	{
		if (Part.Value > 0)
		{
			FFormatNamedArguments Arguments;
			Arguments.Add(TEXT("Value"), Part.Value);
			Shown.Add(FText::Format(FromHudStringTable(Part.Key), Arguments));
		}
	}
	return Shown.IsEmpty() ? FromHudStringTable(TEXT("Barbarian.NothingLost")) : FText::Join(FText::FromString(TEXT(", ")), Shown);
}

void UDoEHudWidget::RefreshBarbarians()
{
	if (!BoundGameState)
	{
		return;
	}
	if (BarbarianCardText)
	{
		const UDoEBarbarianDefinition* Card = BoundGameState->GetProgress().BarbarianCard;
		FText Text;
		if (Card)
		{
			FFormatNamedArguments Arguments;
			Arguments.Add(TEXT("Card"), GetBarbarianDisplayName(*Card));
			Arguments.Add(TEXT("Penalty"), FormatBarbarianLoss(Card->GoldLoss, Card->FoodLoss, Card->MaterialsLoss, Card->LuxuriesLoss,
				Card->VictoryPointsLoss));
			Text = FText::Format(FromHudStringTable(TEXT("Barbarian.Card")), Arguments);
		}
		BarbarianCardText->SetText(Text);
	}
	if (BarbarianStrikeText)
	{
		const FDoEBarbarianStrike& Strike = BoundGameState->GetBarbarianStrike();
		FText Text;
		if (Strike.Card && !Strike.Losses.IsEmpty())
		{
			TArray<FText> Losses;
			for (const FDoEBarbarianLoss& Loss : Strike.Losses)
			{
				FFormatNamedArguments LossArguments;
				LossArguments.Add(TEXT("Name"), FText::FromString(Loss.Player ? Loss.Player->GetPlayerName() : FString()));
				LossArguments.Add(TEXT("Loss"), FormatBarbarianLoss(Loss.Gold, Loss.Food, Loss.Materials, Loss.Luxuries, Loss.VictoryPoints));
				Losses.Add(FText::Format(FromHudStringTable(TEXT("Barbarian.Loss")), LossArguments));
			}
			FFormatNamedArguments Arguments;
			Arguments.Add(TEXT("Card"), GetBarbarianDisplayName(*Strike.Card));
			Arguments.Add(TEXT("Losses"), FText::Join(FText::FromString(TEXT(" / ")), Losses));
			Text = FText::Format(FromHudStringTable(TEXT("Barbarian.Strike")), Arguments);
		}
		BarbarianStrikeText->SetText(Text);
	}
}

FText UDoEHudWidget::GetBarbarianCardText() const
{
	return BarbarianCardText ? BarbarianCardText->GetText() : FText::GetEmpty();
}

FText UDoEHudWidget::GetBarbarianStrikeText() const
{
	return BarbarianStrikeText ? BarbarianStrikeText->GetText() : FText::GetEmpty();
}

void UDoEHudWidget::HandleStockpileChanged(ADoEPlayerState* Player)
{
	RefreshStockpile();
}

void UDoEHudWidget::RefreshStockpile()
{
	if (!Viewer)
	{
		return;
	}
	ShownStockpile = Viewer->GetStockpileSlots();
	if (!StockpileBox || !WidgetTree)
	{
		return;
	}
	if (StockpileTexts.Num() != ShownStockpile.Num())
	{
		StockpileBox->ClearChildren();
		StockpileTexts.Reset();
		for (int32 SlotIndex = 1; SlotIndex <= ShownStockpile.Num(); ++SlotIndex)
		{
			UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			StockpileBox->AddChildToHorizontalBox(Text)->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
			StockpileTexts.Add(Text);
		}
	}
	for (int32 SlotIndex = 1; SlotIndex <= ShownStockpile.Num(); ++SlotIndex)
	{
		StockpileTexts[SlotIndex - 1]->SetText(FormatStockpileSlot(this, SlotIndex, ShownStockpile[SlotIndex - 1]));
	}
}

FDoEStockpileSlot UDoEHudWidget::GetShownStockpileSlot(int32 SlotIndex) const
{
	return ShownStockpile.IsValidIndex(SlotIndex - 1) ? ShownStockpile[SlotIndex - 1] : FDoEStockpileSlot();
}

FText UDoEHudWidget::GetStockpileSlotText(int32 SlotIndex) const
{
	return StockpileTexts.IsValidIndex(SlotIndex - 1) ? StockpileTexts[SlotIndex - 1]->GetText() : FText::GetEmpty();
}

FText UDoEHudWidget::FormatStockpileSlot(const UObject* WorldContext, int32 SlotIndex, const FDoEStockpileSlot& Slot)
{
	FFormatNamedArguments Arguments;
	Arguments.Add(TEXT("Slot"), SlotIndex);
	if (Slot.Count <= 0)
	{
		return FText::Format(FromHudStringTable(TEXT("Stockpile.Empty")), Arguments);
	}
	Arguments.Add(TEXT("Ware"), FormatWare(WorldContext, Slot.WareType, Slot.Number, Slot.Count));
	return FText::Format(FromHudStringTable(TEXT("Stockpile.Slot")), Arguments);
}

FText UDoEHudWidget::FormatWare(const UObject* WorldContext, FName WareType, int32 Number, int32 Count)
{
	FFormatNamedArguments Arguments;
	Arguments.Add(TEXT("Ware"), DoE::Presentation::GetWareDisplayName(WorldContext, WareType));
	Arguments.Add(TEXT("Number"), Number);
	if (Count <= 0)
	{
		return FText::Format(FromHudStringTable(TEXT("Ware.Name")), Arguments);
	}
	Arguments.Add(TEXT("Count"), Count);
	return FText::Format(FromHudStringTable(TEXT("Ware.Count")), Arguments);
}

void UDoEHudWidget::RefreshHoldingArea()
{
	if (!Viewer)
	{
		return;
	}
	ShownHoldingArea = Viewer->GetHoldingAreaSlots();
	if (!HoldingAreaBox || !WidgetTree)
	{
		return;
	}
	if (HoldingSlotButtons.Num() != ShownHoldingArea.Num())
	{
		HoldingAreaBox->ClearChildren();
		HoldingSlotButtons.Reset();
		for (int32 SlotIndex = 1; SlotIndex <= ShownHoldingArea.Num(); ++SlotIndex)
		{
			UDoEHoldingSlotButton* Button = WidgetTree->ConstructWidget<UDoEHoldingSlotButton>(UDoEHoldingSlotButton::StaticClass());
			Button->SetSlot(SlotIndex);
			Button->OnSlotClicked.BindUObject(this, &UDoEHudWidget::ClickHoldingAreaSlot);
			Button->AddChild(WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass()));
			HoldingAreaBox->AddChildToHorizontalBox(Button)->SetPadding(FMargin(4.f, 0.f, 0.f, 0.f));
			HoldingSlotButtons.Add(Button);
		}
	}
	for (int32 SlotIndex = 1; SlotIndex <= ShownHoldingArea.Num(); ++SlotIndex)
	{
		if (UTextBlock* Text = Cast<UTextBlock>(HoldingSlotButtons[SlotIndex - 1]->GetChildAt(0)))
		{
			const FName Tile = ShownHoldingArea[SlotIndex - 1];
			FFormatNamedArguments Arguments;
			Arguments.Add(TEXT("Slot"), SlotIndex);
			Arguments.Add(TEXT("Tile"), GetTileDisplayName(Tile));
			Text->SetText(FText::Format(FromHudStringTable(Tile.IsNone() ? TEXT("HoldingArea.Empty") : TEXT("HoldingArea.Slot")), Arguments));
		}
	}
	RefreshChosenHoldingAreaSlot();
}

FText UDoEHudWidget::GetTileDisplayName(FName TileId) const
{
	const UDoETileDefinition* Definition = DoE::Presentation::FindTileDefinition(this, TileId);
	return Definition && !Definition->DisplayName.IsEmpty() ? Definition->DisplayName : FText::FromName(TileId);
}

void UDoEHudWidget::SetChosenHoldingAreaSlot(int32 SlotIndex)
{
	ChosenHoldingAreaSlot = SlotIndex;
	RefreshChosenHoldingAreaSlot();
}

FLinearColor UDoEHudWidget::GetHoldingAreaSlotColor(int32 SlotIndex) const
{
	return HoldingSlotButtons.IsValidIndex(SlotIndex - 1) ? HoldingSlotButtons[SlotIndex - 1]->GetBackgroundColor() : FLinearColor::Transparent;
}

void UDoEHudWidget::RefreshChosenHoldingAreaSlot()
{
	for (int32 SlotIndex = 1; SlotIndex <= HoldingSlotButtons.Num(); ++SlotIndex)
	{
		HoldingSlotButtons[SlotIndex - 1]->SetBackgroundColor(SlotIndex == ChosenHoldingAreaSlot ? ChosenHoldingSlotColor : HoldingSlotColor);
	}
}

UTextBlock* UDoEHudWidget::GetStatTextBlock(EDoEHudStat Stat) const
{
	switch (Stat)
	{
	case EDoEHudStat::Food: return FoodText;
	case EDoEHudStat::Materials: return MaterialsText;
	case EDoEHudStat::Luxuries: return LuxuriesText;
	case EDoEHudStat::Gold: return GoldText;
	case EDoEHudStat::Population: return PopulationText;
	case EDoEHudStat::VictoryPoints: return VictoryPointsText;
	}
	return nullptr;
}

int32 UDoEHudWidget::GetShownStat(EDoEHudStat Stat) const
{
	const int32 Index = static_cast<int32>(Stat);
	return Index >= 0 && Index < NumStats ? ShownStats[Index] : 0;
}

FText UDoEHudWidget::GetStatText(EDoEHudStat Stat) const
{
	const UTextBlock* Text = GetStatTextBlock(Stat);
	return Text ? Text->GetText() : FText::GetEmpty();
}

FName UDoEHudWidget::GetShownHoldingAreaTile(int32 SlotIndex) const
{
	return ShownHoldingArea.IsValidIndex(SlotIndex - 1) ? ShownHoldingArea[SlotIndex - 1] : NAME_None;
}

FText UDoEHudWidget::GetHoldingAreaSlotText(int32 SlotIndex) const
{
	const UTextBlock* Text = HoldingSlotButtons.IsValidIndex(SlotIndex - 1) ? Cast<UTextBlock>(HoldingSlotButtons[SlotIndex - 1]->GetChildAt(0)) : nullptr;
	return Text ? Text->GetText() : FText::GetEmpty();
}

void UDoEHudWidget::ClickHoldingAreaSlot(int32 SlotIndex)
{
	if (ShownHoldingArea.IsValidIndex(SlotIndex - 1))
	{
		OnHoldingAreaSlotPicked.Broadcast(SlotIndex);
	}
}

int32 UDoEHudWidget::GetShownTurnSeconds() const
{
	const UWorld* World = GetWorld();
	const ADoEGameState* GameState = World ? World->GetGameState<ADoEGameState>() : nullptr;
	return GameState ? FMath::CeilToInt32(GameState->GetTurnSecondsRemaining()) : 0;
}

void UDoEHudWidget::RefreshTurnTimer()
{
	const int32 Seconds = GetShownTurnSeconds();
	if (!TurnTimerText || Seconds == DrawnTurnSeconds)
	{
		return;
	}
	DrawnTurnSeconds = Seconds;
	FFormatNamedArguments Arguments;
	Arguments.Add(TEXT("Seconds"), Seconds);
	TurnTimerText->SetText(FText::Format(FromHudStringTable(TEXT("TurnTimer")), Arguments));
}

FText UDoEHudWidget::GetTurnTimerText() const
{
	return TurnTimerText ? TurnTimerText->GetText() : FText::GetEmpty();
}