#include "GAS/DoEActionAbilities.h"

#include "AbilitySystemComponent.h"
#include "Data/DoETileDefinition.h"
#include "Game/DoEPlayerState.h"
#include "GAS/DoEActionEffects.h"
#include "GAS/DoEActionTargetData.h"
#include "GAS/DoEGameplayCues.h"
#include "GAS/DoEGameplayTags.h"
#include "Rules/DoEEconomy.h"
#include "Rules/DoEGreatPeople.h"
#include "Rules/DoEScoring.h"
#include "Rules/DoETechnologies.h"

using namespace DoE::Rules;

namespace
{
	bool HoldsAnyWare(const FStockpile& Stockpile)
	{
		for (int32 Slot = 1; Slot <= FStockpile::NumSlots; ++Slot)
		{
			if (!Stockpile.GetSlot(Slot).IsEmpty())
			{
				return true;
			}
		}
		return false;
	}

	/** Leaves Count pending actions like Action waiting in Player's turn (a Build Effect). */
	void GrantPendingActions(IDoEActionHost& Host, const ADoEPlayerState& Player, const FPendingAction& Action, int32 Count)
	{
		for (int32 Granted = 0; Granted < Count; ++Granted)
		{
			Host.GrantPendingAction(Player, Action);
		}
	}

	FAcquireRequest ToAcquireRequest(const FDoEActionTargetData& Data)
	{
		return FAcquireRequest{ Data.MarketSector, Data.MarketTile, Data.HoldingAreaSlot };
	}

	TOptional<EGreatPersonChoice> ToGreatPersonChoice(EDoEGreatPersonChoice Choice)
	{
		switch (Choice)
		{
		case EDoEGreatPersonChoice::Gold: return EGreatPersonChoice::Gold;
		case EDoEGreatPersonChoice::Population: return EGreatPersonChoice::Population;
		case EDoEGreatPersonChoice::Pantheon: return EGreatPersonChoice::Pantheon;
		case EDoEGreatPersonChoice::UseNow: return EGreatPersonChoice::UseNow;
		default: return {};
		}
	}

	FPurchaseRequest ToPurchaseRequest(const FDoEActionTargetData& Data)
	{
		return FPurchaseRequest{ Data.MarketTile, Data.HoldingAreaSlot };
	}

	FTradeRequest ToTradeRequest(const FDoEActionTargetData& Data)
	{
		return FTradeRequest{ Data.TradeFood, Data.TradeMaterials, Data.TradeLuxuries };
	}

	/** The definition and rules of the tile in the Build request's Holding Area slot, or the reason there are none. */
	struct FBuildTile
	{
		const UDoETileDefinition* Definition = nullptr;
		TOptional<FTileSpec> Spec;
		EDoEActionRejection Rejection = EDoEActionRejection::None;
	};

	FBuildTile FindBuildTile(const ADoEPlayerState& Player, const FDoEActionTargetData& Data)
	{
		FBuildTile Tile;
		const IDoEActionHost* Host = Player.GetActionHost();
		if (Host == nullptr || Player.GetTerritory() == nullptr)
		{
			Tile.Rejection = EDoEActionRejection::GameNotReady;
			return Tile;
		}
		const FName TileId = Player.GetHoldingArea().GetSlot(Data.HoldingAreaSlot);
		if (TileId.IsNone())
		{
			Tile.Rejection = EDoEActionRejection::EmptyHoldingAreaSlot;
			return Tile;
		}
		Tile.Definition = Host->FindTileDefinition(TileId);
		Tile.Spec = Tile.Definition ? Tile.Definition->ToTileSpec() : TOptional<FTileSpec>();
		if (!Tile.Spec.IsSet())
		{
			Tile.Rejection = EDoEActionRejection::UnknownTile;
		}
		return Tile;
	}

	/** What the action bonus Passives on the Player's Territory add to Action, taking the tile Taken (if any). */
	FPlayerStock FindActionBonus(const ADoEPlayerState& Player, EBonusAction Action, const FTileSpec* Taken = nullptr)
	{
		const IDoEActionHost& Host = *Player.GetActionHost();
		return ActionBonus(*Player.GetTerritory(), Action, Taken, [&Host](FName TileId) { return Host.FindTileSpec(TileId); });
	}

