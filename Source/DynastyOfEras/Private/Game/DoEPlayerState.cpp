#include "Game/DoEPlayerState.h"

#include "AbilitySystemComponent.h"
#include "Data/DoETileDefinition.h"
#include "GAS/DoEActionAbilities.h"
#include "GAS/DoEActionAbility.h"
#include "GAS/DoEActionEffects.h"
#include "GAS/DoEActionTargetData.h"
#include "GAS/DoEAttributeSet.h"
#include "GAS/DoEGameplayTags.h"
#include "Net/UnrealNetwork.h"
#include "Rules/DoEScoring.h"
#include "Rules/DoETechnologies.h"
#include "TimerManager.h"

ADoEPlayerState::ADoEPlayerState()
{
	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	// Turn-based and server-only: GameplayEffects need not replicate. Attributes replicate through the
	// AttributeSet; tags reach clients only when added as replicated (SetTurnActive, MarkActionDieUsed,
	// or tags granted by GameplayEffects), not as plain loose tags.
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);

	AttributeSet = CreateDefaultSubobject<UDoEAttributeSet>(TEXT("AttributeSet"));

	ActionAbilities = DoE::GAS::GetActionAbilityClasses();

	HoldingAreaSlots.Init(NAME_None, GetRuleModifiers().HoldingAreaSlots);
	StockpileSlots.SetNum(DoE::Rules::FStockpile::NumSlots);

	// Turn-based: state changes rarely, and the action and turn paths below call ForceNetUpdate, so a
	// modest rate only bounds the delay of changes made elsewhere.
	SetNetUpdateFrequency(10.f);
}

void ADoEPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	// Territories and Holding Areas are public information, like resources.
	DOREPLIFETIME(ADoEPlayerState, TerritoryState);
	DOREPLIFETIME(ADoEPlayerState, Military);
	DOREPLIFETIME(ADoEPlayerState, Science);
	// Learned Technologies are public, like the Pantheon. The choices left are turn state, in the GameState's progress.
	DOREPLIFETIME(ADoEPlayerState, LearnedTechnologies);
	DOREPLIFETIME(ADoEPlayerState, HoldingAreaSlots);
	// So are Stockpiles: other Players read from them which numbers a Player can Sell (#142).
	DOREPLIFETIME(ADoEPlayerState, StockpileSlots);
	// Pantheons are public information too: they tell other Players which rule exceptions this Player has.
	DOREPLIFETIME(ADoEPlayerState, Pantheon);
	// So are the Great People each Player received, however they chose for them (#84).
	DOREPLIFETIME(ADoEPlayerState, ReceivedGreatPeople);
	// What each Player has Sold is public, like the Stockpile it came from, and end-game Passives count it (#175).
	DOREPLIFETIME(ADoEPlayerState, SoldWareKinds);
	DOREPLIFETIME(ADoEPlayerState, SoldWares);
	// Seats and Player Colors tell every client whose Leader is whose (#12).
	DOREPLIFETIME(ADoEPlayerState, SeatState);
	// Whether a Player can still Purchase this Round is public too, and a reconnecting client needs it (#117).
	DOREPLIFETIME(ADoEPlayerState, bPurchasedThisRound);
}

void ADoEPlayerState::SetPurchasedThisRound(bool bPurchased)
{
	if (HasAuthority() && bPurchasedThisRound != bPurchased)
	{
		bPurchasedThisRound = bPurchased;
		ForceNetUpdate();
		OnPurchasedThisRoundChanged.Broadcast(this);
	}
}

void ADoEPlayerState::OnRep_PurchasedThisRound()
{
	OnPurchasedThisRoundChanged.Broadcast(this);
}

bool ADoEPlayerState::KeepInPantheon(FName GreatPersonId, const FDoEGreatPersonPassive& Passive)
{
	if (!HasAuthority() || GreatPersonId.IsNone() || Pantheon.Num() >= DoE::Rules::PantheonSize)
	{
		return false;
	}
	Pantheon.Add(FDoEPantheonEntry{ GreatPersonId, Passive });
	ForceNetUpdate();
	return true;
}

TArray<FName> ADoEPlayerState::GetPantheon() const
{
	TArray<FName> Ids;
	for (const FDoEPantheonEntry& Entry : Pantheon)
	{
		Ids.Add(Entry.GreatPersonId);
	}
	return Ids;
}

bool ADoEPlayerState::AddReceivedGreatPerson(FName GreatPersonId)
{
	if (!HasAuthority() || GreatPersonId.IsNone())
	{
		return false;
	}
	ReceivedGreatPeople.Add(GreatPersonId);
	ForceNetUpdate();
	return true;
}

