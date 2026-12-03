#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DoEBoardView.generated.h"

class ADoEGameState;
class ADoEMarketBoard;
class UDoEActionComposer;
class ADoEPlayerState;
class ADoERollGatheringDie;
class ADoETerritoryBoard;
class UCameraComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDoEOnTerritoryFocused, ADoEPlayerState*, Player);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FDoEOnRollGatheringChanged);

/**
 * Where and how long the Roll Gathering (#104) plays: the board view's settings. Distances are in world units, times in
 * seconds. The phases play one after another; their sum is the scene's length, which the server's
 * ADoEGameMode::RollGatheringDelaySeconds should match (ADR-0008).
 */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoERollGatheringSettings
{
	GENERATED_BODY()

	/**
	 * How far beyond the Market's edge each Leader stands, on the table between the Market and its own Territory, on its
	 * Seat's side. Its dice roll on from there towards its Territory.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Roll Gathering|Layout", meta = (ClampMin = 0))
	float MarketGap = 40.f;

	/** How far in front of its Leader each pair of dice comes to rest. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Roll Gathering|Layout", meta = (ClampMin = 0))
	float DiceDistance = 160.f;

	/** How far in front of its Leader each die appears, before it rolls out to DiceDistance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Roll Gathering|Layout", meta = (ClampMin = 0))
	float DiceStartDistance = 40.f;

	/** How far apart, side to side, a Leader's two dice are (center to center). Keep it above the dice's size. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Roll Gathering|Layout", meta = (ClampMin = 0))
	float DiceSpacing = 130.f;

	/**
	 * Where the camera stands during the scene, from the middle of the table (+X north, away from the viewer in the
	 * south). Far enough to show every Leader and die around the Market, and no further, through the board view's
	 * CameraVerticalFOV.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Roll Gathering|Camera")
	FVector CameraOffset = FVector(-1550.0, 0.0, 1300.0);

	/** The point the camera looks at during the scene, from the middle of the table (+X north). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Roll Gathering|Camera")
	FVector CameraLookAtOffset = FVector(-200.0, 0.0, 0.0);

	/** 1. The Leaders vanish from their hexes (dissolve, #108). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Roll Gathering|Timing", meta = (ClampMin = 0))
	float TeleportOutSeconds = 0.5f;

	/** 2. The Leaders appear around the Market and the camera moves back to show them all. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Roll Gathering|Timing", meta = (ClampMin = 0))
	float ArriveSeconds = 0.5f;

	/** 3. The dice appear in front of the Leaders. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Roll Gathering|Timing", meta = (ClampMin = 0))
	float DiceAppearSeconds = 0.5f;

	/**
	 * 4. The Leaders strike (the dice montage, #109); the dice start rolling at its end. Each Leader starts its look's
	 * montage so that the look's DiceStrikeHitSeconds comes at that moment, so keep it at least that long, or the
	 * montage starts part way in.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Roll Gathering|Timing", meta = (ClampMin = 0))
	float StrikeSeconds = 1.8f;

	/** 5. The dice roll to their values: they bounce and tumble, slow down, and tip over onto their faces. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Roll Gathering|Timing", meta = (ClampMin = 0))
	float RollSeconds = 1.8f;

	/** 6. The dice lie still showing their values. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Roll Gathering|Timing", meta = (ClampMin = 0))
	float HoldSeconds = 1.4f;

	/** 7. The dice and the Leaders vanish from the gathering. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Roll Gathering|Timing", meta = (ClampMin = 0))
	float DiceVanishSeconds = 0.5f;

	/** 8. The Leaders appear back on their Leader hexes and the camera goes back to the Territory it was on; then the scene ends. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Roll Gathering|Timing", meta = (ClampMin = 0))
	float ReturnSeconds = 0.6f;

	/** The die drawn in front of each Leader, two per Player. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Roll Gathering|Classes")
	TSubclassOf<ADoERollGatheringDie> DieClass;

	/** The whole scene's length: every phase added up. */
	float GetTotalSeconds() const;
};

/** One Player's two dice in the Roll Gathering. */
USTRUCT(BlueprintType)
struct DYNASTYOFERAS_API FDoERollGatheringDice
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Roll Gathering")
	TObjectPtr<ADoEPlayerState> Player;

	/** Action Die 1's die, then Action Die 2's. */
	UPROPERTY(BlueprintReadOnly, Category = "Roll Gathering")
	TArray<TObjectPtr<ADoERollGatheringDie>> Dice;
};

