#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Game/DoEReplicatedTypes.h"
#include "DoEHudWidget.generated.h"

class ADoEGameState;
class ADoEPlayerState;
class UDoEBarbarianDefinition;
class UHorizontalBox;
class UTextBlock;

DECLARE_MULTICAST_DELEGATE_OneParam(FDoEOnHoldingAreaSlotPicked, int32 /*Slot*/);
DECLARE_DELEGATE_OneParam(FDoEOnHoldingSlotButtonClicked, int32 /*Slot*/);

/** One Holding Area slot in the UDoEHudWidget: a button that reports its slot number (from 1) when clicked. */
UCLASS()
class DYNASTYOFERAS_API UDoEHoldingSlotButton : public UButton
{
	GENERATED_BODY()

public:
	void SetSlot(int32 InSlotIndex);
	int32 GetSlot() const { return SlotIndex; }

	FDoEOnHoldingSlotButtonClicked OnSlotClicked;

private:
	UFUNCTION()
	void HandleClicked();

	int32 SlotIndex = 0;
};

/** A value of the viewer's own the HUD shows. */
UENUM(BlueprintType)
enum class EDoEHudStat : uint8
{
	Food,
	Materials,
	Luxuries,
	Gold,
	Population,
	VictoryPoints,
};

/**
 * The always-on HUD (#128): the seconds left in the current turn, whoever's it is, and the viewer's own Holding Area,
 * resources, Gold, Population, Victory Points, Military, Science left to the next Technology and learned Technologies. The viewer is the owning player's ADoEPlayerState, never another
 * Player's. A Holding Area slot shows its tile's DisplayName; a click on one goes out on OnHoldingAreaSlotPicked for the
 * action composer, and the slot the composer has chosen is drawn in ChosenHoldingSlotColor. It follows those values as
 * they change and shows the current ones as soon as it finds the viewer, so a late or returning player sees them at once. It works as a plain C++
 * widget; a Widget Blueprint child may lay it out itself with the BindWidgetOptional slots below.
 */