void ADoEPlayerState::RecordSell(FName Kind, int32 NumWares)
{
	if (HasAuthority() && !Kind.IsNone() && NumWares > 0)
	{
		SoldWareKinds.AddUnique(Kind);
		SoldWares += NumWares;
		ForceNetUpdate();
	}
}

DoE::Rules::FRuleModifiers ADoEPlayerState::GetRuleModifiers() const
{
	TArray<DoE::Rules::FGreatPersonPassive, TInlineAllocator<DoE::Rules::PantheonSize>> Passives;
	for (const FDoEPantheonEntry& Entry : Pantheon)
	{
		// The GameMode checked every Great Person's definition when the game started, so each converts.
		TOptional<DoE::Rules::FGreatPersonPassive> Rules;
		if (Entry.Passive.ToRules(Rules) && Rules.IsSet())
		{
			Passives.Add(Rules.GetValue());
		}
	}
	DoE::Rules::FRuleModifiers Modifiers = DoE::Rules::PantheonRuleModifiers(Passives);
	for (const FDoELearnedTechnology& Learned : LearnedTechnologies)
	{
		// The GameMode checked every Technology's definition when the game started, so each converts.
		if (const TOptional<DoE::Rules::FTechnologyEffect> Effect = Learned.Effect.ToRules())
		{
			DoE::Rules::AddTechnologyEffect(Modifiers, Effect.GetValue());
		}
	}
	return Modifiers;
}

TArray<FName> ADoEPlayerState::GetLearnedTechnologies() const
{
	TArray<FName> Ids;
	for (const FDoELearnedTechnology& Learned : LearnedTechnologies)
	{
		Ids.Add(Learned.TechnologyId);
	}
	return Ids;
}

bool ADoEPlayerState::LearnTechnology(FName TechnologyId, const FDoETechnologyEffect& Effect)
{
	if (!HasAuthority() || TechnologyId.IsNone() || GetLearnedTechnologies().Contains(TechnologyId))
	{
		return false;
	}
	LearnedTechnologies.Add(FDoELearnedTechnology{ TechnologyId, Effect });
	ForceNetUpdate();
	OnTechnologiesChanged.Broadcast(this);
	return true;
}

void ADoEPlayerState::OnRep_Technologies()
{
	OnTechnologiesChanged.Broadcast(this);
}

UAbilitySystemComponent* ADoEPlayerState::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void ADoEPlayerState::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	AbilitySystemComponent->InitAbilityActorInfo(this, this);
}

void ADoEPlayerState::OnDeactivated()
{
	if (!bKeptOnDisconnect || !HasAuthority())
	{
		Super::OnDeactivated();
		return;
	}
	// Keep the whole Player (attributes, tags, Territory, Holding Area) for a reconnect; the turn flow carries on
	// without them through the turn timeout.
	SetIsInactive(true);
	SetOwner(nullptr);
	ForceNetUpdate();
}

void ADoEPlayerState::OnReactivated()
{
	Super::OnReactivated();
	SetIsInactive(false);
	AbilitySystemComponent->InitAbilityActorInfo(this, this);
	ForceNetUpdate();
}

void ADoEPlayerState::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		for (const TSubclassOf<UDoEActionAbility>& Ability : ActionAbilities)
		{
			if (Ability)
			{
				AbilitySystemComponent->GiveAbility(FGameplayAbilitySpec(Ability, 1, INDEX_NONE, this));
			}
		}
	}
}

FDoEActionResult ADoEPlayerState::HandleActionOnServer(FGameplayTag EventTag, const FGameplayAbilityTargetDataHandle& TargetData)
{
	FDoEActionResult Result;

	if (!HasAuthority())
	{
		Result.Rejection = EDoEActionRejection::NotServer;
		return Result;
	}

	if (!EventTag.MatchesTag(DoE::Tags::Event_Action) || EventTag == DoE::Tags::Event_Action)
	{
		Result.Rejection = EDoEActionRejection::NotActionEvent;
		return Result;
	}

	FGameplayEventData Payload;
	Payload.EventTag = EventTag;
	Payload.Instigator = this;
	Payload.Target = this;
	// Client-sent handles may hold any target data subtype; only action target data reaches an Ability.
	for (const TSharedPtr<FGameplayAbilityTargetData>& Data : TargetData.Data)
	{
		if (Data.IsValid() && Data->GetScriptStruct()->IsChildOf(FDoEActionTargetData::StaticStruct()))
		{
			Payload.TargetData.Data.Add(Data);
		}
	}

	CurrentActionRejection.Reset();
	bCurrentActionAffectsTurn = true;
	const int32 NumActivated = AbilitySystemComponent->HandleGameplayEvent(EventTag, &Payload);
	if (CurrentActionRejection.IsSet())
	{
		Result.Rejection = CurrentActionRejection.GetValue();
		CurrentActionRejection.Reset();
	}
	else if (NumActivated > 0)
	{
		PublishPlayerMirrors();
		OnActionActivated.Broadcast(*this, EventTag, bCurrentActionAffectsTurn);
	}
	else
	{
		// The turn gate itself lives on the action Abilities (ActivationRequiredTags); this only names the reason. An
		// action no Ability handles would be refused on the Player's own turn too, so the turn is not its reason.
		const bool bTurnActive = AbilitySystemComponent->HasMatchingGameplayTag(DoE::Tags::State_Turn_Active);
		Result.Rejection = !bTurnActive && HasActionAbilityFor(EventTag)
			? EDoEActionRejection::TurnNotActive
			: EDoEActionRejection::NoAbilityActivated;
	}
	return Result;
}

