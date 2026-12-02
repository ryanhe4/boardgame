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
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Presentation/DoEBoardLooks.h"
#include "Presentation/DoETerritoryBoard.h"
#include "Rules/DoEHex.h"

ADoELeaderView::ADoELeaderView()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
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
	// Only the Leader already shown walks: a first show, another Player or a late join stands it on its hex at once.
	const bool bSameLeader = Player && Player == ShownPlayer && Board == ShownBoard;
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
	ShownBoard = Board;
	ApplyPlayerColor();
	SetActorHiddenInGame(Player == nullptr || Board == nullptr);
	if (!Player || !Board)
	{
		Waypoints.Reset();
		SetActorTickEnabled(false);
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
	const DoE::Rules::FHex NewLeaderHex(Territory.LeaderQ, Territory.LeaderR);
	const bool bLeaderMoved = NewLeaderHex != LeaderHex;
	LeaderHex = NewLeaderHex;
	// On a client the board can show a Player before their Territory arrives: until then the Leader hex is only the
	// default, so the first real one is stood on, not walked to.
	const bool bHadLeaderHex = bHasLeaderHex;
	bHasLeaderHex = !Territory.Terrain.IsEmpty();
	if (!bSameLeader)
	{
		// Another Player's Leader is not the one the Roll Gathering took.
		bHeldForRollGathering = false;
		if (bWeaponStowed)
		{
			bWeaponStowed = false;
			DiceStrikeMontage = nullptr;
			UpdateWeapon();
		}
	}
	if (bHeldForRollGathering)
	{
		// Away at the Roll Gathering: ReturnToLeaderHex stands it on the latest Leader hex.
		return;
	}
	if (!bSameLeader || !bHadLeaderHex)
	{
		StandOnLeaderHex();
	}
	else if (bLeaderMoved)
	{
		WalkToLeaderHex();
	}
}

void ADoELeaderView::StandOnLeaderHex()
{
	Waypoints.Reset();
	GetRootComponent()->SetRelativeLocationAndRotation(ShownBoard->GetStandingLocalLocation(LeaderHex), GetRestRotation());
	SetActorTickEnabled(false);
}

void ADoELeaderView::WalkToLeaderHex()
{
	// From where the Leader is now, even mid-walk, so a Leader that moves again turns straight to its latest hex.
	SegmentStart = GetRootComponent()->GetRelativeLocation();
	SegmentAlpha = 0.f;
	const DoE::Rules::FHex Here = DoE::Presentation::LocalToHex(SegmentStart, ShownBoard->HexSize);
	Waypoints = DoE::Rules::FHex::Line(Here, LeaderHex);
	if (Waypoints.IsEmpty())
	{
		// Back to the center of the hex it is on.
		Waypoints.Add(LeaderHex);
	}
	SetActorTickEnabled(true);
}

void ADoELeaderView::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	USceneComponent* Root = GetRootComponent();
	if (!ShownBoard || bHeldForRollGathering)
	{
		SetActorTickEnabled(false);
		return;
	}

	FRotator Facing = GetRestRotation();
	float TurnSpeed = RestTurnSpeed;
	if (!Waypoints.IsEmpty())
	{
		// Tiles stand at different heights: the Leader keeps its pace across the board and climbs as it goes.
		const FVector SegmentEnd = ShownBoard->GetStandingLocalLocation(Waypoints[0]);
		const double Length = FVector::Dist2D(SegmentStart, SegmentEnd);
		const double HexSpacing = FMath::Sqrt(3.0) * ShownBoard->HexSize;
		SegmentAlpha = Length > UE_KINDA_SMALL_NUMBER
			? FMath::Min(1.f, SegmentAlpha + static_cast<float>(DeltaSeconds * HexSpacing / (SecondsPerHex * Length)))
			: 1.f;
		Root->SetRelativeLocation(FMath::Lerp(SegmentStart, SegmentEnd, static_cast<double>(SegmentAlpha)));
		Facing = Length > UE_KINDA_SMALL_NUMBER ? FRotator(0.f, (SegmentEnd - SegmentStart).Rotation().Yaw, 0.f) : Root->GetRelativeRotation();
		TurnSpeed = WalkTurnSpeed;
		if (SegmentAlpha >= 1.f)
		{
			// Through the center of each hex on the way.
			Waypoints.RemoveAt(0);
			SegmentStart = SegmentEnd;
			SegmentAlpha = 0.f;
		}
	}

	const FRotator Rotation = FMath::RInterpTo(Root->GetRelativeRotation(), Facing, DeltaSeconds, TurnSpeed);
	if (Waypoints.IsEmpty() && Rotation.Equals(GetRestRotation(), 0.1f))
	{
		Root->SetRelativeRotation(GetRestRotation());
		SetActorTickEnabled(false);
		return;
	}
	Root->SetRelativeRotation(Rotation);
}

void ADoELeaderView::HoldForRollGathering()
{
	bHeldForRollGathering = true;
	Waypoints.Reset();
	SetActorTickEnabled(false);
}

void ADoELeaderView::TeleportToGathering(const FVector& WorldLocation, const FRotator& WorldRotation)
{
	PlayTeleportEffect(GetActorLocation());
	SetActorLocationAndRotation(WorldLocation, WorldRotation);
	// The Leader arrives at the gathering empty-handed, to strike with its fist; it is out of sight as it moves.
	bWeaponStowed = true;
	UpdateWeapon();
	PlayTeleportEffect(GetActorLocation());
}

