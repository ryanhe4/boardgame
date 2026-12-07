#include "Presentation/DoEMarketBoard.h"

#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Data/DoETileDefinition.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Game/DoEGameState.h"
#include "Presentation/DoEHudWidget.h"
#include "Rules/DoEEconomy.h"
#include "Rules/DoEGameFlow.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr int32 NumSectors = DoE::Rules::FGameFlow::NumMarketSectors;

	/** The depth (along X) and width (along Y) of a plate drawn with Look: the placeholder cube is 100 units on a side. */
	double Depth(const FDoEMeshLook& Look) { return Look.Scale.X * 100.0; }
	double Width(const FDoEMeshLook& Look) { return Look.Scale.Y * 100.0; }

	/** The world box around a visual's plate, label and tiles. */
	FBox VisualBounds(const FDoEMarketSectorVisual& Visual)
	{
		FBox Bounds(ForceInit);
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
}

ADoEMarketBoard::ADoEMarketBoard()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	// Engine basic shapes as placeholders until art exists (#11). Blueprint children replace them.
	TileLooks = DoE::Presentation::MakePlaceholderTileLooks();
	SectorLook = TileLooks.Default;
	// Long enough for the number at the near end and up to five tiles beyond it, in lines of two: 400 deep, 250 wide.
	SectorLook.Scale = FVector(4.0, 2.5, 0.1);
	SectorLook.Tint = FLinearColor(0.25f, 0.2f, 0.15f);
	// A strip for eight tiles, four by two, with its name and price at the near end: 300 deep, 520 wide.
	BlackMarketLook = SectorLook;
	BlackMarketLook.Scale = FVector(3.0, 5.2, 0.1);
	BlackMarketLook.Tint = FLinearColor(0.3f, 0.08f, 0.12f);
	// A shallow strip per Storehouse Sector, for one line of Wares: 50 deep, 235 wide, six of them fill the corner
	// between Sector 2 and Sector 4.
	StorehouseLook = SectorLook;
	StorehouseLook.Scale = FVector(0.5, 2.35, 0.1);
	StorehouseLook.Tint = FLinearColor(0.15f, 0.2f, 0.25f);
}

void ADoEMarketBoard::ShowMarketOf(ADoEGameState* GameState)
{
	if (ShownGameState != GameState)
	{
		if (ShownGameState)
		{
			ShownGameState->OnMarketChanged.RemoveDynamic(this, &ADoEMarketBoard::Refresh);
			ShownGameState->OnBlackMarketChanged.RemoveDynamic(this, &ADoEMarketBoard::Refresh);
			ShownGameState->OnProgressChanged.RemoveDynamic(this, &ADoEMarketBoard::RefreshStorehouse);
		}
		ShownGameState = GameState;
		if (ShownGameState)
		{
			ShownGameState->OnMarketChanged.AddDynamic(this, &ADoEMarketBoard::Refresh);
			ShownGameState->OnBlackMarketChanged.AddDynamic(this, &ADoEMarketBoard::Refresh);
			// The Storehouse is part of the progress.
			ShownGameState->OnProgressChanged.AddDynamic(this, &ADoEMarketBoard::RefreshStorehouse);
		}
	}
	Refresh();
}

void ADoEMarketBoard::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ShownGameState)
	{
		ShownGameState->OnMarketChanged.RemoveDynamic(this, &ADoEMarketBoard::Refresh);
		ShownGameState->OnBlackMarketChanged.RemoveDynamic(this, &ADoEMarketBoard::Refresh);
		ShownGameState->OnProgressChanged.RemoveDynamic(this, &ADoEMarketBoard::RefreshStorehouse);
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
	return Sectors.IsValidIndex(Sector - 1) ? VisualBounds(Sectors[Sector - 1]) : FBox(ForceInit);
}

void ADoEMarketBoard::SetHighlightedSectors(const TArray<int32>& InSectors)
{
	HighlightedSectors.Reset();
	for (const int32 Sector : InSectors)
	{
		if (Sector >= 1 && Sector <= NumSectors)
		{
			HighlightedSectors.Add(Sector);
		}
	}
	RefreshHighlight();
}