	/** Gives the Player what an action other than a Build gains, its Victory Points counted as the action's. */
	void ApplyActionGain(ADoEPlayerState& Player, const FPlayerStock& Gain)
	{
		DoE::GAS::ApplyStockChange(*Player.GetAbilitySystemComponent(), Gain);
		Player.RecordVictoryPoints(EDoEVictoryPointSource::Action, Gain.VictoryPoints);
	}
}

UDoEAcquireAbility::UDoEAcquireAbility()
{
	ActionEventTag = DoE::Tags::Event_Action_Acquire;
	LimitedActionKind = EPendingActionKind::LimitedAcquire;
	DieAdjustAction = EBonusAction::Acquire;
}

TOptional<FTileSpec> UDoEAcquireAbility::FindDieAdjustTarget(const ADoEPlayerState& Player, const FDoEActionTargetData& Data) const
{
	const IDoEActionHost* Host = Player.GetActionHost();
	return Host ? Host->FindTileSpec(ToAcquireRequest(Data).TileId) : TOptional<FTileSpec>();
}

EDoEActionRejection UDoEAcquireAbility::CheckAction(const ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue,
	FPlayerStock& InOutCost) const
{
	if (Player.IsBonusLapTurn())
	{
		// The Market is the whole table's Era resource: an extra turn must not take from it, not even with a Free Action.
		return ToActionRejection(EActionRejection::NoAcquireInBonusLap);
	}
	const IDoEActionHost* Host = Player.GetActionHost();
	if (Host == nullptr)
	{
		return EDoEActionRejection::GameNotReady;
	}
	const FAcquireRequest Request = ToAcquireRequest(Data);
	if (Data.bLimitedAction)
	{
		// The base found a limited Acquire left; the first one is the one spent, so its targets judge the tile.
		const FPendingAction Limited = Host->FindFirstPendingAction(Player, EPendingActionKind::LimitedAcquire).Get(FPendingAction());
		return ToActionRejection(CheckLimitedAcquire(Request, Host->GetMarketSector(Request.Sector), Player.GetHoldingArea(),
			Player.GetRuleModifiers(), Host->FindTileSpec(Request.TileId), Limited.Targets, Limited.ExcludedTraits));
	}
	const UDoETileDefinition* Tile = Host->FindTileDefinition(Request.TileId);
	const TOptional<ETileCategory> Category = Tile ? DoE::Data::ToRules(Tile->Category) : TOptional<ETileCategory>();
	return ToActionRejection(CheckAcquire(Request, DieValue, Host->GetMarketSector(Request.Sector), Player.GetHoldingArea(), Player.GetRuleModifiers(), Category));
}

void UDoEAcquireAbility::ApplyAction(ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue)
{
	const FAcquireRequest Request = ToAcquireRequest(Data);
	// CheckAction found the tile in the Sector, so taking it succeeds.
	IDoEActionHost& Host = *Player.GetActionHost();
	Host.TakeMarketTile(Request.Sector, Request.TileId);
	ApplyAcquire(Request, Player.GetMutableHoldingArea(), Player.GetRuleModifiers());
	const TOptional<FTileSpec> Taken = Host.FindTileSpec(Request.TileId);
	ApplyActionGain(Player, FindActionBonus(Player, EBonusAction::Acquire, Taken.GetPtrOrNull()));
}

UDoEBuildAbility::UDoEBuildAbility()
{
	ActionEventTag = DoE::Tags::Event_Action_Build;
	LimitedActionKind = EPendingActionKind::LimitedBuild;
	DieAdjustAction = EBonusAction::Build;
}

TOptional<FTileSpec> UDoEBuildAbility::FindDieAdjustTarget(const ADoEPlayerState& Player, const FDoEActionTargetData& Data) const
{
	return FindBuildTile(Player, Data).Spec;
}

EDoEActionRejection UDoEBuildAbility::CheckAction(const ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue,
	FPlayerStock& InOutCost) const
{
	if (Data.bLimitedAction)
	{
		// A limited Build skips the Tile Value condition and gives the tile the Tile Value the Player chose (ADR-0010).
		const EActionRejection TileValue = CheckLimitedBuildTileValue(Data.TileValue);
		return TileValue != EActionRejection::None ? ToActionRejection(TileValue) : CheckBuild(Player, Data, {}, InOutCost);
	}
	return CheckBuild(Player, Data, DieValue, InOutCost);
}