void ADoELeaderView::PlayTeleportEffect(const FVector& WorldLocation)
{
	// A look without an effect (or a clone without its asset) just moves the Leader.
	UNiagaraSystem* Effect = AppliedDefinition ? AppliedDefinition->TeleportEffect.LoadSynchronous() : nullptr;
	if (!Effect)
	{
		return;
	}
	// Spawns nothing where nothing renders.
	UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Effect, WorldLocation, FRotator::ZeroRotator, FVector(1.f),
		/*bAutoDestroy*/ true, /*bAutoActivate*/ true, ENCPoolMethod::None, /*bPreCullCheck*/ false);
	OnTeleportEffectPlayed.Broadcast(WorldLocation);
}

void ADoELeaderView::SetDissolve(float Amount)
{
	Dissolve = FMath::Clamp(Amount, 0.f, 1.f);
	ApplyDissolve();
}

void ADoELeaderView::ApplyDissolve()
{
	if (!AppliedDefinition || AppliedDefinition->DissolveParameter.IsNone())
	{
		return;
	}
	// Each slot's material as ApplyPlayerColor finds it: the dynamic instance it tints is reused, not replaced.
	DoE::Presentation::SetScalarOnEveryMaterial(*Mesh, AppliedDefinition->DissolveParameter, Dissolve);
	// The Weapon's own override materials, which UpdateWeapon puts back for a new weapon.
	for (int32 Slot = 0; Slot < Weapon->GetNumMaterials(); ++Slot)
	{
		if (Weapon->GetMaterial(Slot) && !WeaponMaterialsBeforeDissolve.Contains(Slot))
		{
			WeaponMaterialsBeforeDissolve.Add(Slot, Weapon->OverrideMaterials.IsValidIndex(Slot) ? Weapon->OverrideMaterials[Slot] : nullptr);
		}
	}
	DoE::Presentation::SetScalarOnEveryMaterial(*Weapon, AppliedDefinition->DissolveParameter, Dissolve);
}

void ADoELeaderView::BeginDiceStrike(float StartSeconds)
{
	DiceStrikeMontage = AppliedDefinition ? AppliedDefinition->DiceRollMontage.LoadSynchronous() : nullptr;
	DiceStrikeStartSeconds = FMath::Max(StartSeconds, 0.f);
	// Without a mesh (a clone without the third-party assets, or a test) there is no animation to play it on.
	UAnimInstance* Anim = Mesh->GetAnimInstance();
	if (DiceStrikeMontage && Anim)
	{
		Anim->Montage_Play(DiceStrikeMontage, 1.f, EMontagePlayReturnType::MontageLength, DiceStrikeStartSeconds);
	}
}

float ADoELeaderView::GetDiceStrikeHitSeconds() const
{
	return AppliedDefinition && !AppliedDefinition->DiceRollMontage.IsNull() ? AppliedDefinition->DiceStrikeHitSeconds : 0.f;
}

void ADoELeaderView::ReturnToLeaderHex()
{
	const bool bWasAway = bHeldForRollGathering;
	bHeldForRollGathering = false;
	UAnimInstance* Anim = Mesh->GetAnimInstance();
	if (DiceStrikeMontage && Anim)
	{
		Anim->Montage_Stop(0.f, DiceStrikeMontage);
	}
	DiceStrikeMontage = nullptr;
	bWeaponStowed = false;
	UpdateWeapon();
	if (ShownBoard)
	{
		const FVector From = GetActorLocation();
		StandOnLeaderHex();
		if (bWasAway)
		{
			PlayTeleportEffect(From);
			PlayTeleportEffect(GetActorLocation());
		}
	}
}

FRotator ADoELeaderView::GetRestRotation() const
{
	// Faces the board's -X: the board view turns each Territory's +X to the Market (#94), so this faces the owner's Seat.
	return FRotator(0.f, 180.f, 0.f);
}

void ADoELeaderView::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GameState)
	{
		GameState->OnLeaderDefinitionChanged.RemoveDynamic(this, &ADoELeaderView::HandleLeaderDefinitionChanged);
		GameState->OnEraStarted.RemoveDynamic(this, &ADoELeaderView::HandleEraStarted);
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
	if (LinkedAnimLayerClass)
	{
		Mesh->UnlinkAnimClassLayers(LinkedAnimLayerClass);
	}
	Mesh->SetAnimInstanceClass(Definition ? Definition->AnimClass.LoadSynchronous() : nullptr);
	// The look's layer gives the main animation its sequences. Without a mesh there is no animation to link it into yet.
	LinkedAnimLayerClass = Definition ? Definition->AnimLayerClass.LoadSynchronous() : nullptr;
	if (LinkedAnimLayerClass)
	{
		Mesh->LinkAnimClassLayers(LinkedAnimLayerClass);
	}
	SetActorRelativeScale3D(FVector(Definition ? Definition->Scale : 1.f));
	ApplyPlayerColor();
	UpdateWeapon();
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
	if (WeaponMesh != Weapon->GetStaticMesh())
	{
		// The dissolve's dynamic instances were made from the old weapon's materials.
		for (const TPair<int32, TObjectPtr<UMaterialInterface>>& Before : WeaponMaterialsBeforeDissolve)
		{
			Weapon->SetMaterial(Before.Key, Before.Value);
		}
		WeaponMaterialsBeforeDissolve.Reset();
	}
	Weapon->SetStaticMesh(WeaponMesh);
	if (Dissolve > 0.f)
	{
		// A new weapon in hand mid-fade fades with the Leader.
		ApplyDissolve();
	}
	Weapon->SetVisibility(WeaponMesh != nullptr && !bWeaponStowed);
	// Without the socket on Mesh (a clone without the third-party assets) the weapon sits at the mesh's origin.
	Weapon->AttachToComponent(Mesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale,
		AppliedDefinition ? AppliedDefinition->WeaponSocket : NAME_None);
}
