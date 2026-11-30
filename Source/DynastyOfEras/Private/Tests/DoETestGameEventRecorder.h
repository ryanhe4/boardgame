#pragma once

#include "CoreMinimal.h"
#include "Game/DoEGameState.h"
#include "DoETestGameEventRecorder.generated.h"

/** Test-only listener for ADoEGameState events: records what the GameState showed at the moment an event fired. */
UCLASS(NotBlueprintable, HideDropdown)
class UDoETestGameEventRecorder : public UObject
{
	GENERATED_BODY()

public:
	void Listen(ADoEGameState* InGameState)
	{
		GameState = InGameState;
		GameState->OnEraStarted.AddDynamic(this, &UDoETestGameEventRecorder::HandleEraStarted);
	}

	/** For each OnEraStarted: the Era it named and the Market Sector 1 tiles the GameState showed then. */
	TArray<EDoEEra> StartedEras;
	TArray<TArray<FName>> MarketAtEraStart;

private:
	UFUNCTION()
	void HandleEraStarted(EDoEEra Era)
	{
		StartedEras.Add(Era);
		MarketAtEraStart.Add(GameState->GetMarketSector(1));
	}

	UPROPERTY()
	TObjectPtr<ADoEGameState> GameState;
};
