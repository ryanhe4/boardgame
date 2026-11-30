#include "Presentation/DoEMarketBoard.h"

#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Data/DoETileDefinition.h"
#include "Game/DoEGameState.h"
#include "Rules/DoEGameFlow.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr int32 NumSectors = DoE::Rules::FGameFlow::NumMarketSectors;
}

ADoEMarketBoard::ADoEMarketBoard()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	// Engine basic shapes as placeholders until art exists (#11). Blueprint children replace them.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	SectorLook.Mesh = Cube.Object;
	SectorLook.Material = ShapeMaterial.Object;
	// Long enough for the number at the near end and up to five tiles beyond it.
	SectorLook.Scale = FVector(6.5, 2.5, 0.1);
	SectorLook.Tint = FLinearColor(0.25f, 0.2f, 0.15f);

	TileLooks.Default.Mesh = Cube.Object;
	TileLooks.Default.Material = ShapeMaterial.Object;
	TileLooks.Default.Scale = FVector(0.8, 0.8, 0.5);
	TileLooks.Default.Tint = FLinearColor(0.9f, 0.75f, 0.2f);
}

void ADoEMarketBoard::ShowMarketOf(ADoEGameState* GameState)
{
	if (ShownGameState != GameState)
	{
		if (ShownGameState)
		{
			ShownGameState->OnMarketChanged.RemoveDynamic(this, &ADoEMarketBoard::Refresh);
		}
		ShownGameState = GameState;
		if (ShownGameState)
		{
			ShownGameState->OnMarketChanged.AddDynamic(this, &ADoEMarketBoard::Refresh);
		}
	}
	Refresh();
}

void ADoEMarketBoard::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ShownGameState)
	{
		ShownGameState->OnMarketChanged.RemoveDynamic(this, &ADoEMarketBoard::Refresh);
	}
	Super::EndPlay(EndPlayReason);
}

TArray<FName> ADoEMarketBoard::GetSectorTilesShown(int32 Sector) const
{
	return Sectors.IsValidIndex(Sector - 1) ? Sectors[Sector - 1].TileIds : TArray<FName>();
}

FText ADoEMarketBoard::GetSectorLabelText(int32 Sector) const
{
	return Sectors.IsValidIndex(Sector - 1) && Sectors[Sector - 1].Label ? Sectors[Sector - 1].Label->Text : FText::GetEmpty();
}

FVector ADoEMarketBoard::GetSectorWorldLocation(int32 Sector) const
{
	return GetActorTransform().TransformPosition(GetSectorLocalLocation(Sector));
}

FVector ADoEMarketBoard::GetSectorLocalLocation(int32 Sector) const
{
	// Centered on the board: Sector 1 on the left (-Y), Sector 6 on the right, for a camera south of it.
	return FVector(0.0, (Sector - (NumSectors + 1) / 2.0) * SectorSpacing, 0.0);
}

FDoEMarketSectorVisual& ADoEMarketBoard::FindOrAddSector(int32 Sector)
{
	if (Sectors.Num() < NumSectors)
	{
		Sectors.SetNum(NumSectors);
	}
	FDoEMarketSectorVisual& Visual = Sectors[Sector - 1];
	if (!Visual.Base)
	{
		const FVector Center = GetSectorLocalLocation(Sector);
		Visual.Base = DoE::Presentation::AddMeshComponent(*this, SectorLook, FTransform(FQuat::Identity, Center, SectorLook.Scale));
		// The number lies on the near (camera) end of the plate, just above its top (the cube is 100 units tall).
		const FVector LabelLocation = Center + FVector(-(SectorLook.Scale.X * 50.0 - LabelTextSize * 0.6), 0.0, SectorLook.Scale.Z * 50.0 + 1.0);
		Visual.Label = DoE::Presentation::AddLabelComponent(*this, FText::AsNumber(Sector), LabelLocation, LabelTextSize, LabelColor);
	}
	return Visual;
}

void ADoEMarketBoard::Refresh()
{
	for (int32 Sector = 1; Sector <= NumSectors; ++Sector)
	{
		FDoEMarketSectorVisual& Visual = FindOrAddSector(Sector);
		const TArray<FName> Wanted = ShownGameState ? ShownGameState->GetMarketSector(Sector) : TArray<FName>();
		if (Wanted == Visual.TileIds)
		{
			continue;
		}
		for (UStaticMeshComponent* Mesh : Visual.TileMeshes)
		{
			DoE::Presentation::DestroyComponent(Mesh);
		}
		Visual.TileMeshes.Reset();
		Visual.TileIds = Wanted;

		const FVector Center = GetSectorLocalLocation(Sector);
		for (int32 Index = 0; Index < Wanted.Num(); ++Index)
		{
			const UDoETileDefinition* Definition = DoE::Presentation::FindTileDefinition(this, Wanted[Index]);
			const FDoEMeshLook Look = TileLooks.Resolve(Definition, Definition ? Definition->Category : EDoETileCategory::Development);
			// Centered a little beyond the plate's middle, clear of the number at the near end.
			const double Offset = LabelTextSize * 0.6 + (Index - (Wanted.Num() - 1) / 2.0) * TileSpacing;
			const FVector Location = Center + FVector(Offset, 0.0, 5.0 + Look.Scale.Z * 50.0);
			Visual.TileMeshes.Add(DoE::Presentation::AddMeshComponent(*this, Look, FTransform(FQuat::Identity, Location, Look.Scale)));
		}
	}
}
