#pragma once

#include "CoreMinimal.h"
#include "Data/DoEDefinitionAsset.h"
#include "Rules/DoEActions.h"
#include "DoEBarbarianDefinition.generated.h"

/**
 * One Barbarian card, as content (ADR-0002, ADR-0009): what the Players with the lowest Military lose when the Era it
 * was revealed in ends. Gold, resources and Victory Points only, never tiles. Each Era lists the cards it may reveal
 * (UDoEEraDefinition::BarbarianCards). Its id is the asset's name.
 */
UCLASS(BlueprintType)
class DYNASTYOFERAS_API UDoEBarbarianDefinition : public UDoEDefinitionAsset
{
	GENERATED_BODY()

public:
	UDoEBarbarianDefinition();

	FName GetBarbarianId() const { return GetFName(); }

	/** The penalty for the rule core (DoE::Rules::BarbarianLoss). Unset if a loss is negative or the card takes nothing. */
	TOptional<DoE::Rules::FPlayerStock> ToPenalty() const;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Barbarian|Display")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Barbarian", meta = (ClampMin = 0))
	int32 GoldLoss = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Barbarian", meta = (ClampMin = 0))
	int32 FoodLoss = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Barbarian", meta = (ClampMin = 0))
	int32 MaterialsLoss = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Barbarian", meta = (ClampMin = 0))
	int32 LuxuriesLoss = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Barbarian", meta = (ClampMin = 0))
	int32 VictoryPointsLoss = 0;
};
