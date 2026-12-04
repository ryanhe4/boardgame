#include "Presentation/DoETechnologyChoiceWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"

void UDoETechnologyButton::SetTechnology(FName InTechnologyId)
{
	TechnologyId = InTechnologyId;
	OnClicked.AddUniqueDynamic(this, &UDoETechnologyButton::HandleClicked);
}

void UDoETechnologyButton::HandleClicked()
{
	OnTechnologyClicked.ExecuteIfBound(TechnologyId);
}

FText UDoETechnologyChoiceWidget::GetTechnologyText(const TCHAR* Key)
{
	return DoE::Presentation::FromStringTableFile(TEXT("DoETechnologyChoice"), TEXT("Localization/StringTables/TechnologyChoice.csv"), Key);
}

void UDoETechnologyChoiceWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (!TitleText && !TechnologyBox && WidgetTree && !WidgetTree->RootWidget)
	{
		BuildDefaultLayout();
	}
	const TPair<UButton*, FName> Clicks[] = { { ConfirmButton, GET_FUNCTION_NAME_CHECKED(UDoETechnologyChoiceWidget, HandleConfirmClicked) } };
	DoE::Presentation::BindClicks(*this, Clicks);
	if (TimeoutText)
	{
		TimeoutText->SetText(GetTechnologyText(TEXT("TimeoutNotice")));
	}
	RefreshComposer();
}

void UDoETechnologyChoiceWidget::BuildDefaultLayout()
{
	// No Widget Blueprint layout: a box in the middle of the screen.
	UVerticalBox* Column = BuildDefaultFrame(true);
	TitleText = AddTextLine(*Column);
	TechnologyBox = AddButtonRow(*Column);
	TimeoutText = AddTextLine(*Column);
	ConfirmButton = DoE::Presentation::AddTextButton(*WidgetTree, *AddButtonRow(*Column), UDoEActionComposer::GetComposerText(TEXT("Button.Confirm")));
	ReasonText = AddTextLine(*Column);
}

UDoETechnologyButton* UDoETechnologyChoiceWidget::FindTechnologyButton(FName TechnologyId) const
{
	for (UDoETechnologyButton* Button : TechnologyButtons)
	{
		if (Button && Button->GetTechnology() == TechnologyId)
		{
			return Button;
		}
	}
	return nullptr;
}

void UDoETechnologyChoiceWidget::RebuildTechnologyButtons(const TArray<FName>& Shown)
{
	if (GetShownTechnologies() == Shown || !TechnologyBox || !WidgetTree)
	{
		return;
	}
	TechnologyBox->ClearChildren();
	TechnologyButtons.Reset();
	for (const FName TechnologyId : Shown)
	{
		UDoETechnologyButton* Button = WidgetTree->ConstructWidget<UDoETechnologyButton>(UDoETechnologyButton::StaticClass());
		Button->SetTechnology(TechnologyId);
		Button->OnTechnologyClicked.BindUObject(this, &UDoETechnologyChoiceWidget::ClickTechnology);
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Label->SetText(ActionComposer ? ActionComposer->GetTechnologyName(TechnologyId) : FText::FromName(TechnologyId));
		Button->AddChild(Label);
		TechnologyBox->AddChildToHorizontalBox(Button)->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
		TechnologyButtons.Add(Button);
	}
}

void UDoETechnologyChoiceWidget::RefreshPanel(bool bShown)
{
	const UDoEActionComposer* Composer = ActionComposer;
	RebuildTechnologyButtons(bShown && Composer ? Composer->GetTechnologiesShown() : TArray<FName>());
	if (TitleText)
	{
		FFormatNamedArguments Arguments;
		Arguments.Add(TEXT("Count"), bShown ? Composer->GetTechnologiesLeftToChoose() : 0);
		TitleText->SetText(bShown ? FText::Format(GetTechnologyText(TEXT("Title")), Arguments) : FText::GetEmpty());
	}
	for (UDoETechnologyButton* Button : TechnologyButtons)
	{
		const FName TechnologyId = Button->GetTechnology();
		FDoEComposerOption Option = Composer ? Composer->GetTechnologyOption(TechnologyId) : FDoEComposerOption::Off();
		DoE::Presentation::ShowOption(Button, Option, Composer && Composer->GetChosenTechnology() == TechnologyId);
		if (Option.bEnabled && Composer)
		{
			// An on button's tooltip says what the Technology does.
			Button->SetToolTipText(Composer->GetTechnologyDescription(TechnologyId));
		}
	}
	RefreshConfirm(ConfirmButton, ReasonText, bShown);
}

TArray<FName> UDoETechnologyChoiceWidget::GetShownTechnologies() const
{
	TArray<FName> Shown;
	for (const UDoETechnologyButton* Button : TechnologyButtons)
	{
		Shown.Add(Button->GetTechnology());
	}
	return Shown;
}

bool UDoETechnologyChoiceWidget::IsTechnologyEnabled(FName TechnologyId) const
{
	const UDoETechnologyButton* Button = FindTechnologyButton(TechnologyId);
	return Button && Button->GetIsEnabled();
}

FText UDoETechnologyChoiceWidget::GetShownTechnologyReason(FName TechnologyId) const
{
	const UDoETechnologyButton* Button = FindTechnologyButton(TechnologyId);
	return Button && !Button->GetIsEnabled() ? Button->GetToolTipText() : FText::GetEmpty();
}

FText UDoETechnologyChoiceWidget::GetShownTitle() const
{
	return TitleText ? TitleText->GetText() : FText::GetEmpty();
}

FText UDoETechnologyChoiceWidget::GetShownTimeoutNotice() const
{
	return TimeoutText ? TimeoutText->GetText() : FText::GetEmpty();
}

FText UDoETechnologyChoiceWidget::GetShownReason() const
{
	return ReasonText ? ReasonText->GetText() : FText::GetEmpty();
}

void UDoETechnologyChoiceWidget::ClickTechnology(FName TechnologyId)
{
	if (ActionComposer)
	{
		ActionComposer->ChooseTechnology(TechnologyId);
	}
}
