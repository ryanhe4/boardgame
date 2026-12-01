#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DoEBoardView.generated.h"

class ADoEGameState;
class ADoEMarketBoard;
class ADoEPlayerState;
class ADoETerritoryBoard;
class UCameraComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDoEOnTerritoryFocused, ADoEPlayerState*, Player);

/**
 * The local presentation of the whole board (#11), one per viewing PlayerController (its Owner) and never
 * replicated: the ADoEMarketBoard fixed at the board center (this actor's location), one ADoETerritoryBoard per
 * Player around it on their Seat's side (#94), and the camera.
 *
 * Seats sit clockwise as seen from above: Seat 0 south (-X), Seat 1 west (-Y), Seat 2 north (+X), Seat 3 east (+Y);
 * with two Players, Seat 1 sits north, across from Seat 0. Each Territory board is turned so its +X faces the Market,
 * and the layout never follows the Play Order Track.
 *
 * The camera is turned once, from the viewer's Seat towards the center, and keeps that turn: it starts on the
 * viewer's own Territory (their Territory at the bottom of the screen, the Market above) and FocusTerritory only
 * slides it, unturned, to another Player's. Everything here reads replicated state and animates on its own Tick, so
 * no rule ever waits for it: the next turn can start while the camera or a new tile still moves.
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
	 * NumSeats Players: south (-X), west (-Y), north (+X) or east (+Y). Zero for a negative Seat.
	 */
	UFUNCTION(BlueprintPure, Category = "Board")
	static FVector GetSeatDirection(int32 Seat, int32 NumSeats);

	/**
	 * GetSeatDirection for Player in this game. A Player whose Seat has not arrived yet is placed by play order.
	 * Zero for null or a Player not in the game.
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

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Classes")
	TSubclassOf<ADoETerritoryBoard> TerritoryBoardClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Classes")
	TSubclassOf<ADoEMarketBoard> MarketBoardClass;

	/**
	 * Distance from the board center to each Territory's center. The Market's Sectors stand in a row along Y, so the
	 * west and east Territories need room beyond its ends.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Layout", meta = (ClampMin = 1))
	float TerritoryDistance = 1600.f;

	/**
	 * Where the camera stands relative to the focused Territory's center, in the viewer's frame: +X points from the
	 * viewer's Seat towards the Market, so -X is behind the viewer's own Territory.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Camera")
	FVector CameraOffset = FVector(-1300.0, 0.0, 2100.0);

	/** The point the camera looks at, relative to the focused Territory's center in the viewer's frame: towards the Market. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Camera")
	FVector CameraLookAtOffset = FVector(550.0, 0.0, 0.0);

	/** How quickly the camera glides to a newly focused Territory (FMath::VInterpTo speed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Camera", meta = (ClampMin = 0.1))
	float CameraMoveSpeed = 5.f;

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

	/** The viewer's turn: from their Seat towards the center, or northwards (as Seat 0) without a viewer. */
	FRotator GetViewTurn() const;

	/** The viewer's own Player, from the owning PlayerController; null if it has none yet. */
	ADoEPlayerState* GetViewerPlayer() const;

	/** Focuses Player's Territory; false, changing nothing, for null or a Player with no Territory drawn. */
	bool SetFocus(ADoEPlayerState* Player);

	FVector GetFocusPoint() const;

	/** Places the camera for the current focus, gliding by DeltaSeconds, or at once for a negative one. */
	void MoveTowardsFocus(float DeltaSeconds);

	UPROPERTY(VisibleAnywhere, Category = "Board")
	TObjectPtr<UCameraComponent> Camera;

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

	/** Where the camera's focus point is now, gliding towards GetFocusPoint. */
	FVector CurrentFocusPoint = FVector::ZeroVector;
};