/**
 * The local presentation of the whole board (#11), one per viewing PlayerController (its Owner) and never
 * replicated: the ADoEMarketBoard fixed at the board center (this actor's location), one ADoETerritoryBoard per
 * Player around it on their Seat's side (#94), and the camera.
 *
 * Every board view seats its own viewer south (-X), in front of the Market, and the other Seats clockwise from there
 * as seen from above (#118): the next Seat west (-Y), then north (+X), then east (+Y); with two Players the other
 * sits north, across the Market. Without a viewer (a spectator, a test) Seat 0 sits south. Each Territory board is
 * turned so its +X faces the Market, and the layout never follows the Play Order Track.
 *
 * The camera is never rotated: it looks north from the south, starting on the viewer's own Territory (their Territory
 * at the bottom of the screen, the Market above), and FocusTerritory only slides it to another Player's. It looks
 * CameraPitch down at the focused Territory's center from CameraDistance away, so that center is the screen's center.
 * While the viewer's own action composer is choosing on the Market board (UDoEActionComposer::IsChoosingOnMarketBoard:
 * an Acquire's Market tile, a Purchase's Black Market tile, or a Ship's Storehouse Sector, since the Storehouse is drawn
 * on the Market board actor beside the Market), it slides the same way to the center of the Market board's surface
 * instead, and back to the focused Territory once that step is over; the focused Player stays as it was.
 * Everything here reads replicated state and animates on its own Tick, so no rule ever waits for it: the next turn can start
 * while the camera or a new tile still moves.
 */
UCLASS(Blueprintable)
class DYNASTYOFERAS_API ADoEBoardView : public AActor
{
	GENERATED_BODY()

public:
	ADoEBoardView();

	virtual void Tick(float DeltaSeconds) override;

	/** Moves the camera to Player's Territory. Ignored for null or a Player with no Territory drawn. */
	UFUNCTION(BlueprintCallable, Category = "Board")
	void FocusTerritory(ADoEPlayerState* Player);

	/** The Player whose Territory the camera is on or moving to; null until there is one. */
	UFUNCTION(BlueprintPure, Category = "Board")
	ADoEPlayerState* GetFocusedPlayer() const { return FocusedPlayer; }

	/** The Territory boards in Seat order. */
	UFUNCTION(BlueprintPure, Category = "Board")
	TArray<ADoETerritoryBoard*> GetTerritoryBoards() const;

	UFUNCTION(BlueprintPure, Category = "Board")
	ADoETerritoryBoard* GetTerritoryBoardOf(const ADoEPlayerState* Player) const;

	UFUNCTION(BlueprintPure, Category = "Board")
	ADoEMarketBoard* GetMarketBoard() const { return MarketBoard; }

	/** The middle of the table, where the Market stands and every Territory faces. */
	UFUNCTION(BlueprintPure, Category = "Board")
	FVector GetBoardCenter() const { return GetActorLocation(); }

	/**
	 * The horizontal unit vector from the board center towards the side of the table Seat sits on, in a game of
	 * NumSeats Players, as the Player in ViewerSeat sees it: ViewerSeat south (-X), then the next Seats clockwise, west
	 * (-Y), north (+X) and east (+Y); with two Players the other Seat north. A ViewerSeat outside the game counts as
	 * Seat 0. Zero for a Seat outside the game.
	 */
	UFUNCTION(BlueprintPure, Category = "Board")
	static FVector GetSeatDirection(int32 Seat, int32 NumSeats, int32 ViewerSeat);

	/**
	 * GetSeatDirection for Player in this game, as this board view's viewer sees it. A Player whose Seat has not
	 * arrived yet is placed by play order. Zero for null or a Player not in the game.
	 */
	UFUNCTION(BlueprintPure, Category = "Board")
	FVector GetSeatDirectionOf(const ADoEPlayerState* Player) const;

	UFUNCTION(BlueprintPure, Category = "Board")
	FVector GetCameraLocation() const;

	UFUNCTION(BlueprintPure, Category = "Board")
	FRotator GetCameraRotation() const;

	/** Fires when FocusTerritory picks a new Player (and for the viewer's own Territory at the start). */
	UPROPERTY(BlueprintAssignable, Category = "Board")
	FDoEOnTerritoryFocused OnTerritoryFocused;

	/** Whether the Roll Gathering scene is playing. */
	UFUNCTION(BlueprintPure, Category = "Board|Roll Gathering")
	bool IsRollGatheringPlaying() const { return bRollGatheringPlaying; }

	/** The Roll Gathering's length in seconds: RollGathering's phases added up. */
	UFUNCTION(BlueprintPure, Category = "Board|Roll Gathering")
	float GetRollGatheringSeconds() const { return RollGathering.GetTotalSeconds(); }

