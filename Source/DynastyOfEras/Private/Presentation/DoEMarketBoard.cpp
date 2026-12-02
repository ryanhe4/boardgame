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
	TileLooks = DoE::Presentation::MakePlaceholderTileLooks();
	SectorLook = TileLooks.Default;
	// Long enough for the number at the near end and up to five tiles beyond it, in lines of two.
	SectorLook.Scale = FVector(4.4, 2.5, 0.1);
	SectorLook.Tint = FLinearColor(0.25f, 0.2f, 0.15f);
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

FBox ADoEMarketBoard::GetSectorWorldBounds(int32 Sector) const
{
	FBox Bounds(ForceInit);
	if (!Sectors.IsValidIndex(Sector - 1))
	{
		return Bounds;
	}
	const FDoEMarketSectorVisual& Visual = Sectors[Sector - 1];
	if (Visual.Base)
	{
		Bounds += Visual.Base->Bounds.GetBox();
	}
	if (Visual.Label)
	{
		Bounds += Visual.Label->Bounds.GetBox();
	}
	for (const UStaticMeshComponent* Tile : Visual.TileMeshes)
	{
		Bounds += Tile->Bounds.GetBox();
	}
	return Bounds;
}

FVector ADoEMarketBoard::GetSectorLocalLocation(int32 Sector) const
{
	// Centered on the board, read like a page by a camera south of it: the first row furthest (+X), left (-Y) to right.
	const int32 PerRow = FMath::Max(SectorsPerRow, 1);
	const int32 NumRows = FMath::DivideAndRoundUp(NumSectors, PerRow);
	const int32 Row = (Sector - 1) / PerRow;
	const int32 Column = (Sector - 1) % PerRow;
	return FVector(((NumRows - 1) / 2.0 - Row) * RowSpacing, (Column - (PerRow - 1) / 2.0) * SectorSpacing, 0.0);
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
		const FVector LabelLocation = Center + FVector(-(SectorLook.Scale.X * 50.0 - LabelTextSize * 0.6), 0.0, DoE::Presentation::HalfHeight(SectorLook) + 1.0);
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
			DoE::Presentation::RemoveBoardComponent(Mesh);
		}
		Visual.TileMeshes.Reset();
		Visual.TileIds = Wanted;

		const FVector Center = GetSectorLocalLocation(Sector);
		const int32 PerLine = FMath::Max(TilesPerLine, 1);
		const int32 NumLines = FMath::DivideAndRoundUp(Wanted.Num(), PerLine);
		for (int32 Index = 0; Index < Wanted.Num(); ++Index)
		{
			const UDoETileDefinition* Definition = DoE::Presentation::FindTileDefinition(this, Wanted[Index]);
			const FDoEMeshLook Look = TileLooks.Resolve(Definition, Definition ? Definition->Category : EDoETileCategory::Development);
			// In lines across the plate, centered a little beyond its middle, clear of the number at the near end.
			const int32 Line = Index / PerLine;
			const int32 InLine = FMath::Min(PerLine, Wanted.Num() - Line * PerLine);
			const double Along = LabelTextSize * 0.6 + (Line - (NumLines - 1) / 2.0) * TileSpacing;
			const double Across = (Index % PerLine - (InLine - 1) / 2.0) * TileSpacing;
			const FVector Location = Center + FVector(Along, Across, DoE::Presentation::HalfHeight(SectorLook) + DoE::Presentation::HalfHeight(Look));
			Visual.TileMeshes.Add(DoE::Presentation::AddMeshComponent(*this, Look, FTransform(FQuat::Identity, Location, Look.Scale)));
		}
	}
}
