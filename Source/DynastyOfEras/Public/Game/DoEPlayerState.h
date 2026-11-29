#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "GameFramework/PlayerState.h"
#include "GAS/DoEActionHost.h"
#include "Rules/DoEActions.h"
#include "DoEPlayerState.generated.h"

class UAbilitySystemComponent;
class UDoEActionAbility;
class UDoEAttributeSet;

/**
 * Why the server action entry point did not carry out an action. After the entry point's own reasons come
 * the action rules' reasons, in the order of DoE::Rules::EActionRejection, then the Abilities' own.
 */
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

	// Action rules (DoE::Rules::EActionRejection)
	InvalidActionDie,
	ActionDieUsed,
	NoGoldenAgeBonus,
	CannotAfford,
	InvalidMarketSector,
	SectorDoesNotMatchDie,
	TileNotInSector,
	HoldingAreaFull,
	InvalidDiscardSlot,
	EmptyHoldingAreaSlot,
	HexOffTerritory,
	HexOccupied,
	TileNotPlaceable,
	TerrainNotAllowed,
	SettlementTooClose,
	NoConnectingNeighbor,
	NothingToTrade,
	TradeExceedsActionDie,
	InvalidDieAdjustment,

	// Action Abilities
	/** The request carries no action target data, or lacks a field the action needs (such as Build's hex). */
	MissingActionData,
	/** The Player has no Territory, or no action host (Market and tile definitions) was set. */
	GameNotReady,
	/** The tile has no definition, or its definition is invalid. */
	UnknownTile,
	/** A Golden Age claim chose neither Gold nor a bonus action. */
	InvalidGoldenAgeChoice,
};

/** The entry point reason for an action rules reason. */
DYNASTYOFERAS_API EDoEActionRejection ToActionRejection(DoE::Rules::EActionRejection Rejection);

/** Outcome of the server action entry point. */
USTRUCT(BlueprintType)
struct FDoEActionResult
{
	GENERATED_BODY()

	/** Why the action was not carried out; None exactly when it was (see IsActivated). */
	UPROPERTY(BlueprintReadOnly, Category = "Action")
	EDoEActionRejection Rejection = EDoEActionRejection::None;

	/** Whether an action Ability activated and carried out the action. Blueprints use ADoEPlayerState::IsActionActivated. */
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

	/**
	 * Starts this Player's Round with a roll (from FGameFlow::RollActionDice): sets both Action Die values,
	 * frees both Action Dice, and grants State.GoldenAge.Pending exactly when the roll is a Golden Age. A
	 * Golden Age or bonus action left over from the last Round is dropped. Server only.
	 */
	void ApplyActionDiceRoll(const DoE::Rules::FActionDiceRoll& Roll);

	/** Sets a turn-state tag (State.*) to present or absent, replicated to every client. Server only. Idempotent. */
	void SetStateTag(const FGameplayTag& Tag, bool bPresent);

	/** Gives this Player the game's Market and tile definitions, which Acquire and Build need. Server only. */
	void SetActionHost(TScriptInterface<IDoEActionHost> Host) { ActionHost = Host; }
	IDoEActionHost* GetActionHost() const { return ActionHost.GetInterface(); }

	/** Creates this Player's starting Territory, Capital at the center. Returns false, changing nothing, if the map is not a valid Territory map. */
	bool InitTerritory(const DoE::Rules::FTerritoryMap& Map);
	/** This Player's Territory; null until InitTerritory. Server-side state: replication is #9. */
	const DoE::Rules::FTerritory* GetTerritory() const { return Territory.GetPtrOrNull(); }
	DoE::Rules::FTerritory* GetMutableTerritory() { return Territory.GetPtrOrNull(); }

	/** This Player's Holding Area. Server-side state: replication is #9. */
	const DoE::Rules::FHoldingArea& GetHoldingArea() const { return HoldingArea; }
	DoE::Rules::FHoldingArea& GetMutableHoldingArea() { return HoldingArea; }

	/** Called by an action Ability that refuses the action it was triggered for, so the entry point can report why. */
	void RejectCurrentAction(EDoEActionRejection Rejection) { CurrentActionRejection = Rejection; }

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

	UPROPERTY()
	TScriptInterface<IDoEActionHost> ActionHost;

	TOptional<DoE::Rules::FTerritory> Territory;
	DoE::Rules::FHoldingArea HoldingArea;

	/** The refusal an action Ability reported while HandleActionOnServer dispatched the current action. */
	TOptional<EDoEActionRejection> CurrentActionRejection;
};
