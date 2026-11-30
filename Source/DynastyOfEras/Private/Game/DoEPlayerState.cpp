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

	ActionAbilities = { UDoEAcquireAbility::StaticClass(), UDoEBuildAbility::StaticClass(), UDoETradeAbility::StaticClass(),
		UDoEGrowAbility::StaticClass(), UDoEClaimGoldenAgeAbility::StaticClass(), UDoEInspireAbility::StaticClass(),
		UDoEDeclineFreeActionAbility::StaticClass() };

	HoldingAreaSlots.Init(NAME_None, DoE::Rules::FHoldingArea::NumSlots);

	// Turn-based: state changes rarely, and the action and turn paths below call ForceNetUpdate, so a
	// modest rate only bounds the delay of changes made elsewhere.
	SetNetUpdateFrequency(10.f);
}

void ADoEPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	// Territories and Holding Areas are public information, like resources.
	DOREPLIFETIME(ADoEPlayerState, TerritoryState);
	DOREPLIFETIME(ADoEPlayerState, HoldingAreaSlots);
	DOREPLIFETIME(ADoEPlayerState, GreatPeople);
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
	const int32 NumActivated = AbilitySystemComponent->HandleGameplayEvent(EventTag, &Payload);
	if (CurrentActionRejection.IsSet())
	{
		Result.Rejection = CurrentActionRejection.GetValue();
		CurrentActionRejection.Reset();
	}
	else if (NumActivated > 0)
	{
		PublishTerritoryAndHoldingArea();
		OnActionActivated.Broadcast(*this, EventTag);
	}
	else
	{
		// The turn gate itself lives on the action Abilities (ActivationRequiredTags); this only names the reason.
		Result.Rejection = AbilitySystemComponent->HasMatchingGameplayTag(DoE::Tags::State_Turn_Active)
			? EDoEActionRejection::NoAbilityActivated
			: EDoEActionRejection::TurnNotActive;
	}
	return Result;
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
	SetStateTag(DoE::Tags::State_GoldenAge_Pending, DoE::Rules::IsGoldenAge(Roll));
	SetStateTag(DoE::Tags::State_GoldenAge_BonusAction, false);
}

bool ADoEPlayerState::GrantGreatPerson(FName GreatPersonId)
{
	const IDoEActionHost* Host = GetActionHost();
	const UDoETileDefinition* Definition = Host ? Host->FindTileDefinition(GreatPersonId) : nullptr;
	if (!HasAuthority() || Definition == nullptr || Definition->Category != EDoETileCategory::GreatPerson)
	{
		return false;
	}
	GreatPeople.Add(GreatPersonId);
	ForceNetUpdate();
	return true;
}

bool ADoEPlayerState::InitTerritory(const DoE::Rules::FTerritoryMap& Map)
{
	TOptional<DoE::Rules::FTerritory> Created = DoE::Rules::FTerritory::CreateInitial(Map);
	if (!Created.IsSet())
	{
		return false;
	}
	Territory = MoveTemp(Created);
	PublishTerritoryAndHoldingArea();
	return true;
}

void ADoEPlayerState::PublishTerritoryAndHoldingArea()
{
	if (!HasAuthority())
	{
		return;
	}
	TerritoryState = Territory.IsSet() ? FDoETerritoryState::FromRules(Territory.GetValue()) : FDoETerritoryState();
	for (int32 Slot = 1; Slot <= DoE::Rules::FHoldingArea::NumSlots; ++Slot)
	{
		HoldingAreaSlots[Slot - 1] = HoldingArea.GetSlot(Slot);
	}
	ForceNetUpdate();
	// The listen server's own player gets no OnRep, so the server fires the events itself.
	OnTerritoryChanged.Broadcast(this);
	OnHoldingAreaChanged.Broadcast(this);
}