TArray<int32> ADoEMarketBoard::GetHighlightedSectors() const
{
	TArray<int32> Result = HighlightedSectors.Array();
	Result.Sort();
	return Result;
}

void ADoEMarketBoard::RefreshHighlight()
{
	for (int32 Sector = 1; Sector <= Sectors.Num(); ++Sector)
	{
		UStaticMeshComponent* Base = Sectors[Sector - 1].Base;
		if (!Base || !SectorLook.Material || Base->GetNumMaterials() == 0)
		{
			continue;
		}
		if (UMaterialInstanceDynamic* Instance = Base->CreateAndSetMaterialInstanceDynamic(0))
		{
			Instance->SetVectorParameterValue(TEXT("Color"), IsSectorHighlighted(Sector) ? HighlightTint : SectorLook.Tint);
		}
	}
}

void ADoEMarketBoard::SetHighlightedTiles(int32 Sector, const TArray<FName>& TileIds)
{
	if (TileIds.IsEmpty())
	{
		HighlightedTiles.Remove(Sector);
	}
	else
	{
		HighlightedTiles.Add(Sector, TileIds);
	}
	RefreshTileLift();
}

bool ADoEMarketBoard::IsTileHighlighted(int32 Sector, int32 Index) const
{
	return Sectors.IsValidIndex(Sector - 1) && Sectors[Sector - 1].TileMeshes.IsValidIndex(Index)
		&& LiftedTileMeshes.Contains(Sectors[Sector - 1].TileMeshes[Index]);
}

void ADoEMarketBoard::RefreshTileLift()
{
	// Meshes the Market was redrawn without are gone, raised or not.
	LiftedTileMeshes.RemoveAll([](const TObjectPtr<UStaticMeshComponent>& Mesh) { return !IsValid(Mesh); });
	for (int32 Sector = 1; Sector <= Sectors.Num(); ++Sector)
	{
		const FDoEMarketSectorVisual& Visual = Sectors[Sector - 1];
		const TArray<FName>* Wanted = HighlightedTiles.Find(Sector);
		for (int32 Index = 0; Index < Visual.TileMeshes.Num(); ++Index)
		{
			UStaticMeshComponent* Mesh = Visual.TileMeshes[Index];
			const bool bWanted = Wanted && Visual.TileIds.IsValidIndex(Index) && Wanted->Contains(Visual.TileIds[Index]);
			const bool bLifted = LiftedTileMeshes.Contains(Mesh);
			if (!Mesh || bWanted == bLifted)
			{
				continue;
			}
			Mesh->AddRelativeLocation(FVector(0., 0., bWanted ? HighlightedTileLift : -HighlightedTileLift));
			if (bWanted)
			{
				LiftedTileMeshes.Add(Mesh);
			}
			else
			{
				LiftedTileMeshes.Remove(Mesh);
			}
		}
	}
}

void ADoEMarketBoard::SetChosenTile(int32 Sector, FName TileId)
{
	ChosenSector = Sector;
	ChosenTileId = TileId;
	RefreshChosenTile();
}

int32 ADoEMarketBoard::GetChosenTileIndex(int32 Sector) const
{
	return OutlinedTileMesh && Sectors.IsValidIndex(Sector - 1) ? Sectors[Sector - 1].TileMeshes.IndexOfByKey(OutlinedTileMesh) : INDEX_NONE;
}

void ADoEMarketBoard::RefreshChosenTile()
{
	UStaticMeshComponent* Wanted = nullptr;
	if (Sectors.IsValidIndex(ChosenSector - 1))
	{
		const FDoEMarketSectorVisual& Visual = Sectors[ChosenSector - 1];
		const int32 Index = Visual.TileIds.IndexOfByKey(ChosenTileId);
		Wanted = Visual.TileMeshes.IsValidIndex(Index) ? Visual.TileMeshes[Index].Get() : nullptr;
	}
	if (Wanted == OutlinedTileMesh)
	{
		return;
	}
	if (IsValid(OutlinedTileMesh))
	{
		OutlinedTileMesh->SetRenderCustomDepth(false);
	}
	OutlinedTileMesh = Wanted;
	if (OutlinedTileMesh)
	{
		OutlinedTileMesh->SetCustomDepthStencilValue(ChosenTileStencil);
		OutlinedTileMesh->SetRenderCustomDepth(true);
	}
}

