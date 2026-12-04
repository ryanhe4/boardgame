#pragma once

#include "CoreMinimal.h"
#include "Data/DoEDataTypes.h"
#include "GameFramework/Actor.h"
#include "Presentation/DoEBoardLooks.h"
#include "DoETerritoryBoard.generated.h"

class ADoELeaderView;
class ADoEPlayerState;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

/** One drawn tile. */
USTRUCT()
struct FDoETileVisual
{
	GENERATED_BODY()

	UPROPERTY()
	FName TileId;

	UPROPERTY()
	int32 TileValue = 0;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Null for the Capital, which has no Tile Value. */
	UPROPERTY()
	TObjectPtr<UTextRenderComponent> ValueText;

	UPROPERTY()
	FVector FullScale = FVector::OneVector;

	/** Height of the tile's top above the top of its hex, at full size. */
	UPROPERTY()
	double TopHeight = 0.0;

	UPROPERTY()
	float AppearElapsed = 0.f;
};

/**
 * Draws one Player's Territory from its replicated state (#11): a placeholder mesh per hex by Terrain, a mesh per
 * placed tile and the tile's Tile Value, and a highlight on every hex with an Upgrade mark. It only reads ADoEPlayerState::GetTerritoryState, so it works the same on
 * the server and on clients, and the rules never wait for it: a change is drawn at once and a new tile only plays its
 * appear animation afterwards. Blueprint children set the looks (ADR-0002).
 */
UCLASS(Blueprintable)
class DYNASTYOFERAS_API ADoETerritoryBoard : public AActor
{
	GENERATED_BODY()

public:
	ADoETerritoryBoard();

	virtual void Tick(float DeltaSeconds) override;

	/** Draws Player's Territory and keeps it up to date until another Player is shown. Null clears the board. */
	UFUNCTION(BlueprintCallable, Category = "Board")
	void ShowTerritoryOf(ADoEPlayerState* Player);

	UFUNCTION(BlueprintPure, Category = "Board")
	ADoEPlayerState* GetShownPlayer() const { return ShownPlayer; }

	/** Where the center of hex (Q, R) is in the world, on top of the hex. */
	UFUNCTION(BlueprintPure, Category = "Board")
	FVector GetHexWorldLocation(int32 Q, int32 R) const;

	/** Where a piece stands on hex (Q, R) in the world: on top of its tile at full size, or on the hex if it has none. */
	UFUNCTION(BlueprintPure, Category = "Board")
	FVector GetStandingWorldLocation(int32 Q, int32 R) const;

	/** Where a piece stands on Hex in the board's own space, as GetStandingWorldLocation: for pieces attached to the board. */
	FVector GetStandingLocalLocation(const DoE::Rules::FHex& Hex) const;

	/** The shown Player's Leader; null until a Player is shown. */
	UFUNCTION(BlueprintPure, Category = "Board")
	ADoELeaderView* GetLeaderView() const { return LeaderView; }

	UFUNCTION(BlueprintPure, Category = "Board")
	int32 GetNumHexesShown() const;

	/** Hexes drawn with Terrain's look. */
	UFUNCTION(BlueprintPure, Category = "Board")
	int32 GetNumHexesShownOf(EDoETerrain Terrain) const;

	/** The Chop number drawn on the Forest hex at (Q, R); empty for any other hex, or a Forest a tile stands on. */
	UFUNCTION(BlueprintPure, Category = "Board")
	FText GetChopNumberTextAt(int32 Q, int32 R) const;

	/** Placed tiles drawn, the Capital included. */
	UFUNCTION(BlueprintPure, Category = "Board")
	int32 GetNumTilesShown() const { return TileVisuals.Num(); }

	UFUNCTION(BlueprintPure, Category = "Board")
	bool IsTileShownAt(int32 Q, int32 R) const;

	/** The Tile Value drawn on the tile at (Q, R); empty for the Capital or an empty hex. */
	UFUNCTION(BlueprintPure, Category = "Board")
	FText GetTileValueTextAt(int32 Q, int32 R) const;

	/** Hexes drawn with an Upgrade mark highlight. */
	UFUNCTION(BlueprintPure, Category = "Board")
	int32 GetNumUpgradeMarksShown() const;

	/** Whether hex (Q, R) is drawn with an Upgrade mark highlight. */
	UFUNCTION(BlueprintPure, Category = "Board")
	bool IsUpgradeMarkShownAt(int32 Q, int32 R) const { return ShownUpgradeMarks.Contains(FIntPoint(Q, R)); }

	/**
	 * Highlights exactly these hexes (X = Q, Y = R), such as where the action composer's Build can go, replacing the last
	 * list; an empty list clears it. A local look only: never replicated.
	 */
	UFUNCTION(BlueprintCallable, Category = "Board")
	void SetHighlightedHexes(const TArray<FIntPoint>& Hexes);

	UFUNCTION(BlueprintPure, Category = "Board")
	bool IsHexHighlighted(int32 Q, int32 R) const { return HighlightedHexes.Contains(FIntPoint(Q, R)); }

