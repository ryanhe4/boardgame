#pragma once

#include "CoreMinimal.h"
#include "Data/DoEDataTypes.h"
#include "Rules/DoEHex.h"
#include "DoEBoardLooks.generated.h"

class AActor;
class ADoEPlayerState;
class UDoETechnologyDefinition;
class UMaterialInterface;
class UMeshComponent;
class USceneComponent;
class UStaticMeshComponent;
class UTextRenderComponent;
class UStaticMesh;
class UDoETileDefinition;
class UDoEWareDefinition;

/** How one kind of board piece is drawn: a placeholder mesh, an optional material and a scale. */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoEMeshLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	TObjectPtr<UStaticMesh> Mesh;

	/** Null keeps the mesh's own material. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	TObjectPtr<UMaterialInterface> Material;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	FVector Scale = FVector::OneVector;

	/** Set into the material's "Color" parameter (as on the engine's BasicShapeMaterial); alpha 0 leaves it alone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	FLinearColor Tint = FLinearColor::Transparent;
};

/** How placed and Market tiles are drawn. */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoETileLooks
{
	GENERATED_BODY()

	/** Looks by tile category, for tiles whose definition has no Mesh (all placeholder content). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	TMap<EDoETileCategory, FDoEMeshLook> ByCategory;

	/** Used when neither the definition nor ByCategory gives a look. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	FDoEMeshLook Default;

	/**
	 * The look of a tile: Definition's own Mesh (at Default's scale) if it has one, else its category's look, else
	 * Default. Definition may be null, as when a client has not loaded it; Category is then the tile's category.
	 */
	FDoEMeshLook Resolve(const UDoETileDefinition* Definition, EDoETileCategory Category) const;
};

namespace DoE::Presentation
{
	/**
	 * The definition of the tile type with this id, for drawing: the GameMode's on the server, otherwise the one the
	 * Asset Manager has registered (loaded on demand). Null if neither knows it.
	 */
	DYNASTYOFERAS_API const UDoETileDefinition* FindTileDefinition(const UObject* WorldContext, FName TileId);

	/**
	 * The definition of the Ware kind with this id, for drawing: from the GameMode's game rules on the server, otherwise the
	 * one the Asset Manager has registered (loaded on demand). Null if neither knows it.
	 */
	DYNASTYOFERAS_API const UDoEWareDefinition* FindWareDefinition(const UObject* WorldContext, FName WareType);

	/**
	 * The definition of the Technology with this id, for drawing: from the GameMode's game rules on the server, otherwise
	 * the one the Asset Manager has registered (loaded on demand). Null if neither knows it.
	 */
	DYNASTYOFERAS_API const UDoETechnologyDefinition* FindTechnologyDefinition(const UObject* WorldContext, FName TechnologyId);

	/**
	 * The same, but first from Player's action host when it has one (the server's own rules host knows every Technology of
	 * the game, also where no GameMode is the world's).
	 */
	DYNASTYOFERAS_API const UDoETechnologyDefinition* FindTechnologyDefinition(const UObject* WorldContext, const ADoEPlayerState* Player,
		FName TechnologyId);

	/** How a Technology is named: its definition's display name (FindTechnologyDefinition), or its id if it has none or none is found. */
	DYNASTYOFERAS_API FText GetTechnologyDisplayName(const UObject* WorldContext, const ADoEPlayerState* Player, FName TechnologyId);

	/** How a Ware kind is named on the board: its definition's display name, or its id if it has none or none is found. */
	DYNASTYOFERAS_API FText GetWareDisplayName(const UObject* WorldContext, FName WareType);

	/** Sets Look's material, tinted by Look.Tint, on every slot of Component. */
	DYNASTYOFERAS_API void ApplyMaterial(UMeshComponent& Component, const FDoEMeshLook& Look);

	/**
	 * Sets the scalar Parameter to Value on every material of Component, through a dynamic instance of each (an existing
	 * one is reused, as when it is tinted). A slot with no material draws the engine default, which has no such
	 * parameter, and is skipped.
	 */
	DYNASTYOFERAS_API void SetScalarOnEveryMaterial(UMeshComponent& Component, FName Parameter, float Value);

	/** Adds a registered, collision-free mesh drawn with Look under Owner's root, at Transform relative to it. */
	DYNASTYOFERAS_API UStaticMeshComponent* AddMeshComponent(AActor& Owner, const FDoEMeshLook& Look, const FTransform& Transform);

	/** Adds a registered text label lying flat and readable from above, centered at Location relative to Owner's root. */
	DYNASTYOFERAS_API UTextRenderComponent* AddLabelComponent(AActor& Owner, const FText& Text, const FVector& Location, float TextSize, FColor Color);

	/** Unregisters and destroys a component added by the helpers above; null is ignored. */
	DYNASTYOFERAS_API void RemoveBoardComponent(USceneComponent* Component);

	/** Half the height of a Look drawn with an engine basic shape, which is 100 units tall around its pivot. */
	inline double HalfHeight(const FDoEMeshLook& Look) { return Look.Scale.Z * 50.0; }

	/**
	 * The placeholder tile looks (#11): an engine cube tinted by category. Call only from a constructor, since it
	 * loads the engine shapes with ConstructorHelpers.
	 */
	DYNASTYOFERAS_API FDoETileLooks MakePlaceholderTileLooks();

	/** The engine's basic shape material, which takes a "Color" parameter. Constructor only, as above. */
	DYNASTYOFERAS_API UMaterialInterface* GetPlaceholderMaterial();

	/** A hex's center relative to its Territory's center, pointy-top axial layout. */
	DYNASTYOFERAS_API FVector HexToLocal(int32 Q, int32 R, float HexSize);

	/** The hex whose center is nearest to Location, relative to its Territory's center: the inverse of HexToLocal. */
	DYNASTYOFERAS_API DoE::Rules::FHex LocalToHex(const FVector& Location, float HexSize);
}