	/**
	 * The middle of the gathering, which the camera frames: the board center, on the table. The Leaders stand around the
	 * Market, each on its Seat's side (GetRollGatheringSpotOf).
	 */
	UFUNCTION(BlueprintPure, Category = "Board|Roll Gathering")
	FVector GetRollGatheringPoint() const { return GetBoardCenter(); }

	/**
	 * Where Player's Leader stands during the Roll Gathering: on the table (the board center's height), on its Seat's
	 * side as this viewer sees it (GetSeatDirectionOf), RollGathering.MarketGap beyond the Market's edge.
	 */
	UFUNCTION(BlueprintPure, Category = "Board|Roll Gathering")
	FVector GetRollGatheringSpotOf(const ADoEPlayerState* Player) const;

	/**
	 * Player's two dice from the latest Roll Gathering, Action Die 1's first; empty before they first appear. They stay,
	 * hidden, after the scene until the next one starts.
	 */
	UFUNCTION(BlueprintPure, Category = "Board|Roll Gathering")
	TArray<ADoERollGatheringDie*> GetRollGatheringDiceOf(const ADoEPlayerState* Player) const;

	/** Fires when a new Round's progress arrives with nobody active yet and the scene starts (not on a late join). */
	UPROPERTY(BlueprintAssignable, Category = "Board|Roll Gathering")
	FDoEOnRollGatheringChanged OnRollGatheringStarted;

	/** Fires once when the scene has ended: the Leaders are back on their hexes. The Action Dice panel shows then. */
	UPROPERTY(BlueprintAssignable, Category = "Board|Roll Gathering")
	FDoEOnRollGatheringChanged OnRollGatheringEnded;

