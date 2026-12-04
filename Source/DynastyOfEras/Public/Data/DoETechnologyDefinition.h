#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Data/DoEDataTypes.h"
#include "Data/DoEDefinitionAsset.h"
#include "Rules/DoETechnologies.h"
#include "DoETechnologyDefinition.generated.h"

/** The kind of a Technology's effect (ADR-0009). A closed list, like tile and Great Person Passives. */
UENUM(BlueprintType)
enum class EDoETechnologyEffectKind : uint8
{
	/** Extra Production at the end of every Era for each placed tile of the Player's that the condition counts. */
	TileProduction,
};

/** Which placed tiles of its Player a Technology's effect counts. */
UENUM(BlueprintType)
enum class EDoETechnologyCondition : uint8
{
	/** Tiles on one Terrain. */
	Terrain,
	/** Tiles of one category. */
	TileCategory,
	/** Tiles with one Trait, a Tile.Trait.* tag. */
	Trait,
};

/** What a learned Technology does: a kind, a condition on the Player's Territory and an amount. */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoETechnologyEffect
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EDoETechnologyEffectKind Kind = EDoETechnologyEffectKind::TileProduction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EDoETechnologyCondition Condition = EDoETechnologyCondition::Terrain;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (EditCondition = "Condition == EDoETechnologyCondition::Terrain", EditConditionHides))
	EDoETerrain ConditionTerrain = EDoETerrain::Plains;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (EditCondition = "Condition == EDoETechnologyCondition::TileCategory", EditConditionHides))
	EDoETileCategory ConditionCategory = EDoETileCategory::Development;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (Categories = "Tile.Trait", EditCondition = "Condition == EDoETechnologyCondition::Trait", EditConditionHides))
	FGameplayTag ConditionTrait;

	/** For a Production effect: what each counted tile adds to the Player's Production at the end of every Era. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (EditCondition = "Kind == EDoETechnologyEffectKind::TileProduction", EditConditionHides))
	FDoEResourceAmounts Production;

	/** The effect for the rule core; unset if it is invalid: a Production of nothing, or a Trait condition naming no Tile.Trait.* tag. */
	TOptional<DoE::Rules::FTechnologyEffect> ToRules() const;
};

/**
 * One Technology, as content (ADR-0002, ADR-0009): the Era from which on it can be learned, the one Technology to learn
 * before it (if any) and what it does. Its id is the asset's name. The game rules list the game's Technologies
 * (UDoEGameRulesDefinition::Technologies); DoE::Rules::FindTechnologiesProblem judges that list as a whole.
 */
UCLASS(BlueprintType)
class DYNASTYOFERAS_API UDoETechnologyDefinition : public UDoEDefinitionAsset
{
	GENERATED_BODY()

public:
	UDoETechnologyDefinition();

	FName GetTechnologyId() const { return GetFName(); }

	/** The Technology for the rule core; unset if its effect is invalid. */
	TOptional<DoE::Rules::FTechnologySpec> ToTechnologySpec() const;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Technology|Display")
	FText DisplayName;

	/** What it does, in words, for the choice panel. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Technology|Display", meta = (MultiLine = true))
	FText Description;

	/** The Era from which on it can be learned. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Technology")
	EDoEEra Era = EDoEEra::Ancient;

	/** The one Technology to learn before it, of the same or an earlier Era; none for a Technology without one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Technology")
	TObjectPtr<UDoETechnologyDefinition> Prerequisite;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Technology")
	FDoETechnologyEffect Effect;
};
