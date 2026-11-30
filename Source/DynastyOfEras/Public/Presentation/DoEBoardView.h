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
 * replicated: one ADoETerritoryBoard per Player, side by side in play order, the ADoEMarketBoard, and the camera.
 * The camera starts on the viewer's own Territory and glides to another Player's when FocusTerritory is called,
 * with the Market sliding along so it always stays in view. Everything here reads replicated state and animates on
 * its own Tick, so no rule ever waits for it: the next turn can start while the camera or a new tile still moves.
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

	/** The Territory boards in play order. */
	UFUNCTION(BlueprintPure, Category = "Board")
	TArray<ADoETerritoryBoard*> GetTerritoryBoards() const;

	UFUNCTION(BlueprintPure, Category = "Board")
	ADoETerritoryBoard* GetTerritoryBoardOf(const ADoEPlayerState* Player) const;

	UFUNCTION(BlueprintPure, Category = "Board")
	ADoEMarketBoard* GetMarketBoard() const { return MarketBoard; }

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

	/** Distance between the centers of neighboring Territories, which stand in a row along Y. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Layout", meta = (ClampMin = 1))
	float TerritorySpacing = 1600.f;

	/** Where the Market stands relative to the focused Territory's center: beyond it, as seen from the camera. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Layout")
	FVector MarketOffset = FVector(1000.0, 0.0, 0.0);

	/** Where the camera stands relative to the focused Territory's center. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Camera")
	FVector CameraOffset = FVector(-1300.0, 0.0, 1900.0);

	/** The point the camera looks at, relative to the focused Territory's center: between it and the Market. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board|Camera")
	FVector CameraLookAtOffset = FVector(350.0, 0.0, 0.0);

	/** How quickly the camera and the Market glide to a newly focused Territory (FMath::VInterpTo speed). */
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

	/** Makes one Territory board per Player in play order, reusing a Player's existing board. */
	void RebuildTerritories();

	/** The viewer's own Player, from the owning PlayerController; null if it has none yet. */
	ADoEPlayerState* GetViewerPlayer() const;

	/** Focuses Player's Territory; false, changing nothing, for null or a Player with no Territory drawn. */
	bool SetFocus(ADoEPlayerState* Player);

	FVector GetFocusPoint() const;

	/** Places the camera and the Market for the current focus, gliding by DeltaSeconds, or at once for a negative one. */
	void MoveTowardsFocus(float DeltaSeconds);

	UPROPERTY(VisibleAnywhere, Category = "Board")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY()
	TObjectPtr<ADoEGameState> GameState;

	UPROPERTY()
	TObjectPtr<ADoEMarketBoard> MarketBoard;

	/** In play order. */
	UPROPERTY()
	TArray<TObjectPtr<ADoETerritoryBoard>> TerritoryBoards;

	UPROPERTY()
	TObjectPtr<ADoEPlayerState> FocusedPlayer;

	/** Set once the viewer picks a Territory with FocusTerritory; until then the camera follows their own. */
	bool bViewerChoseFocus = false;

	/** Where the camera's focus point is now, gliding towards GetFocusPoint. */
	FVector CurrentFocusPoint = FVector::ZeroVector;
};
