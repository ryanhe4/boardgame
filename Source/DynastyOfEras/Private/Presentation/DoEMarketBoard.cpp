#include "Presentation/DoEMarketBoard.h"

#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Data/DoETileDefinition.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Game/DoEGameState.h"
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
}

void ADoEMarketBoard::ShowMarketOf(ADoEGameState* GameState)
{
	if (ShownGameState != GameState)
	{
		if (ShownGameState)
		{
			ShownGameState->OnMarketChanged.RemoveDynamic(this, &ADoEMarketBoard::Refresh);
			ShownGameState->OnBlackMarketChanged.RemoveDynamic(this, &ADoEMarketBoard::Refresh);
		}
		ShownGameState = GameState;
		if (ShownGameState)
		{
			ShownGameState->OnMarketChanged.AddDynamic(this, &ADoEMarketBoard::Refresh);
			ShownGameState->OnBlackMarketChanged.AddDynamic(this, &ADoEMarketBoard::Refresh);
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
	OutlinedTileMesh = nullptr;
	if (Sectors.IsValidIndex(ChosenSector - 1))
	{
		const FDoEMarketSectorVisual& Visual = Sectors[ChosenSector - 1];
		const int32 Index = Visual.TileIds.IndexOfByKey(ChosenTileId);
		OutlinedTileMesh = Visual.TileMeshes.IsValidIndex(Index) ? Visual.TileMeshes[Index].Get() : nullptr;
	}
	UStaticMesh* TileMesh = OutlinedTileMesh ? OutlinedTileMesh->GetStaticMesh().Get() : nullptr;
	if (!TileMesh)
	{
		if (ChosenTileOutline)
		{
			ChosenTileOutline->SetVisibility(false);
		}
		return;
	}
	FDoEMeshLook Look;
	Look.Mesh = TileMesh;
	Look.Material = TileLooks.Default.Material;
	Look.Tint = FLinearColor(ChosenOutlineColor.R, ChosenOutlineColor.G, ChosenOutlineColor.B, 1.f);
	if (!ChosenTileOutline)
	{
		ChosenTileOutline = DoE::Presentation::AddMeshComponent(*this, Look, FTransform::Identity);
	}
	else if (ChosenTileOutline->GetStaticMesh() != TileMesh)
	{
		ChosenTileOutline->SetStaticMesh(TileMesh);
		DoE::Presentation::ApplyMaterial(*ChosenTileOutline, Look);
	}
	// The tile's half size in the board's frame; the rim is that much plus the thickness on every side, and its top sits
	// a hair below the tile's so the tile's own top is drawn over it.
	const FVector TileScale = OutlinedTileMesh->GetRelativeScale3D();
	const FVector Half = TileMesh->GetBounds().BoxExtent * TileScale.GetAbs();
	const double TopGap = 0.5;
	const FVector OutlineHalf(Half.X + ChosenOutlineThickness, Half.Y + ChosenOutlineThickness, FMath::Max(Half.Z - TopGap / 2.0, 0.0));
	const FVector OutlineScale(
		Half.X > 0.0 ? TileScale.X * OutlineHalf.X / Half.X : TileScale.X,
		Half.Y > 0.0 ? TileScale.Y * OutlineHalf.Y / Half.Y : TileScale.Y,
		Half.Z > 0.0 ? TileScale.Z * OutlineHalf.Z / Half.Z : TileScale.Z);
	const FVector Location = OutlinedTileMesh->GetRelativeLocation() - FVector(0.0, 0.0, TopGap / 2.0);
	ChosenTileOutline->SetRelativeTransform(FTransform(OutlinedTileMesh->GetRelativeRotation(), Location, OutlineScale));
	ChosenTileOutline->SetVisibility(true);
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

FText ADoEMarketBoard::GetBlackMarketLabelText() const
{
	return BlackMarket.Label ? BlackMarket.Label->Text : FText::GetEmpty();
}

FVector ADoEMarketBoard::GetBlackMarketWorldLocation() const
{
	return GetActorLocation();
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

void ADoEMarketBoard::Refresh()
{
	RefreshBlackMarket();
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
	RefreshChosenTile();
}