	/** Where, how and for how long the Roll Gathering plays. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Roll Gathering")
	FDoERollGatheringSettings RollGathering;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Classes")
	TSubclassOf<ADoETerritoryBoard> TerritoryBoardClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Classes")
	TSubclassOf<ADoEMarketBoard> MarketBoardClass;

	/**
	 * Distance from the board center to each Territory's center: room between the Market and each Territory for the
	 * Roll Gathering's Leader and dice on that side.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Layout", meta = (ClampMin = 1))
	float TerritoryDistance = 1300.f;

	/**
	 * How far below the horizon the camera looks, in degrees, at the focused Territory's center: 56 by default. It looks
	 * north, from behind (south of) the point it looks at.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Camera", meta = (ClampMin = 1, ClampMax = 90))
	float CameraPitch = 56.f;

	/**
	 * How far the camera stands from the point it looks at: the focused Territory's center, on the board's surface, in
	 * world units. The default 2306.2 at 56 degrees below the horizon puts the camera 1289.558 back and 1911.849 up.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Camera", meta = (ClampMin = 1))
	float CameraDistance = 2306.2f;

	/**
	 * The camera's vertical field of view in degrees, the same on any screen shape: a wider screen shows more to the
	 * sides. The Roll Gathering shares it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Camera", meta = (ClampMin = 1, ClampMax = 170))
	float CameraVerticalFOV = 40.f;

	/** How quickly the camera glides to a newly focused Territory (FMath::VInterpTo speed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Camera", meta = (ClampMin = 0.1))
	float CameraMoveSpeed = 5.f;

	/**
	 * The camera's post-process outline around the chosen Market tile (ADoEMarketBoard::SetChosenTile): it draws
	 * ChosenOutlineColor on screen pixels outside anything in the Custom Stencil with ADoEMarketBoard::ChosenTileStencil,
	 * up to ChosenOutlineThickness pixels from it, and never over the tile itself. Null draws no outline.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Looks")
	TObjectPtr<UMaterialInterface> ChosenOutlineMaterial;

	/** The outline's width in screen pixels; its material's "Thickness" parameter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Looks", meta = (ClampMin = 0))
	float ChosenOutlineThickness = 3.f;

	/** The outline's color; its material's "OutlineColor" parameter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Looks")
	FLinearColor ChosenOutlineColor = FLinearColor::Black;

	/** The outline material the camera draws with, made from ChosenOutlineMaterial on BeginPlay; null before or without one. */
	UMaterialInstanceDynamic* GetChosenOutlineInstance() const { return ChosenOutlineInstance; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandlePlayOrderChanged();

	/** Finds the GameState and draws what it already holds; called from BeginPlay and again until it is found. */
	bool TryBindGameState();

	/** Makes one Territory board per Player in Seat order, reusing a Player's existing board. */
	void RebuildTerritories();

	/** Stands every Territory board on its Player's side of the table, facing the center. */
	void LayOutTerritories();

	/** Stands Board on Player's side of the table, facing the center. */
	void StandInSeat(ADoETerritoryBoard& Board, const ADoEPlayerState* Player) const;

	/** Player's Seat, or their place in the play order while their Seat has not arrived; INDEX_NONE if not playing. */
	int32 GetSeatOrPlaceOf(const ADoEPlayerState* Player) const;


	/** The viewer's own Player, from the owning PlayerController; null if it has none yet. */
	ADoEPlayerState* GetViewerPlayer() const;

	/** Focuses Player's Territory; false, changing nothing, for null or a Player with no Territory drawn. */
	bool SetFocus(ADoEPlayerState* Player);

	/**
	 * The point the camera looks at: the focused Territory's center on its surface, or, while the viewer's composer is
	 * choosing on the Market board, the center of the Market board's surface.
	 */
	FVector GetFocusPoint() const;

	/**
	 * Follows the owning PlayerController's action composer; called from BeginPlay and again until it is found. True once
	 * it is bound.
	 */
	bool TryBindComposer();

	/** The viewer's action composer changed: re-reads whether its step is a choice on the Market board. */
	UFUNCTION()
	void HandleComposerChanged();

	/** Gives the camera CameraVerticalFOV on any screen shape. */
	void ApplyCameraFieldOfView();

	/** Places the camera for the current focus, gliding by DeltaSeconds, or at once for a negative one. */
	void MoveTowardsFocus(float DeltaSeconds);

	UPROPERTY(VisibleAnywhere, Category = "Board")
	TObjectPtr<UCameraComponent> Camera;

	/** Puts the chosen Market tile's outline on the camera, from ChosenOutlineMaterial. */
	void PutUpChosenOutline();

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> ChosenOutlineInstance;

	UPROPERTY()
	TObjectPtr<ADoEGameState> GameState;

	UPROPERTY()
	TObjectPtr<ADoEMarketBoard> MarketBoard;

	/** In Seat order. */
	UPROPERTY()
	TArray<TObjectPtr<ADoETerritoryBoard>> TerritoryBoards;

	UPROPERTY()
	TObjectPtr<ADoEPlayerState> FocusedPlayer;

	/** Set once the viewer picks a Territory with FocusTerritory; until then the camera follows their own. */
	bool bViewerChoseFocus = false;

	/** The owning PlayerController's action composer, once bound: only the viewer's own composing moves this camera. */
	UPROPERTY()
	TObjectPtr<UDoEActionComposer> Composer;

	/** Whether the composer is choosing on the Market board, so the camera looks at the Market board's center. */
	bool bMarketInView = false;

	/**
	 * Where the camera is now and the point it looks at, gliding towards where the focus or the Roll Gathering puts them.
	 * Over a Territory the two keep the same distance and direction apart, so the camera slides without rotating.
	 */
	FVector CurrentCameraLocation = FVector::ZeroVector;
	FVector CurrentLookAt = FVector::ZeroVector;

	/** Starts the Roll Gathering from its first phase, ending any scene still playing first. Bound to OnRoundRolled. */
	UFUNCTION()
	void StartRollGathering();

	/** Plays the Roll Gathering on by DeltaSeconds. */
	void TickRollGathering(float DeltaSeconds);

	/** Hides every die and sends every Leader the scene holds back to its Leader hex. */
	void HideDiceAndReturnLeaders();

	/** Puts every Leader back on its Leader hex, solid, hides the dice and ends the scene; Notify fires OnRollGatheringEnded. */
	void EndRollGathering(bool bNotify);

	void DestroyDice();

	/** Where Player's Leader stands during the Roll Gathering, and the way it faces: its Seat's direction. */
	FTransform GetGatheringTransformOf(const ADoEPlayerState* Player) const;

	/** How far the Market reaches from the board center along the horizontal unit Direction; 0 without a Market drawn. */
	double GetMarketReach(const FVector& Direction) const;

	/** Spawns Player's two dice in front of their gathered Leader, at the start of their roll. */
	void SpawnDiceOf(ADoEPlayerState* Player);

	/** Places every die on its roll at Alpha (0 to 1) of the way, landing on the Player's current Action Die value. */
	void PoseDice(float Alpha);

	/** Whether the camera shows the gathering instead of the focused Territory. */
	bool IsCameraOnGathering() const;

	bool bRollGatheringPlaying = false;

	/** Seconds since the Roll Gathering started. */
	float RollGatheringElapsed = 0.f;

	UPROPERTY()
	TArray<FDoERollGatheringDice> RollGatheringDice;
};
