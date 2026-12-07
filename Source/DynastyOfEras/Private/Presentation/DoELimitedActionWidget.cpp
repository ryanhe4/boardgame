#include "Presentation/DoELimitedActionWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"

FText UDoELimitedActionWidget::GetLimitedActionText(const TCHAR* Key)
{
	return DoE::Presentation::FromStringTableFile(TEXT("DoELimitedAction"), TEXT("Localization/StringTables/LimitedAction.csv"), Key);
}

void UDoELimitedActionWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (!PendingText && !TakeButton && WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	const TPair<UButton*, FName> Clicks[] = {
		{ TakeButton, GET_FUNCTION_NAME_CHECKED(UDoELimitedActionWidget, ClickTake) },
		{ DeclineButton, GET_FUNCTION_NAME_CHECKED(UDoELimitedActionWidget, ClickDecline) } };
	DoE::Presentation::BindClicks(*this, Clicks);
	RefreshComposer();
}

void UDoELimitedActionWidget::BuildDefaultLayout()
{
	// No Widget Blueprint layout: a box near the top middle of the screen, below where the Free Action panel sits.
	UVerticalBox* Column = BuildDefaultFrame(false, 220.f);
	PendingText = AddTextLine(*Column);
	UHorizontalBox* Row = AddButtonRow(*Column);
	TakeButton = DoE::Presentation::AddTextButton(*WidgetTree, *Row, GetLimitedActionText(TEXT("Button.Take")));
	DeclineButton = DoE::Presentation::AddTextButton(*WidgetTree, *Row, GetLimitedActionText(TEXT("Button.Decline")));
}

bool UDoELimitedActionWidget::ShouldShowPanel() const
{
	return ActionComposer && !ActionComposer->GetLimitedActionPlaces().IsEmpty();
}

void UDoELimitedActionWidget::RefreshPanel(bool bShown)
{
	if (PendingText)
	{
		FFormatNamedArguments Arguments;
		Arguments.Add(TEXT("Count"), bShown ? ActionComposer->GetLimitedActionPlaces().Num() : 0);
		PendingText->SetText(bShown ? FText::Format(GetLimitedActionText(TEXT("Pending")), Arguments) : FText::GetEmpty());
	}
	const FDoEComposerOption Off = FDoEComposerOption::Off();
	const int32 Next = bShown ? GetNextPlace() : 0;
	DoE::Presentation::ShowOption(TakeButton, Next != 0 ? ActionComposer->GetLimitedActionOption(Next) : Off,
		bShown && ActionComposer->GetChosenLimitedAction() != 0);
	DoE::Presentation::ShowOption(DeclineButton, bShown ? ActionComposer->GetDeclineLimitedActionOption() : Off);
}

int32 UDoELimitedActionWidget::GetNextPlace() const
{
	const TArray<int32> Places = ActionComposer ? ActionComposer->GetLimitedActionPlaces() : TArray<int32>();
	if (Places.IsEmpty())
	{
		return 0;
	}
	const int32 Chosen = Places.IndexOfByKey(ActionComposer->GetChosenLimitedAction());
	return Places[Chosen == INDEX_NONE ? 0 : (Chosen + 1) % Places.Num()];
}

FText UDoELimitedActionWidget::GetShownPendingText() const
{
	return PendingText ? PendingText->GetText() : FText::GetEmpty();
}

bool UDoELimitedActionWidget::IsTakeEnabled() const
{
	return TakeButton && TakeButton->GetIsEnabled();
}

bool UDoELimitedActionWidget::IsDeclineEnabled() const
{
	return DeclineButton && DeclineButton->GetIsEnabled();
}

void UDoELimitedActionWidget::ClickTake()
{
	if (const int32 Next = GetNextPlace())
	{
		ActionComposer->ChooseLimitedAction(Next);
	}
}

void UDoELimitedActionWidget::ClickDecline()
{
	if (ActionComposer)
	{
		ActionComposer->DeclineLimitedAction();
	}
}
