#include "Game/DoEPlayerState.h"

#include "AbilitySystemComponent.h"
#include "GAS/DoEActionAbility.h"
#include "GAS/DoEActionEffects.h"
#include "GAS/DoEActionTargetData.h"
#include "GAS/DoEAttributeSet.h"
#include "GAS/DoEGameplayTags.h"

ADoEPlayerState::ADoEPlayerState()
{
	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	// Turn-based and server-only: GameplayEffects need not replicate. Attributes replicate through the
	// AttributeSet; tags reach clients only when added as replicated (SetTurnActive, MarkActionDieUsed,
	// or tags granted by GameplayEffects), not as plain loose tags.
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);

	AttributeSet = CreateDefaultSubobject<UDoEAttributeSet>(TEXT("AttributeSet"));

	// Turn-based: state changes rarely, and the action and turn paths below call ForceNetUpdate, so a
	// modest rate only bounds the delay of changes made elsewhere.
	SetNetUpdateFrequency(10.f);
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
		ForceNetUpdate();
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

bool ADoEPlayerState::InitTerritory(const DoE::Rules::FTerritoryMap& Map)
{
	TOptional<DoE::Rules::FTerritory> Created = DoE::Rules::FTerritory::CreateInitial(Map);
	if (!Created.IsSet())
	{
		return false;
	}
	Territory = MoveTemp(Created);
	return true;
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
	}
	checkNoEntry();
	return EDoEActionRejection::NoAbilityActivated;
}
