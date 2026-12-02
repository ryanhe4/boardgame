#include "Presentation/DoEActionComposer.h"

#include "AbilitySystemComponent.h"
#include "Data/DoETileDefinition.h"
#include "Engine/World.h"
#include "Game/DoEGameState.h"
#include "Game/DoEPlayerController.h"
#include "GAS/DoEActionEffects.h"
#include "GAS/DoEAttributeSet.h"
#include "GAS/DoEGameplayTags.h"
#include "Internationalization/StringTable.h"
#include "Internationalization/StringTableRegistry.h"
#include "GAS/DoEActionHost.h"
#include "Presentation/DoEBoardLooks.h"
#include "Rules/DoEActions.h"
#include "Data/DoETileDefinition.h"
#include "Rules/DoEGreatPeople.h"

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
	Asc->RegisterGameplayTagEvent(DoE::Tags::State_GoldenAge_Pending, EGameplayTagEventType::NewOrRemoved)
		.AddUObject(this, &UDoEActionComposer::HandleGoldenAgePendingChanged);
	GameState->OnTurnStarted.AddUniqueDynamic(this, &UDoEActionComposer::HandleTurnStarted);
	GameState->OnRoundRolled.AddUniqueDynamic(this, &UDoEActionComposer::HandleGameMoved);
	GameState->OnGameOver.AddUniqueDynamic(this, &UDoEActionComposer::HandleGameMoved);
	GameState->OnProgressChanged.AddUniqueDynamic(this, &UDoEActionComposer::HandleProgressChanged);
	SeenGreatPersonChoices = GameState->GetProgress().GreatPersonChoices;
	SeenFreeActions = GameState->GetProgress().FreeActions;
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
	// The first task that waits, by priority: Great Person > Golden Age > Free Action > Action Die (#126).
	if (Progress.GreatPersonChoices.Num() > 0)
	{
		return EDoEComposerTask::GreatPerson;
	}
	if (Player->IsGoldenAgePending())
	{
		return EDoEComposerTask::GoldenAge;
	}
	if (Progress.FreeActions > 0)
	{
		return EDoEComposerTask::FreeAction;
	}
	return EDoEComposerTask::ActionDie;
}

bool UDoEActionComposer::SpendsActionDie(EDoEComposedAction Action)
{
	return Action != EDoEComposedAction::None && Action != EDoEComposedAction::Purchase;
}

