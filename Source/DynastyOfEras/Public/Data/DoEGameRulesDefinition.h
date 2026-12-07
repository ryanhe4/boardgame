#pragma once

#include "CoreMinimal.h"
#include "Data/DoEDefinitionAsset.h"
#include "Rules/DoEGreatPeople.h"
#include "DoEGameRulesDefinition.generated.h"

class UDoETechnologyDefinition;
class UDoEWareDefinition;

/**
 * The rule numbers of a game that are not scoring, as content (ADR-0002), so balance changes need no recompile.
 * The defaults are a starting balance, not rules (#15 sets them).
 */
UCLASS(BlueprintType)
class DYNASTYOFERAS_API UDoEGameRulesDefinition : public UDoEDefinitionAsset
{
	GENERATED_BODY()

public:
	UDoEGameRulesDefinition();

	/** The Great Person numbers for the pure C++ rule core. */
	DoE::Rules::FGreatPersonRules ToGreatPersonRules() const;

	/** The Sell numbers for the pure C++ rule core. */
	DoE::Rules::FSellRules ToSellRules() const;

	/** Gold a Great Person spent for Gold gives, whichever Great Person it is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Great People", meta = (ClampMin = 0))
	int32 GreatPersonGold = 3;

	/** Population a Great Person spent for Population gives, whichever Great Person it is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Great People", meta = (ClampMin = 0))
	int32 GreatPersonPopulation = 3;

	/** Places on the Play Order Track (ADR-0007). Every Player starts on the first; a game needs at least one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Play Order", meta = (ClampMin = 1))
	int32 PlayOrderTrackPlaces = 8;

	/**
	 * The game's Ware kinds: exactly twelve, two on each number 1 to 6, each with at least one copy
	 * (DoE::Rules::FindWareTypesProblem). A game does not start otherwise. Their copies make the Ware pile the
	 * Storehouse is stocked from, one Ware an Era.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wares")
	TArray<TObjectPtr<UDoEWareDefinition>> WareTypes;

	/** Victory Points each Ware sold gives in a game of two Players. A Sell also gives DoE::Rules::GoldPerSell Gold. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wares", meta = (ClampMin = 0))
	int32 SellVictoryPointsTwoPlayers = 3;

	/** Victory Points each Ware sold gives in a game of three Players. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wares", meta = (ClampMin = 0))
	int32 SellVictoryPointsThreePlayers = 4;

	/** Victory Points each Ware sold gives in a game of four Players. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wares", meta = (ClampMin = 0))
	int32 SellVictoryPointsFourPlayers = 5;

	/**
	 * The game's Technologies (ADR-0009), which every Player can learn as their Science reaches the thresholds
	 * (DoE::Rules::ScienceThresholds). A game does not start if one is missing or invalid, or the list as a whole is
	 * (DoE::Rules::FindTechnologiesProblem).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Technologies")
	TArray<TObjectPtr<UDoETechnologyDefinition>> Technologies;
};
