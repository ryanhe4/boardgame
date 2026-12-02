#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Presentation/DoEBoardLooks.h"
#include "DoEMarketBoard.generated.h"

class ADoEGameState;
class UStaticMeshComponent;
class UTextRenderComponent;

/** One drawn Market Sector. */
USTRUCT()
struct FDoEMarketSectorVisual
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;

	UPROPERTY()
	TObjectPtr<UTextRenderComponent> Label;

	/** The tile ids drawn, in the Sector's order. */
	UPROPERTY()
	TArray<FName> TileIds;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> TileMeshes;
};

/**
 * Draws the shared Market from the replicated ADoEGameState (#11): all six Market Sectors, always, each with its
 * number and the tiles it holds, redrawn whenever OnMarketChanged fires. Like ADoETerritoryBoard it only reads
 * replicated state. Blueprint children set the looks (ADR-0002).
 */
UCLASS(Blueprintable)
class DYNASTYOFERAS_API ADoEMarketBoard : public AActor
{
	GENERATED_BODY()

public:
	ADoEMarketBoard();

	/** Draws GameState's Market and keeps it up to date. */
	UFUNCTION(BlueprintCallable, Category = "Board")
	void ShowMarketOf(ADoEGameState* GameState);

	/** The tile ids drawn in Market Sector 1 to 6, in order; empty for any other Sector. */
	UFUNCTION(BlueprintPure, Category = "Board")
	TArray<FName> GetSectorTilesShown(int32 Sector) const;

	/** The number drawn on Market Sector 1 to 6; empty for any other Sector. */
	UFUNCTION(BlueprintPure, Category = "Board")
	FText GetSectorLabelText(int32 Sector) const;

	/** Where the center of Market Sector 1 to 6 is in the world. */
	UFUNCTION(BlueprintPure, Category = "Board")
	FVector GetSectorWorldLocation(int32 Sector) const;

	/** The box around everything drawn for Market Sector 1 to 6 (its plate, number and tiles) in the world; empty for any other. */
	FBox GetSectorWorldBounds(int32 Sector) const;

	/**
	 * How many Sectors stand side by side in a row, along the board's Y axis. The rows stand one behind another along X,
	 * read like a page from the south (-X): Sectors 1 to 3 in the far row from left to right, then 4 to 6.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Layout", meta = (ClampMin = 1))
	int32 SectorsPerRow = 3;

	/** Distance between the centers of neighboring Sectors in a row. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Layout", meta = (ClampMin = 1))
	float SectorSpacing = 300.f;

	/** Distance between the centers of neighboring rows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Layout", meta = (ClampMin = 1))
	float RowSpacing = 500.f;

	/**
	 * Distance between neighboring tiles in a Sector. They stand in lines of TilesPerLine across the Sector (along Y),
	 * the lines one behind another beyond the Sector's number (along X).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Layout", meta = (ClampMin = 1))
	float TileSpacing = 110.f;

	/** How many tiles stand side by side in a Sector's line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Layout", meta = (ClampMin = 1))
	int32 TilesPerLine = 2;

	/** The plate under each Sector. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Looks")
	FDoEMeshLook SectorLook;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Looks")
	FDoETileLooks TileLooks;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Looks")
	FColor LabelColor = FColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Looks", meta = (ClampMin = 1))
	float LabelTextSize = 80.f;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void Refresh();

	FVector GetSectorLocalLocation(int32 Sector) const;
	FDoEMarketSectorVisual& FindOrAddSector(int32 Sector);

	UPROPERTY()
	TObjectPtr<ADoEGameState> ShownGameState;

	/** Sectors 1 to 6 at indices 0 to 5. */
	UPROPERTY()
	TArray<FDoEMarketSectorVisual> Sectors;
};
