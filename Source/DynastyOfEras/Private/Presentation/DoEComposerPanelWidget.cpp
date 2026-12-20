#include "Presentation/DoEComposerPanelWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Internationalization/StringTable.h"
#include "Internationalization/StringTableRegistry.h"
#include "Misc/Paths.h"

namespace DoE::Presentation
{
	UButton* AddTextButton(UWidgetTree& Tree, UHorizontalBox& Box, const FText& Label)
	{
		UButton* Button = Tree.ConstructWidget<UButton>(UButton::StaticClass());
		UTextBlock* Text = Tree.ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Text->SetText(Label);
		Button->AddChild(Text);
		Box.AddChildToHorizontalBox(Button)->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
		return Button;
	}

	void BindClicks(UObject& Owner, TConstArrayView<TPair<UButton*, FName>> Bindings)
	{
		for (const TPair<UButton*, FName>& Binding : Bindings)
		{
			if (Binding.Key)
			{
				FScriptDelegate Delegate;
				Delegate.BindUFunction(&Owner, Binding.Value);
				Binding.Key->OnClicked.AddUnique(Delegate);
			}
		}
	}

	void ShowOption(UButton* Button, const FDoEComposerOption& Option, bool bChosen)
	{
		if (Button)
		{
			Button->SetIsEnabled(Option.bEnabled);
			Button->SetToolTipText(UDoEActionComposer::GetOptionReasonText(Option));
			Button->SetBackgroundColor(bChosen ? FLinearColor(1.f, 0.8f, 0.3f) : FLinearColor::White);
		}
	}

	UVerticalBox* BuildFrame(UWidgetTree& Tree, bool bCentered, float TopPadding)
	{
		UVerticalBox* Root = Tree.ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Root"));
		Tree.RootWidget = Root;
		UBorder* Frame = Tree.ConstructWidget<UBorder>(UBorder::StaticClass());
		Frame->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.7f));
		Frame->SetPadding(FMargin(16.f));
		UVerticalBoxSlot* FrameSlot = Root->AddChildToVerticalBox(Frame);
		FrameSlot->SetHorizontalAlignment(HAlign_Center);
		if (bCentered)
		{
			FrameSlot->SetVerticalAlignment(VAlign_Center);
			FrameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}
		else
		{
			FrameSlot->SetVerticalAlignment(VAlign_Top);
			FrameSlot->SetPadding(FMargin(0.f, TopPadding, 0.f, 0.f));
		}
		UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Frame->SetContent(Column);
		return Column;
	}

	FText FromStringTableFile(FName TableId, const TCHAR* CsvPath, const TCHAR* Key)
	{
		if (!FStringTableRegistry::Get().FindStringTable(TableId).IsValid())
		{
			FStringTableRegistry::Get().Internal_LocTableFromFile(TableId, TableId.ToString(), CsvPath, FPaths::ProjectContentDir());
		}
		return FText::FromStringTable(TableId, Key);
	}
}

void UDoEComposerPanelWidget::SetActionComposer(UDoEActionComposer* Composer)
{
	if (ActionComposer)
	{
		ActionComposer->OnChanged.RemoveDynamic(this, &UDoEComposerPanelWidget::RefreshComposer);
	}
	ActionComposer = Composer;
	if (ActionComposer)
	{
		ActionComposer->OnChanged.AddUniqueDynamic(this, &UDoEComposerPanelWidget::RefreshComposer);
	}
	RefreshComposer();
}

bool UDoEComposerPanelWidget::IsPanelShown() const
{
	// Read from the property, not the Slate widget, which does not exist until the panel is drawn.
	const ESlateVisibility Shown = GetVisibility();
	return Shown != ESlateVisibility::Collapsed && Shown != ESlateVisibility::Hidden;
}

void UDoEComposerPanelWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (ActionComposer)
	{
		// On a client the Player and the game can arrive after the panel; the composer fires OnChanged once it binds.
		ActionComposer->TryBind();
	}
}

bool UDoEComposerPanelWidget::ShouldShowPanel() const
{
	return ActionComposer && ActionComposer->GetTask() == GetPanelTask();
}

void UDoEComposerPanelWidget::RefreshComposer()
{
	const bool bShown = ShouldShowPanel();
	SetVisibility(bShown ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	RefreshPanel(bShown);
}

UVerticalBox* UDoEComposerPanelWidget::BuildDefaultFrame(bool bCentered, float TopPadding)
{
	return DoE::Presentation::BuildFrame(*WidgetTree, bCentered, TopPadding);
}

UHorizontalBox* UDoEComposerPanelWidget::AddButtonRow(UVerticalBox& Column)
{
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Column.AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
	return Row;
}

UTextBlock* UDoEComposerPanelWidget::AddTextLine(UVerticalBox& Column)
{
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Column.AddChildToVerticalBox(Text)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
	return Text;
}

void UDoEComposerPanelWidget::RefreshConfirm(UButton* ConfirmButton, UTextBlock* ReasonText, bool bShown) const
{
	DoE::Presentation::ShowOption(ConfirmButton, ActionComposer ? ActionComposer->GetConfirmOption() : FDoEComposerOption::Off());
	if (ReasonText)
	{
		ReasonText->SetText(bShown ? ActionComposer->GetReasonText() : FText::GetEmpty());
	}
}

void UDoEComposerPanelWidget::HandleConfirmClicked()
{
	if (ActionComposer)
	{
		ActionComposer->Confirm();
	}
}
