#include "GAS/DoEActionAbility.h"

#include "AbilitySystemComponent.h"
#include "Game/DoEPlayerState.h"
#include "GAS/DoEActionEffects.h"
#include "GAS/DoEActionTargetData.h"
#include "GAS/DoEAttributeSet.h"
#include "GAS/DoEGameplayTags.h"
#include "Rules/DoEScoring.h"

UDoEActionAbility::UDoEActionAbility()
{
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	NetSecurityPolicy = EGameplayAbilityNetSecurityPolicy::ServerOnlyExecution;
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	ActivationRequiredTags.AddTag(DoE::Tags::State_Turn_Active);
}

void UDoEActionAbility::PostInitProperties()
{
	// Runs after every subclass constructor, so a C++ subclass's ActionEventTag is already set.
	Super::PostInitProperties();
	ApplyActionEventTrigger();
}

void UDoEActionAbility::PostLoad()
{
	// A Blueprint subclass's ActionEventTag arrives with its serialized defaults, after PostInitProperties.
	Super::PostLoad();
	ApplyActionEventTrigger();
}

#if WITH_EDITOR
void UDoEActionAbility::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	ApplyActionEventTrigger();
}
#endif

void UDoEActionAbility::ApplyActionEventTrigger()
{
	// Idempotent: drop every action event trigger (stale or duplicated), then add the current one.
	AbilityTriggers.RemoveAll([](const FAbilityTriggerData& Trigger)
	{
		return Trigger.TriggerSource == EGameplayAbilityTriggerSource::GameplayEvent
			&& Trigger.TriggerTag.MatchesTag(DoE::Tags::Event_Action);
	});

	if (ActionEventTag.IsValid())
	{
		FAbilityTriggerData Trigger;
		Trigger.TriggerTag = ActionEventTag;
		Trigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
		AbilityTriggers.Add(Trigger);
	}
}

const FDoEActionTargetData* UDoEActionAbility::GetActionTargetData(const FGameplayEventData* TriggerEventData)
{
	return TriggerEventData ? FDoEActionTargetData::FromHandle(TriggerEventData->TargetData) : nullptr;
}

void UDoEActionAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ADoEPlayerState* Player = Cast<ADoEPlayerState>(ActorInfo->OwnerActor.Get());
	UAbilitySystemComponent* Asc = ActorInfo->AbilitySystemComponent.Get();
	if (Player == nullptr || Asc == nullptr)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	auto Reject = [&](EDoEActionRejection Rejection)
	{
		Player->RejectCurrentAction(Rejection);
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
	};

	const FDoEActionTargetData* Data = GetActionTargetData(TriggerEventData);
	if (Data == nullptr)
	{
		Reject(EDoEActionRejection::MissingActionData);
		return;
	}

	int32 DieValue = 0;
	DoE::Rules::FPlayerStock Cost;
	const EDoEActionRejection Rejection = CheckRequest(*Player, *Data, DieValue, Cost);
	if (Rejection != EDoEActionRejection::None)
	{
		Reject(Rejection);
		return;
	}

	PendingCost = Cost;
	const bool bCommitted = CommitAbility(Handle, ActorInfo, ActivationInfo);
	PendingCost = DoE::Rules::FPlayerStock();
	if (!bCommitted)
	{
		Reject(EDoEActionRejection::CannotAfford);
		return;
	}

	if (Data->bLimitedAction)
	{
		// CheckRequest found a limited action of this kind left. The Action Dice stay as they are.
		Player->GetActionHost()->SpendPendingAction(*Player, LimitedActionKind.GetValue());
	}
	else if (Data->bFreeAction)
	{
		// CheckRequest found a Free Action left, so spending it succeeds. The Action Dice stay as they are.
		Player->GetActionHost()->SpendPendingAction(*Player, DoE::Rules::EPendingActionKind::FreeAction);
	}
	else if (bSpendsActionDie)
	{
		if (Data->HasDieAdjustment())
		{
			DoE::GAS::SetActionDie(*Asc, Data->ActionDie, DieValue);
		}
		Player->MarkActionDieUsed(Data->ActionDie);
	}
	ApplyAction(*Player, *Data, DieValue);
	Player->CompleteCurrentAction(bAffectsTurn);
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

DoE::Rules::EActionRejection UDoEActionAbility::CheckFreeActionPays() const
{
	return bSpendsActionDie ? FreeActionRejection : DoE::Rules::EActionRejection::NotAFreeAction;
}

