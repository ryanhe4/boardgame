#include "Presentation/DoEBoardView.h"

#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "Game/DoEGameState.h"
#include "Game/DoEPlayerState.h"
#include "AbilitySystemComponent.h"
#include "GAS/DoEAttributeSet.h"
#include "Game/DoEPlayerController.h"
#include "GameFramework/PlayerController.h"
#include "Presentation/DoEActionComposer.h"
#include "Presentation/DoELeaderView.h"
#include "Presentation/DoEMarketBoard.h"
#include "Presentation/DoERollGatheringDie.h"
#include "Presentation/DoETerritoryBoard.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ADoEBoardView::ADoEBoardView()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	ApplyCameraFieldOfView();

	TerritoryBoardClass = ADoETerritoryBoard::StaticClass();
	MarketBoardClass = ADoEMarketBoard::StaticClass();
	RollGathering.DieClass = ADoERollGatheringDie::StaticClass();

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Outline(TEXT("/Game/Board/M_PP_ChosenOutline.M_PP_ChosenOutline"));
	ChosenOutlineMaterial = Outline.Object;
}

void ADoEBoardView::BeginPlay()
{
	Super::BeginPlay();
	ApplyCameraFieldOfView();
	PutUpChosenOutline();
	TryBindGameState();
	TryBindComposer();
	MoveTowardsFocus(-1.f);
}

void ADoEBoardView::PutUpChosenOutline()
{
	if (!ChosenOutlineMaterial || ChosenOutlineInstance)
	{
		return;
	}
	ChosenOutlineInstance = UMaterialInstanceDynamic::Create(ChosenOutlineMaterial, this);
	ChosenOutlineInstance->SetScalarParameterValue(TEXT("Thickness"), ChosenOutlineThickness);
	ChosenOutlineInstance->SetVectorParameterValue(TEXT("OutlineColor"), ChosenOutlineColor);
	Camera->PostProcessSettings.AddBlendable(ChosenOutlineInstance, 1.f);
}

void ADoEBoardView::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GameState)
	{
		GameState->OnPlayOrderChanged.RemoveDynamic(this, &ADoEBoardView::HandlePlayOrderChanged);
		GameState->OnRoundRolled.RemoveDynamic(this, &ADoEBoardView::StartRollGathering);
	}
	if (Composer)
	{
		Composer->OnChanged.RemoveDynamic(this, &ADoEBoardView::HandleComposerChanged);
	}
	DestroyDice();
	for (ADoETerritoryBoard* Board : TerritoryBoards)
	{
		if (Board)
		{
			Board->Destroy();
		}
	}
	if (MarketBoard)
	{
		MarketBoard->Destroy();
	}
	Super::EndPlay(EndPlayReason);
}

bool ADoEBoardView::TryBindGameState()
{
	if (GameState)
	{
		return true;
	}
	GameState = GetWorld()->GetGameState<ADoEGameState>();
	if (!GameState)
	{
		return false;
	}
	GameState->OnPlayOrderChanged.AddDynamic(this, &ADoEBoardView::HandlePlayOrderChanged);
	// Bound only from now on, so a board view made in the middle of a game plays no Roll Gathering for the Round already
	// rolled. A client's GameState never rolls the Round it found on joining either (ADoEGameState::OnRoundRolled).
	GameState->OnRoundRolled.AddDynamic(this, &ADoEBoardView::StartRollGathering);

	FActorSpawnParameters Spawn;
	Spawn.Owner = this;
	MarketBoard = GetWorld()->SpawnActor<ADoEMarketBoard>(MarketBoardClass ? MarketBoardClass.Get() : ADoEMarketBoard::StaticClass(), Spawn);
	MarketBoard->SetActorLocation(GetBoardCenter());
	MarketBoard->ShowMarketOf(GameState);
	RebuildTerritories();
	return true;
}

void ADoEBoardView::HandlePlayOrderChanged()
{
	RebuildTerritories();
}

