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

	/** The tile's rules, for the pure C++ rule core. Unset if AllowedTerrain is empty or repeats a Terrain, if FreeActions or LimitedBuilds is negative, if a limited Acquire names a category that cannot be Acquired or a tag that is no Trait, if a Wonder's UpgradeMarks is not 1 or 2, or if a value per neighboring Terrain, an Adjacency Bonus or the Passive is invalid (see FDoENeighborTerrainValue::ToRules, FDoEAdjacencyBonus::ToRules, FDoEPassive::ToRules), or if one Terrain and total has two values per neighboring Terrain. */
	TOptional<DoE::Rules::FTileSpec> ToTileSpec() const;

#if WITH_EDITOR
	/** Invalid for a Great Person with both or neither of a Passive and a one-time effect (ADR-0006), and for a tile other than a Settlement with Free Actions (ADR-0010). */
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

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
	 * Trade or Grow with a die value the Player chooses, without an Action Die. Negative makes the definition invalid, and
	 * only a Settlement may have any (ADR-0010; see IsDataValid).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile", meta = (ClampMin = 0))
	int32 FreeActions = 0;

	/**
	 * The limited Builds of this tile's Build Effect (ADR-0010): how many the Player gains when they Build it. Each Builds a
	 * tile from the Holding Area without an Action Die and without the Tile Value condition, giving it a Tile Value 1-6 the
	 * Player chooses. Negative makes the definition invalid.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile", meta = (ClampMin = 0))
	int32 LimitedBuilds = 0;

	/**
	 * The limited Sells of this tile's Build Effect (ADR-0010): how many the Player gains when they Build it. Each sells
	 * every Ware of one kind in their Stockpile, whatever its number, without an Action Die. Negative makes the definition invalid.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile", meta = (ClampMin = 0))
	int32 LimitedSells = 0;

	/**
	 * A limited Acquire in this tile's Build Effect (ADR-0010): the Player who Builds it may take, without an Action Die
	 * and from any Market Sector, one tile of a category listed here or with a Trait in LimitedAcquireTraits. With both
	 * empty the Build Effect grants none. A category that cannot be Acquired (Great Person) makes the definition invalid.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile|Limited Acquire")
	TArray<EDoETileCategory> LimitedAcquireCategories;

	/** The Traits (Tile.Trait.*) a limited Acquire in this tile's Build Effect may take, besides LimitedAcquireCategories. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile|Limited Acquire", meta = (Categories = "Tile.Trait"))
	FGameplayTagContainer LimitedAcquireTraits;

	/**
	 * The Traits (Tile.Trait.*) a limited Acquire in this tile's Build Effect never takes, even of a category or Trait
	 * listed above: Tile.Trait.Livestock with the Development category takes "a production Development" (the Diocese).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile|Limited Acquire", meta = (Categories = "Tile.Trait"))
	FGameplayTagContainer LimitedAcquireExcludedTraits;

	/**
	 * Whether this tile's Build Effect advances the Player who Builds it one place on the Play Order Track, onto the top
	 * of that place (ADR-0007). The new place counts from the next Round's play order on.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile")
	bool bAdvancesOnPlayOrderTrack = false;

	/**
	 * For a Wonder: how many empty neighboring hexes it gives an Upgrade mark when Built, drawn at random (ADR-0006).
	 * 1 or 2; anything else makes a Wonder's definition invalid. Ignored for other tiles.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile",
		meta = (ClampMin = 1, ClampMax = 2, EditCondition = "Category == EDoETileCategory::Wonder", EditConditionHides))
	int32 UpgradeMarks = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile", meta = (ClampMin = 0))
	int32 Culture = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile", meta = (ClampMin = 0))
	int32 Science = 0;

	/** What the tile adds to its Player's Military while placed: Barracks, Walls and some Wonders have it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile", meta = (ClampMin = 0))
	int32 Military = 0;

	/**
	 * What the tile adds to its Player's Culture, Science or Military for each neighboring hex of a Terrain, on top of
	 * the values above: an Observatory's Science per neighboring Mountain. Each Terrain and total listed once. Ignored for a Ship.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile")
	TArray<FDoENeighborTerrainValue> NeighborTerrainValues;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile")
	TArray<FDoEAdjacencyBonus> AdjacencyBonuses;

	/** What the tile applies to its Player while placed, if anything, such as a Wonder's end-game Victory Points (ADR-0005). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile")
	FDoEPassive Passive;

	/**
	 * For a Great Person: its Passive, an exception to a rule it applies while kept in a Pantheon (ADR-0006). Only a
	 * Great Person with one can be kept there. Ignored for other tiles.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile",
		meta = (EditCondition = "Category == EDoETileCategory::GreatPerson", EditConditionHides))
	FDoEGreatPersonPassive GreatPersonPassive;

	/**
	 * For a Great Person: its one-time effect, which the Player can use at once on earning it instead of keeping it
	 * (ADR-0006). A Great Person has exactly one of a Passive and a one-time effect. Ignored for other tiles.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tile",
		meta = (EditCondition = "Category == EDoETileCategory::GreatPerson", EditConditionHides))
	EDoEGreatPersonOneShot GreatPersonOneShot = EDoEGreatPersonOneShot::None;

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
