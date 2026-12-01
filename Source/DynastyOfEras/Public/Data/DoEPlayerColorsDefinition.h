#pragma once

#include "CoreMinimal.h"
#include "Data/DoEDefinitionAsset.h"
#include "DoEPlayerColorsDefinition.generated.h"

/** The palette each Player's Player Color is drawn from by their Seat, as content (ADR-0002, #12). This asset holds no rule data. */
UCLASS(BlueprintType)
class DYNASTYOFERAS_API UDoEPlayerColorsDefinition : public UDoEDefinitionAsset
{
	GENERATED_BODY()

public:
	UDoEPlayerColorsDefinition();

	/** The Player Color of Seat 0 at index 0 and so on: one color per Seat, four for a four-Player game. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player Colors")
	TArray<FLinearColor> Colors;

	/** The Player Color for Seat; white for a Seat the palette has no color for. */
	UFUNCTION(BlueprintPure, Category = "Player Colors")
	FLinearColor GetColorForSeat(int32 Seat) const;
};