void ADoEBoardView::RebuildTerritories()
{
	TArray<ADoEPlayerState*> Players;
	for (ADoEPlayerState* Player : GameState->GetPlayOrder())
	{
		// On a client a Player can arrive after the play order that names it; the play order then replicates again.
		if (Player)
		{
			Players.Add(Player);
		}
	}
	Players.StableSort([this](const ADoEPlayerState& A, const ADoEPlayerState& B) { return GetSeatOrPlaceOf(&A) < GetSeatOrPlaceOf(&B); });

	TArray<TObjectPtr<ADoETerritoryBoard>> Kept;
	for (ADoEPlayerState* Player : Players)
	{
		ADoETerritoryBoard* Board = GetTerritoryBoardOf(Player);
		if (!Board)
		{
			FActorSpawnParameters Spawn;
			Spawn.Owner = this;
			Board = GetWorld()->SpawnActor<ADoETerritoryBoard>(TerritoryBoardClass ? TerritoryBoardClass.Get() : ADoETerritoryBoard::StaticClass(), Spawn);
			// Stood in place before it shows the Territory, so its Leader is placed on the turned board from the start.
			StandInSeat(*Board, Player);
			Board->ShowTerritoryOf(Player);
		}
		Kept.Add(Board);
	}
	for (ADoETerritoryBoard* Board : TerritoryBoards)
	{
		if (Board && !Kept.Contains(Board))
		{
			Board->Destroy();
		}
	}
	TerritoryBoards = MoveTemp(Kept);
	LayOutTerritories();

	if (!GetTerritoryBoardOf(FocusedPlayer))
	{
		const bool bFirstFocus = FocusedPlayer == nullptr;
		ADoEPlayerState* Viewer = GetViewerPlayer();
		SetFocus(GetTerritoryBoardOf(Viewer) ? Viewer : (Players.IsEmpty() ? nullptr : Players[0]));
		if (bFirstFocus)
		{
			MoveTowardsFocus(-1.f);
		}
	}
}

void ADoEBoardView::LayOutTerritories()
{
	// Again every frame, as on a client a Seat can arrive after the board of its Player: until then it stands by play order.
	for (ADoETerritoryBoard* Board : TerritoryBoards)
	{
		if (Board)
		{
			StandInSeat(*Board, Board->GetShownPlayer());
		}
	}
}

void ADoEBoardView::StandInSeat(ADoETerritoryBoard& Board, const ADoEPlayerState* Player) const
{
	const FVector Direction = GetSeatDirectionOf(Player);
	Board.SetActorLocationAndRotation(GetBoardCenter() + Direction * TerritoryDistance, FRotator(0.f, (-Direction).Rotation().Yaw, 0.f));
}

FVector ADoEBoardView::GetSeatDirection(int32 Seat, int32 NumSeats, int32 ViewerSeat)
{
	// Clockwise as seen from above, from the viewer in the south, whose camera looks north (+X) with east (+Y) on its right.
	static const FVector Sides[] = { FVector(-1.0, 0.0, 0.0), FVector(0.0, -1.0, 0.0), FVector(1.0, 0.0, 0.0), FVector(0.0, 1.0, 0.0) };
	if (Seat < 0 || NumSeats <= Seat)
	{
		return FVector::ZeroVector;
	}
	const int32 Viewer = ViewerSeat >= 0 && ViewerSeat < NumSeats ? ViewerSeat : 0;
	const int32 Place = (Seat - Viewer + NumSeats) % NumSeats;
	// Two Players sit across from each other.
	return Sides[(NumSeats == 2 ? Place * 2 : Place) % UE_ARRAY_COUNT(Sides)];
}

FVector ADoEBoardView::GetSeatDirectionOf(const ADoEPlayerState* Player) const
{
	return GameState ? GetSeatDirection(GetSeatOrPlaceOf(Player), GameState->GetPlayOrder().Num(), GetSeatOrPlaceOf(GetViewerPlayer()))
		: FVector::ZeroVector;
}

int32 ADoEBoardView::GetSeatOrPlaceOf(const ADoEPlayerState* Player) const
{
	if (!Player || !GameState || !GameState->GetPlayOrder().Contains(Player))
	{
		return INDEX_NONE;
	}
	return Player->GetSeat() != INDEX_NONE ? Player->GetSeat() : GameState->GetPlayOrder().IndexOfByKey(Player);
}