bool ADoEMarketBoard::FindTileOfComponent(const UPrimitiveComponent* Component, int32& OutSector, FName& OutTileId) const
{
	if (!Component)
	{
		return false;
	}
	for (int32 Sector = 1; Sector <= Sectors.Num(); ++Sector)
	{
		const int32 Index = Sectors[Sector - 1].TileMeshes.IndexOfByKey(Component);
		const TArray<FName> Tiles = GetSectorTilesShown(Sector);
		if (Index != INDEX_NONE && Tiles.IsValidIndex(Index))
		{
			OutSector = Sector;
			OutTileId = Tiles[Index];
			return true;
		}
	}
	return false;
}

bool ADoEMarketBoard::FindBlackMarketTileOfComponent(const UPrimitiveComponent* Component, FName& OutTileId) const
{
	const int32 Index = Component ? BlackMarket.TileMeshes.IndexOfByKey(Component) : INDEX_NONE;
	if (Index == INDEX_NONE || !BlackMarket.TileIds.IsValidIndex(Index))
	{
		return false;
	}
	OutTileId = BlackMarket.TileIds[Index];
	return true;
}

bool ADoEMarketBoard::FindStorehouseSectorOfComponent(const UPrimitiveComponent* Component, int32& OutSector) const
{
	for (int32 Sector = 1; Component && Sector <= Storehouse.Num(); ++Sector)
	{
		if (Storehouse[Sector - 1].Base == Component)
		{
			OutSector = Sector;
			return true;
		}
	}
	return false;
}

FText ADoEMarketBoard::GetBlackMarketLabelText() const
{
	return BlackMarket.Label ? BlackMarket.Label->Text : FText::GetEmpty();
}

FVector ADoEMarketBoard::GetBlackMarketWorldLocation() const
{
	return GetActorLocation();
}

FVector ADoEMarketBoard::GetCenterSurfaceWorldLocation() const
{
	// The Black Market's plate is centered on the board's origin (RefreshBlackMarket).
	return GetActorTransform().TransformPosition(FVector(0.0, 0.0, DoE::Presentation::HalfHeight(BlackMarketLook)));
}

FVector ADoEMarketBoard::GetBlackMarketTileWorldLocation(int32 Index) const
{
	return BlackMarket.TileMeshes.IsValidIndex(Index) ? BlackMarket.TileMeshes[Index]->GetComponentLocation() : GetBlackMarketWorldLocation();
}

FBox ADoEMarketBoard::GetBlackMarketWorldBounds() const
{
	return VisualBounds(BlackMarket);
}

