#pragma once

#include "CoreMinimal.h"
#include "Data/DoEDefinitionAsset.h"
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
 */
UCLASS(BlueprintType)
class DYNASTYOFERAS_API UDoETileDefinition : public UDoEDefinitionAsset
{
	GENERATED_BODY()

public:
	UDoETileDefinition();

	/** The tile's id in the rule core and the Market: its asset name. */
	FName GetTileId() const { return GetFName(); }

	/** The tile's rules, for the pure C++ rule core. Unset if AllowedTerrain is empty or repeats a Terrain, if FreeActions is negative, if an Adjacency Bonus or the Passive is invalid (see FDoEAdjacencyBonus::ToRules, FDoEPassive::ToRules), or if a Great Person's UpgradableCategories names something other than Development or Building, or repeats one. */
	TOptional<DoE::Rules::FTileSpec> ToTileSpec() const;

	/** The Tile.Category.* tag matching Category. */
	UFUNCTION(BlueprintPure, Category = "Tile")
	FGameplayTag GetCategoryTag() const;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile")
	EDoETileCategory Category = EDoETileCategory::Development;

	/** The Terrain this tile may be Built on: at least one, each listed once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile")
	TArray<EDoETerrain> AllowedTerrain;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile", meta = (ClampMin = 0))
	int32 BaseVictoryPoints = 0;

	/** Gold and resources paid to Build this tile. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile")
	FDoEResourceAmounts Cost;

	/** For a Development: resources it produces for its Player at the end of every Era while it is on their Territory. Ignored for other tiles. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile")
	FDoEResourceAmounts Production;

	/** The resources of this tile's Build Effect: what the Player gains once, when they Build it. OnBuildEffects holds the rest. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile")
	FDoEResourceAmounts BuildEffect;

	/**
	 * The Free Actions of this tile's Build Effect: how many the Player gains when they Build it. Each is an Acquire, Build,
	 * Trade or Grow with a die value the Player chooses, without an Action Die. Negative makes the definition invalid.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile", meta = (ClampMin = 0))
	int32 FreeActions = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile", meta = (ClampMin = 0))
	int32 Culture = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile", meta = (ClampMin = 0))
	int32 Science = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile")
	TArray<FDoEAdjacencyBonus> AdjacencyBonuses;

	/** What the tile applies to its Player while placed, if anything, such as a Wonder's end-game Victory Points (ADR-0005). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile")
	FDoEPassive Passive;

	/**
	 * For a Great Person: the categories of placed tiles its Inspire may Upgrade, Development and/or Building, each
	 * listed once. Ignored for other tiles.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile", meta = (EditCondition = "Category == EDoETileCategory::GreatPerson", EditConditionHides))
	TArray<EDoETileCategory> UpgradableCategories;

	/** Trait tags (Tile.Trait.*) that rules and effects can query. Category has its own tag; see GetCategoryTag. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile|GAS", meta = (Categories = "Tile.Trait"))
	FGameplayTagContainer TraitTags;

	/** GameplayEffects applied to the Player who Builds this tile (placement effect). */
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
