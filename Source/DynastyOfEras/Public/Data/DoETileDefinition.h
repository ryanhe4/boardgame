#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "Data/DoEDataTypes.h"
#include "Rules/DoETileSpec.h"
#include "DoETileDefinition.generated.h"

class UGameplayAbility;
class UGameplayEffect;
class UStaticMesh;
class UTexture2D;

/**
 * One tile type, as content (ADR-0002, ADR-0004). A new tile is a new asset of this class:
 * placement effects are GameplayEffect classes (C++ or Blueprint), so adding a tile needs no C++ change.
 * The asset name is the tile's id, so tile asset names must be unique across /Game/Data/Tiles.
 */
UCLASS(BlueprintType)
class DYNASTYOFERAS_API UDoETileDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	/** The tile's id in the rule core and the Market: its asset name. */
	FName GetTileId() const { return GetFName(); }

	/** The tile's rules, for the pure C++ rule core. */
	DoE::Rules::FTileSpec ToTileSpec() const;

	/** The Tile.Category.* tag matching Category. */
	UFUNCTION(BlueprintPure, Category = "Tile")
	FGameplayTag GetCategoryTag() const;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile")
	EDoETileCategory Category = EDoETileCategory::Development;

	/** The Terrain this tile may be Built on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile")
	TArray<EDoETerrain> AllowedTerrain;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile", meta = (ClampMin = 0))
	int32 BaseVictoryPoints = 0;

	/** Gold and resources paid to Build this tile. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile")
	FDoEResourceAmounts Cost;

	/** Resources this tile produces. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile")
	FDoEResourceAmounts Production;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile", meta = (ClampMin = 0))
	int32 Culture = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile", meta = (ClampMin = 0))
	int32 Science = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile")
	TArray<FDoEAdjacencyBonus> AdjacencyBonuses;

	/** Trait tags (Tile.Trait.*) that rules and effects can query. Category has its own tag; see GetCategoryTag. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile|GAS", meta = (Categories = "Tile.Trait"))
	FGameplayTagContainer TraitTags;

	/** GameplayEffects applied to the Player who Builds this tile is Built (placement effect). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile|GAS")
	TArray<TSubclassOf<UGameplayEffect>> OnBuildEffects;

	/** An Ability the tile grants its owner, such as a Great Person's one-use or permanent ability. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile|GAS")
	TSubclassOf<UGameplayAbility> GrantedAbility;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile|Display")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile|Display")
	TSoftObjectPtr<UStaticMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile|Display")
	TSoftObjectPtr<UTexture2D> Icon;
};
