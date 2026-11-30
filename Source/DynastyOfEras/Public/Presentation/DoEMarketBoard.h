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

	/** Distance between the centers of neighboring Sectors, which stand in a row along the board's Y axis. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Layout", meta = (ClampMin = 1))
	float SectorSpacing = 300.f;

	/** Distance between tiles in a Sector, which stand in a column along the board's X axis. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Layout", meta = (ClampMin = 1))
	float TileSpacing = 110.f;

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
