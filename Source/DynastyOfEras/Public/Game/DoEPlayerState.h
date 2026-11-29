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

	/** Whether an action Ability activated. */
	UPROPERTY(BlueprintReadOnly, Category = "Action")
	bool bActivated = false;

	/** Why nothing activated; None when bActivated. */
	UPROPERTY(BlueprintReadOnly, Category = "Action")
	EDoEActionRejection Rejection = EDoEActionRejection::None;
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
	 * TargetData is passed through to the Ability unchanged.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Action")
	FDoEActionResult ServerHandleAction(FGameplayTag EventTag, const FGameplayAbilityTargetDataHandle& TargetData = FGameplayAbilityTargetDataHandle());

	/** Action Abilities granted to this Player when it begins play on the server. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Action")
	TArray<TSubclassOf<UDoEActionAbility>> ActionAbilities;

protected:
	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Abilities")
	TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY()
	TObjectPtr<UDoEAttributeSet> AttributeSet;
};