bool UDoEActionComposer::UsesDieValue(EDoEComposedAction Action)
{
	// None too: a die adjusted before its action is chosen keeps its steps until an action that ignores them.
	return Action != EDoEComposedAction::Grow && Action != EDoEComposedAction::Purchase;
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
	if (GetTask() == EDoEComposerTask::None)
	{
		return FDoEComposerOption::Blocked(EDoEComposerBlock::NoInput);
	}
	const FDoEComposerOption Pending = JudgePendingChoices();
	if (!Pending.bEnabled)
	{
		return Pending;
	}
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
	// A choice the turn waits for comes before the die, which cannot be chosen meanwhile.
	const FDoEComposerOption Pending = JudgePendingChoices();
	if (!Pending.bEnabled)
	{
		return Pending;
	}
	if (GetTask() == EDoEComposerTask::FreeAction)
	{
		// A Free Action pays with the value chosen in place of a die, and only for an action an Action Die could pay.
		if (!SpendsActionDie(Action))
		{
			return FDoEComposerOption::Rejected(EDoEActionRejection::NotAFreeAction);
		}
		if (FreeActionValue == 0)
		{
			return FDoEComposerOption::Blocked(EDoEComposerBlock::NoValueChosen);
		}
	}
	else if (SpendsActionDie(Action))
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
	switch (Action)
	{
	case EDoEComposedAction::Acquire:
		if (GetPlayer()->IsBonusLapTurn())
		{
			return FDoEComposerOption::Rejected(EDoEActionRejection::NoAcquireInBonusLap);
		}
		// Its targets (a Market tile, maybe a slot to discard) are judged as they are chosen and at Confirm.
		return FDoEComposerOption::On();
	case EDoEComposedAction::Grow:
		// Grow takes no target and costs nothing: the die and the pending choices are all it needs.
		return FDoEComposerOption::On();
	case EDoEComposedAction::Trade:
	{
		const DoE::Rules::FResources Held = DoE::GAS::GetStock(*GetPlayer()->GetAbilitySystemComponent()).Resources;
		return Held.Food > 0 || Held.Materials > 0 || Held.Luxuries > 0 ? FDoEComposerOption::On()
			: FDoEComposerOption::Blocked(EDoEComposerBlock::NoGoodsToTrade);
	}
	case EDoEComposedAction::Build:
		// Which tile and where are judged once chosen (GetConfirmOption): a tile to Build is all it needs to start.
		return HasHoldingAreaTile() ? FDoEComposerOption::On() : FDoEComposerOption::Blocked(EDoEComposerBlock::HoldingAreaEmpty);
	default:
		// Purchase is turned on by its own ticket (#121).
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
	if (GetTask() == EDoEComposerTask::GreatPerson)
	{
		return ChosenGreatPersonChoice == EDoEGreatPersonChoice::None ? FDoEComposerOption::Blocked(EDoEComposerBlock::NoChoiceMade)
			: GetGreatPersonOption(ChosenGreatPersonChoice);
	}
	if (GetTask() == EDoEComposerTask::GoldenAge)
	{
		return ChosenGoldenAgeChoice == EDoEGoldenAgeChoice::None ? FDoEComposerOption::Blocked(EDoEComposerBlock::NoChoiceMade)
			: GetGoldenAgeOption(ChosenGoldenAgeChoice);
	}
	if (ChosenAction == EDoEComposedAction::None)
	{
		if (GetTask() == EDoEComposerTask::FreeAction)
		{
			return FDoEComposerOption::Blocked(FreeActionValue == 0 ? EDoEComposerBlock::NoValueChosen : EDoEComposerBlock::NoActionChosen);
		}
		return FDoEComposerOption::Blocked(ChosenDie == 0 ? EDoEComposerBlock::NoDieChosen : EDoEComposerBlock::NoActionChosen);
	}
	const FDoEComposerOption Action = GetActionOption(ChosenAction);
	if (!Action.bEnabled)
	{
		return Action;
	}
	if (DieSteps != 0 && !DoE::GAS::GetStock(*GetPlayer()->GetAbilitySystemComponent()).Covers(DoE::Rules::DieAdjustmentCost({ DieSteps })))
	{
		return FDoEComposerOption::Rejected(EDoEActionRejection::CannotAfford);
	}
	// Grow needs nothing more than its action; an action with targets adds its own check of them here.
	if (ChosenAction == EDoEComposedAction::Trade)
	{
		return JudgeTrade();
	}
	if (ChosenAction == EDoEComposedAction::Acquire)
	{
		if (ChosenMarketSector == 0)
		{
			return FDoEComposerOption::Blocked(EDoEComposerBlock::NoMarketTileChosen);
		}
		if (ChosenHoldingAreaSlot == 0 && IsHoldingAreaFull())
		{
			return FDoEComposerOption::Blocked(EDoEComposerBlock::NoDiscardSlotChosen);
		}
		const ADoEPlayerState* Player = GetPlayer();
		const UDoETileDefinition* Tile = DoE::Presentation::FindTileDefinition(Player, ChosenMarketTile);
		const TOptional<DoE::Rules::ETileCategory> Category = Tile ? DoE::Data::ToRules(Tile->Category) : TOptional<DoE::Rules::ETileCategory>();
		const DoE::Rules::FAcquireRequest Request{ ChosenMarketSector, ChosenMarketTile, ChosenHoldingAreaSlot };
		const TArray<FName> SectorTiles = GetGameState()->GetMarketSector(ChosenMarketSector);
		const EDoEActionRejection Rejection = ToActionRejection(DoE::Rules::CheckAcquire(Request, GetChosenDieValue(), SectorTiles,
			Player->GetHoldingArea(), Player->GetRuleModifiers(), Category));
		if (Rejection != EDoEActionRejection::None)
		{
			return FDoEComposerOption::Rejected(Rejection);
		}
	}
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
	return Action;
}

int32 UDoEActionComposer::GetChosenDieValue() const
{
	if (GetTask() == EDoEComposerTask::FreeAction)
	{
		return FreeActionValue;
	}
	const int32 Rolled = GetChosenDieRolledValue();
	return Rolled == 0 ? 0 : DoE::Rules::ApplyDieAdjustment(Rolled, { DieSteps });
}

int32 UDoEActionComposer::GetDieAdjustmentCost() const
{
	return DoE::Rules::DieAdjustmentCost({ DieSteps }).Population;
}

FDoEComposerOption UDoEActionComposer::GetDieAdjustOption(int32 Delta) const
{
	switch (GetTask())
	{
	case EDoEComposerTask::None:
		return FDoEComposerOption::Blocked(EDoEComposerBlock::NoInput);
	case EDoEComposerTask::ActionDie:
		break;
	case EDoEComposerTask::FreeAction:
		// A Free Action's value is chosen outright: paying to change it is never meant (CheckFreeAction).
		return FDoEComposerOption::Rejected(EDoEActionRejection::FreeActionAdjusted);
	default:
		// Only a rolled Action Die is adjusted: a Free Action's value is chosen outright (CheckFreeAction).
		return FDoEComposerOption::Off();
	}
	if (ChosenDie == 0)
	{
		return FDoEComposerOption::Blocked(EDoEComposerBlock::NoDieChosen);
	}
	if (bAwaitingResult)
	{
		return FDoEComposerOption::Blocked(EDoEComposerBlock::AwaitingResult);
	}
	if (Delta != 1 && Delta != -1)
	{
		return FDoEComposerOption::Off();
	}
	if (!UsesDieValue(ChosenAction))
	{
		// The server refuses paying to adjust a value the action ignores.
		return FDoEComposerOption::Rejected(EDoEActionRejection::InvalidDieAdjustment);
	}
	const DoE::Rules::FDieAdjustment Next{ DieSteps + Delta };
	const DoE::Rules::EActionRejection Rejection = DoE::Rules::CheckDieAdjustment(Next);
	if (Rejection != DoE::Rules::EActionRejection::None)
	{
		return FDoEComposerOption::Rejected(ToActionRejection(Rejection));
	}
	// A step back toward the rolled value only lowers the cost.
	if (FMath::Abs(Next.Steps) > FMath::Abs(DieSteps)
		&& !DoE::GAS::GetStock(*GetPlayer()->GetAbilitySystemComponent()).Covers(DoE::Rules::DieAdjustmentCost(Next)))
	{
		return FDoEComposerOption::Rejected(EDoEActionRejection::CannotAfford);
	}
	return FDoEComposerOption::On();
}

bool UDoEActionComposer::AdjustDie(int32 Delta)
{
	if (!GetDieAdjustOption(Delta).bEnabled)
	{
		return false;
	}
	DieSteps += Delta;
	DropTargetsOutOfReach();
	NoteChoiceChanged();
	return true;
}

void UDoEActionComposer::DropTargetsOutOfReach()
{
	if (ChosenMarketSector != 0 && !GetHighlightedMarketSectors().Contains(ChosenMarketSector))
	{
		ChosenMarketSector = 0;
		ChosenMarketTile = NAME_None;
		ChosenHoldingAreaSlot = 0;
	}
	if (ChosenHex.IsSet() && !GetHighlightedHexes().Contains(ChosenHex.GetValue()))
	{
		ChosenHex.Reset();
	}
}

int32 UDoEActionComposer::GetChosenDieRolledValue() const
{
	const TOptional<FDoEActionDie> Die = UDoEAttributeSet::FindActionDie(ChosenDie);
	const ADoEPlayerState* Player = GetPlayer();
	if (!Die.IsSet() || !Player)
	{
		return 0;
	}
	return FMath::RoundToInt32(Player->GetAbilitySystemComponent()->GetNumericAttribute(Die->Value));
}

DoE::Rules::FTradeRequest UDoEActionComposer::MakeTradeRequest(EDoETradeGood Good, int32 Delta) const
{
	int32 Amounts[UE_ARRAY_COUNT(TradeAmounts)];
	FMemory::Memcpy(Amounts, TradeAmounts, sizeof(Amounts));
	Amounts[static_cast<int32>(Good)] += Delta;
	const DoE::Rules::ETradeFor For = TradeFor == EDoETradeFor::VictoryPoints ? DoE::Rules::ETradeFor::VictoryPoints : DoE::Rules::ETradeFor::Gold;
	return DoE::Rules::FTradeRequest{ Amounts[0], Amounts[1], Amounts[2], For };
}

FDoEComposerOption UDoEActionComposer::JudgeTrade(EDoETradeGood Good, int32 Delta) const
{
	const DoE::Rules::FTradeRequest Request = MakeTradeRequest(Good, Delta);
	const DoE::Rules::EActionRejection Rejection = DoE::Rules::CheckTrade(Request, GetChosenDieValue());
	if (Rejection != DoE::Rules::EActionRejection::None)
	{
		return FDoEComposerOption::Rejected(ToActionRejection(Rejection));
	}
	if (!DoE::GAS::GetStock(*GetPlayer()->GetAbilitySystemComponent()).Covers(DoE::Rules::TradeCost(Request)))
	{
		return FDoEComposerOption::Rejected(EDoEActionRejection::CannotAfford);
	}
	return FDoEComposerOption::On();
}

int32 UDoEActionComposer::GetTradeAmount(EDoETradeGood Good) const
{
	return TradeAmounts[static_cast<int32>(Good)];
}

FDoEComposerOption UDoEActionComposer::GetTradeIncreaseOption(EDoETradeGood Good) const
{
	if (ChosenAction != EDoEComposedAction::Trade)
	{
		return FDoEComposerOption::Blocked(EDoEComposerBlock::NoActionChosen);
	}
	if (bAwaitingResult)
	{
		return FDoEComposerOption::Blocked(EDoEComposerBlock::AwaitingResult);
	}
	return JudgeTrade(Good, 1);
}

FDoEComposerOption UDoEActionComposer::GetTradeDecreaseOption(EDoETradeGood Good) const
{
	if (ChosenAction != EDoEComposedAction::Trade)
	{
		return FDoEComposerOption::Blocked(EDoEComposerBlock::NoActionChosen);
	}
	if (bAwaitingResult)
	{
		return FDoEComposerOption::Blocked(EDoEComposerBlock::AwaitingResult);
	}
	return GetTradeAmount(Good) > 0 ? FDoEComposerOption::On() : FDoEComposerOption::Off();
}

bool UDoEActionComposer::IncreaseTradeGood(EDoETradeGood Good)
{
	if (!GetTradeIncreaseOption(Good).bEnabled)
	{
		return false;
	}
	++TradeAmounts[static_cast<int32>(Good)];
	NoteChoiceChanged();
	return true;
}

bool UDoEActionComposer::DecreaseTradeGood(EDoETradeGood Good)
{
	if (!GetTradeDecreaseOption(Good).bEnabled)
	{
		return false;
	}
	--TradeAmounts[static_cast<int32>(Good)];
	NoteChoiceChanged();
	return true;
}

bool UDoEActionComposer::ChooseTradeFor(EDoETradeFor For)
{
	if (ChosenAction != EDoEComposedAction::Trade || bAwaitingResult)
	{
		return false;
	}
	TradeFor = For;
	NoteChoiceChanged();
	return true;
}

FDoETradePreview UDoEActionComposer::GetTradePreview() const
{
	const DoE::Rules::FPlayerStock Gain = DoE::Rules::TradeGain(MakeTradeRequest());
	FDoETradePreview Preview;
	Preview.Gold = Gain.Resources.Gold;
	Preview.VictoryPoints = Gain.VictoryPoints;
	return Preview;
}

void UDoEActionComposer::ClearTrade()
{
	for (int32& Amount : TradeAmounts)
	{
		Amount = 0;
	}
	TradeFor = EDoETradeFor::Gold;
}

FText UDoEActionComposer::GetTradeGoodLabel(EDoETradeGood Good)
{
	return FromEnumKey(TEXT("TradeGood"), Good);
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
		DieSteps = 0;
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
		if (!UsesDieValue(Action))
		{
			// The server refuses an adjustment the action ignores, and it would cost Population for nothing.
			DieSteps = 0;
		}
	}
	NoteChoiceChanged();
	return true;
}

