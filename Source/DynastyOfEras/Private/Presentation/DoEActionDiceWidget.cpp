#include "Presentation/DoEActionDiceWidget.h"

#include "AbilitySystemComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Game/DoEPlayerState.h"
#include "Presentation/DoEBoardView.h"
#include "GameFramework/PlayerController.h"
#include "GAS/DoEAttributeSet.h"
#include "Internationalization/StringTable.h"
#include "Internationalization/StringTableRegistry.h"

namespace
{
	/** The Korean String Table for the panel, read from a CSV in Content so it needs no asset. */
	const FName DiceStringTable(TEXT("DoEActionDice"));

	FText FromDiceStringTable(const TCHAR* Key)
	{
		if (!FStringTableRegistry::Get().FindStringTable(DiceStringTable).IsValid())
		{
			LOCTABLE_FROMFILE_GAME("DoEActionDice", "DoEActionDice", "Localization/StringTables/ActionDice.csv");
		}
		return FText::FromStringTable(DiceStringTable, Key);
	}
}

void UDoEActionDiceWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (!Die1Text && !Die2Text && WidgetTree && !WidgetTree->RootWidget)
	{
		// No Widget Blueprint layout: a column at the bottom left of the screen.
		UVerticalBox* Root = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;
		// Fills the screen above the dice, pushing them to the bottom.
		USpacer* Spacer = WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass());
		Root->AddChildToVerticalBox(Spacer)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		for (TObjectPtr<UTextBlock> UDoEActionDiceWidget::* const DieText : DieTexts)
		{
			this->*DieText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			UVerticalBoxSlot* TextSlot = Root->AddChildToVerticalBox(this->*DieText);
			TextSlot->SetHorizontalAlignment(HAlign_Left);
			TextSlot->SetPadding(FMargin(24.f, 0.f, 24.f, 12.f));
		}
	}
	// Shown from the start until Roll Gathering (#107) decides when it appears.
	ShowActionDice();
	// Bound here as well as in NativeConstruct, so the panel reads the dice even before it is drawn.
	TryBindViewer();
}

void UDoEActionDiceWidget::NativeConstruct()
{
	Super::NativeConstruct();
	TryBindViewer();
}

void UDoEActionDiceWidget::NativeDestruct()
{
	UnbindViewer();
	Super::NativeDestruct();
}

void UDoEActionDiceWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!Viewer)
	{
		// On a client the viewer's PlayerState can arrive after the widget.
		TryBindViewer();
	}
}

bool UDoEActionDiceWidget::TryBindViewer()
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
	for (int32 DieIndex = 1; DieIndex <= DoE::Rules::ActionDicePerPlayer; ++DieIndex)
	{
		const FDoEActionDie Die = UDoEAttributeSet::FindActionDie(DieIndex).GetValue();
		ValueHandles.Emplace(Die.Value, Asc->GetGameplayAttributeValueChangeDelegate(Die.Value).AddWeakLambda(this,
			[this](const FOnAttributeChangeData&) { Refresh(); }));
		UsedHandles.Emplace(Die.UsedTag, Asc->RegisterGameplayTagEvent(Die.UsedTag, EGameplayTagEventType::NewOrRemoved).AddWeakLambda(this,
			[this](const FGameplayTag, int32) { Refresh(); }));
	}
	Refresh();
	return true;
}

void UDoEActionDiceWidget::UnbindViewer()
{
	if (UAbilitySystemComponent* Asc = Viewer ? Viewer->GetAbilitySystemComponent() : nullptr)
	{
		for (const TPair<FGameplayAttribute, FDelegateHandle>& Handle : ValueHandles)
		{
			Asc->GetGameplayAttributeValueChangeDelegate(Handle.Key).Remove(Handle.Value);
		}
		for (const TPair<FGameplayTag, FDelegateHandle>& Handle : UsedHandles)
		{
			Asc->UnregisterGameplayTagEvent(Handle.Value, Handle.Key, EGameplayTagEventType::NewOrRemoved);
		}
	}
	ValueHandles.Reset();
	UsedHandles.Reset();
	// Cleared so a widget added again binds again.
	Viewer = nullptr;
}

