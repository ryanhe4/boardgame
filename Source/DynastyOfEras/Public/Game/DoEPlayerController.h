#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagContainer.h"
#include "Game/DoEPlayerState.h"
#include "DoEPlayerController.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDoEOnActionRejected, FGameplayTag, EventTag, EDoEActionRejection, Rejection);

/**
 * PlayerController C++ base. A client sends its action requests through
 * ServerRequestAction; everything else about an action happens on the server.
 */
UCLASS(Blueprintable)
class DYNASTYOFERAS_API ADoEPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	/**
	 * Asks the server to run an action for this Player (ADR-0004). Only forwards to this
	 * controller's own PlayerState's ADoEPlayerState::HandleActionOnServer, so a client can
	 * never act for another Player. TargetData normally holds one FDoEActionTargetData.
	 * A refused request is reported back with ClientActionRejected.
	 */
	UFUNCTION(Server, Reliable, BlueprintCallable, Category = "Action")
	void ServerRequestAction(FGameplayTag EventTag, const FGameplayAbilityTargetDataHandle& TargetData);

	/** Why the server refused this client's latest refused request; None until one is refused. */
	UFUNCTION(BlueprintPure, Category = "Action")
	EDoEActionRejection GetLastActionRejection() const { return LastActionRejection; }

	/** Fires on the owning client when the server refuses one of its action requests. */
	UPROPERTY(BlueprintAssignable, Category = "Action")
	FDoEOnActionRejected OnActionRejected;

protected:
	/** Tells the owning client the server refused its request for EventTag, and why. */
	UFUNCTION(Client, Reliable)
	void ClientActionRejected(FGameplayTag EventTag, EDoEActionRejection Rejection);

private:
	EDoEActionRejection LastActionRejection = EDoEActionRejection::None;
};