EDoEActionRejection UDoEBuildAbility::CheckBuild(const ADoEPlayerState& Player, const FDoEActionTargetData& Data, TOptional<int32> DieValue,
	FPlayerStock& InOutCost)
{
	const FBuildTile Tile = FindBuildTile(Player, Data);
	if (Tile.Rejection != EDoEActionRejection::None)
	{
		return Tile.Rejection;
	}
	const TOptional<FHex> Hex = Data.GetTargetHex();
	if (!Hex.IsSet())
	{
		return EDoEActionRejection::MissingActionData;
	}
	const IDoEActionHost& Host = *Player.GetActionHost();
	auto Lookup = [&Host](FName TileId) { return Host.FindTileSpec(TileId); };
	// A limited Build (no die value) skips only the Tile Value condition (ADR-0010).
	const EActionRejection Placement = DieValue.IsSet()
		? CheckBuildPlacement(*Player.GetTerritory(), Hex.GetValue(), Tile.Spec.GetValue(), DieValue.GetValue(), Player.GetRuleModifiers(), Lookup)
		: CheckLimitedBuildPlacement(*Player.GetTerritory(), Hex.GetValue(), Tile.Spec.GetValue(), Player.GetRuleModifiers(), Lookup);
	if (Placement != EActionRejection::None)
	{
		return ToActionRejection(Placement);
	}
	if (Tile.Spec->bTakesStorehouseSector)
	{
		// A learned Technology may send the Ship to the Sectors after the chosen one too: their Wares come together.
		TArray<FWare> Taken;
		for (const int32 Sector : ShipStorehouseSectors(Data.StorehouseSector, Player.GetRuleModifiers().ExtraStorehouseSectors))
		{
			Taken.Append(Player.GetActionHost()->GetStorehouseSector(Sector));
		}
		const EActionRejection Take = CheckStorehouseTake(Data.StorehouseSector, Taken, Player.GetStockpile(), Data.KeptWareTypes);
		if (Take != EActionRejection::None)
		{
			return ToActionRejection(Take);
		}
	}

	FPlayerStock TileCost;
	TileCost.Resources = Tile.Spec->Cost;
	InOutCost = InOutCost + TileCost;
	return EDoEActionRejection::None;
}

