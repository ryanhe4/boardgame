#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "GameFramework/PlayerState.h"
#include "DoEPlayerState.generated.h"

class UAbilitySystemComponent;
class UDoEActionAbility;
class UDoEAttributeSet;

/** Why the server action entry point did not run an action. */
UENUM(BlueprintType)
enum class EDoEActionRejection : uint8
{
	None,
	/** Called somewhere other than the server. */
	NotServer,
	/** The event tag is not a child of Event.Action. */
	NotActionEvent,
	/** The Player does not own State.Turn.Active. */
	TurnNotActive,
	/** No granted Ability accepted the event (none triggers on it, or its own activation checks failed). */
	NoAbilityActivated,
};

/** Outcome of the server action entry point. */
USTRUCT(BlueprintType)
struct FDoEActionResult
{
	GENERATED_BODY()

	/** Why no action Ability activated; None exactly when one did (see IsActivated). */
	UPROPERTY(BlueprintReadOnly, Category = "Action")
	EDoEActionRejection Rejection = EDoEActionRejection::None;

	/** Whether an action Ability activated. Blueprints use ADoEPlayerState::IsActionActivated. */
	bool IsActivated() const { return Rejection == EDoEActionRejection::None; }
};

/**
 * PlayerState C++ base (ADR-0004). Owns the Player's AbilitySystemComponent;
 * Owner and Avatar are both this PlayerState (the Leader pawn is never the Avatar).
 */
UCLASS(Blueprintable)
class DYNASTYOFERAS_API ADoEPlayerState : public APlayerState, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	ADoEPlayerState();

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	/**
	 * The server action entry point: the single way an action reaches GAS, for the
	 * PlayerController Server RPC and for AI players alike. Rejects tags outside
	 * Event.Action.*, builds the gameplay event data itself (instigator and target are
	 * this PlayerState, never caller-provided) and hands the event to this Player's ASC.
	 * Only the FDoEActionTargetData entries of TargetData reach the Ability, unchanged;
	 * entries of any other target data type are dropped.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Action")
	FDoEActionResult HandleActionOnServer(FGameplayTag EventTag, const FGameplayAbilityTargetDataHandle& TargetData = FGameplayAbilityTargetDataHandle());

	/** Whether the action described by Result activated an Ability. */
	UFUNCTION(BlueprintPure, Category = "Action")
	static bool IsActionActivated(const FDoEActionResult& Result) { return Result.IsActivated(); }

	/**
	 * Starts or ends this Player's turn by granting or removing State.Turn.Active, which action
	 * Abilities require. Server only; the tag replicates to every client. Idempotent.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Turn")
	void SetTurnActive(bool bActive);

	/**
	 * Marks Action Die 1 or 2 as having paid for an action this turn (State.ActionDie.N.Used).
	 * Server only; the tag replicates to every client. Idempotent. Returns false for any other die.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Turn")
	bool MarkActionDieUsed(int32 DieIndex);

	/** Frees both Action Dice for a new turn. Server only; the change replicates to every client. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Turn")
	void ClearActionDiceUsed();

	/** Action Abilities granted to this Player when it begins play on the server. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Action")
	TArray<TSubclassOf<UDoEActionAbility>> ActionAbilities;

protected:
	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;

private:
	/** Sets a turn-state tag to present or absent, replicated to every client. */
	void SetReplicatedStateTag(const FGameplayTag& Tag, bool bPresent);

	UPROPERTY(VisibleAnywhere, Category = "Abilities")
	TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY()
	TObjectPtr<UDoEAttributeSet> AttributeSet;
};
