#pragma once

#include "CoreMinimal.h"
#include "Data/DoEDefinitionAsset.h"
#include "Rules/DoEGreatPeople.h"
#include "DoEGameRulesDefinition.generated.h"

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
	 * The game's Ware types: exactly twelve, two on each number 1 to 6, each with at least one copy
	 * (DoE::Rules::FindWareTypesProblem). A game does not start otherwise. Their copies make the Ware pile the
	 * Storehouse is stocked from, one Ware a Round.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wares")
	TArray<TObjectPtr<UDoEWareDefinition>> WareTypes;
};