void UDoEBuildAbility::ApplyAction(ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue)
{
	const FBuildTile Tile = FindBuildTile(Player, Data);
	const FHex Hex = Data.GetTargetHex().GetValue();
	FTerritory& Territory = *Player.GetMutableTerritory();
	Player.GetMutableHoldingArea().Remove(Data.HoldingAreaSlot);
	// A tile Built on an Upgrade mark is placed upgraded (FTerritory::PlaceTile).
	IDoEActionHost& Host = *Player.GetActionHost();
	auto Lookup = [&Host](FName TileId) { return Host.FindTileSpec(TileId); };
	// Learned Technologies may add Science per tile too.
	const FRuleModifiers Modifiers = Player.GetRuleModifiers();
	const int32 ScienceBefore = TerritoryScience(Territory, Lookup, Modifiers);
	// Found before the tile is placed: its own action bonus applies from the next action on.
	const FPlayerStock Bonus = FindActionBonus(Player, EBonusAction::Build, Tile.Spec.GetPtrOrNull());
	// A limited Build reads no die: the tile takes the Tile Value the Player chose.
	Territory.PlaceTile(Hex, FPlacedTile(Tile.Spec->TileId, Tile.Spec->Category, Data.bLimitedAction ? Data.TileValue : DieValue));
	// Each Science threshold reached leaves a Technology to choose in this turn, unless none can be learned (ADR-0009).
	const int32 ThresholdsReached = CountScienceThresholdsReached(ScienceBefore, TerritoryScience(Territory, Lookup, Modifiers));
	if (ThresholdsReached > 0 && !FindChoosableTechnologies(Host.GetTechnologySpecs(), Player.GetLearnedTechnologies(), Host.GetEra()).IsEmpty())
	{
		Host.GrantTechnologyChoices(Player, ThresholdsReached);
	}

	if (Tile.Spec->UpgradeMarks > 0)
	{
		PlaceUpgradeMarks(Territory, Hex, Tile.Spec->UpgradeMarks, Host.GetTileSpecs(), Host.GetGameRandom());
	}

	// Score before the Leader moves onto the new tile: the Leader bonus is for Building next to where it stood.
	const FScoringRules& Rules = Host.GetScoringRules();
	FPlayerStock Gained = Bonus;
	Gained.Resources += Tile.Spec->BuildEffect;
	// Adds to what the Build gains and to the breakdown by source at once, so the two cannot differ.
	const auto GainVictoryPoints = [&Player, &Gained](EDoEVictoryPointSource Source, int32 Amount)
	{
		Gained.VictoryPoints += Amount;
		Player.RecordVictoryPoints(Source, Amount);
	};
	Gained.VictoryPoints = 0;
	GainVictoryPoints(EDoEVictoryPointSource::Action, Bonus.VictoryPoints);
	GainVictoryPoints(EDoEVictoryPointSource::Build, BuildVictoryPoints(Territory, Hex, Tile.Spec.GetValue(),
		[&Host](FName TileId) { return Host.FindTileSpec(TileId); }, Rules));
	const TArray<FHex> CompletedCities = FindCitiesCompletedBy(Territory, Hex);
	const int32 NumCityCompletions = CompletedCities.Num();
	if (NumCityCompletions > 0)
	{
		// The Era Pioneer bonus is per Player and Era, so one record covers every City Completion of this Build.
		GainVictoryPoints(EDoEVictoryPointSource::CityCompletion, NumCityCompletions * CityCompletionVictoryPoints(Host.GetEra(), Rules));
		GainVictoryPoints(EDoEVictoryPointSource::EraPioneer, Host.RecordCityCompletion(Player.GetPlayerId()));
		for (const FHex& Settlement : CompletedCities)
		{
			Gained = Gained + CityCompletionTerrainBonus(Territory, Settlement);
		}
		Host.EarnGreatPeople(Player, NumCityCompletions);
	}
	Territory.MoveLeader(Hex);

	UAbilitySystemComponent& Asc = *Player.GetAbilitySystemComponent();
	DoE::GAS::ApplyStockChange(Asc, Gained);
	GrantPendingActions(Host, Player, { EPendingActionKind::FreeAction }, Tile.Spec->FreeActions);
	// A limited Build with nothing to Build is lost when the turn would end (ADoEGameMode::DropUntakeableLimitedActions).
	GrantPendingActions(Host, Player, { EPendingActionKind::LimitedBuild }, Tile.Spec->LimitedBuilds);
	if (!Tile.Spec->LimitedAcquireTargets.IsEmpty())
	{
		// The host drops it if the Market holds nothing it may take, or in a Bonus Lap turn.
		Host.GrantPendingAction(Player, FPendingAction{ EPendingActionKind::LimitedAcquire, Tile.Spec->LimitedAcquireTargets,
			Tile.Spec->LimitedAcquireExcludedTraits });
	}
	if (Tile.Spec->bAdvancesOnPlayOrderTrack)
	{
		// Turn state, not a GameplayEffect (ADR-0005, ADR-0007).
		Host.AdvanceOnPlayOrderTrack(Player, /*bKeepOnTop=*/false);
	}
	if (Tile.Spec->bTakesStorehouseSector)
	{
		// CheckAction found the kept kinds valid, so the Stockpile takes the Sector, dropping every other kind.
		TArray<FWare> Taken;
		for (const int32 Sector : ShipStorehouseSectors(Data.StorehouseSector, Player.GetRuleModifiers().ExtraStorehouseSectors))
		{
			Taken.Append(Host.TakeStorehouseSector(Sector));
		}
		Player.GetMutableStockpile().Take(Taken, Data.KeptWareTypes);
	}
	// A limited Sell with no Ware to sell is lost at once (ADR-0010). Granted after a Ship's Wares arrive.
	if (HoldsAnyWare(Player.GetStockpile()))
	{
		GrantPendingActions(Host, Player, { EPendingActionKind::LimitedSell }, Tile.Spec->LimitedSells);
	}
	Player.ExecuteTerritoryCue(DoE::Tags::GameplayCue_Tile_Built, DoE::GAS::MakeHexCueParameters(Hex, Tile.Definition));
	for (const FHex& Settlement : CompletedCities)
	{
		Player.ExecuteTerritoryCue(DoE::Tags::GameplayCue_City_Completed,
			DoE::GAS::MakeHexCueParameters(Settlement, Host.FindTileDefinition(Territory.GetTile(Settlement)->TileId)));
	}
	const int32 VictoryPointsBeforeEffects = DoE::GAS::GetStock(Asc).VictoryPoints;
	for (const TSubclassOf<UGameplayEffect>& Effect : Tile.Definition->OnBuildEffects)
	{
		if (Effect)
		{
			Asc.ApplyGameplayEffectToSelf(Effect->GetDefaultObject<UGameplayEffect>(), 1.f, Asc.MakeEffectContext());
		}
	}
	// A Build Effect GameplayEffect may change any attribute, Victory Points included.
	Player.RecordVictoryPoints(EDoEVictoryPointSource::Build, DoE::GAS::GetStock(Asc).VictoryPoints - VictoryPointsBeforeEffects);
}