bool UDoEActionComposer::IsHoldingAreaFull() const
{
	const ADoEPlayerState* Player = GetPlayer();
	return Player && Player->GetHoldingArea().IsFull(Player->GetRuleModifiers().HoldingAreaSlots);
}

TArray<int32> UDoEActionComposer::GetHighlightedMarketSectors() const
{
	TArray<int32> Sectors;
	if (ChosenAction != EDoEComposedAction::Acquire || !GetActionOption(EDoEComposedAction::Acquire).bEnabled)
	{
		return Sectors;
	}
	const int32 DieValue = GetChosenDieValue();
	const int32 Reach = GetPlayer()->GetRuleModifiers().AcquireSectorReach;
	for (int32 Sector = DoE::Rules::ActionDieMin; Sector <= DoE::Rules::ActionDieMax; ++Sector)
	{
		if (DoE::Rules::DieValueDistance(Sector, DieValue) <= Reach)
		{
			Sectors.Add(Sector);
		}
	}
	return Sectors;
}

FDoEComposerOption UDoEActionComposer::GetMarketTileOption(int32 Sector, FName TileId) const
{
	if (ChosenAction != EDoEComposedAction::Acquire)
	{
		const FDoEComposerOption Action = GetActionOption(EDoEComposedAction::Acquire);
		return Action.bEnabled ? FDoEComposerOption::Blocked(EDoEComposerBlock::NoActionChosen) : Action;
	}
	const FDoEComposerOption Action = GetActionOption(ChosenAction);
	if (!Action.bEnabled)
	{
		return Action;
	}
	// The tile alone: an empty Holding Area leaves out the discard, which is chosen after the tile.
	const UDoETileDefinition* Tile = DoE::Presentation::FindTileDefinition(GetPlayer(), TileId);
	const TOptional<DoE::Rules::ETileCategory> Category = Tile ? DoE::Data::ToRules(Tile->Category) : TOptional<DoE::Rules::ETileCategory>();
	const EDoEActionRejection Rejection = ToActionRejection(DoE::Rules::CheckAcquire(DoE::Rules::FAcquireRequest{ Sector, TileId, 0 },
		GetChosenDieValue(), GetGameState()->GetMarketSector(Sector), DoE::Rules::FHoldingArea(), GetPlayer()->GetRuleModifiers(), Category));
	return Rejection == EDoEActionRejection::None ? FDoEComposerOption::On() : FDoEComposerOption::Rejected(Rejection);
}