	UFUNCTION(BlueprintPure, Category = "Board")
	int32 GetNumHighlightedHexes() const { return HighlightedHexes.Num(); }

	/**
	 * Marks hex (X = Q, Y = R) with ChosenHexLook, as the hex the action composer's Build has chosen; unset clears the
	 * mark. A local look only: never replicated.
	 */
	void SetChosenHex(const TOptional<FIntPoint>& Hex);

	/** The hex marked by SetChosenHex; unset while none is. */
	TOptional<FIntPoint> GetChosenHex() const { return ChosenHex; }

	/**
	 * The hex of the shown Territory a world-space ray (such as the mouse cursor's) meets on top of the board, as
	 * OutHex (X = Q, Y = R). False when it meets the board's plane off the Territory, or not at all.
	 */
	bool FindHexUnderRay(const FVector& Origin, const FVector& Direction, FIntPoint& OutHex) const;

	/** Distance from a hex's center to its corners, in world units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Layout", meta = (ClampMin = 1))
	float HexSize = 100.f;

	/** Height of the top of a hex above the board, where tiles stand: half the default flattened hex. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Layout", meta = (ClampMin = 0))
	float HexHeight = 5.f;

	/** How each Terrain's hex is drawn. A Terrain with no entry uses DefaultTerrainLook. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Looks")
	TMap<EDoETerrain, FDoEMeshLook> TerrainLooks;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Looks")
	FDoEMeshLook DefaultTerrainLook;

	/** Tile looks: a tile definition's own Mesh first, then its category's look, then TileLooks.Default. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Looks")
	FDoETileLooks TileLooks;

	/** The highlight drawn on top of a hex with an Upgrade mark from a Wonder, under any tile Built there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Looks")
	FDoEMeshLook UpgradeMarkLook;

	/** The highlight drawn on top of each hex given to SetHighlightedHexes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Looks")
	FDoEMeshLook HighlightLook;

	/** The mark drawn on top of the hex given to SetChosenHex, over its highlight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Looks")
	FDoEMeshLook ChosenHexLook;

	/** Seconds a newly drawn tile takes to grow to full size. 0 draws it at full size at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Animation", meta = (ClampMin = 0))
	float TileAppearSeconds = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Looks")
	FColor TileValueColor = FColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Looks", meta = (ClampMin = 1))
	float TileValueTextSize = 60.f;

	/** The color of the Chop number drawn on an open Forest hex. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Looks")
	FColor ChopNumberColor = FColor(255, 236, 170);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Looks", meta = (ClampMin = 1))
	float ChopNumberTextSize = 50.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Classes")
	TSubclassOf<ADoELeaderView> LeaderViewClass;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleTerritoryChanged(ADoEPlayerState* Player);

	/** Brings the drawn hexes and tiles in line with the shown Player's Territory. */
	void Refresh();
	void RefreshHexes();
	void RefreshTiles();
	void RefreshUpgradeMarks();
	/** Draws the Chop number of every Forest hex no tile stands on. */
	void RefreshChopNumbers();
	void ClearTiles();
	/** Spawns the Leader view on first use and shows the shown Player's Leader on it. */
	void RefreshLeader();

	/** Terrain's entry in TerrainLooks if it has a Mesh, otherwise DefaultTerrainLook. */
	const FDoEMeshLook& GetTerrainLook(EDoETerrain Terrain) const;

	UInstancedStaticMeshComponent* FindOrAddHexComponent(EDoETerrain Terrain);

	UPROPERTY()
	TObjectPtr<ADoEPlayerState> ShownPlayer;

	UPROPERTY()
	TObjectPtr<ADoELeaderView> LeaderView;

	UPROPERTY()
	TMap<EDoETerrain, TObjectPtr<UInstancedStaticMeshComponent>> HexComponents;

	/** Created on the first Upgrade mark drawn, with UpgradeMarkLook. */
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> UpgradeMarkComponent;

	/** The hexes UpgradeMarkComponent draws (X = Q, Y = R). */
	TSet<FIntPoint> ShownUpgradeMarks;

	/** Created on the first highlight drawn, with HighlightLook. */
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> HighlightComponent;

	/** The hexes HighlightComponent draws (X = Q, Y = R). */
	TSet<FIntPoint> HighlightedHexes;

	/** Created on the first chosen hex marked, with ChosenHexLook; hidden while none is. */
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> ChosenHexComponent;

	/** The hex ChosenHexComponent marks (X = Q, Y = R). */
	TOptional<FIntPoint> ChosenHex;

	/** Keyed by axial hex (X = Q, Y = R). */
	UPROPERTY()
	TMap<FIntPoint, FDoETileVisual> TileVisuals;

	/** The Chop numbers drawn, keyed by axial hex (X = Q, Y = R). */
	UPROPERTY()
	TMap<FIntPoint, TObjectPtr<UTextRenderComponent>> ChopNumberTexts;
};