UDoETradeAbility::UDoETradeAbility()
{
	ActionEventTag = DoE::Tags::Event_Action_Trade;
	DieAdjustAction = EBonusAction::Trade;
}

EDoEActionRejection UDoETradeAbility::CheckAction(const ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue,
	FPlayerStock& InOutCost) const
{
	const FTradeRequest Request = ToTradeRequest(Data);
	const EActionRejection Rejection = CheckTrade(Request, DieValue);
	if (Rejection == EActionRejection::None)
	{
		InOutCost = InOutCost + TradeCost(Request);
	}
	return ToActionRejection(Rejection);
}

void UDoETradeAbility::ApplyAction(ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue)
{
	ApplyActionGain(Player, TradeGain(ToTradeRequest(Data)) + FindActionBonus(Player, EBonusAction::Trade));
}

UDoEGrowAbility::UDoEGrowAbility()
{
	ActionEventTag = DoE::Tags::Event_Action_Grow;
	bUsesDieValue = false;
}

EDoEActionRejection UDoEGrowAbility::CheckAction(const ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue,
	FPlayerStock& InOutCost) const
{
	const EActionRejection Rejection = CheckGrow(Data.GrowFood);
	if (Rejection == EActionRejection::None)
	{
		InOutCost = InOutCost + GrowCost(Data.GrowFood);
	}
	return ToActionRejection(Rejection);
}

void UDoEGrowAbility::ApplyAction(ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue)
{
	ApplyActionGain(Player, GrowGain(Data.GrowFood) + FindActionBonus(Player, EBonusAction::Grow));
}

UDoEClaimGoldenAgeAbility::UDoEClaimGoldenAgeAbility()
{
	ActionEventTag = DoE::Tags::Event_Action_ClaimGoldenAge;
	ActivationRequiredTags.AddTag(DoE::Tags::State_GoldenAge_Pending);
	bSpendsActionDie = false;
	bAllowedDuringGoldenAgeChoice = true;
}

EDoEActionRejection UDoEClaimGoldenAgeAbility::CheckAction(const ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue,
	FPlayerStock& InOutCost) const
{
	if (Data.HasDieAdjustment())
	{
		// Paying to adjust a die for a claim that uses none is never what the Player meant.
		return EDoEActionRejection::InvalidDieAdjustment;
	}
	const bool bValidChoice = Data.GoldenAgeChoice == EDoEGoldenAgeChoice::Gold || Data.GoldenAgeChoice == EDoEGoldenAgeChoice::BonusLap;
	return bValidChoice ? EDoEActionRejection::None : EDoEActionRejection::InvalidGoldenAgeChoice;
}

void UDoEClaimGoldenAgeAbility::ApplyAction(ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue)
{
	Player.SetStateTag(DoE::Tags::State_GoldenAge_Pending, false);
	if (Data.GoldenAgeChoice == EDoEGoldenAgeChoice::Gold)
	{
		DoE::GAS::ApplyStockChange(*Player.GetAbilitySystemComponent(), GoldenAgeGoldGain());
	}
	else
	{
		Player.SetStateTag(DoE::Tags::State_GoldenAge_BonusLap, true);
	}
}