ADoEPlayerState* ADoEBoardView::GetViewerPlayer() const
{
	const APlayerController* Viewer = Cast<APlayerController>(GetOwner());
	return Viewer ? Viewer->GetPlayerState<ADoEPlayerState>() : nullptr;
}

void ADoEBoardView::FocusTerritory(ADoEPlayerState* Player)
{
	if (SetFocus(Player))
	{
		bViewerChoseFocus = true;
	}
}

bool ADoEBoardView::SetFocus(ADoEPlayerState* Player)
{
	if (!Player || !GetTerritoryBoardOf(Player))
	{
		return false;
	}
	if (Player != FocusedPlayer)
	{
		FocusedPlayer = Player;
		OnTerritoryFocused.Broadcast(Player);
	}
	return true;
}

TArray<ADoETerritoryBoard*> ADoEBoardView::GetTerritoryBoards() const
{
	return TArray<ADoETerritoryBoard*>(TerritoryBoards);
}

ADoETerritoryBoard* ADoEBoardView::GetTerritoryBoardOf(const ADoEPlayerState* Player) const
{
	if (!Player)
	{
		return nullptr;
	}
	for (ADoETerritoryBoard* Board : TerritoryBoards)
	{
		if (Board && Board->GetShownPlayer() == Player)
		{
			return Board;
		}
	}
	return nullptr;
}

FVector ADoEBoardView::GetCameraLocation() const
{
	return Camera->GetComponentLocation();
}

FRotator ADoEBoardView::GetCameraRotation() const
{
	return Camera->GetComponentRotation();
}

FVector ADoEBoardView::GetFocusPoint() const
{
	// The Territory's center on the board's surface: the top of its center hex.
	const ADoETerritoryBoard* Board = GetTerritoryBoardOf(FocusedPlayer);
	const FVector TerritoryCenter = Board ? Board->GetHexWorldLocation(0, 0) : GetActorLocation();
	if (bMarketInView && MarketBoard)
	{
		// The Market's center, as high as the Territory's surface, so the camera slides level between the two.
		const FVector MarketCenter = MarketBoard->GetActorLocation();
		return FVector(MarketCenter.X, MarketCenter.Y, TerritoryCenter.Z);
	}
	return TerritoryCenter;
}

void ADoEBoardView::TryBindComposer()
{
	if (Composer)
	{
		return;
	}
	// The owner's alone, made for the local player only: no other Player's composing moves this camera.
	ADoEPlayerController* Viewer = Cast<ADoEPlayerController>(GetOwner());
	Composer = Viewer ? Viewer->GetActionComposer() : nullptr;
	if (Composer)
	{
		Composer->OnChanged.AddDynamic(this, &ADoEBoardView::HandleComposerChanged);
		HandleComposerChanged();
	}
}

void ADoEBoardView::HandleComposerChanged()
{
	bMarketInView = Composer && Composer->NeedsMarketInView();
}

void ADoEBoardView::ApplyCameraFieldOfView()
{
	// Kept vertical on any screen shape. Under "maintain Y FOV" UE 5.8 still reads FieldOfView as a horizontal one at
	// the camera's AspectRatio, and keeps the vertical FOV that gives at that aspect ratio
	// (FMinimalViewInfo::CalculateProjectionMatrixGivenViewRectangle), so store the horizontal FOV matching
	// CameraVerticalFOV there.
	Camera->bOverrideAspectRatioAxisConstraint = true;
	Camera->AspectRatioAxisConstraint = AspectRatio_MaintainYFOV;
	const double HalfVertical = FMath::DegreesToRadians(CameraVerticalFOV * 0.5);
	Camera->SetFieldOfView(FMath::RadiansToDegrees(2.0 * FMath::Atan(FMath::Tan(HalfVertical) * Camera->AspectRatio)));
}