void UDoEActionDiceWidget::Refresh()
{
	const UAbilitySystemComponent* Asc = Viewer ? Viewer->GetAbilitySystemComponent() : nullptr;
	if (!Asc)
	{
		return;
	}
	for (int32 DieIndex = 1; DieIndex <= DoE::Rules::ActionDicePerPlayer; ++DieIndex)
	{
		const FDoEActionDie Die = UDoEAttributeSet::FindActionDie(DieIndex).GetValue();
		FShownDie& Shown = ShownActionDice[DieIndex - 1];
		Shown.Value = FMath::RoundToInt32(Asc->GetNumericAttribute(Die.Value));
		Shown.bUsed = Asc->HasMatchingGameplayTag(Die.UsedTag);
		if (UTextBlock* Text = GetDieTextBlock(DieIndex))
		{
			FFormatNamedArguments Arguments;
			Arguments.Add(TEXT("Index"), DieIndex);
			Arguments.Add(TEXT("Value"), Shown.Value);
			Text->SetText(FText::Format(Shown.bUsed ? GetUsedDieFormat() : GetFreeDieFormat(), Arguments));
		}
	}
}

const UDoEActionDiceWidget::FShownDie* UDoEActionDiceWidget::FindShownDie(int32 DieIndex) const
{
	return DieIndex >= 1 && DieIndex <= DoE::Rules::ActionDicePerPlayer ? &ShownActionDice[DieIndex - 1] : nullptr;
}

UTextBlock* UDoEActionDiceWidget::GetDieTextBlock(int32 DieIndex) const
{
	return FindShownDie(DieIndex) ? (this->*DieTexts[DieIndex - 1]).Get() : nullptr;
}

int32 UDoEActionDiceWidget::GetShownDieValue(int32 DieIndex) const
{
	const FShownDie* Shown = FindShownDie(DieIndex);
	return Shown ? Shown->Value : 0;
}

bool UDoEActionDiceWidget::IsShownDieUsed(int32 DieIndex) const
{
	const FShownDie* Shown = FindShownDie(DieIndex);
	return Shown && Shown->bUsed;
}

FText UDoEActionDiceWidget::GetFreeDieFormat()
{
	return FromDiceStringTable(TEXT("ActionDie.Free"));
}

FText UDoEActionDiceWidget::GetUsedDieFormat()
{
	return FromDiceStringTable(TEXT("ActionDie.Used"));
}

FText UDoEActionDiceWidget::GetDieText(int32 DieIndex) const
{
	const UTextBlock* Text = GetDieTextBlock(DieIndex);
	return Text ? Text->GetText() : FText::GetEmpty();
}

void UDoEActionDiceWidget::ShowActionDice()
{
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
}

void UDoEActionDiceWidget::HideActionDice()
{
	SetVisibility(ESlateVisibility::Collapsed);
}

bool UDoEActionDiceWidget::AreActionDiceShown() const
{
	// Read from the property, not the Slate widget, which does not exist until the panel is drawn.
	const ESlateVisibility Shown = GetVisibility();
	return Shown != ESlateVisibility::Collapsed && Shown != ESlateVisibility::Hidden;
}

void UDoEActionDiceWidget::FollowRollGathering(ADoEBoardView* View)
{
	if (FollowedView)
	{
		FollowedView->OnRollGatheringStarted.RemoveDynamic(this, &UDoEActionDiceWidget::HideActionDice);
		FollowedView->OnRollGatheringEnded.RemoveDynamic(this, &UDoEActionDiceWidget::ShowActionDice);
	}
	FollowedView = View;
	if (!View)
	{
		return;
	}
	View->OnRollGatheringStarted.AddDynamic(this, &UDoEActionDiceWidget::HideActionDice);
	View->OnRollGatheringEnded.AddDynamic(this, &UDoEActionDiceWidget::ShowActionDice);
	if (View->IsRollGatheringPlaying())
	{
		HideActionDice();
	}
}