UDoEDeclinePendingActionAbility::UDoEDeclinePendingActionAbility()
{
	ActionEventTag = DoE::Tags::Event_Action_DeclinePendingAction;
	bSpendsActionDie = false;
}

EDoEActionRejection UDoEDeclinePendingActionAbility::CheckAction(const ADoEPlayerState& Player, const FDoEActionTargetData& Data,
	int32 DieValue, FPlayerStock& InOutCost) const
{
	const IDoEActionHost* Host = Player.GetActionHost();
	if (Host == nullptr)
	{
		return EDoEActionRejection::GameNotReady;
	}
	if (Data.HasDieAdjustment())
	{
		// Paying to adjust a die for an action not taken is never what the Player meant.
		return EDoEActionRejection::InvalidDieAdjustment;
	}
	if (Host->CountPendingActions(Player, DoE::Data::ToRules(Data.DeclinedAction)) > 0)
	{
		return EDoEActionRejection::None;
	}
	return ToActionRejection(Data.DeclinedAction == EDoEPendingActionKind::FreeAction ? EActionRejection::NoFreeAction
		: EActionRejection::NoLimitedAction);
}

void UDoEDeclinePendingActionAbility::ApplyAction(ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue)
{
	// CheckAction found a pending action of the kind left, so spending it succeeds.
	Player.GetActionHost()->SpendPendingAction(Player, DoE::Data::ToRules(Data.DeclinedAction));
}

UDoEChooseGreatPersonAbility::UDoEChooseGreatPersonAbility()
{
	ActionEventTag = DoE::Tags::Event_Action_ChooseGreatPerson;
	bSpendsActionDie = false;
	bAllowedDuringGreatPersonChoice = true;
	// A Great Person earned by the same Build is chosen for first.
	bAllowedDuringTechnologyChoice = true;
}

EDoEActionRejection UDoEChooseGreatPersonAbility::CheckAction(const ADoEPlayerState& Player, const FDoEActionTargetData& Data,
	int32 DieValue, FPlayerStock& InOutCost) const
{
	const IDoEActionHost* Host = Player.GetActionHost();
	if (Host == nullptr)
	{
		return EDoEActionRejection::GameNotReady;
	}
	if (Data.HasDieAdjustment())
	{
		// Paying to adjust a die for a choice that uses none is never what the Player meant.
		return EDoEActionRejection::InvalidDieAdjustment;
	}
	const FName GreatPersonId = Host->GetGreatPersonToChoose(Player);
	TOptional<FTileSpec> GreatPerson;
	if (!GreatPersonId.IsNone())
	{
		// The GameMode checked every Great Person's definition when the game started, so this finds one.
		GreatPerson = Host->FindTileSpec(GreatPersonId);
		if (!GreatPerson.IsSet())
		{
			return EDoEActionRejection::UnknownTile;
		}
	}
	return ToActionRejection(CheckGreatPersonChoice(GreatPerson.GetPtrOrNull(), ToGreatPersonChoice(Data.GreatPersonChoice),
		Player.GetPantheon()));
}

void UDoEChooseGreatPersonAbility::ApplyAction(ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue)
{
	IDoEActionHost& Host = *Player.GetActionHost();
	const FName GreatPersonId = Host.GetGreatPersonToChoose(Player);
	const EGreatPersonChoice Choice = ToGreatPersonChoice(Data.GreatPersonChoice).GetValue();
	// CheckAction found a choice left, its valid definition, a choice made and, to keep it, room in the Pantheon, so all of these succeed.
	const UDoETileDefinition& Definition = *Host.FindTileDefinition(GreatPersonId);
	Host.ResolveGreatPersonChoice(Player);
	if (Choice == EGreatPersonChoice::Pantheon)
	{
		// Its Passive applies from here on, to the rest of this turn's Free Actions too (GetRuleModifiers).
		Player.KeepInPantheon(GreatPersonId, Definition.GreatPersonPassive);
	}
	else if (Choice == EGreatPersonChoice::UseNow && Definition.GreatPersonOneShot == EDoEGreatPersonOneShot::AdvanceAndKeepOnTop)
	{
		// Using it takes it out of the game: it was already out of the pool.
		// Turn state, not a GameplayEffect (ADR-0005, ADR-0007).
		Host.AdvanceOnPlayOrderTrack(Player, /*bKeepOnTop=*/true);
	}
	DoE::GAS::ApplyStockChange(*Player.GetAbilitySystemComponent(), GreatPersonGain(Choice, Host.GetGreatPersonRules()));
}

