#include "Presentation/DoEActionComposer.h"

#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "Game/DoEGameState.h"
#include "Game/DoEPlayerController.h"
#include "GAS/DoEAttributeSet.h"
#include "GAS/DoEGameplayTags.h"
#include "Internationalization/StringTable.h"
#include "Internationalization/StringTableRegistry.h"
#include "Data/DoETileDefinition.h"
#include "GAS/DoEActionHost.h"
#include "Presentation/DoEBoardLooks.h"
#include "Rules/DoEActions.h"

namespace
{
	/** The Korean String Table of the action UI, read from a CSV in Content so it needs no asset. */
	const FName ComposerStringTable(TEXT("DoEActionComposer"));

	template<typename EnumType>
	FText FromEnumKey(const TCHAR* Prefix, EnumType Value)
	{
		const FString Name = StaticEnum<EnumType>()->GetNameStringByValue(static_cast<int64>(Value));
		return UDoEActionComposer::GetComposerText(*FString::Printf(TEXT("%s.%s"), Prefix, *Name));
	}
}

FText UDoEActionComposer::GetComposerText(const TCHAR* Key)
{
	if (!FStringTableRegistry::Get().FindStringTable(ComposerStringTable).IsValid())
	{
		LOCTABLE_FROMFILE_GAME("DoEActionComposer", "DoEActionComposer", "Localization/StringTables/ActionComposer.csv");
	}
	return FText::FromStringTable(ComposerStringTable, Key);
}

void UDoEActionComposer::Init(ADoEPlayerController* InController)
{
	Controller = InController;
	if (Controller)
	{
		Controller->OnActionRejected.AddUniqueDynamic(this, &UDoEActionComposer::HandleActionRejected);
	}
	TryBind();
}

bool UDoEActionComposer::TryBind()
{
	if (BoundPlayer && BoundGameState)
	{
		return true;
	}
	ADoEPlayerState* Player = Controller ? Controller->GetPlayerState<ADoEPlayerState>() : nullptr;
	UAbilitySystemComponent* Asc = Player ? Player->GetAbilitySystemComponent() : nullptr;
	ADoEGameState* GameState = GetGameState();
	if (!Asc || !GameState)
	{
		return false;
	}
	BoundPlayer = Player;
	BoundGameState = GameState;
	for (int32 DieIndex = 1; DieIndex <= DoE::Rules::ActionDicePerPlayer; ++DieIndex)
	{
		Asc->RegisterGameplayTagEvent(UDoEAttributeSet::FindActionDie(DieIndex)->UsedTag, EGameplayTagEventType::NewOrRemoved)
			.AddUObject(this, &UDoEActionComposer::HandleDieUsedChanged);
	}
	GameState->OnTurnStarted.AddUniqueDynamic(this, &UDoEActionComposer::HandleTurnStarted);
	GameState->OnRoundRolled.AddUniqueDynamic(this, &UDoEActionComposer::HandleGameMoved);
	GameState->OnGameOver.AddUniqueDynamic(this, &UDoEActionComposer::HandleGameMoved);
	OnChanged.Broadcast();
	return true;
}

ADoEPlayerState* UDoEActionComposer::GetPlayer() const
{
	return Controller ? Controller->GetPlayerState<ADoEPlayerState>() : nullptr;
}

ADoEGameState* UDoEActionComposer::GetGameState() const
{
	const UWorld* World = Controller ? Controller->GetWorld() : nullptr;
	return World ? World->GetGameState<ADoEGameState>() : nullptr;
}

EDoEComposerTask UDoEActionComposer::GetTask() const
{
	const ADoEPlayerState* Player = GetPlayer();
	const ADoEGameState* GameState = GetGameState();
	if (!Player || !GameState)
	{
		return EDoEComposerTask::None;
	}
	const FDoEGameProgress& Progress = GameState->GetProgress();
	// Nobody is active during a Roll Gathering (ADR-0008), so it needs no check of its own.
	if (Progress.Phase != EDoEGamePhase::InProgress || Progress.ActivePlayer != Player)
	{
		return EDoEComposerTask::None;
	}
	return EDoEComposerTask::ActionDie;
}

bool UDoEActionComposer::SpendsActionDie(EDoEComposedAction Action)
{
	return Action != EDoEComposedAction::None && Action != EDoEComposedAction::Purchase;
}

