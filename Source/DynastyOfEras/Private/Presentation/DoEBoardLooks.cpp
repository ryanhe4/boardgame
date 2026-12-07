#include "Presentation/DoEBoardLooks.h"

#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Data/DoETechnologyDefinition.h"
#include "Data/DoETileDefinition.h"
#include "Data/DoEWareDefinition.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/AssetManager.h"
#include "Engine/World.h"
#include "Game/DoEGameMode.h"
#include "Game/DoEPlayerState.h"

FDoEMeshLook FDoETileLooks::Resolve(const UDoETileDefinition* Definition, EDoETileCategory Category) const
{
	if (Definition)
	{
		if (UStaticMesh* OwnMesh = Definition->Mesh.LoadSynchronous())
		{
			FDoEMeshLook Look = Default;
			Look.Mesh = OwnMesh;
			Look.Material = nullptr;
			return Look;
		}
	}
	if (const FDoEMeshLook* CategoryLook = ByCategory.Find(Category); CategoryLook && CategoryLook->Mesh)
	{
		return *CategoryLook;
	}
	return Default;
}

namespace DoE::Presentation
{
	namespace
	{
		/**
		 * The definition with id Id, for drawing: what the GameMode found for the game on the server (FromGameMode),
		 * otherwise the one the Asset Manager has registered as PrimaryAssetType (loaded on demand). Null if neither knows it.
		 */
		template <typename TDefinition, typename FFromGameMode>
		const TDefinition* FindDefinition(const UObject* WorldContext, FName Id, const TCHAR* PrimaryAssetType, FFromGameMode FromGameMode)
		{
			if (Id.IsNone())
			{
				return nullptr;
			}
			const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
			if (const ADoEGameMode* GameMode = World ? World->GetAuthGameMode<ADoEGameMode>() : nullptr)
			{
				if (const TDefinition* Definition = FromGameMode(*GameMode))
				{
					return Definition;
				}
			}
			if (!UAssetManager::IsInitialized())
			{
				return nullptr;
			}
			const FPrimaryAssetId AssetId(PrimaryAssetType, Id);
			if (UObject* Loaded = UAssetManager::Get().GetPrimaryAssetObject(AssetId))
			{
				return Cast<TDefinition>(Loaded);
			}
			const FSoftObjectPath Path = UAssetManager::Get().GetPrimaryAssetPath(AssetId);
			return Path.IsValid() ? Cast<TDefinition>(Path.TryLoad()) : nullptr;
		}
	}

	const UDoETileDefinition* FindTileDefinition(const UObject* WorldContext, FName TileId)
	{
		return FindDefinition<UDoETileDefinition>(WorldContext, TileId, TEXT("TileDefinition"),
			[TileId](const ADoEGameMode& GameMode) { return GameMode.FindTileDefinition(TileId); });
	}

	const UDoEWareDefinition* FindWareDefinition(const UObject* WorldContext, FName WareType)
	{
		return FindDefinition<UDoEWareDefinition>(WorldContext, WareType, TEXT("WareDefinition"),
			[WareType](const ADoEGameMode& GameMode) { return GameMode.FindWareDefinition(WareType); });
	}

	const UDoETechnologyDefinition* FindTechnologyDefinition(const UObject* WorldContext, FName TechnologyId)
	{
		return FindDefinition<UDoETechnologyDefinition>(WorldContext, TechnologyId, TEXT("TechnologyDefinition"),
			[TechnologyId](const ADoEGameMode& GameMode) { return GameMode.FindTechnologyDefinition(TechnologyId); });
	}

	const UDoETechnologyDefinition* FindTechnologyDefinition(const UObject* WorldContext, const ADoEPlayerState* Player, FName TechnologyId)
	{
		if (const IDoEActionHost* Host = Player ? Player->GetActionHost() : nullptr)
		{
			if (const UDoETechnologyDefinition* Definition = Host->FindTechnologyDefinition(TechnologyId))
			{
				return Definition;
			}
		}
		return FindTechnologyDefinition(WorldContext, TechnologyId);
	}

	FText GetTechnologyDisplayName(const UObject* WorldContext, const ADoEPlayerState* Player, FName TechnologyId)
	{
		const UDoETechnologyDefinition* Definition = FindTechnologyDefinition(WorldContext, Player, TechnologyId);
		return Definition && !Definition->DisplayName.IsEmpty() ? Definition->DisplayName : FText::FromName(TechnologyId);
	}

	FText GetWareDisplayName(const UObject* WorldContext, FName WareType)
	{
		const UDoEWareDefinition* Definition = FindWareDefinition(WorldContext, WareType);
		return Definition && !Definition->DisplayName.IsEmpty() ? Definition->DisplayName : FText::FromName(WareType);
	}