EDoEActionRejection UDoEActionAbility::CheckRequest(const ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32& OutDieValue,
	DoE::Rules::FPlayerStock& OutCost) const
{
	using namespace DoE::Rules;
	const UAbilitySystemComponent& Asc = *Player.GetAbilitySystemComponent();

	OutDieValue = 0;
	OutCost = FPlayerStock();
	if (!bAllowedDuringGreatPersonChoice)
	{
		const IDoEActionHost* Host = Player.GetActionHost();
		if (Host != nullptr && !Host->GetGreatPersonToChoose(Player).IsNone())
		{
			return ToActionRejection(EActionRejection::GreatPersonChoicePending);
		}
	}
	if (!bAllowedDuringTechnologyChoice)
	{
		const IDoEActionHost* Host = Player.GetActionHost();
		if (Host != nullptr && Host->GetTechnologyChoicesLeft(Player) > 0)
		{
			return ToActionRejection(EActionRejection::TechnologyChoicePending);
		}
	}
	if (!bAllowedDuringGoldenAgeChoice && Asc.HasMatchingGameplayTag(DoE::Tags::State_GoldenAge_Pending))
	{
		return ToActionRejection(EActionRejection::GoldenAgeChoicePending);
	}
	if (Data.bLimitedAction)
	{
		if (!LimitedActionKind.IsSet() || Data.bFreeAction)
		{
			return ToActionRejection(EActionRejection::NotALimitedAction);
		}
		const IDoEActionHost* Host = Player.GetActionHost();
		if (Host == nullptr)
		{
			return EDoEActionRejection::GameNotReady;
		}
		if (Host->CountPendingActions(Player, LimitedActionKind.GetValue()) <= 0)
		{
			return ToActionRejection(EActionRejection::NoLimitedAction);
		}
		if (Data.HasDieAdjustment())
		{
			// A limited action reads no die, so paying to adjust one is never what the Player meant.
			return EDoEActionRejection::InvalidDieAdjustment;
		}
	}
	else if (Data.bFreeAction)
	{
		const EActionRejection FreeActionPays = CheckFreeActionPays();
		if (FreeActionPays != EActionRejection::None)
		{
			return ToActionRejection(FreeActionPays);
		}
		const IDoEActionHost* Host = Player.GetActionHost();
		if (Host == nullptr)
		{
			return EDoEActionRejection::GameNotReady;
		}
		const EActionRejection FreeActionLeft = CheckFreeAction(Host->CountPendingActions(Player, EPendingActionKind::FreeAction), Data.FreeActionValue,
			FDieAdjustment{ Data.DieSteps });
		if (FreeActionLeft != EActionRejection::None)
		{
			return ToActionRejection(FreeActionLeft);
		}
		OutDieValue = Data.FreeActionValue;
	}
	else if (bSpendsActionDie)
	{
		const TOptional<FDoEActionDie> Die = UDoEAttributeSet::FindActionDie(Data.ActionDie);
		if (!Die.IsSet())
		{
			return EDoEActionRejection::InvalidActionDie;
		}
		if (Asc.HasMatchingGameplayTag(Die->UsedTag))
		{
			return EDoEActionRejection::ActionDieUsed;
		}

		const FDieAdjustment Adjustment{ Data.DieSteps };
		const EActionRejection AdjustmentRejection = CheckDieAdjustment(Adjustment);
		if (AdjustmentRejection != EActionRejection::None)
		{
			return ToActionRejection(AdjustmentRejection);
		}
		if (!bUsesDieValue && Data.HasDieAdjustment())
		{
			// Paying to adjust a value the action ignores is never what the Player meant.
			return EDoEActionRejection::InvalidDieAdjustment;
		}
		OutDieValue = ApplyDieAdjustment(FMath::RoundToInt32(Asc.GetNumericAttribute(Die->Value)), Adjustment);
		int32 FreeSteps = 0;
		const IDoEActionHost* Host = Player.GetActionHost();
		if (DieAdjustAction.IsSet() && Data.HasDieAdjustment() && Host != nullptr && Player.GetTerritory() != nullptr)
		{
			const TOptional<FTileSpec> Target = FindDieAdjustTarget(Player, Data);
			FreeSteps = FreeDieSteps(*Player.GetTerritory(), DieAdjustAction.GetValue(), Target.GetPtrOrNull(),
				[Host](FName TileId) { return Host->FindTileSpec(TileId); });
		}
		OutCost = DieAdjustmentCost(Adjustment, FreeSteps);
	}

	const EDoEActionRejection ActionRejection = CheckAction(Player, Data, OutDieValue, OutCost);
	if (ActionRejection != EDoEActionRejection::None)
	{
		return ActionRejection;
	}
	return DoE::GAS::GetStock(Asc).Covers(OutCost) ? EDoEActionRejection::None : EDoEActionRejection::CannotAfford;
}

EDoEActionRejection UDoEActionAbility::CheckAction(const ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue,
	DoE::Rules::FPlayerStock& InOutCost) const
{
	return EDoEActionRejection::None;
}

bool UDoEActionAbility::CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags))
	{
		return false;
	}
	const UAbilitySystemComponent* Asc = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	return Asc != nullptr && DoE::GAS::GetStock(*Asc).Covers(PendingCost);
}

void UDoEActionAbility::ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo) const
{
	Super::ApplyCost(Handle, ActorInfo, ActivationInfo);
	if (UAbilitySystemComponent* Asc = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr)
	{
		DoE::GAS::ApplyStockChange(*Asc, PendingCost, -1);
	}
}