void ADoEBoardView::MoveTowardsFocus(float DeltaSeconds)
{
	// Never turned: the viewer always sits south, so the camera looks north whichever Territory is focused, and over the
	// gathering, and only slides across the table.
	const bool bOnGathering = IsCameraOnGathering();
	FVector GoalLocation;
	FVector GoalLookAt;
	if (bOnGathering)
	{
		GoalLocation = GetRollGatheringPoint() + RollGathering.CameraOffset;
		GoalLookAt = GetRollGatheringPoint() + RollGathering.CameraLookAtOffset;
	}
	else
	{
		GoalLookAt = GetFocusPoint();
		GoalLocation = GoalLookAt - FRotator(-CameraPitch, 0.f, 0.f).Vector() * CameraDistance;
	}
	if (DeltaSeconds < 0.f)
	{
		CurrentCameraLocation = GoalLocation;
		CurrentLookAt = GoalLookAt;
	}
	else
	{
		CurrentCameraLocation = FMath::VInterpTo(CurrentCameraLocation, GoalLocation, DeltaSeconds, CameraMoveSpeed);
		CurrentLookAt = FMath::VInterpTo(CurrentLookAt, GoalLookAt, DeltaSeconds, CameraMoveSpeed);
	}
	Camera->SetWorldLocationAndRotation(CurrentCameraLocation, (CurrentLookAt - CurrentCameraLocation).Rotation());
}

bool ADoEBoardView::IsCameraOnGathering() const
{
	const float Arrive = RollGathering.TeleportOutSeconds;
	const float Leave = RollGathering.GetTotalSeconds() - RollGathering.ReturnSeconds;
	return bRollGatheringPlaying && RollGatheringElapsed >= Arrive && RollGatheringElapsed < Leave;
}

float FDoERollGatheringSettings::GetTotalSeconds() const
{
	return TeleportOutSeconds + ArriveSeconds + DiceAppearSeconds + StrikeSeconds + RollSeconds + HoldSeconds + DiceVanishSeconds
		+ ReturnSeconds;
}

TArray<ADoERollGatheringDie*> ADoEBoardView::GetRollGatheringDiceOf(const ADoEPlayerState* Player) const
{
	const FDoERollGatheringDice* Entry = RollGatheringDice.FindByPredicate([Player](const FDoERollGatheringDice& Each) { return Each.Player == Player; });
	return Entry ? TArray<ADoERollGatheringDie*>(Entry->Dice) : TArray<ADoERollGatheringDie*>();
}

void ADoEBoardView::StartRollGathering()
{
	if (bRollGatheringPlaying)
	{
		// A Round rolled while the last scene still played (a server delay shorter than the scene): start again.
		EndRollGathering(false);
	}
	DestroyDice();
	bRollGatheringPlaying = true;
	RollGatheringElapsed = 0.f;
	// Announced before the first step, which ends at once a scene whose phases all last 0 seconds.
	OnRollGatheringStarted.Broadcast();
	TickRollGathering(0.f);
}

