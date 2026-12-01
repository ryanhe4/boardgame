#include "Presentation/DoELeaderView.h"

#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Data/DoELeaderDefinition.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Game/DoEGameState.h"
#include "Game/DoEPlayerState.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Presentation/DoETerritoryBoard.h"

ADoELeaderView::ADoELeaderView()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	// Character meshes face +Y; turned so the Leader faces the actor's forward (+X). Blueprint children can change it.
	Mesh->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ADoELeaderView::ShowLeaderOf(ADoEPlayerState* Player, ADoETerritoryBoard* Board)
{
	if (Player != ShownPlayer)
	{
		// On a client the Seat and Player Color can arrive after the Player's Territory.
		if (ShownPlayer)
		{
			ShownPlayer->OnSeatChanged.RemoveDynamic(this, &ADoELeaderView::HandleSeatChanged);
		}
		if (Player)
		{
			Player->OnSeatChanged.AddDynamic(this, &ADoELeaderView::HandleSeatChanged);
		}
	}
	ShownPlayer = Player;
	ApplyPlayerColor();
	SetActorHiddenInGame(Player == nullptr || Board == nullptr);
	if (!Player || !Board)
	{
		return;
	}

	if (!GameState)
	{
		// On a client the Leader look can arrive after the play order that made this board.
		GameState = GetWorld()->GetGameState<ADoEGameState>();
		if (GameState)
		{
			GameState->OnLeaderDefinitionChanged.AddDynamic(this, &ADoELeaderView::HandleLeaderDefinitionChanged);
		}
	}
	HandleLeaderDefinitionChanged();

	const FDoETerritoryState& Territory = Player->GetTerritoryState();
	LeaderHex = FIntPoint(Territory.LeaderQ, Territory.LeaderR);
	// Faces the board's camera side (-X) until Seats give each Territory its owner's side (#94, #97).
	SetActorLocationAndRotation(Board->GetStandingWorldLocation(LeaderHex.X, LeaderHex.Y),
		Board->GetActorRotation() + FRotator(0.f, 180.f, 0.f));
}

void ADoELeaderView::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GameState)
	{
		GameState->OnLeaderDefinitionChanged.RemoveDynamic(this, &ADoELeaderView::HandleLeaderDefinitionChanged);
	}
	if (ShownPlayer)
	{
		ShownPlayer->OnSeatChanged.RemoveDynamic(this, &ADoELeaderView::HandleSeatChanged);
	}
	Super::EndPlay(EndPlayReason);
}

void ADoELeaderView::HandleLeaderDefinitionChanged()
{
	UDoELeaderDefinition* Definition = GameState ? GameState->GetLeaderDefinition() : nullptr;
	if (Definition == AppliedDefinition)
	{
		return;
	}
	AppliedDefinition = Definition;
	// A look whose assets are missing (a clone without the third-party folder) leaves the Leader with no mesh.
	Mesh->SetSkeletalMeshAsset(Definition ? Definition->Mesh.LoadSynchronous() : nullptr);
	Mesh->SetAnimInstanceClass(Definition ? Definition->AnimClass.LoadSynchronous() : nullptr);
	SetActorRelativeScale3D(FVector(Definition ? Definition->Scale : 1.f));
	ApplyPlayerColor();
}

void ADoELeaderView::HandleSeatChanged(ADoEPlayerState* Player)
{
	ApplyPlayerColor();
}

void ADoELeaderView::ApplyPlayerColor()
{
	PlayerColor = ShownPlayer ? ShownPlayer->GetPlayerColor() : FLinearColor::White;
	if (!AppliedDefinition || AppliedDefinition->TintParameter.IsNone())
	{
		return;
	}
	// Tints each slot's material: a Blueprint child's override material if it sets one (the committed tint material,
	// since the third-party mesh is not committed), otherwise the mesh's own. With no mesh there is nothing to tint;
	// the Leader still records its Player Color.
	for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
	{
		if (UMaterialInstanceDynamic* Tint = Mesh->CreateAndSetMaterialInstanceDynamic(Slot))
		{
			Tint->SetVectorParameterValue(AppliedDefinition->TintParameter, PlayerColor);
		}
	}
}