UDoEChooseTechnologyAbility::UDoEChooseTechnologyAbility()
{
	ActionEventTag = DoE::Tags::Event_Action_ChooseTechnology;
	bSpendsActionDie = false;
	bAllowedDuringTechnologyChoice = true;
}

EDoEActionRejection UDoEChooseTechnologyAbility::CheckAction(const ADoEPlayerState& Player, const FDoEActionTargetData& Data,
	int32 DieValue, FPlayerStock& InOutCost) const
{
	const IDoEActionHost* Host = Player.GetActionHost();
	if (Host == nullptr)
	{
		return EDoEActionRejection::GameNotReady;
	}
	if (Data.HasDieAdjustment())
	{
		// Paying to adjust a die for a choice that uses none is never what the Player meant.
		return EDoEActionRejection::InvalidDieAdjustment;
	}
	if (Host->GetTechnologyChoicesLeft(Player) <= 0)
	{
		return ToActionRejection(EActionRejection::NoTechnologyChoice);
	}
	return ToActionRejection(CheckTechnologyChoice(Data.TechnologyId, Host->GetTechnologySpecs(), Player.GetLearnedTechnologies(), Host->GetEra()));
}

void UDoEChooseTechnologyAbility::ApplyAction(ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue)
{
	IDoEActionHost& Host = *Player.GetActionHost();
	auto Lookup = [&Host](FName TileId) { return Host.FindTileSpec(TileId); };
	const int32 ScienceBefore = TerritoryScience(*Player.GetTerritory(), Lookup, Player.GetRuleModifiers());
	// CheckAction found a choice left and a Technology that can be learned, so learning it succeeds. Its effect applies
	// from here on (GetRuleModifiers).
	const UDoETechnologyDefinition* Definition = Host.FindTechnologyDefinition(Data.TechnologyId);
	Player.LearnTechnology(Data.TechnologyId, Definition ? Definition->Effect : FDoETechnologyEffect());
	Host.ResolveTechnologyChoice(Player);
	// A Technology that adds Science may itself reach the next threshold, which leaves one more choice.
	Host.GrantTechnologyChoices(Player, CountScienceThresholdsReached(ScienceBefore,
		TerritoryScience(*Player.GetTerritory(), Lookup, Player.GetRuleModifiers())));
	// Its Science and Military show in the published totals.
	Player.PublishPlayerMirrors();
	if (FindChoosableTechnologies(Host.GetTechnologySpecs(), Player.GetLearnedTechnologies(), Host.GetEra()).IsEmpty())
	{
		// Nothing is left to learn now, so the choices left are skipped rather than waited for.
		Host.DropTechnologyChoices(Player);
	}
}

UDoEPurchaseAbility::UDoEPurchaseAbility()
{
	ActionEventTag = DoE::Tags::Event_Action_Purchase;
	bSpendsActionDie = false;
	bAffectsTurn = false;
}

EDoEActionRejection UDoEPurchaseAbility::CheckAction(const ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue,
	FPlayerStock& InOutCost) const
{
	const IDoEActionHost* Host = Player.GetActionHost();
	if (Host == nullptr)
	{
		return EDoEActionRejection::GameNotReady;
	}
	if (Data.HasDieAdjustment())
	{
		// Paying to adjust a die for a Purchase that uses none is never what the Player meant.
		return EDoEActionRejection::InvalidDieAdjustment;
	}
	const EActionRejection Rejection = CheckPurchase(ToPurchaseRequest(Data), Host->HasPurchasedThisRound(Player), Host->GetBlackMarket(),
		Player.GetHoldingArea(), Player.GetRuleModifiers());
	if (Rejection == EActionRejection::None)
	{
		InOutCost = InOutCost + PurchaseCost();
	}
	return ToActionRejection(Rejection);
}