bool ADoEPlayerState::HasActionAbilityFor(const FGameplayTag& EventTag) const
{
	return AbilitySystemComponent->GetActivatableAbilities().ContainsByPredicate([&EventTag](const FGameplayAbilitySpec& Spec)
	{
		const UDoEActionAbility* Ability = Cast<UDoEActionAbility>(Spec.Ability);
		// An Ability also triggers on the children of its tag.
		return Ability && EventTag.MatchesTag(Ability->GetActionEventTag());
	});
}

void ADoEPlayerState::SetTurnActive(bool bActive)
{
	SetStateTag(DoE::Tags::State_Turn_Active, bActive);
}

bool ADoEPlayerState::MarkActionDieUsed(int32 DieIndex)
{
	const TOptional<FDoEActionDie> Die = UDoEAttributeSet::FindActionDie(DieIndex);
	if (!Die.IsSet() || !HasAuthority())
	{
		return false;
	}
	SetStateTag(Die->UsedTag, true);
	return true;
}

DoE::Rules::FUsedActionDice ADoEPlayerState::GetUsedActionDice() const
{
	return DoE::Rules::FUsedActionDice(AbilitySystemComponent->HasMatchingGameplayTag(DoE::Tags::State_ActionDie_1_Used),
		AbilitySystemComponent->HasMatchingGameplayTag(DoE::Tags::State_ActionDie_2_Used));
}

bool ADoEPlayerState::IsGoldenAgePending() const
{
	return AbilitySystemComponent->HasMatchingGameplayTag(DoE::Tags::State_GoldenAge_Pending);
}

bool ADoEPlayerState::HasChosenBonusLap() const
{
	return AbilitySystemComponent->HasMatchingGameplayTag(DoE::Tags::State_GoldenAge_BonusLap);
}

bool ADoEPlayerState::IsBonusLapTurn() const
{
	return AbilitySystemComponent->HasMatchingGameplayTag(DoE::Tags::State_BonusLap_Turn);
}

void ADoEPlayerState::ClearActionDiceUsed()
{
	SetStateTag(DoE::Tags::State_ActionDie_1_Used, false);
	SetStateTag(DoE::Tags::State_ActionDie_2_Used, false);
}

void ADoEPlayerState::ApplyActionDiceRoll(const DoE::Rules::FActionDiceRoll& Roll)
{
	if (!HasAuthority())
	{
		return;
	}
	for (int32 Die = 1; Die <= DoE::Rules::ActionDicePerPlayer; ++Die)
	{
		DoE::GAS::SetActionDie(*AbilitySystemComponent, Die, Roll[Die - 1]);
	}
	ClearActionDiceUsed();
	SetStateTag(DoE::Tags::State_GoldenAge_Pending, DoE::Rules::IsGoldenAge(Roll, GetRuleModifiers()));
	SetStateTag(DoE::Tags::State_GoldenAge_BonusLap, false);
	SetStateTag(DoE::Tags::State_BonusLap_Turn, false);
}

void ADoEPlayerState::StartBonusLapTurn(int32 DieValue)
{
	if (!HasAuthority())
	{
		return;
	}
	DoE::GAS::SetActionDie(*AbilitySystemComponent, 1, DieValue);
	SetStateTag(DoE::Tags::State_ActionDie_1_Used, false);
	SetStateTag(DoE::Tags::State_ActionDie_2_Used, true);
	SetStateTag(DoE::Tags::State_BonusLap_Turn, true);
}

bool ADoEPlayerState::InitTerritory(const DoE::Rules::FTerritoryMap& Map)
{
	TOptional<DoE::Rules::FTerritory> Created = DoE::Rules::FTerritory::CreateInitial(Map);
	if (!Created.IsSet())
	{
		return false;
	}
	Territory = MoveTemp(Created);
	PublishPlayerMirrors();
	return true;
}

