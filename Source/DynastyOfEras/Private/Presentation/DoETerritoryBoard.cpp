#include "Presentation/DoETerritoryBoard.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Data/DoETileDefinition.h"
#include "Game/DoEPlayerState.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ADoETerritoryBoard::ADoETerritoryBoard()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bReplicates = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	// Engine basic shapes as placeholders until art exists (#11). Blueprint children replace them.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	DefaultTerrainLook.Mesh = Cylinder.Object;
	DefaultTerrainLook.Material = ShapeMaterial.Object;
	// The 100-unit cylinder, flattened and widened to fill a hex of HexSize 100 (173 units across the flats).
	DefaultTerrainLook.Scale = FVector(1.7, 1.7, 0.1);

	const TPair<EDoETerrain, FLinearColor> TerrainColors[] = {
		{ EDoETerrain::Plains, FLinearColor(0.35f, 0.6f, 0.2f) },
		{ EDoETerrain::Hills, FLinearColor(0.55f, 0.45f, 0.25f) },
		{ EDoETerrain::River, FLinearColor(0.2f, 0.45f, 0.8f) },
		{ EDoETerrain::Coast, FLinearColor(0.85f, 0.8f, 0.55f) },
		{ EDoETerrain::Mountain, FLinearColor(0.45f, 0.45f, 0.5f) },
	};
	for (const TPair<EDoETerrain, FLinearColor>& Terrain : TerrainColors)
	{
		FDoEMeshLook Look = DefaultTerrainLook;
		Look.Tint = Terrain.Value;
		TerrainLooks.Add(Terrain.Key, Look);
	}

	TileLooks.Default.Mesh = Cube.Object;
	TileLooks.Default.Material = ShapeMaterial.Object;
	TileLooks.Default.Scale = FVector(0.8, 0.8, 0.5);
	const TPair<EDoETileCategory, FLinearColor> CategoryColors[] = {
		{ EDoETileCategory::Settlement, FLinearColor(0.8f, 0.15f, 0.1f) },
		{ EDoETileCategory::Development, FLinearColor(0.9f, 0.75f, 0.2f) },
		{ EDoETileCategory::Building, FLinearColor(0.3f, 0.3f, 0.9f) },
		{ EDoETileCategory::Wonder, FLinearColor(0.7f, 0.2f, 0.8f) },
		{ EDoETileCategory::GreatPerson, FLinearColor(1.f, 1.f, 1.f) },
	};
	for (const TPair<EDoETileCategory, FLinearColor>& Category : CategoryColors)
	{
		FDoEMeshLook Look = TileLooks.Default;
		Look.Tint = Category.Value;
		TileLooks.ByCategory.Add(Category.Key, Look);
	}
}

void ADoETerritoryBoard::ShowTerritoryOf(ADoEPlayerState* Player)
{
	if (ShownPlayer == Player)
	{
		Refresh();
		return;
	}
	if (ShownPlayer)
	{
		ShownPlayer->OnTerritoryChanged.RemoveDynamic(this, &ADoETerritoryBoard::HandleTerritoryChanged);
	}
	ClearTiles();
	ShownPlayer = Player;
	if (ShownPlayer)
	{
		ShownPlayer->OnTerritoryChanged.AddDynamic(this, &ADoETerritoryBoard::HandleTerritoryChanged);
	}
	Refresh();
}

void ADoETerritoryBoard::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ShownPlayer)
	{
		ShownPlayer->OnTerritoryChanged.RemoveDynamic(this, &ADoETerritoryBoard::HandleTerritoryChanged);
	}
	Super::EndPlay(EndPlayReason);
}

void ADoETerritoryBoard::HandleTerritoryChanged(ADoEPlayerState* Player)
{
	if (Player == ShownPlayer)
	{
		Refresh();
	}
}

FVector ADoETerritoryBoard::GetHexWorldLocation(int32 Q, int32 R) const
{
	return GetActorTransform().TransformPosition(DoE::Presentation::HexToLocal(Q, R, HexSize) + FVector(0.0, 0.0, HexHeight));
}

int32 ADoETerritoryBoard::GetNumHexesShown() const
{
	int32 Count = 0;
	for (const TPair<EDoETerrain, TObjectPtr<UInstancedStaticMeshComponent>>& Hexes : HexComponents)
	{
		Count += Hexes.Value->GetInstanceCount();
	}
	return Count;
}

bool ADoETerritoryBoard::IsTileShownAt(int32 Q, int32 R) const
{
	return TileVisuals.Contains(FIntPoint(Q, R));
}

FText ADoETerritoryBoard::GetTileValueTextAt(int32 Q, int32 R) const
{
	const FDoETileVisual* Visual = TileVisuals.Find(FIntPoint(Q, R));
	return Visual && Visual->ValueText ? Visual->ValueText->Text : FText::GetEmpty();
}

void ADoETerritoryBoard::Refresh()
{
	RefreshHexes();
	RefreshTiles();
}

void ADoETerritoryBoard::RefreshHexes()
{
	for (const TPair<EDoETerrain, TObjectPtr<UInstancedStaticMeshComponent>>& Hexes : HexComponents)
	{
		Hexes.Value->ClearInstances();
	}
	if (!ShownPlayer)
	{
		return;
	}
	for (const FDoEMapHex& Hex : ShownPlayer->GetTerritoryState().Terrain)
	{
		UInstancedStaticMeshComponent* Hexes = FindOrAddHexComponent(Hex.Terrain);
		const FDoEMeshLook* Look = TerrainLooks.Find(Hex.Terrain);
		const FVector Scale = Look ? Look->Scale : DefaultTerrainLook.Scale;
		Hexes->AddInstance(FTransform(FQuat::Identity, DoE::Presentation::HexToLocal(Hex.Q, Hex.R, HexSize), Scale));
	}
}