void ADoEBoardView::TickRollGathering(float DeltaSeconds)
{
	const FDoERollGatheringSettings& S = RollGathering;
	const float Previous = RollGatheringElapsed;
	RollGatheringElapsed += DeltaSeconds;
	const float Now = RollGatheringElapsed;

	// The phase boundaries, in seconds from the start.
	const float Arrived = S.TeleportOutSeconds;
	const float DiceShown = Arrived + S.ArriveSeconds;
	const float StrikeStart = DiceShown + S.DiceAppearSeconds;
	const float RollStart = StrikeStart + S.StrikeSeconds;
	const float Landed = RollStart + S.RollSeconds;
	const float VanishStart = Landed + S.HoldSeconds;
	const float Returned = VanishStart + S.DiceVanishSeconds;
	const float End = Returned + S.ReturnSeconds;

	// Whether this step reached Time: each boundary is reached exactly once, even by a long frame or a zero-length phase.
	const bool bFirstStep = DeltaSeconds <= 0.f && Previous <= 0.f;
	const auto Reached = [Previous, Now, bFirstStep](float Time) { return Now >= Time && (Previous < Time || (bFirstStep && Time <= 0.f)); };
	const auto Fraction = [Now](float From, float Seconds) { return Seconds > 0.f ? FMath::Clamp((Now - From) / Seconds, 0.f, 1.f) : 1.f; };

	if (Now < Returned)
	{
		for (ADoETerritoryBoard* Board : TerritoryBoards)
		{
			ADoELeaderView* Leader = Board ? Board->GetLeaderView() : nullptr;
			if (!Leader || !Leader->GetShownPlayer())
			{
				continue;
			}
			// Every frame, so a Leader shown late (a client's late play order) still joins in.
			if (!Leader->IsHeldForRollGathering())
			{
				Leader->HoldForRollGathering();
			}
			if (Now < Arrived)
			{
				Leader->SetDissolve(Fraction(0.f, S.TeleportOutSeconds));
				continue;
			}
			// Again whenever the spot moves, as when a client's Seats arrive late.
			const FTransform Spot = GetGatheringTransformOf(Leader->GetShownPlayer());
			if (!Leader->GetActorLocation().Equals(Spot.GetLocation(), 0.1) || !Leader->GetActorQuat().Equals(Spot.GetRotation(), 1.e-4))
			{
				Leader->TeleportToGathering(Spot.GetLocation(), Spot.Rotator());
			}
			// In as it arrives, and out again with the dice, so it is gone before it teleports back.
			Leader->SetDissolve(Now < VanishStart ? 1.f - Fraction(Arrived, S.ArriveSeconds) : Fraction(VanishStart, S.DiceVanishSeconds));
			// The montage starts so that its hit comes as the dice start rolling: later in the strike phase for an early
			// hit, or with the phase but part way into the montage for a hit later than the phase is long.
			const float Hit = Leader->GetDiceStrikeHitSeconds();
			if (Reached(FMath::Max(StrikeStart, RollStart - Hit)))
			{
				Leader->BeginDiceStrike(Hit - (RollStart - Now));
			}
		}
	}

	if (Now >= DiceShown && Now < Returned)
	{
		for (ADoETerritoryBoard* Board : TerritoryBoards)
		{
			ADoEPlayerState* Player = Board ? Board->GetShownPlayer() : nullptr;
			if (Player && GetRollGatheringDiceOf(Player).IsEmpty())
			{
				SpawnDiceOf(Player);
			}
		}
		// The dice start rolling when the fist hits, StrikeSeconds after the strike starts.
		PoseDice(Fraction(RollStart, S.RollSeconds));
		const float Dissolve = Now < VanishStart ? 1.f - Fraction(DiceShown, S.DiceAppearSeconds) : Fraction(VanishStart, S.DiceVanishSeconds);
		for (const FDoERollGatheringDice& Entry : RollGatheringDice)
		{
			for (ADoERollGatheringDie* Die : Entry.Dice)
			{
				Die->SetDissolve(Dissolve);
			}
		}
	}

	if (Reached(Returned))
	{
		HideDiceAndReturnLeaders();
	}
	if (Now >= Returned)
	{
		for (ADoETerritoryBoard* Board : TerritoryBoards)
		{
			if (ADoELeaderView* Leader = Board ? Board->GetLeaderView() : nullptr)
			{
				Leader->SetDissolve(1.f - Fraction(Returned, S.ReturnSeconds));
			}
		}
	}
	if (Reached(End))
	{
		EndRollGathering(true);
	}
}

void ADoEBoardView::HideDiceAndReturnLeaders()
{
	for (const FDoERollGatheringDice& Entry : RollGatheringDice)
	{
		for (ADoERollGatheringDie* Die : Entry.Dice)
		{
			Die->SetActorHiddenInGame(true);
		}
	}
	for (ADoETerritoryBoard* Board : TerritoryBoards)
	{
		ADoELeaderView* Leader = Board ? Board->GetLeaderView() : nullptr;
		if (Leader && Leader->IsHeldForRollGathering())
		{
			Leader->ReturnToLeaderHex();
		}
	}
}

void ADoEBoardView::EndRollGathering(bool bNotify)
{
	bRollGatheringPlaying = false;
	HideDiceAndReturnLeaders();
	for (ADoETerritoryBoard* Board : TerritoryBoards)
	{
		if (ADoELeaderView* Leader = Board ? Board->GetLeaderView() : nullptr)
		{
			Leader->SetDissolve(0.f);
		}
	}
	if (bNotify)
	{
		OnRollGatheringEnded.Broadcast();
	}
}