void ADoEPlayerState::PublishPlayerMirrors()
{
	if (!HasAuthority())
	{
		return;
	}
	TerritoryState = Territory.IsSet() ? FDoETerritoryState::FromRules(Territory.GetValue()) : FDoETerritoryState();
	const IDoEActionHost* Host = GetActionHost();
	// Learned Technologies may add Military and Science per tile.
	const DoE::Rules::FRuleModifiers Modifiers = GetRuleModifiers();
	Military = Territory.IsSet() && Host
		? DoE::Rules::TerritoryMilitary(Territory.GetValue(), [Host](FName TileId) { return Host->FindTileSpec(TileId); }, Modifiers)
		: 0;
	Science = Territory.IsSet() && Host
		? DoE::Rules::TerritoryScience(Territory.GetValue(), [Host](FName TileId) { return Host->FindTileSpec(TileId); }, Modifiers)
		: 0;
	HoldingAreaSlots.SetNum(GetRuleModifiers().HoldingAreaSlots);
	for (int32 Slot = 1; Slot <= HoldingAreaSlots.Num(); ++Slot)
	{
		HoldingAreaSlots[Slot - 1] = HoldingArea.GetSlot(Slot);
	}
	StockpileSlots.SetNum(DoE::Rules::FStockpile::NumSlots);
	for (int32 Slot = 1; Slot <= StockpileSlots.Num(); ++Slot)
	{
		StockpileSlots[Slot - 1] = FDoEStockpileSlot::FromRules(Stockpile.GetSlot(Slot));
	}
	ForceNetUpdate();
	// The listen server's own player gets no OnRep, so the server fires the events itself.
	OnTerritoryChanged.Broadcast(this);
	OnHoldingAreaChanged.Broadcast(this);
	OnStockpileChanged.Broadcast(this);
}

void ADoEPlayerState::ExecuteTerritoryCue(const FGameplayTag& CueTag, const FGameplayCueParameters& Parameters)
{
	if (!HasAuthority())
	{
		return;
	}
	// The forced net update sends the Territory at the end of this frame; the cue's multicast follows a frame later.
	PublishPlayerMirrors();
	GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, CueTag, Parameters]()
	{
		AbilitySystemComponent->ExecuteGameplayCue(CueTag, Parameters);
	}));
}

bool ADoEPlayerState::AssignSeat(int32 Seat, const FLinearColor& PlayerColor)
{
	if (!HasAuthority() || Seat < 0 || SeatState.Seat != INDEX_NONE)
	{
		return false;
	}
	SeatState.Seat = Seat;
	SeatState.PlayerColor = PlayerColor;
	ForceNetUpdate();
	// The listen server's own player gets no OnRep, so the server fires the event itself.
	OnSeatChanged.Broadcast(this);
	return true;
}

void ADoEPlayerState::OnRep_SeatState()
{
	OnSeatChanged.Broadcast(this);
}

void ADoEPlayerState::OnRep_TerritoryState()
{
	Territory = TerritoryState.ToRules();
	OnTerritoryChanged.Broadcast(this);
}

void ADoEPlayerState::OnRep_Military()
{
	OnTerritoryChanged.Broadcast(this);
}

void ADoEPlayerState::OnRep_Science()
{
	OnTerritoryChanged.Broadcast(this);
}

void ADoEPlayerState::OnRep_HoldingAreaSlots()
{
	HoldingArea = DoE::Rules::FHoldingArea::FromSlots(HoldingAreaSlots);
	OnHoldingAreaChanged.Broadcast(this);
}

void ADoEPlayerState::OnRep_StockpileSlots()
{
	TArray<DoE::Rules::FStockpileSlot> Slots;
	for (const FDoEStockpileSlot& Slot : StockpileSlots)
	{
		Slots.Add(Slot.ToRules());
	}
	Stockpile = DoE::Rules::FStockpile::FromSlots(Slots);
	OnStockpileChanged.Broadcast(this);
}

void ADoEPlayerState::SetStateTag(const FGameplayTag& Tag, bool bPresent)
{
	if (!HasAuthority())
	{
		return;
	}
	// Setting the count (not adding) keeps repeated calls idempotent; TagOnly makes it a replicated loose tag.
	AbilitySystemComponent->SetLooseGameplayTagCount(Tag, bPresent ? 1 : 0, EGameplayTagReplicationState::TagOnly);
	ForceNetUpdate();
}

EDoEActionRejection ToActionRejection(DoE::Rules::EActionRejection Rejection)
{
	using DoE::Rules::EActionRejection;
	switch (Rejection)
	{
	case EActionRejection::None: return EDoEActionRejection::None;
#define DOE_MAP_ACTION_REJECTION(Name) case EActionRejection::Name: return EDoEActionRejection::Name;
	DOE_ACTION_RULE_REJECTIONS(DOE_MAP_ACTION_REJECTION)
#undef DOE_MAP_ACTION_REJECTION
	}
	checkNoEntry();
	return EDoEActionRejection::NoAbilityActivated;
}