FGameplayTag UDoEActionComposer::GetEventTag(EDoEComposedAction Action)
{
	switch (Action)
	{
	case EDoEComposedAction::Acquire: return DoE::Tags::Event_Action_Acquire;
	case EDoEComposedAction::Build: return DoE::Tags::Event_Action_Build;
	case EDoEComposedAction::Trade: return DoE::Tags::Event_Action_Trade;
	case EDoEComposedAction::Grow: return DoE::Tags::Event_Action_Grow;
	case EDoEComposedAction::Purchase: return DoE::Tags::Event_Action_Purchase;
	default: return FGameplayTag();
	}
}

FDoEComposerOption UDoEActionComposer::GetDieOption(int32 DieIndex) const
{
	if (GetTask() != EDoEComposerTask::ActionDie)
	{
		return FDoEComposerOption::Blocked(EDoEComposerBlock::NoInput);
	}
	const TOptional<FDoEActionDie> Die = UDoEAttributeSet::FindActionDie(DieIndex);
	if (!Die.IsSet())
	{
		return FDoEComposerOption::Rejected(EDoEActionRejection::InvalidActionDie);
	}
	if (GetPlayer()->GetAbilitySystemComponent()->HasMatchingGameplayTag(Die->UsedTag))
	{
		return FDoEComposerOption::Rejected(EDoEActionRejection::ActionDieUsed);
	}
	return FDoEComposerOption::On();
}

FDoEComposerOption UDoEActionComposer::JudgePendingChoices() const
{
	const ADoEPlayerState* Player = GetPlayer();
	if (GetGameState()->GetProgress().GreatPersonChoices.Num() > 0)
	{
		return FDoEComposerOption::Rejected(EDoEActionRejection::GreatPersonChoicePending);
	}
	if (Player->IsGoldenAgePending())
	{
		return FDoEComposerOption::Rejected(EDoEActionRejection::GoldenAgeChoicePending);
	}
	return FDoEComposerOption::On();
}

FDoEComposerOption UDoEActionComposer::GetActionOption(EDoEComposedAction Action) const
{
	if (GetTask() == EDoEComposerTask::None)
	{
		return FDoEComposerOption::Blocked(EDoEComposerBlock::NoInput);
	}
	if (SpendsActionDie(Action))
	{
		if (ChosenDie == 0)
		{
			return FDoEComposerOption::Blocked(EDoEComposerBlock::NoDieChosen);
		}
		const FDoEComposerOption Die = GetDieOption(ChosenDie);
		if (!Die.bEnabled)
		{
			return Die;
		}
	}
	const FDoEComposerOption Pending = JudgePendingChoices();
	if (!Pending.bEnabled)
	{
		return Pending;
	}
	switch (Action)
	{
	case EDoEComposedAction::Grow:
		// Grow takes no target and costs nothing: the die and the pending choices are all it needs.
		return FDoEComposerOption::On();
	case EDoEComposedAction::Build:
		// Which tile and where are judged once chosen (GetConfirmOption): a tile to Build is all it needs to start.
		return HasHoldingAreaTile() ? FDoEComposerOption::On() : FDoEComposerOption::Blocked(EDoEComposerBlock::HoldingAreaEmpty);
	default:
		// Acquire, Trade and Purchase are turned on by their own tickets (#129, #131, #132, #121).
		return FDoEComposerOption::Off();
	}
}

FDoEComposerOption UDoEActionComposer::GetConfirmOption() const
{
	if (GetTask() == EDoEComposerTask::None)
	{
		return FDoEComposerOption::Blocked(EDoEComposerBlock::NoInput);
	}
	if (bAwaitingResult)
	{
		return FDoEComposerOption::Blocked(EDoEComposerBlock::AwaitingResult);
	}
	if (ChosenAction == EDoEComposedAction::None)
	{
		return FDoEComposerOption::Blocked(ChosenDie == 0 ? EDoEComposerBlock::NoDieChosen : EDoEComposerBlock::NoActionChosen);
	}
	// Grow needs nothing more than its action; an action with targets adds its own check of them here.
	if (ChosenAction == EDoEComposedAction::Build)
	{
		if (ChosenHoldingAreaSlot == 0)
		{
			return FDoEComposerOption::Blocked(EDoEComposerBlock::NoBuildTileChosen);
		}
		const TArray<FIntPoint> Highlighted = GetHighlightedHexes();
		if (Highlighted.IsEmpty())
		{
			return FDoEComposerOption::Blocked(EDoEComposerBlock::NoBuildableHex);
		}
		// A hex chosen with another die value may no longer be buildable.
		if (!ChosenHex.IsSet() || !Highlighted.Contains(ChosenHex.GetValue()))
		{
			return FDoEComposerOption::Blocked(EDoEComposerBlock::NoHexChosen);
		}
	}
	return GetActionOption(ChosenAction);
}