	void ApplyMaterial(UMeshComponent& Component, const FDoEMeshLook& Look)
	{
		if (!Look.Material)
		{
			return;
		}
		UMaterialInterface* Material = Look.Material;
		if (Look.Tint.A > 0.f)
		{
			UMaterialInstanceDynamic* Tinted = UMaterialInstanceDynamic::Create(Look.Material, &Component);
			Tinted->SetVectorParameterValue(TEXT("Color"), Look.Tint);
			Material = Tinted;
		}
		for (int32 Slot = 0; Slot < FMath::Max(Component.GetNumMaterials(), 1); ++Slot)
		{
			Component.SetMaterial(Slot, Material);
		}
	}

	void SetScalarOnEveryMaterial(UMeshComponent& Component, FName Parameter, float Value)
	{
		for (int32 Slot = 0; Slot < Component.GetNumMaterials(); ++Slot)
		{
			if (UMaterialInstanceDynamic* Instance = Component.GetMaterial(Slot) ? Component.CreateAndSetMaterialInstanceDynamic(Slot) : nullptr)
			{
				Instance->SetScalarParameterValue(Parameter, Value);
			}
		}
	}

	UStaticMeshComponent* AddMeshComponent(AActor& Owner, const FDoEMeshLook& Look, const FTransform& Transform)
	{
		UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(&Owner);
		Mesh->SetupAttachment(Owner.GetRootComponent());
		Mesh->SetRelativeTransform(Transform);
		Mesh->SetStaticMesh(Look.Mesh);
		ApplyMaterial(*Mesh, Look);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->RegisterComponent();
		return Mesh;
	}

	UTextRenderComponent* AddLabelComponent(AActor& Owner, const FText& Text, const FVector& Location, float TextSize, FColor Color)
	{
		UTextRenderComponent* Label = NewObject<UTextRenderComponent>(&Owner);
		Label->SetupAttachment(Owner.GetRootComponent());
		// Lies flat, facing up, with its top towards +X: it reads upright for a camera south of the board (-X).
		// Checked in the editor (#11): other pitch-90 rotations mirror or flip the text.
		Label->SetRelativeLocationAndRotation(Location, FRotator(90.f, 0.f, 180.f));
		Label->SetHorizontalAlignment(EHTA_Center);
		Label->SetVerticalAlignment(EVRTA_TextCenter);
		Label->SetWorldSize(TextSize);
		Label->SetTextRenderColor(Color);
		Label->SetText(Text);
		Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Label->RegisterComponent();
		return Label;
	}

	void RemoveBoardComponent(USceneComponent* Component)
	{
		if (Component)
		{
			Component->DestroyComponent();
		}
	}

	UMaterialInterface* GetPlaceholderMaterial()
	{
		static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		return ShapeMaterial.Object;
	}

	FDoETileLooks MakePlaceholderTileLooks()
	{
		static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
		FDoETileLooks Looks;
		Looks.Default.Mesh = Cube.Object;
		Looks.Default.Material = GetPlaceholderMaterial();
		Looks.Default.Scale = FVector(0.8, 0.8, 0.5);
		Looks.Default.Tint = FLinearColor(0.9f, 0.75f, 0.2f);
		const TPair<EDoETileCategory, FLinearColor> CategoryColors[] = {
			{ EDoETileCategory::Settlement, FLinearColor(0.8f, 0.15f, 0.1f) },
			{ EDoETileCategory::Development, FLinearColor(0.9f, 0.75f, 0.2f) },
			{ EDoETileCategory::Building, FLinearColor(0.3f, 0.3f, 0.9f) },
			{ EDoETileCategory::Wonder, FLinearColor(0.7f, 0.2f, 0.8f) },
			{ EDoETileCategory::GreatPerson, FLinearColor(1.f, 1.f, 1.f) },
			{ EDoETileCategory::Ship, FLinearColor(0.15f, 0.6f, 0.75f) },
		};
		for (const TPair<EDoETileCategory, FLinearColor>& Category : CategoryColors)
		{
			FDoEMeshLook Look = Looks.Default;
			Look.Tint = Category.Value;
			Looks.ByCategory.Add(Category.Key, Look);
		}
		return Looks;
	}

	FVector HexToLocal(int32 Q, int32 R, float HexSize)
	{
		return FVector(HexSize * 1.5 * R, HexSize * FMath::Sqrt(3.0) * (Q + R / 2.0), 0.0);
	}

	DoE::Rules::FHex LocalToHex(const FVector& Location, float HexSize)
	{
		const double R = Location.X / (1.5 * HexSize);
		return DoE::Rules::FHex::Round(Location.Y / (FMath::Sqrt(3.0) * HexSize) - R / 2.0, R);
	}
}
