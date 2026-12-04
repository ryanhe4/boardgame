#include "Presentation/DoETerritoryBoard.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Data/DoETileDefinition.h"
#include "Engine/World.h"
#include "Game/DoEPlayerState.h"
#include "Presentation/DoELeaderView.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

using DoE::Presentation::RemoveBoardComponent;

ADoETerritoryBoard::ADoETerritoryBoard()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bReplicates = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	// Placeholders until art exists (#11). Blueprint children replace them. SM_HexTile is a hexagonal prism sized like
	// the engine basic shapes (corners 50 from the pivot on +-X, 100 tall), generated from SourceArt/Board (#78).
	static ConstructorHelpers::FObjectFinder<UStaticMesh> HexTile(TEXT("/Game/Board/SM_HexTile.SM_HexTile"));

	DefaultTerrainLook.Mesh = HexTile.Object;
	DefaultTerrainLook.Material = DoE::Presentation::GetPlaceholderMaterial();
	// Flattened, and widened to just under a hex of HexSize 100 (corners 100 from the center) so neighbors show a seam.
	DefaultTerrainLook.Scale = FVector(1.92, 1.92, 0.1);

	const TPair<EDoETerrain, FLinearColor> TerrainColors[] = {
		{ EDoETerrain::Plains, FLinearColor(0.35f, 0.6f, 0.2f) },
		{ EDoETerrain::Hills, FLinearColor(0.55f, 0.45f, 0.25f) },
		{ EDoETerrain::River, FLinearColor(0.2f, 0.45f, 0.8f) },
		{ EDoETerrain::Coast, FLinearColor(0.85f, 0.8f, 0.55f) },
		{ EDoETerrain::Mountain, FLinearColor(0.45f, 0.45f, 0.5f) },
		{ EDoETerrain::Forest, FLinearColor(0.1f, 0.32f, 0.12f) },
	};
	for (const TPair<EDoETerrain, FLinearColor>& Terrain : TerrainColors)
	{
		FDoEMeshLook Look = DefaultTerrainLook;
		Look.Tint = Terrain.Value;
		TerrainLooks.Add(Terrain.Key, Look);
	}

	TileLooks = DoE::Presentation::MakePlaceholderTileLooks();
	LeaderViewClass = ADoELeaderView::StaticClass();

	// A thin gold hex inset on the Terrain hex, so its rim shows around a tile Built on it.
	UpgradeMarkLook = DefaultTerrainLook;
	UpgradeMarkLook.Scale = FVector(1.6, 1.6, 0.02);
	UpgradeMarkLook.Tint = FLinearColor(1.f, 0.78f, 0.1f);

	// A pale cyan hex inset just above the Upgrade mark's height, so a buildable hex stands out over the Terrain.
	HighlightLook = DefaultTerrainLook;
	HighlightLook.Scale = FVector(1.7, 1.7, 0.03);
	HighlightLook.Tint = FLinearColor(0.3f, 0.95f, 1.f);

	// A bright orange hex inset a little above the highlight, so the chosen hex stands out among the buildable ones.
	ChosenHexLook = DefaultTerrainLook;
	ChosenHexLook.Scale = FVector(1.5, 1.5, 0.05);
	ChosenHexLook.Tint = FLinearColor(1.f, 0.45f, 0.05f);
}

void ADoETerritoryBoard::SetHighlightedHexes(const TArray<FIntPoint>& Hexes)
{
	HighlightedHexes = TSet<FIntPoint>(Hexes);
	if (!HighlightComponent && HighlightedHexes.IsEmpty())
	{
		return;
	}
	if (!HighlightComponent)
	{
		HighlightComponent = NewObject<UInstancedStaticMeshComponent>(this);
		HighlightComponent->SetupAttachment(RootComponent);
		HighlightComponent->SetStaticMesh(HighlightLook.Mesh);
		DoE::Presentation::ApplyMaterial(*HighlightComponent, HighlightLook);
		HighlightComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		HighlightComponent->RegisterComponent();
	}
	HighlightComponent->ClearInstances();
	// Basic-shape meshes are 100 units tall around their pivot: lift the highlight so it lies on top of the hex.
	const FVector Lift(0.0, 0.0, HexHeight + DoE::Presentation::HalfHeight(HighlightLook));
	for (const FIntPoint& Hex : HighlightedHexes)
	{
		HighlightComponent->AddInstance(FTransform(FQuat::Identity, DoE::Presentation::HexToLocal(Hex.X, Hex.Y, HexSize) + Lift, HighlightLook.Scale));
	}
}

