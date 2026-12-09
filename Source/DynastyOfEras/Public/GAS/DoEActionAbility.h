#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "Rules/DoEActions.h"
#include "Rules/DoEGameFlow.h"
#include "DoEActionAbility.generated.h"

class ADoEPlayerState;
enum class EDoEActionRejection : uint8;
struct FDoEActionTargetData;

/**
 * Base of every action Ability (Acquire, Build, Trade, Grow) (ADR-0004).
 * Runs on the server only, without prediction, instanced per actor, and requires
 * State.Turn.Active, so turn gating is declared here once. A subclass, C++ or Blueprint,
 * only states its ActionEventTag; this base turns it into the Ability's gameplay event trigger.
 *
 * Each activation handles one confirmed request (#7): it validates the whole request first (the Action
 * Die, its adjustment, the subclass's CheckAction and the total cost), and only then pays the cost as the
 * Ability Cost, sets the adjusted Action Die value, marks the die used and calls ApplyAction. A Free Action
 * request (bFreeAction) pays with one of the Player's Free
 * Actions instead: the action is judged with the chosen value, and no Action Die is changed or marked used. A limited
 * action request (LimitedAction, ADR-0010) takes the pending action of LimitedActionKind it names instead: no die value,
 * no Action Die, and NotALimitedAction when no such action waits there.
 * A refused request changes nothing and reports its reason to the PlayerState's action entry point.
 */
UCLASS(Abstract, Blueprintable)
class DYNASTYOFERAS_API UDoEActionAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UDoEActionAbility();

	/**
	 * Whether carrying this out can end the turn or restart its timer. False for a Purchase, which is not an action: the
	 * GameMode leaves the turn and its timer as they were.
	 */
	bool AffectsTurn() const { return bAffectsTurn; }

	/** The Event.Action.* tag that triggers this Ability. */
	const FGameplayTag& GetActionEventTag() const { return ActionEventTag; }

	/**
	 * Why a Free Action cannot pay for this action in place of an Action Die, or None if it can: NotAFreeAction for an
	 * action that spends no Action Die, otherwise FreeActionRejection. The server judges a Free Action request by it,
	 * and the Action Composer turns actions off by it.
	 */
	DoE::Rules::EActionRejection CheckFreeActionPays() const;

	virtual void PostInitProperties() override;
	virtual void PostLoad() override;
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

protected:
	/**
	 * The Event.Action.* tag that triggers this Ability. Set it in a C++ subclass constructor or in a
	 * Blueprint subclass's defaults. Do not add Event.Action.* entries to Ability Triggers yourself:
	 * this base replaces them with this tag.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Action", meta = (Categories = "Event.Action"))
	FGameplayTag ActionEventTag;

	/** The action's arguments as sent to the server action entry point, or null when the event carries none. */
	static const FDoEActionTargetData* GetActionTargetData(const FGameplayEventData* TriggerEventData);

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	/** Checks the Player holds the cost of the request being committed, on top of any CostGameplayEffectClass. */
	virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	/** Pays the cost of the request being committed, on top of any CostGameplayEffectClass. */
	virtual void ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo) const override;

	/**
	 * Judges the request without changing anything. DieValue is the adjusted Action Die value (0 if the
	 * action spends no die). Adds what the action costs to InOutCost, which already holds the die adjustment.
	 */
	virtual EDoEActionRejection CheckAction(const ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue,
		DoE::Rules::FPlayerStock& InOutCost) const;

	/** Carries out a request CheckAction allowed, after its cost is paid and its Action Die spent. */
	virtual void ApplyAction(ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue) {}

	/** Whether the action is paid for by an Action Die. True for the five actions; a Free Action can pay for any of them but Sell instead (FreeActionRejection). */
	bool bSpendsActionDie = true;

	/**
	 * Why a Free Action may not pay for this action in place of an Action Die, or None if it may (CheckFreeActionPays).
	 * Sell sets NoSellAsFreeAction: such a request is refused before the Free Action is judged.
	 */
	DoE::Rules::EActionRejection FreeActionRejection = DoE::Rules::EActionRejection::None;

	/**
	 * The kind of pending limited action that can pay for this action in place of an Action Die (ADR-0010), or unset if
	 * none can: a request with bLimitedAction is then refused with NotALimitedAction.
	 */
	TOptional<DoE::Rules::EPendingActionKind> LimitedActionKind;

	/** Whether the action reads the Action Die value. When false (Grow), a die adjustment is rejected. */
	bool bUsesDieValue = true;

	/**
	 * The action die-adjust Passives name for this one (Acquire, Build, Trade), or unset if none can: their free steps
	 * lower what an Action Die adjustment costs (DoE::Rules::FreeDieSteps).
	 */
	TOptional<DoE::Rules::EBonusAction> DieAdjustAction;

	/**
	 * The tile the request takes or Builds, which a die-adjust Passive with targets must match; unset for an action
	 * without one, or a request naming none it can find (CheckAction then refuses it).
	 */
	virtual TOptional<DoE::Rules::FTileSpec> FindDieAdjustTarget(const ADoEPlayerState& Player, const FDoEActionTargetData& Data) const { return {}; }

	/**
	 * Whether the action may go ahead while a Great Person waits for the Player's choice. Only the choice itself may:
	 * the turn does not go on until it is made (#84), so every other request is refused with GreatPersonChoicePending.
	 */
	bool bAllowedDuringGreatPersonChoice = false;

	/**
	 * Whether the action may go ahead while the Player has a Technology to choose (ADR-0009). Only the choice itself and
	 * a Great Person choice (which comes first) may: every other request is refused with TechnologyChoicePending.
	 */
	bool bAllowedDuringTechnologyChoice = false;

	/**
	 * Whether the action may go ahead while the Player's Golden Age waits for their choice. Only the claim itself may: the
	 * reward is settled before the turn goes on (#44), so every other request is refused with GoldenAgeChoicePending.
	 */
	bool bAllowedDuringGoldenAgeChoice = false;

	/** See AffectsTurn. */
	bool bAffectsTurn = true;

private:
	/** Judges the whole request: die, adjustment, CheckAction and affordability. Sets the die value and total cost. */
	EDoEActionRejection CheckRequest(const ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32& OutDieValue,
		DoE::Rules::FPlayerStock& OutCost) const;

	/** The cost of the request being committed; zero outside ActivateAbility, so activation checks see no cost. */
	DoE::Rules::FPlayerStock PendingCost;

	/** Makes ActionEventTag the only Event.Action.* gameplay event trigger in AbilityTriggers. */
	void ApplyActionEventTrigger();
};