void ADoEPlayerState::ExecuteTerritoryCue(const FGameplayTag& CueTag, const FGameplayCueParameters& Parameters)
{
	if (!HasAuthority())
	{
		return;
	}
	// The forced net update sends the Territory at the end of this frame; the cue's multicast follows a frame later.
	PublishTerritoryAndHoldingArea();
	GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, CueTag, Parameters]()
	{
		AbilitySystemComponent->ExecuteGameplayCue(CueTag, Parameters);
	}));
}

void ADoEPlayerState::OnRep_TerritoryState()
{
	Territory = TerritoryState.ToRules();
	OnTerritoryChanged.Broadcast(this);
}

void ADoEPlayerState::OnRep_HoldingAreaSlots()
{
	HoldingArea = DoE::Rules::FHoldingArea::FromSlots(HoldingAreaSlots);
	OnHoldingAreaChanged.Broadcast(this);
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
	case EActionRejection::InvalidActionDie: return EDoEActionRejection::InvalidActionDie;
	case EActionRejection::ActionDieUsed: return EDoEActionRejection::ActionDieUsed;
	case EActionRejection::NoGoldenAgeBonus: return EDoEActionRejection::NoGoldenAgeBonus;
	case EActionRejection::CannotAfford: return EDoEActionRejection::CannotAfford;
	case EActionRejection::InvalidMarketSector: return EDoEActionRejection::InvalidMarketSector;
	case EActionRejection::SectorDoesNotMatchDie: return EDoEActionRejection::SectorDoesNotMatchDie;
	case EActionRejection::TileNotInSector: return EDoEActionRejection::TileNotInSector;
	case EActionRejection::TileNotAcquirable: return EDoEActionRejection::TileNotAcquirable;
	case EActionRejection::HoldingAreaFull: return EDoEActionRejection::HoldingAreaFull;
	case EActionRejection::InvalidDiscardSlot: return EDoEActionRejection::InvalidDiscardSlot;
	case EActionRejection::EmptyHoldingAreaSlot: return EDoEActionRejection::EmptyHoldingAreaSlot;
	case EActionRejection::HexOffTerritory: return EDoEActionRejection::HexOffTerritory;
	case EActionRejection::HexOccupied: return EDoEActionRejection::HexOccupied;
	case EActionRejection::TileNotPlaceable: return EDoEActionRejection::TileNotPlaceable;
	case EActionRejection::TerrainNotAllowed: return EDoEActionRejection::TerrainNotAllowed;
	case EActionRejection::SettlementTooClose: return EDoEActionRejection::SettlementTooClose;
	case EActionRejection::NoConnectingNeighbor: return EDoEActionRejection::NoConnectingNeighbor;
	case EActionRejection::NothingToTrade: return EDoEActionRejection::NothingToTrade;
	case EActionRejection::TradeExceedsActionDie: return EDoEActionRejection::TradeExceedsActionDie;
	case EActionRejection::InvalidDieAdjustment: return EDoEActionRejection::InvalidDieAdjustment;
	case EActionRejection::NoGreatPerson: return EDoEActionRejection::NoGreatPerson;
	case EActionRejection::NoTileOnHex: return EDoEActionRejection::NoTileOnHex;
	case EActionRejection::TileNotUpgradable: return EDoEActionRejection::TileNotUpgradable;
	case EActionRejection::UpgradeCategoryMismatch: return EDoEActionRejection::UpgradeCategoryMismatch;
	case EActionRejection::AlreadyUpgraded: return EDoEActionRejection::AlreadyUpgraded;
	case EActionRejection::NoFreeAction: return EDoEActionRejection::NoFreeAction;
	case EActionRejection::InvalidFreeActionValue: return EDoEActionRejection::InvalidFreeActionValue;
	case EActionRejection::FreeActionAdjusted: return EDoEActionRejection::FreeActionAdjusted;
	case EActionRejection::NotAFreeAction: return EDoEActionRejection::NotAFreeAction;
	}
	checkNoEntry();
	return EDoEActionRejection::NoAbilityActivated;
}