void UDoEPurchaseAbility::ApplyAction(ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue)
{
	const FPurchaseRequest Request = ToPurchaseRequest(Data);
	// CheckAction found the tile in the Black Market and no Purchase yet this Round, so taking it succeeds.
	Player.GetActionHost()->TakeBlackMarketTile(Player, Request.TileId);
	ApplyPurchase(Request, Player.GetMutableHoldingArea(), Player.GetRuleModifiers());
}

UDoESellAbility::UDoESellAbility()
{
	ActionEventTag = DoE::Tags::Event_Action_Sell;
	FreeActionRejection = EActionRejection::NoSellAsFreeAction;
	LimitedActionKind = EPendingActionKind::LimitedSell;
}

EDoEActionRejection UDoESellAbility::CheckAction(const ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue,
	FPlayerStock& InOutCost) const
{
	if (Player.GetActionHost() == nullptr)
	{
		return EDoEActionRejection::GameNotReady;
	}
	// A limited Sell sells a held kind whatever its number (ADR-0010).
	return ToActionRejection(Data.bLimitedAction ? CheckLimitedSell(Player.GetStockpile(), Data.SoldWareKind)
		: CheckSell(DieValue, Player.GetStockpile(), Data.SoldWareKind));
}

void UDoESellAbility::ApplyAction(ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue)
{
	const int32 NumWares = Player.GetMutableStockpile().TakeKind(Data.SoldWareKind);
	Player.RecordSell(Data.SoldWareKind, NumWares);
	ApplyActionGain(Player,
		SellGain(NumWares, Player.GetActionHost()->GetSellVictoryPointsPerWare()) + FindActionBonus(Player, EBonusAction::Sell));
}

UDoEChopAbility::UDoEChopAbility()
{
	ActionEventTag = DoE::Tags::Event_Action_Chop;
	FreeActionRejection = EActionRejection::NoChopAsFreeAction;
}

EDoEActionRejection UDoEChopAbility::CheckAction(const ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue,
	FPlayerStock& InOutCost) const
{
	if (Player.GetTerritory() == nullptr)
	{
		return EDoEActionRejection::GameNotReady;
	}
	const TOptional<FHex> Hex = Data.GetTargetHex();
	if (!Hex.IsSet())
	{
		return EDoEActionRejection::MissingActionData;
	}
	return ToActionRejection(CheckChop(*Player.GetTerritory(), Hex.GetValue(), DieValue));
}

void UDoEChopAbility::ApplyAction(ADoEPlayerState& Player, const FDoEActionTargetData& Data, int32 DieValue)
{
	// CheckAction found a Forest there, so clearing it succeeds. The Leader stays: it stands on the latest Build.
	Player.GetMutableTerritory()->ChopForest(Data.GetTargetHex().GetValue());
	DoE::GAS::ApplyStockChange(*Player.GetAbilitySystemComponent(), ChopGain(Player.GetRuleModifiers().ChopExtraMaterials));
}

EDoEActionRejection DoE::GAS::CheckFreeActionPays(const FGameplayTag& ActionEventTag)
{
	for (const TSubclassOf<UDoEActionAbility>& AbilityClass : GetActionAbilityClasses())
	{
		const UDoEActionAbility* Ability = AbilityClass ? AbilityClass->GetDefaultObject<UDoEActionAbility>() : nullptr;
		if (Ability && Ability->GetActionEventTag() == ActionEventTag)
		{
			return ToActionRejection(Ability->CheckFreeActionPays());
		}
	}
	return ToActionRejection(EActionRejection::NotAFreeAction);
}

TArray<TSubclassOf<UDoEActionAbility>> DoE::GAS::GetActionAbilityClasses()
{
	return { UDoEAcquireAbility::StaticClass(), UDoEBuildAbility::StaticClass(), UDoETradeAbility::StaticClass(),
		UDoEGrowAbility::StaticClass(), UDoEClaimGoldenAgeAbility::StaticClass(), UDoEDeclinePendingActionAbility::StaticClass(),
		UDoEChooseGreatPersonAbility::StaticClass(), UDoEPurchaseAbility::StaticClass(),
		UDoESellAbility::StaticClass(), UDoEChopAbility::StaticClass(), UDoEChooseTechnologyAbility::StaticClass() };
}
