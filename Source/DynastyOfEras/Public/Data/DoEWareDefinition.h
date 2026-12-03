#pragma once

#include "CoreMinimal.h"
#include "Data/DoEDefinitionAsset.h"
#include "Rules/DoEWares.h"
#include "DoEWareDefinition.generated.h"

/**
 * One Ware kind, as content (ADR-0002): its name, the die number it is Sold with, and its copies in the Ware pile.
 * Its id is the asset's name. The game rules list the game's twelve Ware kinds (UDoEGameRulesDefinition::WareTypes).
 */
UCLASS(BlueprintType)
class DYNASTYOFERAS_API UDoEWareDefinition : public UDoEDefinitionAsset
{
	GENERATED_BODY()

public:
	UDoEWareDefinition();

	FName GetWareId() const { return GetFName(); }

	/** The Ware kind for the rule core, as entered: DoE::Rules::FindWareTypesProblem judges the whole list. */
	DoE::Rules::FWareSpec ToWareSpec() const { return { GetWareId(), Number, Count }; }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ware|Display")
	FText DisplayName;

	/** The die number, 1 to 6, the Ware is Sold with; two Ware kinds share each number. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ware", meta = (ClampMin = 1, ClampMax = 6))
	int32 Number = 1;

	/** Copies of this Ware kind in the Ware pile; at least 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ware", meta = (ClampMin = 1))
	int32 Count = 1;
};
