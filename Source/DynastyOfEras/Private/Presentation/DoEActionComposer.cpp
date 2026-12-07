#include "Presentation/DoEActionComposer.h"

#include "AbilitySystemComponent.h"
#include "Algo/Count.h"
#include "Data/DoETechnologyDefinition.h"
#include "Data/DoETileDefinition.h"
#include "Engine/World.h"
#include "Game/DoEGameState.h"
#include "Game/DoEPlayerController.h"
#include "GAS/DoEActionAbilities.h"
#include "GAS/DoEActionEffects.h"
#include "GAS/DoEActionHost.h"
#include "GAS/DoEAttributeSet.h"
#include "GAS/DoEGameplayTags.h"
#include "Internationalization/StringTable.h"
#include "Internationalization/StringTableRegistry.h"
#include "Presentation/DoEBoardLooks.h"
#include "Rules/DoEActions.h"
#include "Rules/DoEEconomy.h"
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

	FDoEComposerOption FromRejection(EDoEActionRejection Rejection)
	{
		return Rejection == EDoEActionRejection::None ? FDoEComposerOption::On() : FDoEComposerOption::Rejected(Rejection);
	}

	FDoEComposerOption FromRejection(DoE::Rules::EActionRejection Rejection)
	{
		return FromRejection(ToActionRejection(Rejection));
	}

	/**
	 * The action buttons as they are laid out: the actions an Action Die (or a Free Action's value) pays for, then
	 * Purchase, which spends neither.
	 */
	const EDoEComposedAction ActionButtons[] = { EDoEComposedAction::Acquire, EDoEComposedAction::Build, EDoEComposedAction::Trade,
		EDoEComposedAction::Grow, EDoEComposedAction::Sell, EDoEComposedAction::Chop, EDoEComposedAction::Purchase };
}

FText UDoEActionComposer::GetComposerText(const TCHAR* Key)
{
	if (!FStringTableRegistry::Get().FindStringTable(ComposerStringTable).IsValid())
	{
		LOCTABLE_FROMFILE_GAME("DoEActionComposer", "DoEActionComposer", "Localization/StringTables/ActionComposer.csv");
	}
	return FText::FromStringTable(ComposerStringTable, Key);
}

int32& UDoEActionComposer::FTradeAmounts::operator[](EDoETradeGood Good)
{
	switch (Good)
	{
	case EDoETradeGood::Materials: return Materials;
	case EDoETradeGood::Luxuries: return Luxuries;
	default: return Food;
	}
}