void ADoEBoardView::DestroyDice()
{
	for (const FDoERollGatheringDice& Entry : RollGatheringDice)
	{
		for (ADoERollGatheringDie* Die : Entry.Dice)
		{
			if (Die)
			{
				Die->Destroy();
			}
		}
	}
	RollGatheringDice.Reset();
}

FTransform ADoEBoardView::GetGatheringTransformOf(const ADoEPlayerState* Player) const
{
	// On the table between the Market and the Player's Territory, just beyond the Market's edge on that side.
	const FVector Direction = GetSeatDirectionOf(Player);
	const double Distance = GetMarketReach(Direction) + RollGathering.MarketGap;
	return FTransform(FRotator(0.f, Direction.Rotation().Yaw, 0.f), GetBoardCenter() + Direction * Distance);
}

double ADoEBoardView::GetMarketReach(const FVector& Direction) const
{
	const FBox Box = MarketBoard ? MarketBoard->GetComponentsBoundingBox(true) : FBox(ForceInit);
	if (!Box.IsValid)
	{
		return 0.0;
	}
	// The box's furthest corner along Direction.
	const FVector Center = GetBoardCenter();
	double Reach = 0.0;
	for (int32 Axis = 0; Axis < 2; ++Axis)
	{
		Reach += Direction[Axis] > 0.0 ? Direction[Axis] * (Box.Max[Axis] - Center[Axis]) : Direction[Axis] * (Box.Min[Axis] - Center[Axis]);
	}
	return FMath::Max(Reach, 0.0);
}

FVector ADoEBoardView::GetRollGatheringSpotOf(const ADoEPlayerState* Player) const
{
	return GetGatheringTransformOf(Player).GetLocation();
}

void ADoEBoardView::SpawnDiceOf(ADoEPlayerState* Player)
{
	const FVector Spot = GetGatheringTransformOf(Player).GetLocation();
	const FVector Forward = GetSeatDirectionOf(Player);
	// The Leader's right, seen from above with Z up: Action Die 1 on its left, Action Die 2 on its right.
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);

	FDoERollGatheringDice Entry;
	Entry.Player = Player;
	for (const double Side : { -0.5, 0.5 })
	{
		const FVector Across = Right * (Side * RollGathering.DiceSpacing);
		FActorSpawnParameters Spawn;
		Spawn.Owner = this;
		ADoERollGatheringDie* Die = GetWorld()->SpawnActor<ADoERollGatheringDie>(
			RollGathering.DieClass ? RollGathering.DieClass.Get() : ADoERollGatheringDie::StaticClass(), Spawn);
		Die->SetRollPath(Spot + Forward * RollGathering.DiceStartDistance + Across, Spot + Forward * RollGathering.DiceDistance + Across);
		Entry.Dice.Add(Die);
	}
	RollGatheringDice.Add(Entry);
}

void ADoEBoardView::PoseDice(float Alpha)
{
	for (const FDoERollGatheringDice& Entry : RollGatheringDice)
	{
		const UAbilitySystemComponent* Abilities = Entry.Player ? Entry.Player->GetAbilitySystemComponent() : nullptr;
		for (int32 Index = 0; Index < Entry.Dice.Num(); ++Index)
		{
			// Read every frame: on a client the rolled values can arrive after the Round that rolled them.
			if (Abilities)
			{
				const FGameplayAttribute Attribute = Index == 0 ? UDoEAttributeSet::GetActionDie1Attribute() : UDoEAttributeSet::GetActionDie2Attribute();
				Entry.Dice[Index]->SetValue(FMath::RoundToInt32(Abilities->GetNumericAttribute(Attribute)));
			}
			Entry.Dice[Index]->SetRollAlpha(Alpha);
		}
	}
}

void ADoEBoardView::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!TryBindGameState())
	{
		return;
	}
	TryBindComposer();
	LayOutTerritories();
	if (bRollGatheringPlaying)
	{
		TickRollGathering(DeltaSeconds);
	}
	// On a client the viewer's own PlayerState can arrive after the boards: move to it unless the viewer chose already.
	if (!bViewerChoseFocus && FocusedPlayer != GetViewerPlayer())
	{
		SetFocus(GetViewerPlayer());
	}
	MoveTowardsFocus(DeltaSeconds);
}
