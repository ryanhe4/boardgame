#include "Presentation/DoEActionComposer.h"

#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "Game/DoEGameState.h"
#include "Game/DoEPlayerController.h"
#include "GAS/DoEActionEffects.h"
#include "GAS/DoEAttributeSet.h"
#include "GAS/DoEGameplayTags.h"
#include "Internationalization/StringTable.h"
#include "Internationalization/StringTableRegistry.h"
#include "Presentation/DoEBoardLooks.h"
#include "Data/DoETileDefinition.h"
#include "Rules/DoEGreatPeople.h"
#include "GAS/DoEActionHost.h"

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
	GameState->OnProgressChanged.AddUniqueDynamic(this, &UDoEActionComposer::HandleProgressChanged);
	SeenGreatPersonChoices = GameState->GetProgress().GreatPersonChoices;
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
	switch (Action)
	{
	case EDoEComposedAction::Grow:
		// Grow takes no target and costs nothing: the die and the pending choices are all it needs.
		return FDoEComposerOption::On();
	case EDoEComposedAction::Trade:
	{
		const DoE::Rules::FResources Held = DoE::GAS::GetStock(*GetPlayer()->GetAbilitySystemComponent()).Resources;
		return Held.Food > 0 || Held.Materials > 0 || Held.Luxuries > 0 ? FDoEComposerOption::On()
			: FDoEComposerOption::Blocked(EDoEComposerBlock::NoGoodsToTrade);
	}
	default:
		// Acquire, Build, Trade and Purchase are turned on by their own tickets (#129, #131, #132, #121).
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
	if (ChosenAction == EDoEComposedAction::None)
	{
		return FDoEComposerOption::Blocked(ChosenDie == 0 ? EDoEComposerBlock::NoDieChosen : EDoEComposerBlock::NoActionChosen);
	}
	// Grow needs nothing more than its action; an action with targets adds its own check of them here.
	const FDoEComposerOption Action = GetActionOption(ChosenAction);
	if (!Action.bEnabled)
	{
		return Action;
	}
	if (ChosenAction == EDoEComposedAction::Trade)
	{
		return JudgeTrade();
	}
	return Action;
}

int32 UDoEActionComposer::GetChosenDieValue() const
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
		ChosenAction = EDoEComposedAction::None;
		ClearTrade();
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
		ClearTrade();
	}
	ChosenAction = Action;
	NoteChoiceChanged();
	return true;
}

void UDoEActionComposer::Back()
{
	if (ChosenGreatPersonChoice != EDoEGreatPersonChoice::None)
	{
		ChosenGreatPersonChoice = EDoEGreatPersonChoice::None;
	}
	else if (ChosenAction != EDoEComposedAction::None)
	{
		ChosenAction = EDoEComposedAction::None;
		ClearTrade();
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
	if (GetTask() == EDoEComposerTask::GreatPerson)
	{
		Request.GreatPersonChoice = ChosenGreatPersonChoice;
		return Request;
	}
	if (SpendsActionDie(ChosenAction))
	{
		Request.ActionDie = static_cast<uint8>(ChosenDie);
	}
	if (ChosenAction == EDoEComposedAction::Trade)
	{
		Request.TradeFood = static_cast<uint8>(GetTradeAmount(EDoETradeGood::Food));
		Request.TradeMaterials = static_cast<uint8>(GetTradeAmount(EDoETradeGood::Materials));
		Request.TradeLuxuries = static_cast<uint8>(GetTradeAmount(EDoETradeGood::Luxuries));
		Request.TradeFor = TradeFor;
	}
	return Request;
}

bool UDoEActionComposer::Confirm()
{
	if (!GetConfirmOption().bEnabled)
	{
		return false;
	}
	const FGameplayTag EventTag = GetTask() == EDoEComposerTask::GreatPerson ? DoE::Tags::Event_Action_ChooseGreatPerson
		: GetEventTag(ChosenAction);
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
	ChosenGreatPersonChoice = EDoEGreatPersonChoice::None;
	ClearTrade();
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
	const TArray<FName>& Choices = GetGameState()->GetProgress().GreatPersonChoices;
	if (Choices != SeenGreatPersonChoices)
	{
		// A Great Person was chosen for (the request went through) or a new one earned: what was chosen is done with.
		SeenGreatPersonChoices = Choices;
		ClearSelection();
	}
	OnChanged.Broadcast();
}