int32 UDoEActionComposer::FTradeAmounts::operator[](EDoETradeGood Good) const
{
	switch (Good)
	{
	case EDoETradeGood::Materials: return Materials;
	case EDoETradeGood::Luxuries: return Luxuries;
	default: return Food;
	}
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
	Player->OnHoldingAreaChanged.AddUniqueDynamic(this, &UDoEActionComposer::HandleHoldingsChanged);
	Player->OnTerritoryChanged.AddUniqueDynamic(this, &UDoEActionComposer::HandleHoldingsChanged);
	Player->OnStockpileChanged.AddUniqueDynamic(this, &UDoEActionComposer::HandleHoldingsChanged);
	Player->OnPurchasedThisRoundChanged.AddUniqueDynamic(this, &UDoEActionComposer::HandlePurchasedChanged);
	Player->OnTechnologiesChanged.AddUniqueDynamic(this, &UDoEActionComposer::HandleTechnologiesChanged);
	Asc->GetGameplayAttributeValueChangeDelegate(UDoEAttributeSet::GetGoldAttribute()).AddUObject(this, &UDoEActionComposer::HandleGoldChanged);
	GameState->OnTurnStarted.AddUniqueDynamic(this, &UDoEActionComposer::HandleTurnStarted);
	GameState->OnRoundRolled.AddUniqueDynamic(this, &UDoEActionComposer::HandleGameMoved);
	GameState->OnGameOver.AddUniqueDynamic(this, &UDoEActionComposer::HandleGameMoved);
	GameState->OnProgressChanged.AddUniqueDynamic(this, &UDoEActionComposer::HandleProgressChanged);
	GameState->OnMarketChanged.AddUniqueDynamic(this, &UDoEActionComposer::HandleBoardChanged);
	GameState->OnBlackMarketChanged.AddUniqueDynamic(this, &UDoEActionComposer::HandleBoardChanged);
	SeenGreatPersonChoices = GameState->GetProgress().GreatPersonChoices;
	SeenFreeActions = GameState->GetProgress().PendingActions.Num();
	SeenTechnologyChoices = GameState->GetProgress().TechnologyChoices;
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

DoE::Rules::FPlayerStock UDoEActionComposer::GetStock() const
{
	return DoE::GAS::GetStock(*GetPlayer()->GetAbilitySystemComponent());
}

const UDoETileDefinition* UDoEActionComposer::FindTileDefinition(FName TileId) const
{
	// The server's own rules host knows every tile of the game; a client finds it through the Asset Manager.
	const ADoEPlayerState* Player = GetPlayer();
	if (const IDoEActionHost* Host = Player ? Player->GetActionHost() : nullptr)
	{
		if (const UDoETileDefinition* Definition = Host->FindTileDefinition(TileId))
		{
			return Definition;
		}
	}
	return DoE::Presentation::FindTileDefinition(Controller, TileId);
}

TOptional<DoE::Rules::FTileSpec> UDoEActionComposer::FindTileSpec(FName TileId) const
{
	const UDoETileDefinition* Definition = FindTileDefinition(TileId);
	return Definition ? Definition->ToTileSpec() : TOptional<DoE::Rules::FTileSpec>();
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
	// The first task that waits, by priority: Great Person > Technology > Golden Age > Free Action > Action Die (#126, #167).
	if (Progress.GreatPersonChoices.Num() > 0)
	{
		return EDoEComposerTask::GreatPerson;
	}
	if (Progress.TechnologyChoices > 0)
	{
		return EDoEComposerTask::Technology;
	}
	if (Player->IsGoldenAgePending())
	{
		return EDoEComposerTask::GoldenAge;
	}
	// The Free Action or limited Sell granted first is the one to use or decline now. A limited Acquire or limited Build
	// waits beside the task, which goes on, for the Player to take when they like (ChooseLimitedAction).
	const FDoEPendingAction* First = Progress.PendingActions.FindByPredicate([](const FDoEPendingAction& Action)
		{ return Action.Kind != EDoEPendingActionKind::LimitedAcquire && Action.Kind != EDoEPendingActionKind::LimitedBuild; });
	if (First)
	{
		return First->Kind == EDoEPendingActionKind::LimitedSell ? EDoEComposerTask::LimitedSell : EDoEComposerTask::FreeAction;
	}
	return EDoEComposerTask::ActionDie;
}

EDoEComposerTask UDoEActionComposer::GetActionTask() const
{
	const EDoEComposerTask Task = GetTask();
	return Task == EDoEComposerTask::FreeAction || Task == EDoEComposerTask::LimitedSell ? Task : EDoEComposerTask::ActionDie;
}

FDoEComposerOption UDoEActionComposer::JudgeInputFor(EDoEComposerTask Task) const
{
	const EDoEComposerTask Current = GetTask();
	if (Current == EDoEComposerTask::None)
	{
		return FDoEComposerOption::Blocked(EDoEComposerBlock::NoInput);
	}
	// A choice the turn waits for comes before the tasks after it, and says so.
	if (Task == EDoEComposerTask::ActionDie || Task == EDoEComposerTask::FreeAction || Task == EDoEComposerTask::LimitedSell)
	{
		const FDoEComposerOption Pending = JudgePendingChoices();
		if (!Pending.bEnabled)
		{
			return Pending;
		}
	}
	if (Current != Task)
	{
		return FDoEComposerOption::Blocked(EDoEComposerBlock::NoInput);
	}
	if (bAwaitingResult)
	{
		return FDoEComposerOption::Blocked(EDoEComposerBlock::AwaitingResult);
	}
	return FDoEComposerOption::On();
}

FDoEComposerOption UDoEActionComposer::JudgePendingChoices() const
{
	if (GetGameState()->GetProgress().GreatPersonChoices.Num() > 0)
	{
		return FDoEComposerOption::Rejected(EDoEActionRejection::GreatPersonChoicePending);
	}
	if (GetGameState()->GetProgress().TechnologyChoices > 0)
	{
		return FDoEComposerOption::Rejected(EDoEActionRejection::TechnologyChoicePending);
	}
	if (GetPlayer()->IsGoldenAgePending())
	{
		return FDoEComposerOption::Rejected(EDoEActionRejection::GoldenAgeChoicePending);
	}
	return FDoEComposerOption::On();
}

bool UDoEActionComposer::SpendsActionDie(EDoEComposedAction Action)
{
	return Action != EDoEComposedAction::None && Action != EDoEComposedAction::Purchase;
}

bool UDoEActionComposer::SpendsFreeAction(EDoEComposedAction Action)
{
	// A Free Action stands in for an Action Die, so it pays for what a die would.
	return SpendsActionDie(Action);
}

bool UDoEActionComposer::UsesHoldingAreaSlot(EDoEComposedAction Action)
{
	return Action == EDoEComposedAction::Acquire || Action == EDoEComposedAction::Build || Action == EDoEComposedAction::Purchase;
}

bool UDoEActionComposer::UsesDieValue(EDoEComposedAction Action)
{
	// None too: a die adjusted before its action is chosen keeps its steps until an action that ignores them.
	return Action != EDoEComposedAction::Grow && Action != EDoEComposedAction::Purchase;
}

FGameplayTag UDoEActionComposer::GetConfirmEventTag() const
{
	switch (GetTask())
	{
	case EDoEComposerTask::GreatPerson: return DoE::Tags::Event_Action_ChooseGreatPerson;
	case EDoEComposerTask::Technology: return DoE::Tags::Event_Action_ChooseTechnology;
	case EDoEComposerTask::GoldenAge: return DoE::Tags::Event_Action_ClaimGoldenAge;
	default: break;
	}
	return GetActionEventTag(ChosenAction);
}

FGameplayTag UDoEActionComposer::GetActionEventTag(EDoEComposedAction Action)
{
	switch (Action)
	{
	case EDoEComposedAction::Acquire: return DoE::Tags::Event_Action_Acquire;
	case EDoEComposedAction::Build: return DoE::Tags::Event_Action_Build;
	case EDoEComposedAction::Trade: return DoE::Tags::Event_Action_Trade;
	case EDoEComposedAction::Grow: return DoE::Tags::Event_Action_Grow;
	case EDoEComposedAction::Purchase: return DoE::Tags::Event_Action_Purchase;
	case EDoEComposedAction::Sell: return DoE::Tags::Event_Action_Sell;
	case EDoEComposedAction::Chop: return DoE::Tags::Event_Action_Chop;
	default: return FGameplayTag();
	}
}

FDoEComposerOption UDoEActionComposer::GetDieOption(int32 DieIndex) const
{
	const FDoEComposerOption Input = JudgeInputFor(EDoEComposerTask::ActionDie);
	if (!Input.bEnabled)
	{
		return Input;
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

FDoEComposerOption UDoEActionComposer::GetActionOption(EDoEComposedAction Action) const
{
	if (Action == EDoEComposedAction::Purchase)
	{
		// Not an action: neither a die nor a Free Action's value pays for it (UDoEPurchaseAbility), so neither is needed.
		return JudgePurchaseOpen();
	}
	const EDoEComposerTask Task = GetActionTask();
	const FDoEComposerOption Input = JudgeInputFor(Task);
	if (!Input.bEnabled)
	{
		return Input;
	}
	if (ChosenLimitedAction != 0)
	{
		// The limited action chosen pays, without a die or a Free Action, for its own action only.
		const TOptional<DoE::Rules::FPendingAction> Limited = FindLimitedAction(ChosenLimitedAction);
		if (!Limited.IsSet() || GetLimitedActionComposedAction(Limited->Kind) != Action)
		{
			return FDoEComposerOption::Rejected(EDoEActionRejection::NotALimitedAction);
		}
	}
	else if (Task == EDoEComposerTask::LimitedSell)
	{
		// A limited Sell pays for a Sell only, without a die (ADR-0010).
		if (Action != EDoEComposedAction::Sell)
		{
			return FDoEComposerOption::Rejected(EDoEActionRejection::NotALimitedAction);
		}
	}
	else if (Task == EDoEComposerTask::FreeAction && SpendsFreeAction(Action))
	{
		// A Free Action pays with the value chosen in place of a die, for the actions the server lets it pay for.
		const EDoEActionRejection FreeActionPays = DoE::GAS::CheckFreeActionPays(GetActionEventTag(Action));
		if (FreeActionPays != EDoEActionRejection::None)
		{
			return FDoEComposerOption::Rejected(FreeActionPays);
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
		// Its targets (a Market tile, maybe a slot to discard) are judged as they are chosen and at Confirm.
		if (GetPlayer()->IsBonusLapTurn())
		{
			return FDoEComposerOption::Rejected(EDoEActionRejection::NoAcquireInBonusLap);
		}
		// Off when no Sector it may take from holds a tile it can take, so it is not chosen only to find nothing there.
		return HasAcquirableMarketTile() ? FDoEComposerOption::On() : FDoEComposerOption::Blocked(EDoEComposerBlock::NoAcquirableTile);
	case EDoEComposedAction::Grow:
		// Grow takes no target and may spend no Food: the die and the pending choices are all it needs.
		return FDoEComposerOption::On();
	case EDoEComposedAction::Trade:
	{
		const DoE::Rules::FResources Held = GetStock().Resources;
		return Held.Food > 0 || Held.Materials > 0 || Held.Luxuries > 0 ? FDoEComposerOption::On()
			: FDoEComposerOption::Blocked(EDoEComposerBlock::NoGoodsToTrade);
	}
	case EDoEComposedAction::Build:
		// Which tile and where are judged once chosen (GetConfirmOption): a tile to Build is all it needs to start.
		return HasHoldingAreaTile() ? FDoEComposerOption::On() : FDoEComposerOption::Blocked(EDoEComposerBlock::HoldingAreaEmpty);
	case EDoEComposedAction::Sell:
		// The action value and the Stockpile settle whether any kind can be sold, by the server's rule; which one is
		// chosen after (GetConfirmOption).
		return FromRejection(CheckSellOf(FindFirstSellableKind()));
	case EDoEComposedAction::Chop:
		// Off when no Forest can be Chopped with the action value, so it is not chosen only to find none highlighted.
		return FindChoppableHexes().IsEmpty() ? FDoEComposerOption::Blocked(EDoEComposerBlock::NoChoppableHex) : FDoEComposerOption::On();
	default:
		return FDoEComposerOption::Off();
	}
}

FDoEComposerOption UDoEActionComposer::JudgePurchaseOpen() const
{
	// The turn and the choices it waits for first, as for every action: the server refuses a Purchase while a Great
	// Person or Golden Age choice waits (UDoEActionAbility::CheckRequest).
	const FDoEComposerOption Input = JudgeInputFor(GetActionTask());
	if (!Input.bEnabled)
	{
		// Off turn the Purchase button still says why, as the server would (TurnNotActive).
		const bool bOffTurn = Input.Block == EDoEComposerBlock::NoInput && GetPlayer() && GetGameState();
		return bOffTurn ? FDoEComposerOption::Rejected(EDoEActionRejection::TurnNotActive) : Input;
	}
	// In the server's order (CheckPurchase, then the cost): once a Round, then a tile to take, then the Gold.
	if (GetPlayer()->HasPurchasedThisRound())
	{
		return FDoEComposerOption::Rejected(EDoEActionRejection::AlreadyPurchasedThisRound);
	}
	if (GetGameState()->GetBlackMarket().IsEmpty())
	{
		// No tile is chosen yet, so the reason is the Black Market's, not a tile's (TileNotInBlackMarket).
		return FDoEComposerOption::Blocked(EDoEComposerBlock::BlackMarketEmpty);
	}
	return GetStock().Covers(DoE::Rules::PurchaseCost()) ? FDoEComposerOption::On() : FDoEComposerOption::Rejected(EDoEActionRejection::CannotAfford);
}

FDoEComposerOption UDoEActionComposer::JudgeTileChosen() const
{
	if (ChosenAction == EDoEComposedAction::Purchase)
	{
		return ChosenBlackMarketTile.IsNone() ? FDoEComposerOption::Blocked(EDoEComposerBlock::NoBlackMarketTileChosen) : FDoEComposerOption::On();
	}
	return ChosenMarketSector == 0 ? FDoEComposerOption::Blocked(EDoEComposerBlock::NoMarketTileChosen) : FDoEComposerOption::On();
}

FDoEComposerOption UDoEActionComposer::JudgePurchase(FName TileId, int32 DiscardSlot, const DoE::Rules::FHoldingArea& HoldingArea) const
{
	const ADoEPlayerState* Player = GetPlayer();
	return FromRejection(DoE::Rules::CheckPurchase(DoE::Rules::FPurchaseRequest{ TileId, DiscardSlot }, Player->HasPurchasedThisRound(),
		GetGameState()->GetBlackMarket(), HoldingArea, Player->GetRuleModifiers()));
}

FDoEComposerOption UDoEActionComposer::GetConfirmOption() const
{
	switch (GetTask())
	{
	case EDoEComposerTask::None:
		return FDoEComposerOption::Blocked(EDoEComposerBlock::NoInput);
	case EDoEComposerTask::GreatPerson:
		return bAwaitingResult ? FDoEComposerOption::Blocked(EDoEComposerBlock::AwaitingResult)
			: ChosenGreatPersonChoice == EDoEGreatPersonChoice::None ? FDoEComposerOption::Blocked(EDoEComposerBlock::NoChoiceMade)
			: GetGreatPersonOption(ChosenGreatPersonChoice);
	case EDoEComposerTask::Technology:
		return bAwaitingResult ? FDoEComposerOption::Blocked(EDoEComposerBlock::AwaitingResult)
			: ChosenTechnology.IsNone() ? FDoEComposerOption::Blocked(EDoEComposerBlock::NoChoiceMade)
			: GetTechnologyOption(ChosenTechnology);
	case EDoEComposerTask::GoldenAge:
		return bAwaitingResult ? FDoEComposerOption::Blocked(EDoEComposerBlock::AwaitingResult)
			: ChosenGoldenAgeChoice == EDoEGoldenAgeChoice::None ? FDoEComposerOption::Blocked(EDoEComposerBlock::NoChoiceMade)
			: GetGoldenAgeOption(ChosenGoldenAgeChoice);
	case EDoEComposerTask::FreeAction:
		if (ChosenAction == EDoEComposedAction::None && !bAwaitingResult)
		{
			return FDoEComposerOption::Blocked(FreeActionValue == 0 ? EDoEComposerBlock::NoValueChosen : EDoEComposerBlock::NoActionChosen);
		}
		break;
	case EDoEComposerTask::LimitedSell:
		if (ChosenAction == EDoEComposedAction::None && !bAwaitingResult)
		{
			return FDoEComposerOption::Blocked(EDoEComposerBlock::NoActionChosen);
		}
		break;
	default:
		if (ChosenAction == EDoEComposedAction::None && !bAwaitingResult)
		{
			return FDoEComposerOption::Blocked(ChosenDie == 0 ? EDoEComposerBlock::NoDieChosen : EDoEComposerBlock::NoActionChosen);
		}
		break;
	}
	const FDoEComposerOption Action = GetActionOption(ChosenAction);
	if (!Action.bEnabled)
	{
		return Action;
	}
	// A Purchase sends no die, so a die adjusted before it costs nothing yet.
	if (SpendsActionDie(ChosenAction) && DieSteps != 0 && !GetStock().Covers(DoE::Rules::DieAdjustmentCost({ DieSteps })))
	{
		return FDoEComposerOption::Rejected(EDoEActionRejection::CannotAfford);
	}
	// An action with targets or goods to pay checks them here.
	switch (ChosenAction)
	{
	case EDoEComposedAction::Trade:
		return JudgeTrade();
	case EDoEComposedAction::Grow:
		// The Food chosen may no longer be held.
		return JudgeGrowFood(GrowFood);
	case EDoEComposedAction::Acquire:
	case EDoEComposedAction::Purchase:
	{
		// A tile into the Holding Area: the tile, then a slot to discard from a full one, then the rules.
		const FDoEComposerOption Tile = JudgeTileChosen();
		if (!Tile.bEnabled)
		{
			return Tile;
		}
		if (ChosenHoldingAreaSlot == 0 && IsHoldingAreaFull())
		{
			return FDoEComposerOption::Blocked(EDoEComposerBlock::NoDiscardSlotChosen);
		}
		const DoE::Rules::FHoldingArea& HoldingArea = GetPlayer()->GetHoldingArea();
		return ChosenAction == EDoEComposedAction::Acquire
			? JudgeAcquire(ChosenMarketSector, ChosenMarketTile, ChosenHoldingAreaSlot, HoldingArea)
			: JudgePurchase(ChosenBlackMarketTile, ChosenHoldingAreaSlot, HoldingArea);
	}
	case EDoEComposedAction::Build:
	{
		if (ChosenHoldingAreaSlot == 0)
		{
			return FDoEComposerOption::Blocked(EDoEComposerBlock::NoBuildTileChosen);
		}
		// The tile's cost (Materials for a Wonder or a tile with Military, #160) is paid with the die adjustment's, as the
		// server adds them up (UDoEBuildAbility::CheckAction, then the affordability check).
		if (const TOptional<DoE::Rules::FTileSpec> Spec = GetChosenBuildTileSpec())
		{
			DoE::Rules::FPlayerStock Cost;
			Cost.Resources = Spec->Cost;
			if (!GetStock().Covers(Cost + DoE::Rules::DieAdjustmentCost({ DieSteps })))
			{
				return FDoEComposerOption::Rejected(EDoEActionRejection::CannotAfford);
			}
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
		if (IsLimitedBuildChosen() && ChosenTileValue == 0)
		{
			return FDoEComposerOption::Blocked(EDoEComposerBlock::NoValueChosen);
		}
		if (NeedsStorehouseSector())
		{
			if (ChosenStorehouseSector == 0)
			{
				return FDoEComposerOption::Blocked(EDoEComposerBlock::NoStorehouseSectorChosen);
			}
			const FDoEComposerOption Sector = GetStorehouseSectorOption(ChosenStorehouseSector);
			if (!Sector.bEnabled)
			{
				return Sector;
			}
			// The Storehouse or the Stockpile may have changed since the kept kinds were chosen: the rules judge them again.
			if (NeedsKeptWareTypes() && KeptWareTypes.Num() != DoE::Rules::FStockpile::NumSlots)
			{
				return FDoEComposerOption::Blocked(EDoEComposerBlock::KeptWareTypesNotChosen);
			}
			return FromRejection(DoE::Rules::CheckStorehouseTake(ChosenStorehouseSector, GetChosenSectorWares(), GetPlayer()->GetStockpile(),
				GetRequestKeptWareTypes()));
		}
		return Action;
	}
	case EDoEComposedAction::Sell:
	{
		const FName Kind = GetChosenSoldWareKind();
		return Kind.IsNone() ? FDoEComposerOption::Blocked(EDoEComposerBlock::SoldWareKindNotChosen) : FromRejection(CheckSellOf(Kind));
	}
	case EDoEComposedAction::Chop:
		// A hex chosen with another die value may no longer be choppable.
		return ChosenHex.IsSet() && GetHighlightedHexes().Contains(ChosenHex.GetValue()) ? Action
			: FDoEComposerOption::Blocked(EDoEComposerBlock::NoHexChosen);
	default:
		return Action;
	}
}

int32 UDoEActionComposer::GetActionValue() const
{
	if (ChosenLimitedAction != 0)
	{
		// A limited action has no die value.
		return 0;
	}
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
	if (GetTask() == EDoEComposerTask::FreeAction)
	{
		// A Free Action's value is chosen outright: paying to change it is never meant (CheckFreeAction).
		return FDoEComposerOption::Rejected(EDoEActionRejection::FreeActionAdjusted);
	}
	const FDoEComposerOption Input = JudgeInputFor(EDoEComposerTask::ActionDie);
	if (!Input.bEnabled)
	{
		return Input;
	}
	if (ChosenDie == 0)
	{
		return FDoEComposerOption::Blocked(EDoEComposerBlock::NoDieChosen);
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
	const FDoEComposerOption Steps = FromRejection(DoE::Rules::CheckDieAdjustment(Next));
	if (!Steps.bEnabled)
	{
		return Steps;
	}
	// A step back toward the rolled value only lowers the cost.
	if (FMath::Abs(Next.Steps) > FMath::Abs(DieSteps) && !GetStock().Covers(DoE::Rules::DieAdjustmentCost(Next)))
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

int32 UDoEActionComposer::GetBuildCostPreview() const
{
	if (ChosenAction != EDoEComposedAction::Build)
	{
		return 0;
	}
	const TOptional<DoE::Rules::FTileSpec> Spec = GetChosenBuildTileSpec();
	return Spec.IsSet() ? Spec->Cost.Materials : 0;
}

int32 UDoEActionComposer::GetGrowPreview() const
{
	return ChosenAction == EDoEComposedAction::Grow ? DoE::Rules::GrowGain(GrowFood).Population : 0;
}

FDoEComposerOption UDoEActionComposer::JudgeGrowFood(int32 Food) const
{
	const FDoEComposerOption Allowed = FromRejection(DoE::Rules::CheckGrow(Food));
	if (!Allowed.bEnabled)
	{
		return Allowed;
	}
	return GetStock().Covers(DoE::Rules::GrowCost(Food)) ? FDoEComposerOption::On()
		: FDoEComposerOption::Rejected(EDoEActionRejection::CannotAfford);
}

FDoEComposerOption UDoEActionComposer::GetGrowFoodOption(int32 Food) const
{
	if (ChosenAction != EDoEComposedAction::Grow)
	{
		return FDoEComposerOption::Blocked(EDoEComposerBlock::NoActionChosen);
	}
	if (bAwaitingResult)
	{
		return FDoEComposerOption::Blocked(EDoEComposerBlock::AwaitingResult);
	}
	return JudgeGrowFood(Food);
}

bool UDoEActionComposer::ChooseGrowFood(int32 Food)
{
	if (!GetGrowFoodOption(Food).bEnabled)
	{
		return false;
	}
	GrowFood = Food;
	NoteChoiceChanged();
	return true;
}

FDoESellPreview UDoEActionComposer::GetSellPreview() const
{
	FDoESellPreview Preview;
	if (ChosenAction != EDoEComposedAction::Sell || !GetActionOption(EDoEComposedAction::Sell).bEnabled)
	{
		return Preview;
	}
	const FName Kind = GetChosenSoldWareKind();
	if (Kind.IsNone() || CheckSellOf(Kind) != DoE::Rules::EActionRejection::None)
	{
		return Preview;
	}
	Preview.Wares = GetPlayer()->GetStockpile().CountOfKind(Kind);
	const DoE::Rules::FPlayerStock Gain = DoE::Rules::SellGain(Preview.Wares, GetGameState()->GetProgress().SellVictoryPointsPerWare);
	Preview.Gold = Gain.Resources.Gold;
	Preview.VictoryPoints = Gain.VictoryPoints;
	return Preview;
}

bool UDoEActionComposer::IsSellable(const DoE::Rules::FStockpileSlot& Held) const
{
	return !Held.IsEmpty() && (GetTask() == EDoEComposerTask::LimitedSell || Held.Number == GetActionValue());
}

DoE::Rules::EActionRejection UDoEActionComposer::CheckSellOf(FName Kind) const
{
	const DoE::Rules::FStockpile& Stockpile = GetPlayer()->GetStockpile();
	return GetTask() == EDoEComposerTask::LimitedSell ? DoE::Rules::CheckLimitedSell(Stockpile, Kind)
		: DoE::Rules::CheckSell(GetActionValue(), Stockpile, Kind);
}

FName UDoEActionComposer::FindFirstSellableKind() const
{
	const ADoEPlayerState* Player = GetPlayer();
	for (int32 Slot = 1; Player && Slot <= DoE::Rules::FStockpile::NumSlots; ++Slot)
	{
		const DoE::Rules::FStockpileSlot Held = Player->GetStockpile().GetSlot(Slot);
		if (IsSellable(Held))
		{
			return Held.Type;
		}
	}
	return NAME_None;
}

TArray<FDoESellKindChoice> UDoEActionComposer::GetSoldWareKindChoices() const
{
	TArray<FDoESellKindChoice> Choices;
	if (ChosenAction != EDoEComposedAction::Sell || !GetActionOption(EDoEComposedAction::Sell).bEnabled)
	{
		return Choices;
	}
	const int32 VictoryPointsPerWare = GetGameState()->GetProgress().SellVictoryPointsPerWare;
	for (int32 Slot = 1; Slot <= DoE::Rules::FStockpile::NumSlots; ++Slot)
	{
		const DoE::Rules::FStockpileSlot Held = GetPlayer()->GetStockpile().GetSlot(Slot);
		if (!IsSellable(Held))
		{
			continue;
		}
		FDoESellKindChoice& Choice = Choices.AddDefaulted_GetRef();
		Choice.WareType = Held.Type;
		Choice.Number = Held.Number;
		Choice.Count = Held.Count;
		const DoE::Rules::FPlayerStock Gain = DoE::Rules::SellGain(Held.Count, VictoryPointsPerWare);
		Choice.VictoryPoints = Gain.VictoryPoints;
		Choice.Gold = Gain.Resources.Gold;
	}
	// A lone match is the kind to sell without a choice.
	const FName Chosen = Choices.Num() == 1 ? Choices[0].WareType : ChosenSoldWareKind;
	for (FDoESellKindChoice& Choice : Choices)
	{
		Choice.bChosen = Choice.WareType == Chosen;
	}
	return Choices;
}

bool UDoEActionComposer::NeedsSoldWareKind() const
{
	return GetSoldWareKindChoices().Num() > 1;
}

FName UDoEActionComposer::GetChosenSoldWareKind() const
{
	for (const FDoESellKindChoice& Choice : GetSoldWareKindChoices())
	{
		if (Choice.bChosen)
		{
			return Choice.WareType;
		}
	}
	return NAME_None;
}

bool UDoEActionComposer::ChooseSoldWareKind(FName WareType)
{
	if (bAwaitingResult || WareType.IsNone()
		|| !GetSoldWareKindChoices().ContainsByPredicate([WareType](const FDoESellKindChoice& Choice) { return Choice.WareType == WareType; }))
	{
		return false;
	}
	ChosenSoldWareKind = WareType;
	NoteChoiceChanged();
	return true;
}

DoE::Rules::FTradeRequest UDoEActionComposer::MakeTradeRequest(EDoETradeGood Good, int32 Delta) const
{
	FTradeAmounts Amounts = TradeAmounts;
	Amounts[Good] += Delta;
	return DoE::Rules::FTradeRequest{ Amounts.Food, Amounts.Materials, Amounts.Luxuries };
}

FDoEComposerOption UDoEActionComposer::JudgeTrade(EDoETradeGood Good, int32 Delta) const
{
	const DoE::Rules::FTradeRequest Request = MakeTradeRequest(Good, Delta);
	const FDoEComposerOption Allowed = FromRejection(DoE::Rules::CheckTrade(Request, GetActionValue()));
	if (!Allowed.bEnabled)
	{
		return Allowed;
	}
	return GetStock().Covers(DoE::Rules::TradeCost(Request)) ? FDoEComposerOption::On()
		: FDoEComposerOption::Rejected(EDoEActionRejection::CannotAfford);
}

FDoEComposerOption UDoEActionComposer::JudgeTradeInput() const
{
	if (ChosenAction != EDoEComposedAction::Trade)
	{
		return FDoEComposerOption::Blocked(EDoEComposerBlock::NoActionChosen);
	}
	return bAwaitingResult ? FDoEComposerOption::Blocked(EDoEComposerBlock::AwaitingResult) : FDoEComposerOption::On();
}

int32 UDoEActionComposer::GetTradeAmount(EDoETradeGood Good) const
{
	return TradeAmounts[Good];
}

FDoEComposerOption UDoEActionComposer::GetTradeIncreaseOption(EDoETradeGood Good) const
{
	const FDoEComposerOption Input = JudgeTradeInput();
	return Input.bEnabled ? JudgeTrade(Good, 1) : Input;
}

FDoEComposerOption UDoEActionComposer::GetTradeDecreaseOption(EDoETradeGood Good) const
{
	const FDoEComposerOption Input = JudgeTradeInput();
	if (!Input.bEnabled)
	{
		return Input;
	}
	return GetTradeAmount(Good) > 0 ? FDoEComposerOption::On() : FDoEComposerOption::Off();
}

bool UDoEActionComposer::IncreaseTradeGood(EDoETradeGood Good)
{
	if (!GetTradeIncreaseOption(Good).bEnabled)
	{
		return false;
	}
	++TradeAmounts[Good];
	NoteChoiceChanged();
	return true;
}

bool UDoEActionComposer::DecreaseTradeGood(EDoETradeGood Good)
{
	if (!GetTradeDecreaseOption(Good).bEnabled)
	{
		return false;
	}
	--TradeAmounts[Good];
	NoteChoiceChanged();
	return true;
}

FDoETradePreview UDoEActionComposer::GetTradePreview() const
{
	const DoE::Rules::FPlayerStock Gain = DoE::Rules::TradeGain(MakeTradeRequest());
	FDoETradePreview Preview;
	Preview.Gold = Gain.Resources.Gold;
	return Preview;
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
	if (ChosenDie != DieIndex || ChosenLimitedAction != 0)
	{
		ChosenDie = DieIndex;
		DieSteps = 0;
		ChosenAction = EDoEComposedAction::None;
		ChosenLimitedAction = 0;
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
		if (SpendsActionDie(Action) && !UsesDieValue(Action))
		{
			// The server refuses an adjustment the action ignores, and it would cost Population for nothing. A Purchase
			// sends no die, so the die keeps its adjustment for the action after it.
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
	if (ChosenLimitedAction != 0)
	{
		// A limited Acquire takes from any Sector: those holding a tile it may take.
		TArray<int32> Sectors;
		for (int32 Sector = DoE::Rules::ActionDieMin; Sector <= DoE::Rules::ActionDieMax; ++Sector)
		{
			if (!GetHighlightedMarketTiles(Sector).IsEmpty())
			{
				Sectors.Add(Sector);
			}
		}
		return Sectors;
	}
	// Acquire is chosen only while it is on, and the selection is cleared once the game moves on.
	return GetMarketSectorsInReach(ChosenAction == EDoEComposedAction::Acquire ? GetActionValue() : 0);
}

TArray<FName> UDoEActionComposer::GetHighlightedMarketTiles(int32 Sector) const
{
	TArray<FName> Tiles;
	if (ChosenLimitedAction == 0 || ChosenAction != EDoEComposedAction::Acquire || !GetGameState())
	{
		return Tiles;
	}
	for (const FName TileId : GetGameState()->GetMarketSector(Sector))
	{
		// The tile alone, as GetMarketTileOption judges it: the discard is chosen after.
		if (!Tiles.Contains(TileId) && JudgeAcquire(Sector, TileId, 0, DoE::Rules::FHoldingArea()).bEnabled)
		{
			Tiles.Add(TileId);
		}
	}
	return Tiles;
}

bool UDoEActionComposer::HasAcquirableMarketTile() const
{
	if (ChosenLimitedAction != 0)
	{
		for (int32 Sector = DoE::Rules::ActionDieMin; Sector <= DoE::Rules::ActionDieMax; ++Sector)
		{
			for (const FName TileId : GetGameState()->GetMarketSector(Sector))
			{
				if (JudgeAcquire(Sector, TileId, 0, DoE::Rules::FHoldingArea()).bEnabled)
				{
					return true;
				}
			}
		}
		return false;
	}
	for (const int32 Sector : GetMarketSectorsInReach(GetActionValue()))
	{
		for (const FName TileId : GetGameState()->GetMarketSector(Sector))
		{
			// The tile alone, as GetMarketTileOption judges it: the discard is chosen after.
			if (JudgeAcquire(Sector, TileId, 0, DoE::Rules::FHoldingArea()).bEnabled)
			{
				return true;
			}
		}
	}
	return false;
}

TArray<int32> UDoEActionComposer::GetMarketSectorsInReach(int32 Value) const
{
	TArray<int32> Sectors;
	if (Value == 0 || !GetPlayer())
	{
		return Sectors;
	}
	const int32 Reach = GetPlayer()->GetRuleModifiers().AcquireSectorReach;
	for (int32 Sector = DoE::Rules::ActionDieMin; Sector <= DoE::Rules::ActionDieMax; ++Sector)
	{
		if (DoE::Rules::DieValueDistance(Sector, Value) <= Reach)
		{
			Sectors.Add(Sector);
		}
	}
	return Sectors;
}

FDoEComposerOption UDoEActionComposer::JudgeAcquire(int32 Sector, FName TileId, int32 DiscardSlot,
	const DoE::Rules::FHoldingArea& HoldingArea) const
{
	if (ChosenLimitedAction != 0)
	{
		// From any Sector, of a tile the limited Acquire allows, as the server judges it (UDoEAcquireAbility).
		const TOptional<DoE::Rules::FPendingAction> Limited = FindLimitedAction(ChosenLimitedAction);
		return FromRejection(DoE::Rules::CheckLimitedAcquire(DoE::Rules::FAcquireRequest{ Sector, TileId, DiscardSlot },
			GetGameState()->GetMarketSector(Sector), HoldingArea, GetPlayer()->GetRuleModifiers(), FindTileSpec(TileId),
			Limited.IsSet() ? Limited->Targets : TArray<DoE::Rules::FTileCondition>()));
	}
	const UDoETileDefinition* Tile = FindTileDefinition(TileId);
	const TOptional<DoE::Rules::ETileCategory> Category = Tile ? DoE::Data::ToRules(Tile->Category) : TOptional<DoE::Rules::ETileCategory>();
	return FromRejection(DoE::Rules::CheckAcquire(DoE::Rules::FAcquireRequest{ Sector, TileId, DiscardSlot }, GetActionValue(),
		GetGameState()->GetMarketSector(Sector), HoldingArea, GetPlayer()->GetRuleModifiers(), Category));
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
	return JudgeAcquire(Sector, TileId, 0, DoE::Rules::FHoldingArea());
}

bool UDoEActionComposer::ChooseMarketTile(int32 Sector, FName TileId)
{
	const FDoEComposerOption Option = GetMarketTileOption(Sector, TileId);
	if (!Option.bEnabled)
	{
		// A click on the board while Acquire is chosen: say why it was not taken.
		if (ChosenAction == EDoEComposedAction::Acquire)
		{
			NoteClickRefused(Option);
		}
		return false;
	}
	ChosenMarketSector = Sector;
	ChosenMarketTile = TileId;
	ChosenHoldingAreaSlot = 0;
	NoteChoiceChanged();
	return true;
}

FDoEComposerOption UDoEActionComposer::GetBlackMarketTileOption(FName TileId) const
{
	if (ChosenAction != EDoEComposedAction::Purchase)
	{
		const FDoEComposerOption Action = GetActionOption(EDoEComposedAction::Purchase);
		return Action.bEnabled ? FDoEComposerOption::Blocked(EDoEComposerBlock::NoActionChosen) : Action;
	}
	const FDoEComposerOption Action = GetActionOption(ChosenAction);
	if (!Action.bEnabled)
	{
		return Action;
	}
	// The tile alone: an empty Holding Area leaves out the discard, which is chosen after the tile.
	return JudgePurchase(TileId, 0, DoE::Rules::FHoldingArea());
}

bool UDoEActionComposer::ChooseBlackMarketTile(FName TileId)
{
	const FDoEComposerOption Option = GetBlackMarketTileOption(TileId);
	if (!Option.bEnabled)
	{
		// A click on the Black Market while Purchase is chosen: say why it was not taken.
		if (ChosenAction == EDoEComposedAction::Purchase)
		{
			NoteClickRefused(Option);
		}
		return false;
	}
	ChosenBlackMarketTile = TileId;
	ChosenHoldingAreaSlot = 0;
	NoteChoiceChanged();
	return true;
}

FDoEComposerOption UDoEActionComposer::GetHoldingAreaSlotOption(int32 SlotIndex) const
{
	if (!UsesHoldingAreaSlot(ChosenAction))
	{
		return FDoEComposerOption::Blocked(GetTask() == EDoEComposerTask::None ? EDoEComposerBlock::NoInput : EDoEComposerBlock::NoActionChosen);
	}
	const FDoEComposerOption Action = GetActionOption(ChosenAction);
	if (!Action.bEnabled)
	{
		return Action;
	}
	if (ChosenAction != EDoEComposedAction::Build)
	{
		const FDoEComposerOption Tile = JudgeTileChosen();
		if (!Tile.bEnabled)
		{
			return Tile;
		}
		// An Acquire or a Purchase discards only from a full Holding Area, and only a slot it has.
		const bool bDiscardable = IsHoldingAreaFull()
			&& DoE::Rules::FHoldingArea::IsValidSlot(SlotIndex, GetPlayer()->GetRuleModifiers().HoldingAreaSlots);
		return bDiscardable ? FDoEComposerOption::On() : FDoEComposerOption::Rejected(EDoEActionRejection::InvalidDiscardSlot);
	}
	// A Build takes the tile to Build from a slot that holds one.
	return GetPlayer()->GetHoldingArea().GetSlot(SlotIndex).IsNone() ? FDoEComposerOption::Rejected(EDoEActionRejection::EmptyHoldingAreaSlot)
		: FDoEComposerOption::On();
}

bool UDoEActionComposer::ChooseHoldingAreaSlot(int32 SlotIndex)
{
	const FDoEComposerOption Option = GetHoldingAreaSlotOption(SlotIndex);
	if (!Option.bEnabled)
	{
		// A click on the HUD while an action with a slot is chosen: say why it was not taken.
		if (UsesHoldingAreaSlot(ChosenAction))
		{
			NoteClickRefused(Option);
		}
		return false;
	}
	if (ChosenHoldingAreaSlot != SlotIndex)
	{
		ChosenHoldingAreaSlot = SlotIndex;
		// A new tile to Build drops the hex, Storehouse Sector and kept Ware kinds chosen for the last one.
		ChosenHex.Reset();
		ChosenStorehouseSector = 0;
		KeptWareTypes.Reset();
	}
	NoteChoiceChanged();
	return true;
}

FDoEComposerOption UDoEActionComposer::GetHexOption(int32 Q, int32 R) const
{
	if (ChosenAction == EDoEComposedAction::Chop)
	{
		const FDoEComposerOption Action = GetActionOption(ChosenAction);
		if (!Action.bEnabled)
		{
			return Action;
		}
		return FromRejection(DoE::Rules::CheckChop(*GetPlayer()->GetTerritory(), DoE::Rules::FHex(Q, R), GetActionValue()));
	}
	if (ChosenAction != EDoEComposedAction::Build)
	{
		const FDoEComposerOption Action = GetActionOption(EDoEComposedAction::Build);
		return Action.bEnabled ? FDoEComposerOption::Blocked(EDoEComposerBlock::NoActionChosen) : Action;
	}
	const FDoEComposerOption Action = GetActionOption(ChosenAction);
	if (!Action.bEnabled)
	{
		return Action;
	}
	if (ChosenHoldingAreaSlot == 0)
	{
		return FDoEComposerOption::Blocked(EDoEComposerBlock::NoBuildTileChosen);
	}
	const ADoEPlayerState* Player = GetPlayer();
	const UDoETileDefinition* Tile = FindTileDefinition(Player->GetHoldingArea().GetSlot(ChosenHoldingAreaSlot));
	const TOptional<DoE::Rules::FTileSpec> Spec = Tile ? Tile->ToTileSpec() : TOptional<DoE::Rules::FTileSpec>();
	if (!Spec.IsSet() || !Player->GetTerritory())
	{
		return FDoEComposerOption::Rejected(EDoEActionRejection::UnknownTile);
	}
	auto Lookup = [this](FName TileId) { return FindTileSpec(TileId); };
	if (IsLimitedBuildChosen())
	{
		return FromRejection(DoE::Rules::CheckLimitedBuildPlacement(*Player->GetTerritory(), DoE::Rules::FHex(Q, R), Spec.GetValue(),
			Player->GetRuleModifiers(), Lookup));
	}
	return FromRejection(DoE::Rules::CheckBuildPlacement(*Player->GetTerritory(), DoE::Rules::FHex(Q, R), Spec.GetValue(),
		GetActionValue(), Player->GetRuleModifiers(), Lookup));
}

bool UDoEActionComposer::ChooseHex(int32 Q, int32 R)
{
	const FDoEComposerOption Option = GetHexOption(Q, R);
	if (!Option.bEnabled)
	{
		// A click on the Territory while Build or Chop is chosen: say why it was not taken.
		if (ChosenAction == EDoEComposedAction::Build || ChosenAction == EDoEComposedAction::Chop)
		{
			NoteClickRefused(Option);
		}
		return false;
	}
	ChosenHex = FIntPoint(Q, R);
	NoteChoiceChanged();
	return true;
}

TOptional<DoE::Rules::FTileSpec> UDoEActionComposer::GetChosenBuildTileSpec() const
{
	const ADoEPlayerState* Player = GetPlayer();
	if (ChosenHoldingAreaSlot == 0 || !Player)
	{
		return {};
	}
	const UDoETileDefinition* Tile = FindTileDefinition(Player->GetHoldingArea().GetSlot(ChosenHoldingAreaSlot));
	return Tile ? Tile->ToTileSpec() : TOptional<DoE::Rules::FTileSpec>();
}

bool UDoEActionComposer::NeedsStorehouseSector() const
{
	if (ChosenAction != EDoEComposedAction::Build)
	{
		return false;
	}
	const TOptional<DoE::Rules::FTileSpec> Spec = GetChosenBuildTileSpec();
	return Spec.IsSet() && Spec->bTakesStorehouseSector;
}

bool UDoEActionComposer::IsChoosingOnMarketBoard() const
{
	switch (ChosenAction)
	{
	case EDoEComposedAction::Acquire:
	case EDoEComposedAction::Purchase:
		return true;
	case EDoEComposedAction::Build:
		// The hex is chosen on the Territory first; the Storehouse Sector, drawn on the Market board, comes next, and the
		// step stays there (with the kept Ware kinds) until the Build is confirmed, as an Acquire's does after its tile.
		return ChosenHex.IsSet() && NeedsStorehouseSector();
	default:
		return false;
	}
}

FDoEComposerOption UDoEActionComposer::GetStorehouseSectorOption(int32 Sector) const
{
	if (ChosenAction != EDoEComposedAction::Build)
	{
		return FDoEComposerOption::Blocked(GetTask() == EDoEComposerTask::None ? EDoEComposerBlock::NoInput : EDoEComposerBlock::NoActionChosen);
	}
	const FDoEComposerOption Action = GetActionOption(ChosenAction);
	if (!Action.bEnabled)
	{
		return Action;
	}
	if (ChosenHoldingAreaSlot == 0)
	{
		return FDoEComposerOption::Blocked(EDoEComposerBlock::NoBuildTileChosen);
	}
	if (!NeedsStorehouseSector())
	{
		return FDoEComposerOption::Blocked(EDoEComposerBlock::NotAShip);
	}
	if (!ChosenHex.IsSet())
	{
		return FDoEComposerOption::Blocked(EDoEComposerBlock::NoHexChosen);
	}
	// Any Sector 1 to 6 may be taken: when its Wares overflow the Stockpile, the next step keeps three kinds. Judged
	// without its Wares, the rules check only the Sector.
	return FromRejection(DoE::Rules::CheckStorehouseTake(Sector, {}, GetPlayer()->GetStockpile()));
}

TArray<DoE::Rules::FWare> UDoEActionComposer::GetChosenSectorWares() const
{
	TArray<DoE::Rules::FWare> Wares;
	const ADoEGameState* GameState = GetGameState();
	if (ChosenStorehouseSector == 0 || !GameState)
	{
		return Wares;
	}
	// A learned Technology may send the Ship to the Sectors after the chosen one too.
	const ADoEPlayerState* Player = GetPlayer();
	for (const int32 Sector : DoE::Rules::ShipStorehouseSectors(ChosenStorehouseSector, Player ? Player->GetRuleModifiers().ExtraStorehouseSectors : 0))
	{
		for (const FDoEWare& Ware : GameState->GetStorehouseSector(Sector))
		{
			Wares.Add(Ware.ToRules());
		}
	}
	return Wares;
}

bool UDoEActionComposer::NeedsKeptWareTypes() const
{
	const ADoEPlayerState* Player = GetPlayer();
	return Player && NeedsStorehouseSector() && ChosenStorehouseSector != 0 && Player->GetStockpile().MustChooseKept(GetChosenSectorWares());
}

TArray<FDoEWareKeepChoice> UDoEActionComposer::GetWareKeepChoices() const
{
	TArray<FDoEWareKeepChoice> Choices;
	if (!NeedsKeptWareTypes())
	{
		return Choices;
	}
	const DoE::Rules::FStockpile& Stockpile = GetPlayer()->GetStockpile();
	const TArray<DoE::Rules::FWare> Incoming = GetChosenSectorWares();
	for (const DoE::Rules::FWare& Kind : Stockpile.ListTypesWith(Incoming))
	{
		FDoEWareKeepChoice& Choice = Choices.AddDefaulted_GetRef();
		Choice.WareType = Kind.Type;
		Choice.Number = Kind.Number;
		Choice.HeldCount = Stockpile.CountOfKind(Kind.Type);
		Choice.IncomingCount = Algo::CountIf(Incoming, [&Kind](const DoE::Rules::FWare& Ware) { return Ware.Type == Kind.Type; });
		Choice.bKept = KeptWareTypes.Contains(Kind.Type);
	}
	return Choices;
}

bool UDoEActionComposer::ToggleKeptWareType(FName WareType)
{
	if (bAwaitingResult || !NeedsKeptWareTypes())
	{
		return false;
	}
	if (KeptWareTypes.Remove(WareType) > 0)
	{
		NoteChoiceChanged();
		return true;
	}
	const bool bListed = GetWareKeepChoices().ContainsByPredicate([WareType](const FDoEWareKeepChoice& Choice) { return Choice.WareType == WareType; });
	if (!bListed || KeptWareTypes.Num() >= DoE::Rules::FStockpile::NumSlots)
	{
		return false;
	}
	KeptWareTypes.Add(WareType);
	NoteChoiceChanged();
	return true;
}

TArray<FDoEWareCount> UDoEActionComposer::GetDroppedWares() const
{
	TArray<FDoEWareCount> Dropped;
	if (!NeedsKeptWareTypes() || KeptWareTypes.Num() != DoE::Rules::FStockpile::NumSlots)
	{
		return Dropped;
	}
	for (const FDoEWareKeepChoice& Choice : GetWareKeepChoices())
	{
		if (!Choice.bKept)
		{
			Dropped.Add({ Choice.WareType, Choice.Number, Choice.HeldCount + Choice.IncomingCount });
		}
	}
	return Dropped;
}

TArray<FName> UDoEActionComposer::GetRequestKeptWareTypes() const
{
	return NeedsKeptWareTypes() ? KeptWareTypes : TArray<FName>();
}

bool UDoEActionComposer::ChooseStorehouseSector(int32 Sector)
{
	const FDoEComposerOption Option = GetStorehouseSectorOption(Sector);
	if (!Option.bEnabled)
	{
		// A click on the Storehouse while a Ship's Build is chosen: say why it was not taken.
		if (NeedsStorehouseSector())
		{
			NoteClickRefused(Option);
		}
		return false;
	}
	if (ChosenStorehouseSector != Sector)
	{
		// Another Sector brings other kinds to keep.
		ChosenStorehouseSector = Sector;
		KeptWareTypes.Reset();
	}
	NoteChoiceChanged();
	return true;
}

TArray<FIntPoint> UDoEActionComposer::FindChoppableHexes() const
{
	TArray<FIntPoint> Hexes;
	const ADoEPlayerState* Player = GetPlayer();
	const int32 Value = GetActionValue();
	if (!Player || !Player->GetTerritory() || Value == 0)
	{
		return Hexes;
	}
	for (const DoE::Rules::FHex& Hex : DoE::Rules::FindChoppableHexes(*Player->GetTerritory(), Value))
	{
		Hexes.Add(FIntPoint(Hex.Q, Hex.R));
	}
	return Hexes;
}

TArray<FIntPoint> UDoEActionComposer::GetHighlightedHexes() const
{
	TArray<FIntPoint> Hexes;
	const ADoEPlayerState* Player = GetPlayer();
	if (ChosenAction == EDoEComposedAction::Chop)
	{
		return FindChoppableHexes();
	}
	if (ChosenAction != EDoEComposedAction::Build || ChosenHoldingAreaSlot == 0 || !Player || !Player->GetTerritory())
	{
		return Hexes;
	}
	const UDoETileDefinition* Tile = FindTileDefinition(Player->GetHoldingArea().GetSlot(ChosenHoldingAreaSlot));
	const TOptional<DoE::Rules::FTileSpec> Spec = Tile ? Tile->ToTileSpec() : TOptional<DoE::Rules::FTileSpec>();
	const int32 Value = GetActionValue();
	const bool bLimited = IsLimitedBuildChosen();
	if (!Spec.IsSet() || (Value == 0 && !bLimited))
	{
		return Hexes;
	}
	auto Lookup = [this](FName TileId) { return FindTileSpec(TileId); };
	// A limited Build skips the Tile Value condition (ADR-0010).
	const TArray<DoE::Rules::FHex> Buildable = bLimited
		? DoE::Rules::FindLimitedBuildableHexes(*Player->GetTerritory(), Spec.GetValue(), Player->GetRuleModifiers(), Lookup)
		: DoE::Rules::FindBuildableHexes(*Player->GetTerritory(), Spec.GetValue(), Value, Player->GetRuleModifiers(), Lookup);
	for (const DoE::Rules::FHex& Hex : Buildable)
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
	if (bAwaitingResult)
	{
		// The request on its way was made from these choices; its result still belongs to them.
		return;
	}
	if (ChosenGreatPersonChoice != EDoEGreatPersonChoice::None)
	{
		ChosenGreatPersonChoice = EDoEGreatPersonChoice::None;
	}
	else if (!ChosenTechnology.IsNone())
	{
		ChosenTechnology = NAME_None;
	}
	else if (ChosenGoldenAgeChoice != EDoEGoldenAgeChoice::None)
	{
		ChosenGoldenAgeChoice = EDoEGoldenAgeChoice::None;
	}
	else if (!KeptWareTypes.IsEmpty())
	{
		KeptWareTypes.Reset();
	}
	else if (ChosenTileValue != 0)
	{
		ChosenTileValue = 0;
	}
	else if (!ChosenSoldWareKind.IsNone() && NeedsSoldWareKind())
	{
		// A lone match is never chosen by the Player, so Back goes past it to the action.
		ChosenSoldWareKind = NAME_None;
	}
	else if (ChosenStorehouseSector != 0)
	{
		ChosenStorehouseSector = 0;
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
	else if (!ChosenBlackMarketTile.IsNone())
	{
		ChosenBlackMarketTile = NAME_None;
	}
	else if (ChosenAction != EDoEComposedAction::None)
	{
		// A limited action's action is part of choosing it, so both go.
		ChosenAction = EDoEComposedAction::None;
		ChosenLimitedAction = 0;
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
	if (bAwaitingResult)
	{
		// The request on its way was made from these choices; its result still belongs to them.
		return;
	}
	ClearSelection();
	OnChanged.Broadcast();
}

FDoEActionTargetData UDoEActionComposer::MakeRequest() const
{
	FDoEActionTargetData Request;
	switch (ChosenLimitedAction != 0 ? EDoEComposerTask::None : GetTask())
	{
	case EDoEComposerTask::None:
		// A limited action pays in place of a die or a Free Action.
		// The server spends the first pending limited action of its kind (ADR-0010), which FindLimitedAction judges by.
		Request.bLimitedAction = true;
		break;
	case EDoEComposerTask::GreatPerson:
		Request.GreatPersonChoice = ChosenGreatPersonChoice;
		return Request;
	case EDoEComposerTask::Technology:
		Request.TechnologyId = ChosenTechnology;
		return Request;
	case EDoEComposerTask::GoldenAge:
		Request.GoldenAgeChoice = ChosenGoldenAgeChoice;
		return Request;
	case EDoEComposerTask::FreeAction:
		if (SpendsFreeAction(ChosenAction))
		{
			// The chosen value stands in for the die, which is never adjusted (CheckFreeAction).
			Request.bFreeAction = true;
			Request.FreeActionValue = static_cast<uint8>(FreeActionValue);
		}
		break;
	case EDoEComposerTask::LimitedSell:
		// The limited Sell pays in place of a die (ADR-0010).
		Request.bLimitedAction = true;
		break;
	default:
		if (SpendsActionDie(ChosenAction))
		{
			Request.ActionDie = static_cast<uint8>(ChosenDie);
			// Population pays for the adjustment; Gold no longer adjusts dice (#125).
			Request.DieSteps = DieSteps;
		}
		break;
	}
	switch (ChosenAction)
	{
	case EDoEComposedAction::Trade:
		Request.TradeFood = static_cast<uint8>(TradeAmounts.Food);
		Request.TradeMaterials = static_cast<uint8>(TradeAmounts.Materials);
		Request.TradeLuxuries = static_cast<uint8>(TradeAmounts.Luxuries);
		break;
	case EDoEComposedAction::Grow:
		Request.GrowFood = static_cast<uint8>(GrowFood);
		break;
	case EDoEComposedAction::Acquire:
		Request.MarketSector = static_cast<uint8>(ChosenMarketSector);
		Request.MarketTile = ChosenMarketTile;
		Request.HoldingAreaSlot = static_cast<uint8>(ChosenHoldingAreaSlot);
		break;
	case EDoEComposedAction::Build:
		Request.HoldingAreaSlot = static_cast<uint8>(ChosenHoldingAreaSlot);
		if (IsLimitedBuildChosen())
		{
			Request.TileValue = static_cast<uint8>(ChosenTileValue);
		}
		if (ChosenHex.IsSet())
		{
			Request.SetTargetHex(DoE::Rules::FHex(ChosenHex->X, ChosenHex->Y));
		}
		Request.StorehouseSector = static_cast<uint8>(ChosenStorehouseSector);
		Request.KeptWareTypes = GetRequestKeptWareTypes();
		break;
	case EDoEComposedAction::Sell:
		Request.SoldWareKind = GetChosenSoldWareKind();
		break;
	case EDoEComposedAction::Chop:
		if (ChosenHex.IsSet())
		{
			Request.SetTargetHex(DoE::Rules::FHex(ChosenHex->X, ChosenHex->Y));
		}
		break;
	case EDoEComposedAction::Purchase:
		// The Black Market tile, and the slot to discard from a full Holding Area (0 for none).
		Request.MarketTile = ChosenBlackMarketTile;
		Request.HoldingAreaSlot = static_cast<uint8>(ChosenHoldingAreaSlot);
		break;
	default:
		break;
	}
	return Request;
}

bool UDoEActionComposer::Confirm()
{
	if (!GetConfirmOption().bEnabled)
	{
		return false;
	}
	SendRequest(GetConfirmEventTag(), MakeRequest());
	return true;
}

void UDoEActionComposer::SendRequest(FGameplayTag EventTag, const FDoEActionTargetData& Request)
{
	const FGameplayAbilityTargetDataHandle TargetData = Request.MakeHandle();
	// Set before sending: on a listen server or offline, the result comes back before the send returns.
	LastRejection = EDoEActionRejection::None;
	RefusedClick = FDoEComposerOption::On();
	bAwaitingResult = true;
	AwaitedDie = Request.ActionDie;
	// Only a request that uses or declines a Free Action or a limited action waits for the pending actions to move.
	bAwaitingFreeActionResult = Request.bFreeAction || Request.bLimitedAction || EventTag == DoE::Tags::Event_Action_DeclineFreeAction;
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
	return GetTask() == EDoEComposerTask::FreeAction ? GetGameState()->GetProgress().CountFreeActions() : 0;
}

FDoEComposerOption UDoEActionComposer::GetFreeActionValueOption(int32 Value) const
{
	const FDoEComposerOption Input = JudgeInputFor(EDoEComposerTask::FreeAction);
	if (!Input.bEnabled)
	{
		return Input;
	}
	return FromRejection(DoE::Rules::CheckFreeAction(GetFreeActionsLeft(), Value, DoE::Rules::FDieAdjustment()));
}

bool UDoEActionComposer::ChooseFreeActionValue(int32 Value)
{
	if (!GetFreeActionValueOption(Value).bEnabled)
	{
		return false;
	}
	if (FreeActionValue != Value || ChosenLimitedAction != 0)
	{
		FreeActionValue = Value;
		ChosenLimitedAction = 0;
		ChosenAction = EDoEComposedAction::None;
		ClearTargets();
	}
	NoteChoiceChanged();
	return true;
}

FDoEComposerOption UDoEActionComposer::GetDeclineFreeActionOption() const
{
	// Outside a Free Action the reason is the rule's: there is none to decline.
	const EDoEComposerTask Task = GetActionTask();
	const FDoEComposerOption Input = JudgeInputFor(Task);
	if (!Input.bEnabled)
	{
		return Input;
	}
	return Task == EDoEComposerTask::FreeAction || Task == EDoEComposerTask::LimitedSell ? FDoEComposerOption::On()
		: FDoEComposerOption::Rejected(EDoEActionRejection::NoFreeAction);
}

bool UDoEActionComposer::DeclineFreeAction()
{
	if (!GetDeclineFreeActionOption().bEnabled)
	{
		return false;
	}
	FDoEActionTargetData Decline;
	if (GetTask() == EDoEComposerTask::LimitedSell)
	{
		Decline.DeclinedAction = EDoEPendingActionKind::LimitedSell;
	}
	SendRequest(DoE::Tags::Event_Action_DeclineFreeAction, Decline);
	return true;
}

namespace
{
	/** Whether a pending action of Kind waits beside the task, for the Player to take by place (ChooseLimitedAction). */
	bool IsChosenByPlace(EDoEPendingActionKind Kind)
	{
		return Kind == EDoEPendingActionKind::LimitedAcquire || Kind == EDoEPendingActionKind::LimitedBuild;
	}
}

TOptional<DoE::Rules::FPendingAction> UDoEActionComposer::FindLimitedAction(int32 Place) const
{
	const ADoEGameState* GameState = GetGameState();
	const TArray<FDoEPendingAction>* Pending = GameState ? &GameState->GetProgress().PendingActions : nullptr;
	// A limited Sell is its own task (EDoEComposerTask::LimitedSell): only a limited Acquire or Build is chosen by place.
	if (!Pending || !Pending->IsValidIndex(Place - 1) || !IsChosenByPlace((*Pending)[Place - 1].Kind))
	{
		return {};
	}
	// The server takes the first one of the kind (SpendPendingAction), so its targets are the ones to judge by.
	const EDoEPendingActionKind Kind = (*Pending)[Place - 1].Kind;
	return Pending->FindByPredicate([Kind](const FDoEPendingAction& Action) { return Action.Kind == Kind; })->ToRules();
}

bool UDoEActionComposer::IsLimitedBuildChosen() const
{
	const TOptional<DoE::Rules::FPendingAction> Limited = ChosenLimitedAction != 0 ? FindLimitedAction(ChosenLimitedAction)
		: TOptional<DoE::Rules::FPendingAction>();
	return Limited.IsSet() && Limited->Kind == DoE::Rules::EPendingActionKind::LimitedBuild;
}

EDoEComposedAction UDoEActionComposer::GetLimitedActionComposedAction(DoE::Rules::EPendingActionKind Kind)
{
	switch (Kind)
	{
	case DoE::Rules::EPendingActionKind::LimitedAcquire: return EDoEComposedAction::Acquire;
	case DoE::Rules::EPendingActionKind::LimitedBuild: return EDoEComposedAction::Build;
	default: return EDoEComposedAction::None;
	}
}

TArray<int32> UDoEActionComposer::GetLimitedActionPlaces() const
{
	TArray<int32> Places;
	if (GetTask() == EDoEComposerTask::None)
	{
		return Places;
	}
	const TArray<FDoEPendingAction>& Pending = GetGameState()->GetProgress().PendingActions;
	for (int32 Index = 0; Index < Pending.Num(); ++Index)
	{
		if (IsChosenByPlace(Pending[Index].Kind))
		{
			Places.Add(Index + 1);
		}
	}
	return Places;
}

FDoEComposerOption UDoEActionComposer::GetLimitedActionOption(int32 Place) const
{
	// A limited action is taken beside the Action Dice or the Free Actions, in the order the Player likes.
	const FDoEComposerOption Input = JudgeInputFor(GetActionTask());
	if (!Input.bEnabled)
	{
		return Input;
	}
	return FindLimitedAction(Place).IsSet() ? FDoEComposerOption::On() : FDoEComposerOption::Rejected(EDoEActionRejection::NotALimitedAction);
}

bool UDoEActionComposer::ChooseLimitedAction(int32 Place)
{
	if (!GetLimitedActionOption(Place).bEnabled)
	{
		return false;
	}
	if (ChosenLimitedAction != Place)
	{
		ChosenDie = 0;
		DieSteps = 0;
		FreeActionValue = 0;
		ChosenLimitedAction = Place;
		ChosenAction = GetLimitedActionComposedAction(FindLimitedAction(Place)->Kind);
		ClearTargets();
	}
	NoteChoiceChanged();
	return true;
}

FDoEComposerOption UDoEActionComposer::GetDeclineLimitedActionOption() const
{
	const FDoEComposerOption Input = JudgeInputFor(GetActionTask());
	if (!Input.bEnabled)
	{
		return Input;
	}
	return ChosenLimitedAction != 0 && FindLimitedAction(ChosenLimitedAction).IsSet() ? FDoEComposerOption::On()
		: FDoEComposerOption::Rejected(EDoEActionRejection::NotALimitedAction);
}

bool UDoEActionComposer::DeclineLimitedAction()
{
	if (!GetDeclineLimitedActionOption().bEnabled)
	{
		return false;
	}
	FDoEActionTargetData Decline;
	Decline.DeclinedAction = GetGameState()->GetProgress().PendingActions[ChosenLimitedAction - 1].Kind;
	SendRequest(DoE::Tags::Event_Action_DeclineFreeAction, Decline);
	return true;
}

FDoEComposerOption UDoEActionComposer::GetTileValueOption(int32 Value) const
{
	const FDoEComposerOption Input = JudgeInputFor(GetActionTask());
	if (!Input.bEnabled)
	{
		return Input;
	}
	if (!IsLimitedBuildChosen())
	{
		return FDoEComposerOption::Rejected(EDoEActionRejection::NotALimitedAction);
	}
	return FromRejection(DoE::Rules::CheckLimitedBuildTileValue(Value));
}

bool UDoEActionComposer::ChooseTileValue(int32 Value)
{
	if (!GetTileValueOption(Value).bEnabled)
	{
		return false;
	}
	ChosenTileValue = Value;
	NoteChoiceChanged();
	return true;
}

void UDoEActionComposer::ClearTargets()
{
	ChosenMarketSector = 0;
	ChosenMarketTile = NAME_None;
	ChosenBlackMarketTile = NAME_None;
	ChosenHoldingAreaSlot = 0;
	ChosenHex.Reset();
	ChosenStorehouseSector = 0;
	KeptWareTypes.Reset();
	ChosenTileValue = 0;
	ChosenSoldWareKind = NAME_None;
	TradeAmounts = FTradeAmounts();
	GrowFood = 0;
}

void UDoEActionComposer::ClearSelection()
{
	ChosenDie = 0;
	DieSteps = 0;
	ChosenAction = EDoEComposedAction::None;
	ChosenGreatPersonChoice = EDoEGreatPersonChoice::None;
	ChosenGoldenAgeChoice = EDoEGoldenAgeChoice::None;
	ChosenTechnology = NAME_None;
	FreeActionValue = 0;
	ChosenLimitedAction = 0;
	ClearTargets();
	bAwaitingResult = false;
	AwaitedDie = 0;
	bAwaitingFreeActionResult = false;
	LastRejection = EDoEActionRejection::None;
	RefusedClick = FDoEComposerOption::On();
}

void UDoEActionComposer::NoteChoiceChanged()
{
	LastRejection = EDoEActionRejection::None;
	RefusedClick = FDoEComposerOption::On();
	OnChanged.Broadcast();
}

void UDoEActionComposer::NoteClickRefused(const FDoEComposerOption& Refused)
{
	RefusedClick = Refused;
	OnChanged.Broadcast();
}

void UDoEActionComposer::HandleActionRejected(FGameplayTag EventTag, EDoEActionRejection Rejection)
{
	bAwaitingResult = false;
	AwaitedDie = 0;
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
	const TOptional<FDoEActionDie> Awaited = UDoEAttributeSet::FindActionDie(AwaitedDie);
	const TOptional<FDoEActionDie> Chosen = UDoEAttributeSet::FindActionDie(ChosenDie);
	const bool bAwaitedUsed = Awaited.IsSet() && Awaited->UsedTag == Tag;
	const bool bChosenUsed = Chosen.IsSet() && Chosen->UsedTag == Tag;
	if (Count > 0 && (bAwaitedUsed || bChosenUsed))
	{
		// The request's die paid for an action (the request went through), or the chosen one can no longer pay.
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

void UDoEActionComposer::HandleTechnologiesChanged(ADoEPlayerState* Player)
{
	// A Technology was learned (the request went through, or the timeout).
	ClearSelection();
	OnChanged.Broadcast();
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
	if (Progress.TechnologyChoices != SeenTechnologyChoices)
	{
		// A Technology choice was made, dropped, or newly left by a Build: what was chosen is done with.
		SeenTechnologyChoices = Progress.TechnologyChoices;
		ClearSelection();
	}
	if (Progress.PendingActions.Num() != SeenFreeActions || bAwaitingFreeActionResult)
	{
		// A Free Action or limited action was used (one that earns the next leaves the count as it was), declined, lost to
		// the timeout or newly earned: what was chosen is done with.
		SeenFreeActions = Progress.PendingActions.Num();
		ClearSelection();
	}
	OnChanged.Broadcast();
}

void UDoEActionComposer::HandleBoardChanged()
{
	OnChanged.Broadcast();
}

void UDoEActionComposer::HandleHoldingsChanged(ADoEPlayerState* Player)
{
	HandleBoardChanged();
}

void UDoEActionComposer::HandleGoldChanged(const FOnAttributeChangeData& Change)
{
	OnChanged.Broadcast();
}

void UDoEActionComposer::HandlePurchasedChanged(ADoEPlayerState* Player)
{
	if (Player && Player->HasPurchasedThisRound() && ChosenAction == EDoEComposedAction::Purchase)
	{
		// The Purchase went through (no die shows it): what was chosen for it is done with, and no other can follow this
		// Round. The die (or Free Action value) chosen before it stays, for the action the turn goes on with.
		ChosenAction = EDoEComposedAction::None;
		ClearTargets();
		bAwaitingResult = false;
		AwaitedDie = 0;
		bAwaitingFreeActionResult = false;
		LastRejection = EDoEActionRejection::None;
		RefusedClick = FDoEComposerOption::On();
	}
	OnChanged.Broadcast();
}

FDoEComposerOption UDoEActionComposer::GetGoldenAgeOption(EDoEGoldenAgeChoice Choice) const
{
	const FDoEComposerOption Input = JudgeInputFor(EDoEComposerTask::GoldenAge);
	if (!Input.bEnabled)
	{
		return Input;
	}
	// The server takes either reward for any Golden Age (UDoEClaimGoldenAgeAbility).
	const bool bValidChoice = Choice == EDoEGoldenAgeChoice::Gold || Choice == EDoEGoldenAgeChoice::BonusLap;
	return bValidChoice ? FDoEComposerOption::On() : FDoEComposerOption::Rejected(EDoEActionRejection::InvalidGoldenAgeChoice);
}

bool UDoEActionComposer::ChooseGoldenAge(EDoEGoldenAgeChoice Choice)
{
	if (!GetGoldenAgeOption(Choice).bEnabled)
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

FText UDoEActionComposer::GetReasonText() const
{
	if (LastRejection != EDoEActionRejection::None)
	{
		return GetLastRejectionText();
	}
	if (GetTask() == EDoEComposerTask::None)
	{
		// Off turn every choice is off, so the line stays quiet.
		return FText::GetEmpty();
	}
	return GetOptionReasonText(RefusedClick.bEnabled ? GetConfirmOption() : RefusedClick);
}

FText UDoEActionComposer::GetActionsReasonText() const
{
	TArray<FString> Lines;
	const FString Shown = GetReasonText().ToString();
	auto AddLine = [&Lines, &Shown](const FString& Line)
	{
		if (!Line.IsEmpty() && Line != Shown && !Lines.Contains(Line))
		{
			Lines.Add(Line);
		}
	};
	if (GetTask() == EDoEComposerTask::GreatPerson || GetTask() == EDoEComposerTask::Technology || GetTask() == EDoEComposerTask::GoldenAge)
	{
		// The dice wait for the choice: say which.
		AddLine(GetOptionReasonText(JudgePendingChoices()).ToString());
	}
	else if (GetTask() != EDoEComposerTask::None && !bAwaitingResult)
	{
		for (const EDoEComposedAction Action : ActionButtons)
		{
			const FDoEComposerOption Option = GetActionOption(Action);
			// Only a reason of the action's own: the steps every action waits for (a die, a value) are on the main line.
			const bool bOwnReason = Option.Rejection != EDoEActionRejection::None || Option.Block == EDoEComposerBlock::NoGoodsToTrade
				|| Option.Block == EDoEComposerBlock::HoldingAreaEmpty || Option.Block == EDoEComposerBlock::BlackMarketEmpty
				|| Option.Block == EDoEComposerBlock::NoAcquirableTile || Option.Block == EDoEComposerBlock::NoChoppableHex;
			if (!Option.bEnabled && bOwnReason)
			{
				FFormatNamedArguments Arguments;
				Arguments.Add(TEXT("Action"), GetActionLabel(Action));
				Arguments.Add(TEXT("Reason"), GetOptionReasonText(Option));
				AddLine(FText::Format(GetComposerText(TEXT("Reason.Action")), Arguments).ToString());
			}
		}
	}
	return FText::FromString(FString::Join(Lines, TEXT("\n")));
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
	const UDoETileDefinition* Definition = FindTileDefinition(GreatPersonId);
	return Definition && !Definition->DisplayName.IsEmpty() ? Definition->DisplayName : FText::FromName(GreatPersonId);
}

FDoEComposerOption UDoEActionComposer::GetGreatPersonOption(EDoEGreatPersonChoice Choice) const
{
	const FDoEComposerOption Input = JudgeInputFor(EDoEComposerTask::GreatPerson);
	if (!Input.bEnabled)
	{
		return Input;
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
	const UDoETileDefinition* Definition = FindTileDefinition(GetGreatPersonToChoose());
	const TOptional<DoE::Rules::FTileSpec> GreatPerson = Definition ? Definition->ToTileSpec() : TOptional<DoE::Rules::FTileSpec>();
	if (!GreatPerson.IsSet())
	{
		// The server knows every Great Person; a client that cannot find this one leaves only what any Great Person allows.
		const bool bAlwaysAllowed = Choice == EDoEGreatPersonChoice::Gold || Choice == EDoEGreatPersonChoice::Population;
		return bAlwaysAllowed ? FDoEComposerOption::On() : FDoEComposerOption::Rejected(EDoEActionRejection::UnknownTile);
	}
	return FromRejection(DoE::Rules::CheckGreatPersonChoice(GreatPerson.GetPtrOrNull(), RulesChoice, GetPlayer()->GetPantheon()));
}

bool UDoEActionComposer::ChooseGreatPerson(EDoEGreatPersonChoice Choice)
{
	if (!GetGreatPersonOption(Choice).bEnabled)
	{
		return false;
	}
	ChosenGreatPersonChoice = Choice;
	NoteChoiceChanged();
	return true;
}

const UDoETechnologyDefinition* UDoEActionComposer::FindTechnologyDefinition(FName TechnologyId) const
{
	return DoE::Presentation::FindTechnologyDefinition(Controller, GetPlayer(), TechnologyId);
}

TArray<DoE::Rules::FTechnologySpec> UDoEActionComposer::GetTechnologySpecs() const
{
	TArray<DoE::Rules::FTechnologySpec> Specs;
	const ADoEGameState* GameState = GetGameState();
	if (!GameState)
	{
		return Specs;
	}
	for (const FName TechnologyId : GameState->GetTechnologies())
	{
		const UDoETechnologyDefinition* Definition = FindTechnologyDefinition(TechnologyId);
		if (const TOptional<DoE::Rules::FTechnologySpec> Spec = Definition ? Definition->ToTechnologySpec() : TOptional<DoE::Rules::FTechnologySpec>())
		{
			Specs.Add(Spec.GetValue());
		}
	}
	return Specs;
}

TArray<FName> UDoEActionComposer::GetTechnologiesShown() const
{
	TArray<FName> Shown;
	if (GetTask() != EDoEComposerTask::Technology)
	{
		return Shown;
	}
	const DoE::Rules::EEra Era = DoE::Data::ToRules(GetGameState()->GetProgress().Era);
	const TArray<FName>& Learned = GetPlayer()->GetLearnedTechnologies();
	const TArray<DoE::Rules::FTechnologySpec> Technologies = GetTechnologySpecs();
	for (const DoE::Rules::FTechnologySpec& Technology : Technologies)
	{
		// A Technology of a later Era is not offered yet; one waiting for its prerequisite is, to say what it needs.
		const DoE::Rules::EActionRejection Rejection = DoE::Rules::CheckTechnologyChoice(Technology.TechnologyId, Technologies, Learned, Era);
		if (Rejection == DoE::Rules::EActionRejection::None || Rejection == DoE::Rules::EActionRejection::TechnologyPrerequisiteNotLearned)
		{
			Shown.Add(Technology.TechnologyId);
		}
	}
	return Shown;
}

int32 UDoEActionComposer::GetTechnologiesLeftToChoose() const
{
	return GetTask() == EDoEComposerTask::Technology ? GetGameState()->GetProgress().TechnologyChoices : 0;
}

FText UDoEActionComposer::GetTechnologyName(FName TechnologyId) const
{
	return DoE::Presentation::GetTechnologyDisplayName(Controller, GetPlayer(), TechnologyId);
}

FText UDoEActionComposer::GetTechnologyDescription(FName TechnologyId) const
{
	const UDoETechnologyDefinition* Definition = FindTechnologyDefinition(TechnologyId);
	return Definition ? Definition->Description : FText::GetEmpty();
}

FDoEComposerOption UDoEActionComposer::GetTechnologyOption(FName TechnologyId) const
{
	const FDoEComposerOption Input = JudgeInputFor(EDoEComposerTask::Technology);
	if (!Input.bEnabled)
	{
		return Input;
	}
	return FromRejection(DoE::Rules::CheckTechnologyChoice(TechnologyId, GetTechnologySpecs(), GetPlayer()->GetLearnedTechnologies(),
		DoE::Data::ToRules(GetGameState()->GetProgress().Era)));
}

bool UDoEActionComposer::ChooseTechnology(FName TechnologyId)
{
	if (!GetTechnologyOption(TechnologyId).bEnabled)
	{
		return false;
	}
	ChosenTechnology = TechnologyId;
	NoteChoiceChanged();
	return true;
}
