#pragma once

#include "CoreMinimal.h"
#include "Game/DoEGameState.h"
#include "GameFramework/Actor.h"
#include "Presentation/DoEBoardLooks.h"
#include "DoEMarketBoard.generated.h"

class ADoEGameState;
class UPrimitiveComponent;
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

/** One drawn Storehouse Sector: its plate and the label listing its Wares. */
USTRUCT()
struct FDoEStorehouseSectorVisual
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Base;

	UPROPERTY()
	TObjectPtr<UTextRenderComponent> Label;

	/** The Wares drawn, in the Sector's order. */
	UPROPERTY()
	TArray<FDoEWare> Wares;
};

/**
 * Draws the shared Market from the replicated ADoEGameState (#11): all six Market Sectors, always, each with its
 * number and the tiles it holds, and the Black Market in their middle with its price and tiles (#119), redrawn whenever
 * OnMarketChanged or OnBlackMarketChanged fires. The local Player's action UI (#131) highlights Sectors on it and
 * outlines the tile it has chosen (SetHighlightedSectors, SetChosenTile, local only); its controller finds the Sector tile
 * under the cursor with FindTileOfComponent. Like ADoETerritoryBoard it only reads replicated state. Blueprint children
 * set the looks (ADR-0002).
 *
 * The board stands in the E layout, in Seat 0's frame (X north, Y east), read like a page from the south (-X): Sectors 1
 * and 2 in the far row, Sector 3, the Black Market and Sector 4 in the middle row, Sectors 5 and 6 in the near row.
 *
 * Beside them, in the empty corner between Sectors 2 and 4, stands the Storehouse (#141): its six Sectors in a column, 1 farthest, each a plate with a
 * label naming its number and every Ware in it (kind and number), redrawn whenever the progress changes. The Sector this
 * Era's Ware was placed in is tinted for the whole Era, and that Ware, the last in it, is bracketed.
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

	/** Highlights exactly these Market Sectors (1 to 6) and no other, as the action composer asks. Local only, never replicated. */
	UFUNCTION(BlueprintCallable, Category = "Board")
	void SetHighlightedSectors(const TArray<int32>& InSectors);

	/** The highlighted Market Sectors, ascending. */
	UFUNCTION(BlueprintPure, Category = "Board")
	TArray<int32> GetHighlightedSectors() const;

	UFUNCTION(BlueprintPure, Category = "Board")
	bool IsSectorHighlighted(int32 Sector) const { return HighlightedSectors.Contains(Sector); }

	/**
	 * Raises by HighlightedTileLift every tile of Market Sector 1 to 6 whose id is in TileIds, and lowers back the others
	 * of that Sector, as the action composer asks for a limited Acquire's targets (ADR-0010). Local only, never
	 * replicated; it follows the Sector when the Market is redrawn.
	 */
	UFUNCTION(BlueprintCallable, Category = "Board")
	void SetHighlightedTiles(int32 Sector, const TArray<FName>& TileIds);

	/** Whether the tile at Index (from 0) among those drawn in Sector is raised as highlighted. */
	UFUNCTION(BlueprintPure, Category = "Board")
	bool IsTileHighlighted(int32 Sector, int32 Index) const;

	/**
	 * Outlines the first tile TileId drawn in Market Sector 1 to 6, as the action composer's chosen tile, in place of the
	 * one outlined before. Sector 0 or a tile the Sector does not show outlines none. Local only, never replicated; it
	 * follows the Sector when the Market is redrawn.
	 *
	 * The chosen tile is drawn into the Custom Stencil with ChosenTileStencil; the board camera's post-process outline
	 * (ADoEBoardView::ChosenOutlineMaterial) draws a rim around it there, outside its silhouette only.
	 */
	UFUNCTION(BlueprintCallable, Category = "Board")
	void SetChosenTile(int32 Sector, FName TileId);

	/** The index (from 0) of the outlined tile among those drawn in Sector; INDEX_NONE when none of its tiles is outlined. */
	UFUNCTION(BlueprintPure, Category = "Board")
	int32 GetChosenTileIndex(int32 Sector) const;

	/** The Custom Stencil value the chosen tile is drawn with, which the post-process outline looks for. */
	static constexpr int32 ChosenTileStencil = 1;

	/**
	 * Which Market Sector tile Component draws: its Sector (1 to 6) and tile id. False for anything else, such as a
	 * Sector plate or the Black Market. The local Player's controller uses it on the component under the cursor.
	 */
	bool FindTileOfComponent(const UPrimitiveComponent* Component, int32& OutSector, FName& OutTileId) const;

	/**
	 * Which Black Market tile Component draws: its tile id. False for anything else, such as the Black Market's plate or a
	 * Market Sector tile. The local Player's controller uses it on the component under the cursor to choose the tile a
	 * Purchase takes (#121).
	 */
	bool FindBlackMarketTileOfComponent(const UPrimitiveComponent* Component, FName& OutTileId) const;

	/**
	 * Which Storehouse Sector (1 to 6) Component is the plate of. False for anything else. The local Player's controller
	 * uses it on the component under the cursor to choose the Sector a Ship takes (#142).
	 */
	bool FindStorehouseSectorOfComponent(const UPrimitiveComponent* Component, int32& OutSector) const;

	/** The tile ids drawn in the Black Market, in order. */
	UFUNCTION(BlueprintPure, Category = "Board")
	TArray<FName> GetBlackMarketTilesShown() const { return BlackMarket.TileIds; }

	/** The name and price drawn on the Black Market. */
	UFUNCTION(BlueprintPure, Category = "Board")
	FText GetBlackMarketLabelText() const;

	/** Where the center of the Black Market is in the world: the board's center. */
	UFUNCTION(BlueprintPure, Category = "Board")
	FVector GetBlackMarketWorldLocation() const;

	/** The board's center on its surface, in the world: the middle of the top of the Black Market's plate. */
	FVector GetCenterSurfaceWorldLocation() const;

	/** Where the Index-th tile drawn in the Black Market stands in the world; the Black Market's center for any other Index. */
	UFUNCTION(BlueprintPure, Category = "Board")
	FVector GetBlackMarketTileWorldLocation(int32 Index) const;

	/** The box around everything drawn for the Black Market (its plate, label and tiles) in the world. */
	FBox GetBlackMarketWorldBounds() const;

	/** The Wares drawn in Storehouse Sector 1 to 6, in order; empty for any other Sector. */
	UFUNCTION(BlueprintPure, Category = "Board")
	TArray<FDoEWare> GetStorehouseWaresShown(int32 Sector) const;

	/** The label drawn on Storehouse Sector 1 to 6: its number and its Wares; empty for any other Sector. */
	UFUNCTION(BlueprintPure, Category = "Board")
	FText GetStorehouseLabelText(int32 Sector) const;

	/** The Storehouse Sector drawn as holding this Era's new Ware, 1 to 6; 0 for none. */
	UFUNCTION(BlueprintPure, Category = "Board")
	int32 GetHighlightedStorehouseSector() const { return ShownStorehousePlacedSector; }

	/** The box around everything drawn for Storehouse Sector 1 to 6 (its plate and label) in the world; empty for any other. */
	FBox GetStorehouseWorldBounds(int32 Sector) const;

	/** Distance between the centers of the two Sectors of the far (1, 2) or near (5, 6) row. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Layout", meta = (ClampMin = 1))
	float SectorPairSpacing = 300.f;

	/** The gap between the Black Market's plate and the plates of the Sectors around it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Layout", meta = (ClampMin = 0))
	float SectorGap = 40.f;

	/**
	 * Distance between neighboring tiles in a Sector. They stand in lines of TilesPerLine across the Sector (along Y),
	 * the lines one behind another beyond the Sector's number (along X).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Layout", meta = (ClampMin = 1))
	float TileSpacing = 110.f;

	/** How many tiles stand side by side in a Sector's line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Layout", meta = (ClampMin = 1))
	int32 TilesPerLine = 2;

	/** How many tiles stand side by side in a line of the Black Market: eight tiles make a strip of four by two. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Layout", meta = (ClampMin = 1))
	int32 BlackMarketTilesPerLine = 4;

	/** The plate under each Sector. Its X and Y scale (x 100) set the plate's depth and width, and so the layout. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Looks")
	FDoEMeshLook SectorLook;

	/** The plate under the Black Market, a strip across the middle row. Its X and Y scale (x 100) set its depth and width. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Looks")
	FDoEMeshLook BlackMarketLook;

	/** The tint of a highlighted Sector's plate, set into its material's "Color" parameter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Looks")
	FLinearColor HighlightTint = FLinearColor(0.9f, 0.8f, 0.3f);

	/** How far a highlighted tile (SetHighlightedTiles) stands raised above the others. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Looks", meta = (ClampMin = 0))
	float HighlightedTileLift = 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Looks")
	FDoETileLooks TileLooks;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Looks")
	FColor LabelColor = FColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Looks", meta = (ClampMin = 1))
	float LabelTextSize = 80.f;

	/** Size of the Black Market's name and price, at the near end of its strip. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Looks", meta = (ClampMin = 1))
	float BlackMarketLabelTextSize = 40.f;

	/** The gap between neighboring Storehouse Sectors, and between the first one and the Market's far edge. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Layout", meta = (ClampMin = 0))
	float StorehouseGap = 12.f;

	/** The plate under each Storehouse Sector. Its X and Y scale (x 100) set the plate's depth and width. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Looks")
	FDoEMeshLook StorehouseLook;

	/** The tint of the Storehouse Sector this Era's Ware was placed in, set into its material's "Color" parameter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Looks")
	FLinearColor StorehousePlacedTint = FLinearColor(0.2f, 0.6f, 0.8f);

	/** Size of a Storehouse Sector's label. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Looks", meta = (ClampMin = 1))
	float StorehouseLabelTextSize = 20.f;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void Refresh();

	FVector GetSectorLocalLocation(int32 Sector) const;
	FDoEMarketSectorVisual& FindOrAddSector(int32 Sector);
	void RefreshBlackMarket();

	UFUNCTION()
	void RefreshStorehouse();

	FVector GetStorehouseLocalLocation(int32 Sector) const;
	FText MakeStorehouseLabel(int32 Sector, const TArray<FDoEWare>& Wares, bool bPlacedHere) const;

	/** Tints each Sector's plate by whether it is highlighted. */
	void RefreshHighlight();

	/** Draws the chosen tile, if it is drawn, into the Custom Stencil, and takes the one drawn before out of it. */
	void RefreshChosenTile();

	/** Raises each highlighted tile (HighlightedTiles) and lowers back each other one. */
	void RefreshTileLift();

	/** The tile ids to raise per Sector, as the action composer last asked. */
	TMap<int32, TArray<FName>> HighlightedTiles;

	/** The tile meshes now raised by HighlightedTileLift. */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> LiftedTileMeshes;

	/** The highlighted Sectors, as the action composer last asked. */
	TSet<int32> HighlightedSectors;

	/** The chosen tile's Sector (0 for none) and id, as the action composer last asked. */
	int32 ChosenSector = 0;
	FName ChosenTileId;

	/** The tile mesh drawn into the Custom Stencil; null when none is. */
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> OutlinedTileMesh;

	UPROPERTY()
	TObjectPtr<ADoEGameState> ShownGameState;

	/** Sectors 1 to 6 at indices 0 to 5. */
	UPROPERTY()
	TArray<FDoEMarketSectorVisual> Sectors;

	/** The Black Market, drawn like a Sector: its plate, its name and price label, and its tiles. */
	UPROPERTY()
	FDoEMarketSectorVisual BlackMarket;

	/** Storehouse Sectors 1 to 6 at indices 0 to 5. */
	UPROPERTY()
	TArray<FDoEStorehouseSectorVisual> Storehouse;

	/** The Storehouse Sector drawn as holding this Round's new Ware; 0 for none. */
	int32 ShownStorehousePlacedSector = 0;
};