FVector ADoEMarketBoard::GetSectorLocalLocation(int32 Sector) const
{
	// The E layout around the Black Market at the center, read like a page by a camera south of it (-X): the far pair
	// (1, 2) and the near pair (5, 6) beyond the strip's long sides, one Sector (3 left, 4 right) beyond each short side.
	const double PairX = Depth(BlackMarketLook) / 2.0 + Depth(SectorLook) / 2.0 + SectorGap;
	const double SideY = Width(BlackMarketLook) / 2.0 + Width(SectorLook) / 2.0 + SectorGap;
	const double PairY = SectorPairSpacing / 2.0;
	switch (Sector)
	{
	case 1: return FVector(PairX, -PairY, 0.0);
	case 2: return FVector(PairX, PairY, 0.0);
	case 3: return FVector(0.0, -SideY, 0.0);
	case 4: return FVector(0.0, SideY, 0.0);
	case 5: return FVector(-PairX, -PairY, 0.0);
	case 6: return FVector(-PairX, PairY, 0.0);
	default: return FVector::ZeroVector;
	}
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

void ADoEMarketBoard::RefreshBlackMarket()
{
	if (!BlackMarket.Base)
	{
		BlackMarket.Base = DoE::Presentation::AddMeshComponent(*this, BlackMarketLook, FTransform(FQuat::Identity, FVector::ZeroVector, BlackMarketLook.Scale));
		// The name and price lie on the near (camera) end of the strip, just above its top.
		const FVector LabelLocation(-(Depth(BlackMarketLook) / 2.0 - BlackMarketLabelTextSize * 0.75), 0.0, DoE::Presentation::HalfHeight(BlackMarketLook) + 1.0);
		const FText Label = FText::Format(NSLOCTEXT("DoEMarketBoard", "BlackMarketLabel", "Black Market: {0} Gold"), FText::AsNumber(DoE::Rules::GoldPerPurchase));
		BlackMarket.Label = DoE::Presentation::AddLabelComponent(*this, Label, LabelLocation, BlackMarketLabelTextSize, LabelColor);
	}

	const TArray<FName> Wanted = ShownGameState ? ShownGameState->GetBlackMarket() : TArray<FName>();
	if (Wanted == BlackMarket.TileIds)
	{
		return;
	}
	for (UStaticMeshComponent* Mesh : BlackMarket.TileMeshes)
	{
		DoE::Presentation::RemoveBoardComponent(Mesh);
	}
	BlackMarket.TileMeshes.Reset();
	BlackMarket.TileIds = Wanted;

	// In lines across the strip (along Y), centered a little beyond its middle, clear of the label at the near end.
	const int32 PerLine = FMath::Max(BlackMarketTilesPerLine, 1);
	const int32 NumLines = FMath::DivideAndRoundUp(Wanted.Num(), PerLine);
	for (int32 Index = 0; Index < Wanted.Num(); ++Index)
	{
		const UDoETileDefinition* Definition = DoE::Presentation::FindTileDefinition(this, Wanted[Index]);
		const FDoEMeshLook Look = TileLooks.Resolve(Definition, Definition ? Definition->Category : EDoETileCategory::Development);
		const int32 Line = Index / PerLine;
		const int32 InLine = FMath::Min(PerLine, Wanted.Num() - Line * PerLine);
		const double Along = BlackMarketLabelTextSize * 0.5 + (Line - (NumLines - 1) / 2.0) * TileSpacing;
		const double Across = (Index % PerLine - (InLine - 1) / 2.0) * TileSpacing;
		const FVector Location(Along, Across, DoE::Presentation::HalfHeight(BlackMarketLook) + DoE::Presentation::HalfHeight(Look));
		BlackMarket.TileMeshes.Add(DoE::Presentation::AddMeshComponent(*this, Look, FTransform(FQuat::Identity, Location, Look.Scale)));
	}
}

TArray<FDoEWare> ADoEMarketBoard::GetStorehouseWaresShown(int32 Sector) const
{
	return Storehouse.IsValidIndex(Sector - 1) ? Storehouse[Sector - 1].Wares : TArray<FDoEWare>();
}

FText ADoEMarketBoard::GetStorehouseLabelText(int32 Sector) const
{
	return Storehouse.IsValidIndex(Sector - 1) && Storehouse[Sector - 1].Label ? Storehouse[Sector - 1].Label->Text : FText::GetEmpty();
}

FBox ADoEMarketBoard::GetStorehouseWorldBounds(int32 Sector) const
{
	FBox Bounds(ForceInit);
	if (Storehouse.IsValidIndex(Sector - 1))
	{
		const FDoEStorehouseSectorVisual& Visual = Storehouse[Sector - 1];
		if (Visual.Base)
		{
			Bounds += Visual.Base->Bounds.GetBox();
		}
		if (Visual.Label)
		{
			Bounds += Visual.Label->Bounds.GetBox();
		}
	}
	return Bounds;
}

FVector ADoEMarketBoard::GetStorehouseLocalLocation(int32 Sector) const
{
	// A column in the empty north-east corner of the E layout, between Sector 2 (west of it) and Sector 4 (south of it),
	// so the Market's footprint, which the Roll Gathering stands around, does not grow. Read from the south like the
	// Market: Sector 1 farthest (+X), against the far row's north edge.
	const double FarRowNorthX = Depth(BlackMarketLook) / 2.0 + Depth(SectorLook) + SectorGap;
	const double FarRowEastY = SectorPairSpacing / 2.0 + Width(SectorLook) / 2.0;
	const double MarketEastY = Width(BlackMarketLook) / 2.0 + Width(SectorLook) + SectorGap;
	const double ColumnY = (FarRowEastY + MarketEastY) / 2.0;
	const double Step = Depth(StorehouseLook) + StorehouseGap;
	const double FirstX = FarRowNorthX - StorehouseGap - Depth(StorehouseLook) / 2.0;
	return FVector(FirstX - (Sector - 1) * Step, ColumnY, 0.0);
}

FText ADoEMarketBoard::MakeStorehouseLabel(int32 Sector, const TArray<FDoEWare>& Wares, bool bPlacedHere) const
{
	TArray<FText> Shown;
	for (int32 Index = 0; Index < Wares.Num(); ++Index)
	{
		const FText Ware = UDoEHudWidget::FormatWare(this, Wares[Index].WareType, Wares[Index].Number);
		// This Era's Ware is the last one in the Sector it was placed in.
		const bool bNew = bPlacedHere && Index == Wares.Num() - 1;
		Shown.Add(bNew ? FText::Format(NSLOCTEXT("DoEMarketBoard", "StorehouseNewWare", "[{0}]"), Ware) : Ware);
	}
	return FText::Format(NSLOCTEXT("DoEMarketBoard", "StorehouseLabel", "{0}: {1}"), FText::AsNumber(Sector),
		FText::Join(FText::FromString(TEXT(", ")), Shown));
}

void ADoEMarketBoard::RefreshStorehouse()
{
	const int32 NumStorehouseSectors = DoE::Rules::FGameFlow::NumStorehouseSectors;
	if (Storehouse.Num() < NumStorehouseSectors)
	{
		Storehouse.SetNum(NumStorehouseSectors);
	}
	const int32 PlacedSector = ShownGameState ? ShownGameState->GetProgress().StorehousePlacedSector : 0;
	for (int32 Sector = 1; Sector <= NumStorehouseSectors; ++Sector)
	{
		FDoEStorehouseSectorVisual& Visual = Storehouse[Sector - 1];
		const FVector Center = GetStorehouseLocalLocation(Sector);
		if (!Visual.Base)
		{
			Visual.Base = DoE::Presentation::AddMeshComponent(*this, StorehouseLook, FTransform(FQuat::Identity, Center, StorehouseLook.Scale));
			// The plate is what a click on the Sector hits, to choose it for a Ship (FindStorehouseSectorOfComponent).
			Visual.Base->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Visual.Base->SetCollisionResponseToAllChannels(ECR_Ignore);
			Visual.Base->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
			Visual.Label = DoE::Presentation::AddLabelComponent(*this, MakeStorehouseLabel(Sector, {}, false),
				Center + FVector(0.0, 0.0, DoE::Presentation::HalfHeight(StorehouseLook) + 1.0), StorehouseLabelTextSize, LabelColor);
		}
		const TArray<FDoEWare> Wanted = ShownGameState ? ShownGameState->GetStorehouseSector(Sector) : TArray<FDoEWare>();
		const bool bWasPlacedHere = ShownStorehousePlacedSector == Sector;
		const bool bPlacedHere = PlacedSector == Sector;
		if (Wanted != Visual.Wares || bWasPlacedHere != bPlacedHere)
		{
			Visual.Wares = Wanted;
			Visual.Label->SetText(MakeStorehouseLabel(Sector, Wanted, bPlacedHere));
		}
		if (bWasPlacedHere != bPlacedHere && StorehouseLook.Material && Visual.Base->GetNumMaterials() > 0)
		{
			if (UMaterialInstanceDynamic* Instance = Visual.Base->CreateAndSetMaterialInstanceDynamic(0))
			{
				Instance->SetVectorParameterValue(TEXT("Color"), bPlacedHere ? StorehousePlacedTint : StorehouseLook.Tint);
			}
		}
	}
	ShownStorehousePlacedSector = PlacedSector;
}

void ADoEMarketBoard::Refresh()
{
	RefreshBlackMarket();
	RefreshStorehouse();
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
			UStaticMeshComponent* Mesh = DoE::Presentation::AddMeshComponent(*this, Look, FTransform(FQuat::Identity, Location, Look.Scale));
			// Clickable under the mouse cursor (#131): the controller's click trace uses the Visibility channel.
			Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
			Mesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
			Visual.TileMeshes.Add(Mesh);
		}
	}
	RefreshHighlight();
	RefreshTileLift();
	RefreshChosenTile();
}