bool UDoEActionComposer::ChooseMarketTile(int32 Sector, FName TileId)
{
	if (!GetMarketTileOption(Sector, TileId).bEnabled)
	{
		return false;
	}
	ChosenMarketSector = Sector;
	ChosenMarketTile = TileId;
	ChosenHoldingAreaSlot = 0;
	NoteChoiceChanged();
	return true;
}

FDoEComposerOption UDoEActionComposer::GetHoldingAreaSlotOption(int32 SlotIndex) const
{
	if (ChosenAction != EDoEComposedAction::Acquire && ChosenAction != EDoEComposedAction::Build)
	{
		return FDoEComposerOption::Blocked(GetTask() == EDoEComposerTask::None ? EDoEComposerBlock::NoInput : EDoEComposerBlock::NoActionChosen);
	}
	const FDoEComposerOption Action = GetActionOption(ChosenAction);
	if (!Action.bEnabled)
	{
		return Action;
	}
	switch (ChosenAction)
	{
	case EDoEComposedAction::Acquire:
		if (ChosenMarketSector == 0)
		{
			return FDoEComposerOption::Blocked(EDoEComposerBlock::NoMarketTileChosen);
		}
		// An Acquire discards only from a full Holding Area, and only a slot it has.
		if (!IsHoldingAreaFull() || !DoE::Rules::FHoldingArea::IsValidSlot(SlotIndex, GetPlayer()->GetRuleModifiers().HoldingAreaSlots))
		{
			return FDoEComposerOption::Rejected(EDoEActionRejection::InvalidDiscardSlot);
		}
		return FDoEComposerOption::On();
	case EDoEComposedAction::Build:
		// A Build takes the tile to Build from a slot that holds one.
		if (GetPlayer()->GetHoldingArea().GetSlot(SlotIndex).IsNone())
		{
			return FDoEComposerOption::Rejected(EDoEActionRejection::EmptyHoldingAreaSlot);
		}
		return FDoEComposerOption::On();
	default:
		return FDoEComposerOption::Off();
	}
}