UInstancedStaticMeshComponent* ADoETerritoryBoard::FindOrAddHexComponent(EDoETerrain Terrain)
{
	if (TObjectPtr<UInstancedStaticMeshComponent>* Found = HexComponents.Find(Terrain))
	{
		return *Found;
	}
	const FDoEMeshLook* TerrainLook = TerrainLooks.Find(Terrain);
	const FDoEMeshLook& Look = TerrainLook && TerrainLook->Mesh ? *TerrainLook : DefaultTerrainLook;
	UInstancedStaticMeshComponent* Hexes = NewObject<UInstancedStaticMeshComponent>(this);
	Hexes->SetupAttachment(RootComponent);
	Hexes->SetStaticMesh(Look.Mesh);
	DoE::Presentation::ApplyMaterial(*Hexes, Look);
	Hexes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Hexes->RegisterComponent();
	HexComponents.Add(Terrain, Hexes);
	return Hexes;
}

void ADoETerritoryBoard::RefreshTiles()
{
	TMap<FIntPoint, const FDoEPlacedTileState*> Wanted;
	if (ShownPlayer)
	{
		for (const FDoEPlacedTileState& Tile : ShownPlayer->GetTerritoryState().Tiles)
		{
			Wanted.Add(FIntPoint(Tile.Q, Tile.R), &Tile);
		}
	}

	// Drop tiles that left or changed; tiles only ever get added in play, so this is for a reconnect or a new Player.
	for (auto It = TileVisuals.CreateIterator(); It; ++It)
	{
		const FDoEPlacedTileState* const* Tile = Wanted.Find(It.Key());
		if (!Tile || (*Tile)->TileId != It.Value().TileId || (*Tile)->TileValue != It.Value().TileValue)
		{
			DoE::Presentation::DestroyComponent(It.Value().Mesh);
			DoE::Presentation::DestroyComponent(It.Value().ValueText);
			It.RemoveCurrent();
		}
	}

	bool bAnyAppearing = false;
	for (const TPair<FIntPoint, const FDoEPlacedTileState*>& Pair : Wanted)
	{
		if (TileVisuals.Contains(Pair.Key))
		{
			continue;
		}
		const FDoEPlacedTileState& Tile = *Pair.Value;
		const FDoEMeshLook Look = TileLooks.Resolve(DoE::Presentation::FindTileDefinition(this, Tile.TileId), Tile.Category);
		// Basic-shape meshes are 100 units tall around their pivot: lift the tile so it stands on the hex.
		const double HalfHeight = Look.Scale.Z * 50.0;
		const FVector Location = DoE::Presentation::HexToLocal(Tile.Q, Tile.R, HexSize) + FVector(0.0, 0.0, HexHeight + HalfHeight);

		FDoETileVisual& Visual = TileVisuals.Add(Pair.Key);
		Visual.TileId = Tile.TileId;
		Visual.TileValue = Tile.TileValue;
		Visual.FullScale = Look.Scale;
		Visual.Mesh = DoE::Presentation::AddMeshComponent(*this, Look, FTransform(FQuat::Identity, Location, Look.Scale));
		if (!Tile.bCapital && Tile.TileValue > 0)
		{
			Visual.ValueText = DoE::Presentation::AddLabelComponent(*this, FText::AsNumber(Tile.TileValue),
				Location + FVector(0.0, 0.0, HalfHeight + 1.0), TileValueTextSize, TileValueColor);
		}
		if (TileAppearSeconds > 0.f)
		{
			Visual.Mesh->SetRelativeScale3D(FVector(KINDA_SMALL_NUMBER));
			bAnyAppearing = true;
		}
		else
		{
			Visual.AppearElapsed = TileAppearSeconds;
		}
	}
	if (bAnyAppearing)
	{
		SetActorTickEnabled(true);
	}
}

void ADoETerritoryBoard::ClearTiles()
{
	for (TPair<FIntPoint, FDoETileVisual>& Pair : TileVisuals)
	{
		DoE::Presentation::DestroyComponent(Pair.Value.Mesh);
		DoE::Presentation::DestroyComponent(Pair.Value.ValueText);
	}
	TileVisuals.Reset();
}

void ADoETerritoryBoard::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	bool bAnyAppearing = false;
	for (TPair<FIntPoint, FDoETileVisual>& Pair : TileVisuals)
	{
		FDoETileVisual& Visual = Pair.Value;
		if (Visual.AppearElapsed >= TileAppearSeconds)
		{
			continue;
		}
		Visual.AppearElapsed = FMath::Min(Visual.AppearElapsed + DeltaSeconds, TileAppearSeconds);
		const float Alpha = FMath::InterpEaseOut(0.f, 1.f, Visual.AppearElapsed / TileAppearSeconds, 2.f);
		Visual.Mesh->SetRelativeScale3D(Visual.FullScale * FMath::Max(Alpha, KINDA_SMALL_NUMBER));
		bAnyAppearing |= Visual.AppearElapsed < TileAppearSeconds;
	}
	if (!bAnyAppearing)
	{
		SetActorTickEnabled(false);
	}
}