bool UDoEActionComposer::ChooseDie(int32 DieIndex)
{
	if (!GetDieOption(DieIndex).bEnabled)
	{
		return false;
	}
	if (ChosenDie != DieIndex)
	{
		ChosenDie = DieIndex;
		ChosenAction = EDoEComposedAction::None;
		ClearTargets();
	}
	NoteChoiceChanged();
	return true;
}

bool UDoEActionComposer::ChooseAction(EDoEComposedAction Action)
{
	if (Action == EDoEComposedAction::None || !GetActionOption(Action).bEnabled)
	{
		return false;
	}
	if (ChosenAction != Action)
	{
		ChosenAction = Action;
		ClearTargets();
	}
	NoteChoiceChanged();
	return true;
}

bool UDoEActionComposer::ChooseHoldingAreaSlot(int32 SlotIndex)
{
	if (GetTask() == EDoEComposerTask::None)
	{
		return false;
	}
	switch (ChosenAction)
	{
	case EDoEComposedAction::Build:
		if (GetPlayer()->GetHoldingArea().GetSlot(SlotIndex).IsNone())
		{
			return false;
		}
		if (ChosenHoldingAreaSlot != SlotIndex)
		{
			ChosenHoldingAreaSlot = SlotIndex;
			ChosenHex.Reset();
		}
		NoteChoiceChanged();
		return true;
	default:
		return false;
	}
}

bool UDoEActionComposer::ChooseHex(int32 Q, int32 R)
{
	if (GetTask() == EDoEComposerTask::None || ChosenAction != EDoEComposedAction::Build
		|| !GetHighlightedHexes().Contains(FIntPoint(Q, R)))
	{
		return false;
	}
	ChosenHex = FIntPoint(Q, R);
	NoteChoiceChanged();
	return true;
}

TArray<FIntPoint> UDoEActionComposer::GetHighlightedHexes() const
{
	TArray<FIntPoint> Hexes;
	const ADoEPlayerState* Player = GetPlayer();
	if (ChosenAction != EDoEComposedAction::Build || ChosenHoldingAreaSlot == 0 || !Player || !Player->GetTerritory())
	{
		return Hexes;
	}
	// The server's own game content first (a listen server, offline), else the tile's asset as a client finds it.
	const FName TileId = Player->GetHoldingArea().GetSlot(ChosenHoldingAreaSlot);
	const IDoEActionHost* Host = Player->GetActionHost();
	const UDoETileDefinition* Tile = Host ? Host->FindTileDefinition(TileId) : nullptr;
	Tile = Tile ? Tile : DoE::Presentation::FindTileDefinition(Controller, TileId);
	const TOptional<DoE::Rules::FTileSpec> Spec = Tile ? Tile->ToTileSpec() : TOptional<DoE::Rules::FTileSpec>();
	const int32 DieValue = GetJudgedDieValue();
	if (!Spec.IsSet() || DieValue == 0)
	{
		return Hexes;
	}
	for (const DoE::Rules::FHex& Hex : DoE::Rules::FindBuildableHexes(*Player->GetTerritory(), Spec.GetValue(), DieValue, Player->GetRuleModifiers()))
	{
		Hexes.Add(FIntPoint(Hex.Q, Hex.R));
	}
	return Hexes;
}

int32 UDoEActionComposer::GetJudgedDieValue() const
{
	const TOptional<FDoEActionDie> Die = UDoEAttributeSet::FindActionDie(ChosenDie);
	const ADoEPlayerState* Player = GetPlayer();
	if (!Die.IsSet() || !Player)
	{
		return 0;
	}
	return FMath::RoundToInt(Player->GetAbilitySystemComponent()->GetNumericAttribute(Die->Value));
}

bool UDoEActionComposer::HasHoldingAreaTile() const
{
	const ADoEPlayerState* Player = GetPlayer();
	if (!Player)
	{
		return false;
	}
	const int32 NumSlots = Player->GetRuleModifiers().HoldingAreaSlots;
	for (int32 SlotIndex = 1; SlotIndex <= NumSlots; ++SlotIndex)
	{
		if (!Player->GetHoldingArea().GetSlot(SlotIndex).IsNone())
		{
			return true;
		}
	}
	return false;
}