UCLASS(Blueprintable)
class DYNASTYOFERAS_API UDoEHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** The value shown for Stat; 0 while there is no viewer. */
	UFUNCTION(BlueprintPure, Category = "HUD")
	int32 GetShownStat(EDoEHudStat Stat) const;

	/**
	 * Whole seconds left in the current turn, rounded up, from the turn deadline (ADoEGameState::GetTurnSecondsRemaining);
	 * 0 when no turn is running. The same for every Player, whoever's turn it is.
	 */
	UFUNCTION(BlueprintPure, Category = "HUD")
	int32 GetShownTurnSeconds() const;

	/** The text drawn for the turn timer. */
	UFUNCTION(BlueprintPure, Category = "HUD")
	FText GetTurnTimerText() const;

	/** The text drawn for Stat. */
	UFUNCTION(BlueprintPure, Category = "HUD")
	FText GetStatText(EDoEHudStat Stat) const;

	/** The viewer's Military as shown (ADoEPlayerState::GetMilitary); 0 while there is no viewer. */
	UFUNCTION(BlueprintPure, Category = "HUD")
	int32 GetShownMilitary() const { return ShownMilitary; }

	/** The text drawn for the viewer's Military. */
	UFUNCTION(BlueprintPure, Category = "HUD")
	FText GetMilitaryText() const;

	/**
	 * The text drawn for this Era's Barbarian card (FDoEGameProgress::BarbarianCard): its name and what the Players with
	 * the lowest Military lose when the Era ends. Empty while the Era has none.
	 */
	UFUNCTION(BlueprintPure, Category = "HUD")
	FText GetBarbarianCardText() const;

	/**
	 * The notice drawn for the last Barbarian strike (ADoEGameState::GetBarbarianStrike): the card and who lost what.
	 * Empty before any strike.
	 */
	UFUNCTION(BlueprintPure, Category = "HUD")
	FText GetBarbarianStrikeText() const;

	/** The Korean text for a Barbarian loss, such as "자재 2, 승점 3": each nonzero part. */
	static FText FormatBarbarianLoss(int32 Gold, int32 Food, int32 Materials, int32 Luxuries, int32 VictoryPoints);

	/** The name shown for a Barbarian card: its DisplayName, or its id when it has none. */
	static FText GetBarbarianDisplayName(const UDoEBarbarianDefinition& Card);
	/** The Technologies the viewer has learned, as shown (ADR-0009), in the order learned. */
	UFUNCTION(BlueprintPure, Category = "HUD")
	const TArray<FName>& GetShownTechnologies() const { return ShownTechnologies; }

	/** The text drawn for the viewer's learned Technologies, by name. */
	UFUNCTION(BlueprintPure, Category = "HUD")
	FText GetTechnologiesText() const;

	/** The Science the viewer still needs for their next Technology (DoE::Rules::ScienceToNextThreshold); 0 past the last threshold. */
	UFUNCTION(BlueprintPure, Category = "HUD")
	int32 GetShownScienceToNext() const { return ShownScienceToNext; }

	/** The text drawn for the viewer's Science and what is left to their next Technology. */
	UFUNCTION(BlueprintPure, Category = "HUD")
	FText GetScienceText() const;

	/** The attribute Stat shows. */
	static FGameplayAttribute GetStatAttribute(EDoEHudStat Stat);

	/** The Korean String Table format for Stat, with {Value}. */
	static FText GetStatFormat(EDoEHudStat Stat);

	/** The text for Key in the HUD's Korean String Table (Content/Localization/StringTables/Hud.csv). */
	static FText FromHudStringTable(const TCHAR* Key);

	/** How many Holding Area slots the HUD shows: the viewer's Holding Area size; 0 while there is no viewer. */
	UFUNCTION(BlueprintPure, Category = "HUD")
	int32 GetShownHoldingAreaSlotCount() const { return ShownHoldingArea.Num(); }

	/** The tile id shown in Holding Area slot SlotIndex (from 1); None for an empty slot or one the Holding Area lacks. */
	UFUNCTION(BlueprintPure, Category = "HUD")
	FName GetShownHoldingAreaTile(int32 SlotIndex) const;

	/** The text drawn on Holding Area slot SlotIndex (from 1); empty for a slot the HUD does not draw. */
	UFUNCTION(BlueprintPure, Category = "HUD")
	FText GetHoldingAreaSlotText(int32 SlotIndex) const;

	/** What a click on Holding Area slot SlotIndex (from 1) does: reports it on OnHoldingAreaSlotPicked. Ignores a slot the HUD does not show. */
	UFUNCTION(BlueprintCallable, Category = "HUD")
	void ClickHoldingAreaSlot(int32 SlotIndex);

	/** Draws Holding Area slot SlotIndex (from 1) as the action composer's chosen slot, and no other; 0 draws none chosen. */
	UFUNCTION(BlueprintCallable, Category = "HUD")
	void SetChosenHoldingAreaSlot(int32 SlotIndex);

	/** The Holding Area slot drawn as chosen (from 1); 0 for none. */
	UFUNCTION(BlueprintPure, Category = "HUD")
	int32 GetChosenHoldingAreaSlot() const { return ChosenHoldingAreaSlot; }

	/** The background color of Holding Area slot SlotIndex's button (from 1); transparent for a slot the HUD does not draw. */
	FLinearColor GetHoldingAreaSlotColor(int32 SlotIndex) const;

	/** How many Stockpile slots the HUD shows: DoE::Rules::FStockpile::NumSlots once it has a viewer; 0 before. */
	UFUNCTION(BlueprintPure, Category = "HUD")
	int32 GetShownStockpileSlotCount() const { return ShownStockpile.Num(); }

	/** The viewer's Stockpile slot SlotIndex (from 1) as shown; an empty slot for one the HUD does not show. */
	UFUNCTION(BlueprintPure, Category = "HUD")
	FDoEStockpileSlot GetShownStockpileSlot(int32 SlotIndex) const;

	/** The text drawn for Stockpile slot SlotIndex (from 1): its Ware kind, number and count; empty for a slot the HUD does not draw. */
	UFUNCTION(BlueprintPure, Category = "HUD")
	FText GetStockpileSlotText(int32 SlotIndex) const;

	/** The Korean text for Stockpile slot SlotIndex (from 1) holding Slot, naming its Ware kind as WorldContext's game names it. */
	static FText FormatStockpileSlot(const UObject* WorldContext, int32 SlotIndex, const FDoEStockpileSlot& Slot);

	/**
	 * The Korean text for a Ware kind as every panel and the board show it: its name as WorldContext's game names it and
	 * its number, then how many when Count is above 0.
	 */
	static FText FormatWare(const UObject* WorldContext, FName WareType, int32 Number, int32 Count = 0);

	/** The name shown for TileId: its definition's DisplayName, or the id itself when it has none or is not known. */
	FText GetTileDisplayName(FName TileId) const;

	/** A Holding Area slot was clicked, with its number from 1. The action composer listens to pick the slot for a Build or a discard. */
	FDoEOnHoldingAreaSlotPicked OnHoldingAreaSlotPicked;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Optional in a Widget Blueprint child; the C++ widget builds its own. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TurnTimerText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> FoodText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> MaterialsText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> LuxuriesText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> GoldText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> PopulationText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> VictoryPointsText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> MilitaryText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> BarbarianCardText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> BarbarianStrikeText;
	TObjectPtr<UTextBlock> ScienceText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TechnologiesText;

	/** Optional in a Widget Blueprint child; the HUD fills it with one button per Holding Area slot. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UHorizontalBox> HoldingAreaBox;

	/** Optional in a Widget Blueprint child; the HUD fills it with one text per Stockpile slot (#142). */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UHorizontalBox> StockpileBox;

