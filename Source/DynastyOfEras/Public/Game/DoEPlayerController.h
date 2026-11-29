#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagContainer.h"
#include "DoEPlayerController.generated.h"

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
	 */
	UFUNCTION(Server, Reliable, BlueprintCallable, Category = "Action")
	void ServerRequestAction(FGameplayTag EventTag, const FGameplayAbilityTargetDataHandle& TargetData);
};
