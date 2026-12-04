#pragma once

#include "CoreMinimal.h"
#include "Game/DoEGameState.h"
#include "Presentation/DoEBoardView.h"
#include "Presentation/DoELeaderView.h"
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
		GameState->OnRoundRolled.AddDynamic(this, &UDoETestGameEventRecorder::HandleRoundRolled);
		GameState->OnBlackMarketChanged.AddDynamic(this, &UDoETestGameEventRecorder::HandleBlackMarketChanged);
		GameState->OnBarbariansStruck.AddDynamic(this, &UDoETestGameEventRecorder::HandleBarbariansStruck);
	}

	/** For each OnEraStarted: the Era it named and the Market Sector 1 tiles and Black Market the GameState showed then. */
	TArray<EDoEEra> StartedEras;
	TArray<TArray<FName>> MarketAtEraStart;
	TArray<TArray<FName>> BlackMarketAtEraStart;

	/** For each OnBlackMarketChanged: the Black Market the GameState showed then. */
	TArray<TArray<FName>> BlackMarketChanges;

	/** How many times OnRoundRolled fired. */
	int32 RoundsRolled = 0;

	/** How many times OnBarbariansStruck fired. */
	int32 BarbarianStrikes = 0;

private:
	UFUNCTION()
	void HandleBarbariansStruck() { ++BarbarianStrikes; }

	UFUNCTION()
	void HandleRoundRolled() { ++RoundsRolled; }

	UFUNCTION()
	void HandleEraStarted(EDoEEra Era)
	{
		StartedEras.Add(Era);
		MarketAtEraStart.Add(GameState->GetMarketSector(1));
		BlackMarketAtEraStart.Add(GameState->GetBlackMarket());
	}

	UFUNCTION()
	void HandleBlackMarketChanged() { BlackMarketChanges.Add(GameState->GetBlackMarket()); }

	UPROPERTY()
	TObjectPtr<ADoEGameState> GameState;
};

/** Test-only listener for an ADoEBoardView's Roll Gathering events: counts them. */
UCLASS(NotBlueprintable, HideDropdown)
class UDoETestRollGatheringRecorder : public UObject
{
	GENERATED_BODY()

public:
	void Listen(ADoEBoardView* View)
	{
		View->OnRollGatheringStarted.AddDynamic(this, &UDoETestRollGatheringRecorder::HandleStarted);
		View->OnRollGatheringEnded.AddDynamic(this, &UDoETestRollGatheringRecorder::HandleEnded);
	}

	int32 Started = 0;
	int32 Ended = 0;

private:
	UFUNCTION()
	void HandleStarted() { ++Started; }

	UFUNCTION()
	void HandleEnded() { ++Ended; }
};

/** Test-only listener for Leader views' teleport effects: where each one played, from every Leader it listens to. */
UCLASS(NotBlueprintable, HideDropdown)
class UDoETestTeleportEffectRecorder : public UObject
{
	GENERATED_BODY()

public:
	void Listen(ADoELeaderView* Leader)
	{
		Leader->OnTeleportEffectPlayed.AddDynamic(this, &UDoETestTeleportEffectRecorder::HandlePlayed);
	}

	TArray<FVector> Played;

private:
	UFUNCTION()
	void HandlePlayed(FVector WorldLocation) { Played.Add(WorldLocation); }
};