private:
	UFUNCTION()
	void HandleHoldingAreaChanged(ADoEPlayerState* Player);

	UFUNCTION()
	void HandleStockpileChanged(ADoEPlayerState* Player);

	UFUNCTION()
	void HandleTerritoryChanged(ADoEPlayerState* Player);

	UFUNCTION()
	void HandleProgressChanged();

	UFUNCTION()
	void HandleBarbariansStruck();

	/** Follows the GameState's Barbarian card and strikes; true once it does. */
	bool TryBindGameState();

	/** Draws this Era's Barbarian card and the last strike from the GameState. */
	void RefreshBarbarians();

	UPROPERTY()
	TObjectPtr<ADoEGameState> BoundGameState;

	/** Reads the viewer's Military into the HUD. */
	void RefreshMilitary();

	int32 ShownMilitary = 0;

	UFUNCTION()
	void HandleTechnologiesChanged(ADoEPlayerState* Player);

	/** Reads the viewer's Science and learned Technologies into the HUD. */
	void RefreshTechnologies();

	TArray<FName> ShownTechnologies;
	int32 ShownScienceToNext = 0;

	/** Reads the viewer's Stockpile into the HUD, one text per slot. */
	void RefreshStockpile();

	/** The viewer's Stockpile slots as shown, slot 1 first. */
	TArray<FDoEStockpileSlot> ShownStockpile;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> StockpileTexts;

	/** Reads the viewer's Holding Area into the HUD, one button per slot. */
	void RefreshHoldingArea();

	/** Colors each Holding Area slot button by whether it is the chosen one. */
	void RefreshChosenHoldingAreaSlot();

	/** The Holding Area slot drawn as chosen (from 1); 0 for none. */
	int32 ChosenHoldingAreaSlot = 0;

	static constexpr int32 NumStats = static_cast<int32>(EDoEHudStat::VictoryPoints) + 1;

	/** Finds the viewer's Player and follows their values; true once following them. */
	bool TryBindViewer();
	void UnbindViewer();

	/** Reads the viewer's values into the HUD. */
	void RefreshStats();

	/** Draws the seconds left in the turn; the HUD calls it every frame, since time passes without an event. */
	void RefreshTurnTimer();

	/** The seconds the timer text was last drawn with; INDEX_NONE before it is first drawn. */
	int32 DrawnTurnSeconds = INDEX_NONE;

	UTextBlock* GetStatTextBlock(EDoEHudStat Stat) const;

	UPROPERTY()
	TObjectPtr<ADoEPlayerState> Viewer;

	int32 ShownStats[NumStats] = {};

	/** The tile id in each shown Holding Area slot, slot 1 first. */
	TArray<FName> ShownHoldingArea;

	UPROPERTY()
	TArray<TObjectPtr<UDoEHoldingSlotButton>> HoldingSlotButtons;

	TArray<TPair<FGameplayAttribute, FDelegateHandle>> StatHandles;
};
