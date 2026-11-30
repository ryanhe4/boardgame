#pragma once

#include "CoreMinimal.h"
#include "Data/DoEDefinitionAsset.h"
#include "Rules/DoEScoring.h"
#include "DoEScoringDefinition.generated.h"

/**
 * The scoring numbers of a game, and the other rules numbers set by playtesting (the Play Order Track's length), as
 * content (ADR-0002, #8), so balance changes need no recompile. The defaults are a starting balance, not rules. A list
 * indexed by Era or by place scores 0 past its end.
 */
UCLASS(BlueprintType)
class DYNASTYOFERAS_API UDoEScoringDefinition : public UDoEDefinitionAsset
{
	GENERATED_BODY()

public:
	UDoEScoringDefinition();

	/** The numbers for the pure C++ rule core. */
	DoE::Rules::FScoringRules ToScoringRules() const;

	/** Victory Points for a City Completion, by Era: Ancient first. Earlier Eras should score more. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scoring", meta = (ClampMin = 0))
	TArray<int32> CityCompletionVictoryPoints;

	/** Victory Points for the first, second, ... Player to make a City Completion in an Era. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scoring", meta = (ClampMin = 0))
	TArray<int32> EraPioneerVictoryPoints;

	/** Victory Points at the end of each Era for the highest, second highest, ... Culture. Tied Players share the higher place. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scoring", meta = (ClampMin = 0))
	TArray<int32> CultureRankVictoryPoints;

	/** The same for Science. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scoring", meta = (ClampMin = 0))
	TArray<int32> ScienceRankVictoryPoints;

	/** Victory Points for Building next to the Leader. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scoring", meta = (ClampMin = 0))
	int32 LeaderAdjacencyVictoryPoints = 1;

	/** Leftover Gold, Food, Materials and Luxuries, together, worth one Victory Point at the end of the game; 0 for none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scoring", meta = (ClampMin = 0))
	int32 ResourcesPerVictoryPoint = 3;

	/** Places on the Play Order Track (ADR-0007). Every Player starts on the first; a game needs at least one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Play Order", meta = (ClampMin = 1))
	int32 PlayOrderTrackPlaces = 5;
};