void UDoEActionComposer::ClearTargets()
{
	ChosenHoldingAreaSlot = 0;
	ChosenHex.Reset();
}

void UDoEActionComposer::Back()
{
	if (ChosenHex.IsSet())
	{
		ChosenHex.Reset();
	}
	else if (ChosenHoldingAreaSlot != 0)
	{
		ChosenHoldingAreaSlot = 0;
	}
	else if (ChosenAction != EDoEComposedAction::None)
	{
		ChosenAction = EDoEComposedAction::None;
	}
	else
	{
		ChosenDie = 0;
	}
	NoteChoiceChanged();
}

void UDoEActionComposer::Cancel()
{
	ClearSelection();
	OnChanged.Broadcast();
}

FDoEActionTargetData UDoEActionComposer::MakeRequest() const
{
	FDoEActionTargetData Request;
	if (SpendsActionDie(ChosenAction))
	{
		Request.ActionDie = static_cast<uint8>(ChosenDie);
	}
	Request.HoldingAreaSlot = static_cast<uint8>(ChosenHoldingAreaSlot);
	if (ChosenHex.IsSet())
	{
		Request.SetTargetHex(DoE::Rules::FHex(ChosenHex->X, ChosenHex->Y));
	}
	return Request;
}

bool UDoEActionComposer::Confirm()
{
	if (!GetConfirmOption().bEnabled)
	{
		return false;
	}
	const FGameplayTag EventTag = GetEventTag(ChosenAction);
	const FGameplayAbilityTargetDataHandle TargetData = MakeRequest().MakeHandle();
	// Set before sending: on a listen server or offline, the result comes back before the send returns.
	LastRejection = EDoEActionRejection::None;
	bAwaitingResult = true;
	OnChanged.Broadcast();
	if (RequestSender)
	{
		RequestSender(EventTag, TargetData);
	}
	else
	{
		Controller->ServerRequestAction(EventTag, TargetData);
	}
	return true;
}

void UDoEActionComposer::ClearSelection()
{
	ChosenDie = 0;
	ChosenAction = EDoEComposedAction::None;
	ClearTargets();
	bAwaitingResult = false;
	LastRejection = EDoEActionRejection::None;
}

void UDoEActionComposer::NoteChoiceChanged()
{
	LastRejection = EDoEActionRejection::None;
	OnChanged.Broadcast();
}

void UDoEActionComposer::HandleActionRejected(FGameplayTag EventTag, EDoEActionRejection Rejection)
{
	bAwaitingResult = false;
	LastRejection = Rejection;
	OnChanged.Broadcast();
}

void UDoEActionComposer::HandleTurnStarted(ADoEPlayerState* ActivePlayer)
{
	HandleGameMoved();
}

void UDoEActionComposer::HandleGameMoved()
{
	ClearSelection();
	OnChanged.Broadcast();
}

void UDoEActionComposer::HandleDieUsedChanged(const FGameplayTag Tag, int32 Count)
{
	const TOptional<FDoEActionDie> Chosen = UDoEAttributeSet::FindActionDie(ChosenDie);
	if (Chosen.IsSet() && Chosen->UsedTag == Tag && Count > 0)
	{
		// The chosen die paid for an action: the request went through.
		ClearSelection();
	}
	OnChanged.Broadcast();
}

FText UDoEActionComposer::GetLastRejectionText() const
{
	return GetRejectionText(LastRejection);
}

FText UDoEActionComposer::GetRejectionText(EDoEActionRejection Rejection)
{
	return Rejection == EDoEActionRejection::None ? FText::GetEmpty() : FromEnumKey(TEXT("Rejection"), Rejection);
}

FText UDoEActionComposer::GetBlockText(EDoEComposerBlock Block)
{
	return Block == EDoEComposerBlock::None ? FText::GetEmpty() : FromEnumKey(TEXT("Block"), Block);
}

FText UDoEActionComposer::GetOptionReasonText(const FDoEComposerOption& Option)
{
	if (Option.bEnabled)
	{
		return FText::GetEmpty();
	}
	return Option.Rejection != EDoEActionRejection::None ? GetRejectionText(Option.Rejection) : GetBlockText(Option.Block);
}

FText UDoEActionComposer::GetActionLabel(EDoEComposedAction Action)
{
	return Action == EDoEComposedAction::None ? FText::GetEmpty() : FromEnumKey(TEXT("Action"), Action);
}