void ADoETerritoryBoard::SetChosenHex(const TOptional<FIntPoint>& Hex)
{
	ChosenHex = Hex;
	if (!ChosenHexComponent && !ChosenHex.IsSet())
	{
		return;
	}
	if (!ChosenHexComponent)
	{
		ChosenHexComponent = DoE::Presentation::AddMeshComponent(*this, ChosenHexLook, FTransform(FQuat::Identity, FVector::ZeroVector, ChosenHexLook.Scale));
	}
	ChosenHexComponent->SetVisibility(ChosenHex.IsSet());
	if (ChosenHex.IsSet())
	{
		// Basic-shape meshes are 100 units tall around their pivot: lift the mark so it lies on top of the hex.
		const FVector Lift(0.0, 0.0, HexHeight + DoE::Presentation::HalfHeight(ChosenHexLook));
		ChosenHexComponent->SetRelativeLocation(DoE::Presentation::HexToLocal(ChosenHex->X, ChosenHex->Y, HexSize) + Lift);
	}
}

bool ADoETerritoryBoard::FindHexUnderRay(const FVector& Origin, const FVector& Direction, FIntPoint& OutHex) const
{
	const DoE::Rules::FTerritory* Territory = ShownPlayer ? ShownPlayer->GetTerritory() : nullptr;
	if (!Territory)
	{
		return false;
	}
	const FTransform& Transform = GetActorTransform();
	const FVector LocalOrigin = Transform.InverseTransformPosition(Origin);
	const FVector LocalDirection = Transform.InverseTransformVector(Direction);
	if (FMath::IsNearlyZero(LocalDirection.Z))
	{
		return false;
	}
	const double Distance = (HexHeight - LocalOrigin.Z) / LocalDirection.Z;
	if (Distance < 0.0)
	{
		return false;
	}
	const DoE::Rules::FHex Hex = DoE::Presentation::LocalToHex(LocalOrigin + LocalDirection * Distance, HexSize);
	if (!Territory->Contains(Hex))
	{
		return false;
	}
	OutHex = FIntPoint(Hex.Q, Hex.R);
	return true;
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
	if (LeaderView)
	{
		LeaderView->Destroy();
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

FVector ADoETerritoryBoard::GetStandingWorldLocation(int32 Q, int32 R) const
{
	return GetActorTransform().TransformPosition(GetStandingLocalLocation(DoE::Rules::FHex(Q, R)));
}

FVector ADoETerritoryBoard::GetStandingLocalLocation(const DoE::Rules::FHex& Hex) const
{
	const FDoETileVisual* Visual = TileVisuals.Find(FIntPoint(Hex.Q, Hex.R));
	return DoE::Presentation::HexToLocal(Hex.Q, Hex.R, HexSize) + FVector(0.0, 0.0, HexHeight + (Visual ? Visual->TopHeight : 0.0));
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

int32 ADoETerritoryBoard::GetNumHexesShownOf(EDoETerrain Terrain) const
{
	const TObjectPtr<UInstancedStaticMeshComponent>* Hexes = HexComponents.Find(Terrain);
	return Hexes ? (*Hexes)->GetInstanceCount() : 0;
}

FText ADoETerritoryBoard::GetChopNumberTextAt(int32 Q, int32 R) const
{
	const TObjectPtr<UTextRenderComponent>* Text = ChopNumberTexts.Find(FIntPoint(Q, R));
	return Text && *Text ? (*Text)->Text : FText::GetEmpty();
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

int32 ADoETerritoryBoard::GetNumUpgradeMarksShown() const
{
	return ShownUpgradeMarks.Num();
}

void ADoETerritoryBoard::Refresh()
{
	RefreshHexes();
	RefreshUpgradeMarks();
	RefreshTiles();
	RefreshChopNumbers();
	RefreshLeader();
}

void ADoETerritoryBoard::RefreshChopNumbers()
{
	for (const TPair<FIntPoint, TObjectPtr<UTextRenderComponent>>& Text : ChopNumberTexts)
	{
		RemoveBoardComponent(Text.Value);
	}
	ChopNumberTexts.Reset();
	if (!ShownPlayer)
	{
		return;
	}
	const FDoETerritoryState& State = ShownPlayer->GetTerritoryState();
	TSet<FIntPoint> Occupied;
	for (const FDoEPlacedTileState& Tile : State.Tiles)
	{
		Occupied.Add(FIntPoint(Tile.Q, Tile.R));
	}
	for (const FDoEChopNumberState& Chop : State.ChopNumbers)
	{
		const FIntPoint Hex(Chop.Q, Chop.R);
		if (Occupied.Contains(Hex))
		{
			continue;
		}
		// Just above the hex top, like a tile's Tile Value lies on the tile.
		const FVector Location = DoE::Presentation::HexToLocal(Chop.Q, Chop.R, HexSize) + FVector(0.0, 0.0, HexHeight + 1.0);
		ChopNumberTexts.Add(Hex, DoE::Presentation::AddLabelComponent(*this, FText::AsNumber(Chop.Number), Location, ChopNumberTextSize, ChopNumberColor));
	}
}

void ADoETerritoryBoard::RefreshLeader()
{
	if (!LeaderView && ShownPlayer)
	{
		FActorSpawnParameters Spawn;
		Spawn.Owner = this;
		LeaderView = GetWorld()->SpawnActor<ADoELeaderView>(LeaderViewClass ? LeaderViewClass.Get() : ADoELeaderView::StaticClass(),
			GetActorTransform(), Spawn);
		// Attached, so the Leader moves with the board when the board view lays the Territories out again.
		LeaderView->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
	}
	if (LeaderView)
	{
		LeaderView->ShowLeaderOf(ShownPlayer, this);
	}
}

void ADoETerritoryBoard::RefreshUpgradeMarks()
{
	ShownUpgradeMarks.Reset();
	if (UpgradeMarkComponent)
	{
		UpgradeMarkComponent->ClearInstances();
	}
	if (!ShownPlayer || ShownPlayer->GetTerritoryState().UpgradeMarks.IsEmpty())
	{
		return;
	}
	if (!UpgradeMarkComponent)
	{
		UpgradeMarkComponent = NewObject<UInstancedStaticMeshComponent>(this);
		UpgradeMarkComponent->SetupAttachment(RootComponent);
		UpgradeMarkComponent->SetStaticMesh(UpgradeMarkLook.Mesh);
		DoE::Presentation::ApplyMaterial(*UpgradeMarkComponent, UpgradeMarkLook);
		UpgradeMarkComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		UpgradeMarkComponent->RegisterComponent();
	}
	// Basic-shape meshes are 100 units tall around their pivot: lift the highlight so it lies on top of the hex.
	const FVector Lift(0.0, 0.0, HexHeight + DoE::Presentation::HalfHeight(UpgradeMarkLook));
	for (const FIntPoint& Mark : ShownPlayer->GetTerritoryState().UpgradeMarks)
	{
		UpgradeMarkComponent->AddInstance(FTransform(FQuat::Identity, DoE::Presentation::HexToLocal(Mark.X, Mark.Y, HexSize) + Lift, UpgradeMarkLook.Scale));
		ShownUpgradeMarks.Add(Mark);
	}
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
		Hexes->AddInstance(FTransform(FQuat::Identity, DoE::Presentation::HexToLocal(Hex.Q, Hex.R, HexSize), GetTerrainLook(Hex.Terrain).Scale));
	}
}

const FDoEMeshLook& ADoETerritoryBoard::GetTerrainLook(EDoETerrain Terrain) const
{
	const FDoEMeshLook* Look = TerrainLooks.Find(Terrain);
	return Look && Look->Mesh ? *Look : DefaultTerrainLook;
}

UInstancedStaticMeshComponent* ADoETerritoryBoard::FindOrAddHexComponent(EDoETerrain Terrain)
{
	if (TObjectPtr<UInstancedStaticMeshComponent>* Found = HexComponents.Find(Terrain))
	{
		return *Found;
	}
	const FDoEMeshLook& Look = GetTerrainLook(Terrain);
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
			RemoveBoardComponent(It.Value().Mesh);
			RemoveBoardComponent(It.Value().ValueText);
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
		const double HalfHeight = DoE::Presentation::HalfHeight(Look);
		const FVector Location = DoE::Presentation::HexToLocal(Tile.Q, Tile.R, HexSize) + FVector(0.0, 0.0, HexHeight + HalfHeight);

		FDoETileVisual& Visual = TileVisuals.Add(Pair.Key);
		Visual.TileId = Tile.TileId;
		Visual.TileValue = Tile.TileValue;
		Visual.FullScale = Look.Scale;
		Visual.TopHeight = 2.0 * HalfHeight;
		Visual.Mesh = DoE::Presentation::AddMeshComponent(*this, Look, FTransform(FQuat::Identity, Location, Look.Scale));
		if (!Tile.bCapital && Tile.TileValue > 0)
		{
			Visual.ValueText = DoE::Presentation::AddLabelComponent(*this, FText::AsNumber(Tile.TileValue),
				Location + FVector(0.0, 0.0, HalfHeight + 1.0), TileValueTextSize, TileValueColor);
		}
		if (TileAppearSeconds > 0.f)
		{
			Visual.Mesh->SetRelativeScale3D(FVector(KINDA_SMALL_NUMBER));
			// The Tile Value shows once the tile has grown to the height it is drawn at.
			if (Visual.ValueText)
			{
				Visual.ValueText->SetVisibility(false);
			}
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
		RemoveBoardComponent(Pair.Value.Mesh);
		RemoveBoardComponent(Pair.Value.ValueText);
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
		if (Visual.ValueText && Visual.AppearElapsed >= TileAppearSeconds)
		{
			Visual.ValueText->SetVisibility(true);
		}
		bAnyAppearing |= Visual.AppearElapsed < TileAppearSeconds;
	}
	if (!bAnyAppearing)
	{
		SetActorTickEnabled(false);
	}
}
