#include "Presentation/DoELeaderView.h"

#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/DoELeaderDefinition.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Game/DoEGameState.h"
#include "Game/DoEPlayerState.h"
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

	Weapon = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Weapon"));
	Weapon->SetupAttachment(Mesh);
	Weapon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Weapon->SetVisibility(false);
}

void ADoELeaderView::ShowLeaderOf(ADoEPlayerState* Player, ADoETerritoryBoard* Board)
{
	ShownPlayer = Player;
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
			GameState->OnEraStarted.AddDynamic(this, &ADoELeaderView::HandleEraStarted);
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
		GameState->OnEraStarted.RemoveDynamic(this, &ADoELeaderView::HandleEraStarted);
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
	UpdateWeapon();
}

void ADoELeaderView::HandleEraStarted(EDoEEra Era)
{
	UpdateWeapon();
}

void ADoELeaderView::UpdateWeapon()
{
	// Every Leader reads the one replicated Era, so all of them change weapons together when a new Era starts.
	UStaticMesh* WeaponMesh = AppliedDefinition && GameState
		? AppliedDefinition->GetWeaponMeshFor(GameState->GetProgress().Era).LoadSynchronous()
		: nullptr;
	Weapon->SetStaticMesh(WeaponMesh);
	Weapon->SetVisibility(WeaponMesh != nullptr);
	// Without the socket on Mesh (a clone without the third-party assets) the weapon sits at the mesh's origin.
	Weapon->AttachToComponent(Mesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale,
		AppliedDefinition ? AppliedDefinition->WeaponSocket : NAME_None);
}
