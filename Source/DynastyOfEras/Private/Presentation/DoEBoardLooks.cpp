#include "Presentation/DoEBoardLooks.h"

#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Data/DoETileDefinition.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/AssetManager.h"
#include "Engine/World.h"
#include "Game/DoEGameMode.h"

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
	const UDoETileDefinition* FindTileDefinition(const UObject* WorldContext, FName TileId)
	{
		if (TileId.IsNone())
		{
			return nullptr;
		}
		const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
		if (const ADoEGameMode* GameMode = World ? World->GetAuthGameMode<ADoEGameMode>() : nullptr)
		{
			if (const UDoETileDefinition* Definition = GameMode->FindTileDefinition(TileId))
			{
				return Definition;
			}
		}
		if (!UAssetManager::IsInitialized())
		{
			return nullptr;
		}
		const FPrimaryAssetId AssetId(TEXT("TileDefinition"), TileId);
		if (UObject* Loaded = UAssetManager::Get().GetPrimaryAssetObject(AssetId))
		{
			return Cast<UDoETileDefinition>(Loaded);
		}
		const FSoftObjectPath Path = UAssetManager::Get().GetPrimaryAssetPath(AssetId);
		return Path.IsValid() ? Cast<UDoETileDefinition>(Path.TryLoad()) : nullptr;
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

	void DestroyComponent(USceneComponent* Component)
	{
		if (Component)
		{
			Component->DestroyComponent();
		}
	}

	FVector HexToLocal(int32 Q, int32 R, float HexSize)
	{
		return FVector(HexSize * 1.5 * R, HexSize * FMath::Sqrt(3.0) * (Q + R / 2.0), 0.0);
	}
}