bool UDoEActionComposer::ChooseHoldingAreaSlot(int32 SlotIndex)
{
	if (!GetHoldingAreaSlotOption(SlotIndex).bEnabled)
	{
		return false;
	}
	if (ChosenHoldingAreaSlot != SlotIndex)
	{
		ChosenHoldingAreaSlot = SlotIndex;
		// A new tile to Build drops the hex chosen for the last one.
		ChosenHex.Reset();
	}
	NoteChoiceChanged();
	return true;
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
	const int32 DieValue = GetChosenDieValue();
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

void UDoEActionComposer::Back()
{
	if (ChosenGreatPersonChoice != EDoEGreatPersonChoice::None)
	{
		ChosenGreatPersonChoice = EDoEGreatPersonChoice::None;
	}
	else if (ChosenGoldenAgeChoice != EDoEGoldenAgeChoice::None)
	{
		ChosenGoldenAgeChoice = EDoEGoldenAgeChoice::None;
	}
	else if (ChosenHex.IsSet())
	{
		ChosenHex.Reset();
	}
	else if (ChosenHoldingAreaSlot != 0)
	{
		ChosenHoldingAreaSlot = 0;
	}
	else if (ChosenMarketSector != 0)
	{
		ChosenMarketSector = 0;
		ChosenMarketTile = NAME_None;
	}
	else if (ChosenAction != EDoEComposedAction::None)
	{
		ChosenAction = EDoEComposedAction::None;
		ClearTargets();
	}
	else if (FreeActionValue != 0)
	{
		FreeActionValue = 0;
	}
	else
	{
		ChosenDie = 0;
		DieSteps = 0;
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
	if (GetTask() == EDoEComposerTask::GreatPerson)
	{
		Request.GreatPersonChoice = ChosenGreatPersonChoice;
		return Request;
	}
	if (GetTask() == EDoEComposerTask::GoldenAge)
	{
		Request.GoldenAgeChoice = ChosenGoldenAgeChoice;
		return Request;
	}
	if (GetTask() == EDoEComposerTask::FreeAction)
	{
		// The chosen value stands in for the die, which is never adjusted (CheckFreeAction).
		Request.bFreeAction = true;
		Request.FreeActionValue = static_cast<uint8>(FreeActionValue);
	}
	else if (SpendsActionDie(ChosenAction))
	{
		Request.ActionDie = static_cast<uint8>(ChosenDie);
		// Population pays for the adjustment; Gold no longer adjusts dice (#125).
		Request.DieSteps = DieSteps;
	}
	if (ChosenAction == EDoEComposedAction::Trade)
	{
		Request.TradeFood = static_cast<uint8>(GetTradeAmount(EDoETradeGood::Food));
		Request.TradeMaterials = static_cast<uint8>(GetTradeAmount(EDoETradeGood::Materials));
		Request.TradeLuxuries = static_cast<uint8>(GetTradeAmount(EDoETradeGood::Luxuries));
		Request.TradeFor = TradeFor;
	}
	if (ChosenAction == EDoEComposedAction::Acquire)
	{
		Request.MarketSector = static_cast<uint8>(ChosenMarketSector);
		Request.MarketTile = ChosenMarketTile;
		Request.HoldingAreaSlot = static_cast<uint8>(ChosenHoldingAreaSlot);
	}
	if (ChosenAction == EDoEComposedAction::Build)
	{
		Request.HoldingAreaSlot = static_cast<uint8>(ChosenHoldingAreaSlot);
		if (ChosenHex.IsSet())
		{
			Request.SetTargetHex(DoE::Rules::FHex(ChosenHex->X, ChosenHex->Y));
		}
	}
	return Request;
}

bool UDoEActionComposer::Confirm()
{
	if (!GetConfirmOption().bEnabled)
	{
		return false;
	}
	const EDoEComposerTask Task = GetTask();
	const FGameplayTag EventTag = Task == EDoEComposerTask::GreatPerson ? DoE::Tags::Event_Action_ChooseGreatPerson
		: Task == EDoEComposerTask::GoldenAge ? DoE::Tags::Event_Action_ClaimGoldenAge
		: GetEventTag(ChosenAction);
	SendRequest(EventTag, MakeRequest());
	return true;
}

void UDoEActionComposer::SendRequest(FGameplayTag EventTag, const FDoEActionTargetData& Request)
{
	const FGameplayAbilityTargetDataHandle TargetData = Request.MakeHandle();
	// Set before sending: on a listen server or offline, the result comes back before the send returns.
	LastRejection = EDoEActionRejection::None;
	bAwaitingResult = true;
	bAwaitingFreeActionResult = GetTask() == EDoEComposerTask::FreeAction;
	OnChanged.Broadcast();
	if (RequestSender)
	{
		RequestSender(EventTag, TargetData);
	}
	else
	{
		Controller->ServerRequestAction(EventTag, TargetData);
	}
}

int32 UDoEActionComposer::GetFreeActionsLeft() const
{
	return GetTask() == EDoEComposerTask::FreeAction ? GetGameState()->GetProgress().FreeActions : 0;
}

FDoEComposerOption UDoEActionComposer::GetFreeActionValueOption(int32 Value) const
{
	if (GetTask() == EDoEComposerTask::None)
	{
		return FDoEComposerOption::Blocked(EDoEComposerBlock::NoInput);
	}
	const FDoEComposerOption Pending = JudgePendingChoices();
	if (!Pending.bEnabled)
	{
		return Pending;
	}
	if (GetTask() != EDoEComposerTask::FreeAction)
	{
		return FDoEComposerOption::Blocked(EDoEComposerBlock::NoInput);
	}
	if (bAwaitingResult)
	{
		return FDoEComposerOption::Blocked(EDoEComposerBlock::AwaitingResult);
	}
	const EDoEActionRejection Rejection = ToActionRejection(
		DoE::Rules::CheckFreeAction(GetFreeActionsLeft(), Value, DoE::Rules::FDieAdjustment()));
	return Rejection == EDoEActionRejection::None ? FDoEComposerOption::On() : FDoEComposerOption::Rejected(Rejection);
}

bool UDoEActionComposer::ChooseFreeActionValue(int32 Value)
{
	if (!GetFreeActionValueOption(Value).bEnabled)
	{
		return false;
	}
	if (FreeActionValue != Value)
	{
		FreeActionValue = Value;
		ChosenAction = EDoEComposedAction::None;
		ClearTargets();
	}
	NoteChoiceChanged();
	return true;
}

FDoEComposerOption UDoEActionComposer::GetDeclineFreeActionOption() const
{
	if (GetTask() == EDoEComposerTask::None)
	{
		return FDoEComposerOption::Blocked(EDoEComposerBlock::NoInput);
	}
	const FDoEComposerOption Pending = JudgePendingChoices();
	if (!Pending.bEnabled)
	{
		return Pending;
	}
	if (GetTask() != EDoEComposerTask::FreeAction)
	{
		return FDoEComposerOption::Rejected(EDoEActionRejection::NoFreeAction);
	}
	return bAwaitingResult ? FDoEComposerOption::Blocked(EDoEComposerBlock::AwaitingResult) : FDoEComposerOption::On();
}

bool UDoEActionComposer::DeclineFreeAction()
{
	if (!GetDeclineFreeActionOption().bEnabled)
	{
		return false;
	}
	SendRequest(DoE::Tags::Event_Action_DeclineFreeAction, FDoEActionTargetData());
	return true;
}

void UDoEActionComposer::ClearTargets()
{
	ChosenMarketSector = 0;
	ChosenMarketTile = NAME_None;
	ChosenHoldingAreaSlot = 0;
	ChosenHex.Reset();
	ClearTrade();
}

void UDoEActionComposer::ClearSelection()
{
	ChosenDie = 0;
	DieSteps = 0;
	ChosenAction = EDoEComposedAction::None;
	ChosenGreatPersonChoice = EDoEGreatPersonChoice::None;
	ChosenGoldenAgeChoice = EDoEGoldenAgeChoice::None;
	FreeActionValue = 0;
	ClearTargets();
	bAwaitingResult = false;
	bAwaitingFreeActionResult = false;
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
	bAwaitingFreeActionResult = false;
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

void UDoEActionComposer::HandleGoldenAgePendingChanged(const FGameplayTag Tag, int32 Count)
{
	if (Count == 0)
	{
		// The Golden Age was claimed, by the request sent or by the turn's timeout.
		ClearSelection();
	}
	OnChanged.Broadcast();
}

FDoEComposerOption UDoEActionComposer::GetGoldenAgeOption(EDoEGoldenAgeChoice Choice) const
{
	if (GetTask() != EDoEComposerTask::GoldenAge)
	{
		return FDoEComposerOption::Blocked(EDoEComposerBlock::NoInput);
	}
	// The server takes either reward for any Golden Age (UDoEClaimGoldenAgeAbility).
	const bool bValidChoice = Choice == EDoEGoldenAgeChoice::Gold || Choice == EDoEGoldenAgeChoice::BonusLap;
	return bValidChoice ? FDoEComposerOption::On() : FDoEComposerOption::Rejected(EDoEActionRejection::InvalidGoldenAgeChoice);
}

bool UDoEActionComposer::ChooseGoldenAge(EDoEGoldenAgeChoice Choice)
{
	if (bAwaitingResult || !GetGoldenAgeOption(Choice).bEnabled)
	{
		return false;
	}
	ChosenGoldenAgeChoice = Choice;
	NoteChoiceChanged();
	return true;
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

const UDoETileDefinition* UDoEActionComposer::FindGreatPersonDefinition(FName GreatPersonId) const
{
	// The server's own rules host knows every Great Person of the game; a client finds it through the Asset Manager.
	const ADoEPlayerState* Player = GetPlayer();
	if (const IDoEActionHost* Host = Player ? Player->GetActionHost() : nullptr)
	{
		if (const UDoETileDefinition* Definition = Host->FindTileDefinition(GreatPersonId))
		{
			return Definition;
		}
	}
	return DoE::Presentation::FindTileDefinition(Controller, GreatPersonId);
}

FName UDoEActionComposer::GetGreatPersonToChoose() const
{
	const ADoEGameState* GameState = GetGameState();
	if (GetTask() != EDoEComposerTask::GreatPerson || !GameState)
	{
		return NAME_None;
	}
	return GameState->GetProgress().GreatPersonChoices[0];
}

int32 UDoEActionComposer::GetGreatPeopleLeftToChoose() const
{
	return GetTask() == EDoEComposerTask::GreatPerson ? GetGameState()->GetProgress().GreatPersonChoices.Num() : 0;
}

FText UDoEActionComposer::GetGreatPersonName() const
{
	const FName GreatPersonId = GetGreatPersonToChoose();
	if (GreatPersonId.IsNone())
	{
		return FText::GetEmpty();
	}
	const UDoETileDefinition* Definition = FindGreatPersonDefinition(GreatPersonId);
	return Definition && !Definition->DisplayName.IsEmpty() ? Definition->DisplayName : FText::FromName(GreatPersonId);
}

FDoEComposerOption UDoEActionComposer::GetGreatPersonOption(EDoEGreatPersonChoice Choice) const
{
	if (GetTask() != EDoEComposerTask::GreatPerson)
	{
		return FDoEComposerOption::Blocked(EDoEComposerBlock::NoInput);
	}
	TOptional<DoE::Rules::EGreatPersonChoice> RulesChoice;
	switch (Choice)
	{
	case EDoEGreatPersonChoice::Gold: RulesChoice = DoE::Rules::EGreatPersonChoice::Gold; break;
	case EDoEGreatPersonChoice::Population: RulesChoice = DoE::Rules::EGreatPersonChoice::Population; break;
	case EDoEGreatPersonChoice::Pantheon: RulesChoice = DoE::Rules::EGreatPersonChoice::Pantheon; break;
	case EDoEGreatPersonChoice::UseNow: RulesChoice = DoE::Rules::EGreatPersonChoice::UseNow; break;
	default: break;
	}
	const UDoETileDefinition* Definition = FindGreatPersonDefinition(GetGreatPersonToChoose());
	const TOptional<DoE::Rules::FTileSpec> GreatPerson = Definition ? Definition->ToTileSpec() : TOptional<DoE::Rules::FTileSpec>();
	if (!GreatPerson.IsSet())
	{
		// The server knows every Great Person; a client that cannot find this one leaves only what any Great Person allows.
		const bool bAlwaysAllowed = Choice == EDoEGreatPersonChoice::Gold || Choice == EDoEGreatPersonChoice::Population;
		return bAlwaysAllowed ? FDoEComposerOption::On() : FDoEComposerOption::Rejected(EDoEActionRejection::UnknownTile);
	}
	const EDoEActionRejection Rejection = ToActionRejection(
		DoE::Rules::CheckGreatPersonChoice(GreatPerson.GetPtrOrNull(), RulesChoice, GetPlayer()->GetPantheon()));
	return Rejection == EDoEActionRejection::None ? FDoEComposerOption::On() : FDoEComposerOption::Rejected(Rejection);
}

bool UDoEActionComposer::ChooseGreatPerson(EDoEGreatPersonChoice Choice)
{
	if (bAwaitingResult || !GetGreatPersonOption(Choice).bEnabled)
	{
		return false;
	}
	ChosenGreatPersonChoice = Choice;
	NoteChoiceChanged();
	return true;
}

void UDoEActionComposer::HandleProgressChanged()
{
	const FDoEGameProgress& Progress = GetGameState()->GetProgress();
	if (Progress.GreatPersonChoices != SeenGreatPersonChoices)
	{
		// A Great Person was chosen for (the request went through) or a new one earned: what was chosen is done with.
		SeenGreatPersonChoices = Progress.GreatPersonChoices;
		ClearSelection();
	}
	if (Progress.FreeActions != SeenFreeActions || bAwaitingFreeActionResult)
	{
		// A Free Action was used (one that earns the next leaves the count as it was), declined, lost to the timeout or
		// newly earned: what was chosen is done with.
		SeenFreeActions = Progress.FreeActions;
		ClearSelection();
	}
	OnChanged.Broadcast();
}
