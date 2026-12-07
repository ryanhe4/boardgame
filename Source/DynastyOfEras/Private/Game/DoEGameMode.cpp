#include "Game/DoEGameMode.h"

#include "AbilitySystemComponent.h"
#include "Data/DoEBarbarianDefinition.h"
#include "Data/DoEEraDefinition.h"
#include "Data/DoEGameRulesDefinition.h"
#include "Data/DoEPlayerColorsDefinition.h"
#include "Data/DoEScoringDefinition.h"
#include "Data/DoETechnologyDefinition.h"
#include "Data/DoETerritoryMapDefinition.h"
#include "Data/DoETileDefinition.h"
#include "Data/DoEWareDefinition.h"
#include "DynastyOfEras.h"
#include "Game/DoEGameState.h"
#include "Game/DoEPlayerController.h"
#include "Game/DoEPlayerState.h"
#include "GAS/DoEActionEffects.h"
#include "GAS/DoEActionTargetData.h"
#include "GAS/DoEAttributeSet.h"
#include "GAS/DoEGameScoring.h"
#include "GAS/DoEGameplayTags.h"
#include "Rules/DoEActions.h"
#include "Rules/DoEEconomy.h"
#include "Rules/DoETechnologies.h"

using namespace DoE::Rules;

ADoEGameMode::ADoEGameMode()
{
	PlayerControllerClass = ADoEPlayerController::StaticClass();
	PlayerStateClass = ADoEPlayerState::StaticClass();
	GameStateClass = ADoEGameState::StaticClass();
	// Players need no pawn: each PlayerController views the board through its ADoEBoardView (#78).
	DefaultPawnClass = nullptr;
}

ADoEGameState* ADoEGameMode::GetDoEGameState() const
{
	return GetGameState<ADoEGameState>();
}

TArray<ADoEPlayerState*> ADoEGameMode::FindJoinedPlayers() const
{
	TArray<ADoEPlayerState*> Joined;
	if (const ADoEGameState* DoEGameState = GetDoEGameState())
	{
		for (APlayerState* Player : DoEGameState->PlayerArray)
		{
			ADoEPlayerState* DoEPlayer = Cast<ADoEPlayerState>(Player);
			if (DoEPlayer && !DoEPlayer->IsSpectator() && !DoEPlayer->IsInactive())
			{
				Joined.Add(DoEPlayer);
			}
		}
	}
	return Joined;
}

bool ADoEGameMode::IsGameInProgress() const
{
	return Flow.IsSet() && !Flow->IsGameOver();
}

bool ADoEGameMode::StartDynastyGame()
{
	ADoEGameState* DoEGameState = GetDoEGameState();
	if (Flow.IsSet() || DoEGameState == nullptr || TerritoryMap == nullptr || Scoring == nullptr)
	{
		return false;
	}

	const TArray<ADoEPlayerState*> Joined = FindJoinedPlayers();

	TArray<FEraSpec> EraSpecs;
	TMap<FName, TObjectPtr<UDoETileDefinition>> Tiles;
	for (const UDoEEraDefinition* Era : Eras)
	{
		const TOptional<FEraSpec> Spec = Era ? Era->ToEraSpec() : TOptional<FEraSpec>();
		if (!Spec.IsSet())
		{
			UE_LOG(LogDynastyOfEras, Warning, TEXT("%s cannot start: an Era definition is missing or invalid"), *GetName());
			return false;
		}
		EraSpecs.Add(Spec.GetValue());
		for (const FDoEEraMarketEntry& Entry : Era->MarketTiles)
		{
			Tiles.Add(Entry.Tile->GetTileId(), Entry.Tile);
		}
		for (const FDoEEraMarketEntry& Entry : Era->BlackMarketTiles)
		{
			Tiles.Add(Entry.Tile->GetTileId(), Entry.Tile);
		}
	}
	TArray<FName> GreatPersonIds;
	for (UDoETileDefinition* GreatPerson : GreatPeople)
	{
		if (GreatPerson == nullptr || GreatPerson->Category != EDoETileCategory::GreatPerson || !GreatPerson->ToTileSpec().IsSet())
		{
			UE_LOG(LogDynastyOfEras, Warning, TEXT("%s cannot start: a Great Person definition is missing or invalid"), *GetName());
			return false;
		}
		GreatPersonIds.Add(GreatPerson->GetTileId());
		Tiles.Add(GreatPerson->GetTileId(), GreatPerson);
	}
	TOptional<FTerritoryMap> Map = TerritoryMap->ToTerritoryMap();
	if (!Map.IsSet() || !FTerritory::CreateInitial(Map.GetValue()).IsSet())
	{
		UE_LOG(LogDynastyOfEras, Warning, TEXT("%s cannot start: the Territory map is invalid"), *GetName());
		return false;
	}

	const UDoEGameRulesDefinition* RulesData = GameRules ? GameRules.Get() : GetDefault<UDoEGameRulesDefinition>();
	TArray<FWareSpec> WareSpecs;
	for (const UDoEWareDefinition* Ware : RulesData->WareTypes)
	{
		if (Ware == nullptr)
		{
			UE_LOG(LogDynastyOfEras, Warning, TEXT("%s cannot start: a Ware kind in the game rules is missing"), *GetName());
			return false;
		}
		WareSpecs.Add(Ware->ToWareSpec());
	}
	const FString WareProblem = FindWareTypesProblem(WareSpecs);
	if (!WareProblem.IsEmpty())
	{
		UE_LOG(LogDynastyOfEras, Warning, TEXT("%s cannot start: %s"), *GetName(), *WareProblem);
		return false;
	}

	TArray<FTechnologySpec> Technologies;
	for (const UDoETechnologyDefinition* Technology : RulesData->Technologies)
	{
		const TOptional<FTechnologySpec> Spec = Technology ? Technology->ToTechnologySpec() : TOptional<FTechnologySpec>();
		if (!Spec.IsSet())
		{
			UE_LOG(LogDynastyOfEras, Warning, TEXT("%s cannot start: a Technology in the game rules is missing or invalid"), *GetName());
			return false;
		}
		Technologies.Add(Spec.GetValue());
	}
	const FString TechnologyProblem = FindTechnologiesProblem(Technologies);
	if (!TechnologyProblem.IsEmpty())
	{
		UE_LOG(LogDynastyOfEras, Warning, TEXT("%s cannot start: %s"), *GetName(), *TechnologyProblem);
		return false;
	}

	const int32 GameSeed = Seed != 0 ? Seed : FMath::Rand();
	TOptional<FGameFlow> Started = FGameFlow::Start(Joined.Num(), EraSpecs, GameSeed, RulesData->PlayOrderTrackPlaces, GreatPersonIds, WareSpecs);
	if (!Started.IsSet())
	{
		UE_LOG(LogDynastyOfEras, Warning, TEXT("%s cannot start with %d Players, these Eras and a Play Order Track of %d places"),
			*GetName(), Joined.Num(), RulesData->PlayOrderTrackPlaces);
		return false;
	}

	// One Chop number per Forest hex for the whole game, so every Player's Territory gets the same ones. Drawn from a
	// stream of their own, seeded from the game's seed, so they shift none of GameRandom's draws.
	FRandomStream ChopRandom(static_cast<int32>(HashCombine(GetTypeHash(GameSeed), GetTypeHash(FString(TEXT("Chop"))))));
	DrawChopNumbers(Map.GetValue(), ChopRandom);

	Flow = MoveTemp(Started);
	TileDefinitions = MoveTemp(Tiles);
	ScoringRules = Scoring->ToScoringRules();
	GreatPersonRules = RulesData->ToGreatPersonRules();
	SellRules = RulesData->ToSellRules();
	TechnologySpecs = MoveTemp(Technologies);
	EraPioneers = FEraPioneers();
	Players.Reset();
	for (ADoEPlayerState* Player : Joined)
	{
		Players.Add(Player);
		Player->SetActionHost(this);
		Player->InitTerritory(Map.GetValue());
		Player->OnActionActivated.AddUObject(this, &ADoEGameMode::HandleActionActivated);
		Player->SetKeptOnDisconnect(true);
	}

	TArray<ADoEPlayerState*> PlayOrder;
	// The game's seed also draws the starting goods, so a seeded game starts the same every time. The starting goods,
	// Great Person draws and Wonder Upgrade marks share this one stream, in the order they happen: a seed replays the
	// same game, but adding or removing a draw shifts every later draw for the same seed.
	GameRandom.Initialize(GameSeed);
	BarbarianRandom.Initialize(HashCombine(GetTypeHash(GameSeed), FCrc::StrCrc32(TEXT("Barbarians"))));
	BarbarianCard = nullptr;
	for (const int32 Index : Flow->GetRoundOrder())
	{
		DoE::GAS::ApplyStockChange(*Players[Index]->GetAbilitySystemComponent(), StartingStock(PlayOrder.Num(), GameRandom));
		PlayOrder.Add(Players[Index]);
	}
	// Seats follow the starting play order and stay for the whole game, whatever the Play Order Track does later.
	// With no palette set, the empty default palette gives every Seat its fallback color.
	const UDoEPlayerColorsDefinition* Palette = PlayerColors ? PlayerColors.Get() : GetDefault<UDoEPlayerColorsDefinition>();
	for (int32 Seat = 0; Seat < PlayOrder.Num(); ++Seat)
	{
		PlayOrder[Seat]->AssignSeat(Seat, Palette->GetColorForSeat(Seat));
	}
	DoEGameState->SetLeaderDefinition(LeaderDefinition);
	TArray<FName> TechnologyIds;
	for (const FTechnologySpec& Technology : TechnologySpecs)
	{
		TechnologyIds.Add(Technology.TechnologyId);
	}
	DoEGameState->SetTechnologies(TechnologyIds);
	DoEGameState->SetPlayOrder(PlayOrder);
	StartRound(true);
	return true;
}

void ADoEGameMode::PostLogin(APlayerController* NewPlayer)
{
	// Before Super, so the rest of the login sees the restored PlayerState.
	RestoreDisconnectedPlayer(NewPlayer);
	Super::PostLogin(NewPlayer);

	if (!Flow.IsSet() && AutoStartPlayerCount > 0 && FindJoinedPlayers().Num() >= AutoStartPlayerCount)
	{
		StartDynastyGame();
	}
}

bool ADoEGameMode::RestoreDisconnectedPlayer(APlayerController* Controller)
{
	APlayerState* FreshState = Controller ? Controller->PlayerState.Get() : nullptr;
	if (!IsGameInProgress() || FreshState == nullptr || !FreshState->GetUniqueId().IsValid())
	{
		return false;
	}
	const TObjectPtr<ADoEPlayerState>* Found = Players.FindByPredicate([FreshState](const ADoEPlayerState* Player)
	{
		return Player->IsInactive() && Player->GetUniqueId() == FreshState->GetUniqueId();
	});
	if (Found == nullptr)
	{
		return false;
	}

	ADoEPlayerState* Kept = *Found;
	Controller->SetPlayerState(Kept);
	Kept->SetOwner(Controller);
	Kept->OnReactivated();
	FreshState->Destroy();
	UE_LOG(LogDynastyOfEras, Log, TEXT("%s reconnected into their game"), *Kept->GetPlayerName());
	return true;
}

void ADoEGameMode::StartRound(bool bNewMarket)
{
	const TArray<FActionDiceRoll> Rolls = Flow->RollActionDice();
	for (int32 Index = 0; Index < Rolls.Num(); ++Index)
	{
		Players[Index]->ApplyActionDiceRoll(Rolls[Index]);
		Players[Index]->SetTurnActive(false);
		// Every Player may Purchase once in the new Round.
		Players[Index]->SetPurchasedThisRound(Flow->HasPurchasedThisRound(Index));
	}

	if (bNewMarket)
	{
		// The new Era's Barbarian card is revealed with its Market.
		RevealBarbarianCard();
	}

	// The Roll Gathering (ADR-0008): the rolled Round goes out at once with nobody active, so clients can show the scene,
	// and its first turn starts after a fixed delay. The server never waits on a client.
	bInRollGathering = true;
	PublishProgress(bNewMarket);
	if (RollGatheringDelaySeconds <= 0.f)
	{
		FinishRollGathering();
		return;
	}
	GetWorldTimerManager().SetTimer(RollGatheringTimer, this, &ADoEGameMode::FinishRollGathering, RollGatheringDelaySeconds, false);
}

void ADoEGameMode::FinishRollGathering()
{
	bInRollGathering = false;
	StartTurn();
}

void ADoEGameMode::StartTurn()
{
	const int32 Active = Flow->GetActivePlayer();
	if (Flow->IsBonusLapTurn())
	{
		// The flow rolls each Bonus Lap turn's new Action Die once, from the game's seed; GAS keeps its value and Used mark.
		if (const TOptional<int32> Die = Flow->RollBonusLapDie())
		{
			Players[Active]->StartBonusLapTurn(Die.GetValue());
		}
	}
	for (int32 Index = 0; Index < Players.Num(); ++Index)
	{
		Players[Index]->SetTurnActive(Index == Active);
	}
	PublishProgress();
}

void ADoEGameMode::HandleActionActivated(ADoEPlayerState& Player, const FGameplayTag& EventTag, bool bAffectsTurn)
{
	if (!bAffectsTurn)
	{
		// Such as a Purchase: it keeps the turn and its timer, and already published the state it changed.
		return;
	}
	if (EventTag == DoE::Tags::Event_Action_ClaimGoldenAge && Player.HasChosenBonusLap())
	{
		// The flow keeps who takes a Bonus Lap turn this Round, in play order, after Lap 2.
		const int32 PlayerIndex = FindFlowPlayer(Player);
		if (PlayerIndex != INDEX_NONE)
		{
			Flow->JoinBonusLap(PlayerIndex);
		}
	}
	if (!TryEndTurn(Player) && IsGameInProgress() && Players[Flow->GetActivePlayer()] == &Player)
	{
		// An action that spends no Action Die (such as a Golden Age claim) keeps the turn and restarts its timer: after a
		// Golden Age claim, that is the turn's action time.
		PublishProgress();
	}
}

void ADoEGameMode::DropUntakeableLimitedActions(const ADoEPlayerState& Player)
{
	using namespace DoE::Rules;
	const int32 PlayerIndex = FindFlowPlayer(Player);
	if (PlayerIndex == INDEX_NONE)
	{
		return;
	}
	TArray<FTileSpec> MarketTiles;
	for (int32 Sector = 1; Sector <= FGameFlow::NumMarketSectors; ++Sector)
	{
		for (const FName TileId : GetMarketSector(Sector))
		{
			if (const TOptional<FTileSpec> Spec = FindTileSpec(TileId))
			{
				MarketTiles.Add(Spec.GetValue());
			}
		}
	}
	const TArray<FPendingAction> Pending(Flow->GetPendingActions(PlayerIndex));
	for (int32 Index = Pending.Num() - 1; Index >= 0; --Index)
	{
		const FPendingAction& Action = Pending[Index];
		if (Action.Kind == EPendingActionKind::LimitedAcquire && (Player.IsBonusLapTurn()
			|| !MarketTiles.ContainsByPredicate([&Action](const FTileSpec& Tile) { return AllowsLimitedAcquire(Tile, Action.Targets); })))
		{
			Flow->ResolvePendingAction(PlayerIndex, Index);
		}
	}
	// A Free Action or a limited Acquire left may still bring a tile to Build, so the Player may use it first.
	if (Flow->CountPendingActions(PlayerIndex, EPendingActionKind::LimitedBuild) == 0 || Flow->GetFreeActions(PlayerIndex) > 0
		|| Flow->CountPendingActions(PlayerIndex, EPendingActionKind::LimitedAcquire) > 0 || CanTakeLimitedBuild(Player))
	{
		return;
	}
	// Nothing held can be Built anywhere, or paid for: the limited Builds are lost and the turn goes on.
	while (Flow->SpendPendingAction(PlayerIndex, EPendingActionKind::LimitedBuild))
	{
	}
}

bool ADoEGameMode::CanTakeLimitedBuild(const ADoEPlayerState& Player) const
{
	using namespace DoE::Rules;
	if (Player.GetTerritory() == nullptr)
	{
		return false;
	}
	auto Lookup = [this](FName TileId) { return FindTileSpec(TileId); };
	const FPlayerStock Stock = DoE::GAS::GetStock(*Player.GetAbilitySystemComponent());
	const FRuleModifiers Modifiers = Player.GetRuleModifiers();
	for (int32 Slot = 1; Slot <= Modifiers.HoldingAreaSlots; ++Slot)
	{
		const TOptional<FTileSpec> Tile = FindTileSpec(Player.GetHoldingArea().GetSlot(Slot));
		if (!Tile.IsSet())
		{
			continue;
		}
		FPlayerStock Cost;
		Cost.Resources = Tile->Cost;
		if (Stock.Covers(Cost) && !FindLimitedBuildableHexes(*Player.GetTerritory(), Tile.GetValue(), Modifiers, Lookup).IsEmpty())
		{
			return true;
		}
	}
	return false;
}

bool ADoEGameMode::TryEndTurn(ADoEPlayerState& Player)
{
	const int32 PlayerIndex = FindFlowPlayer(Player);
	if (PlayerIndex == INDEX_NONE)
	{
		return false;
	}
	DropUntakeableLimitedActions(Player);
	const TOptional<ETurnEnd> TurnEnd = Flow->EndTurn(PlayerIndex, Player.GetUsedActionDice());
	if (!TurnEnd.IsSet())
	{
		return false;
	}

	switch (TurnEnd.GetValue())
	{
	case ETurnEnd::NextTurn:
	// A Bonus Lap turn's new Action Die is rolled as the turn starts.
	case ETurnEnd::BonusLap:
		StartTurn();
		break;
	case ETurnEnd::NextRound:
		StartRound();
		break;
	case ETurnEnd::NextEra:
		// The flow has already moved on to the next Era; Era end scoring depends only on the Territories. The ending
		// Era's Barbarians strike first.
		StrikeWithBarbarians();
		DoE::GAS::ApplyEraEndScoring(ToRawPtrTArrayUnsafe(Players), *this);
		DoE::GAS::ApplyEraEndProduction(ToRawPtrTArrayUnsafe(Players), *this);
		// The new Era and its Market are published together, so no listener sees one without the other.
		StartRound(true);
		break;
	case ETurnEnd::GameOver:
		EndGame();
		break;
	}
	return true;
}

void ADoEGameMode::EndTurnOrPublishProgress(ADoEPlayerState& Player)
{
	if (!TryEndTurn(Player))
	{
		// The turn goes on, with a new timer for what is left in it.
		PublishProgress();
	}
}

void ADoEGameMode::EndGame()
{
	for (ADoEPlayerState* Player : Players)
	{
		Player->SetTurnActive(false);
		// Nothing is left to reconnect into.
		Player->SetKeptOnDisconnect(false);
	}
	// The last Era ends with the game, so its Barbarians strike and it scores like every other Era before the end-game scoring.
	StrikeWithBarbarians();
	DoE::GAS::ApplyEraEndScoring(ToRawPtrTArrayUnsafe(Players), *this);
	// Gold the last Era produces counts as leftover Gold in the end-game scoring; its goods score nothing.
	DoE::GAS::ApplyEraEndProduction(ToRawPtrTArrayUnsafe(Players), *this);
	DoE::GAS::ApplyEndGameScoring(ToRawPtrTArrayUnsafe(Players), *this);
	GetDoEGameState()->SetWinners(DoE::GAS::FindWinners(ToRawPtrTArrayUnsafe(Players)));
	PublishProgress(true);
}

void ADoEGameMode::RevealBarbarianCard()
{
	BarbarianCard = nullptr;
	BarbarianCardEra = Flow->GetEra();
	const EDoEEra Era = DoE::Data::FromRules(BarbarianCardEra);
	const TObjectPtr<UDoEEraDefinition>* Definition = Eras.FindByPredicate([Era](const UDoEEraDefinition* Candidate)
	{
		return Candidate && Candidate->Era == Era;
	});
	if (Definition && !(*Definition)->BarbarianCards.IsEmpty())
	{
		const TArray<TObjectPtr<UDoEBarbarianDefinition>>& Cards = (*Definition)->BarbarianCards;
		BarbarianCard = Cards[BarbarianRandom.RandRange(0, Cards.Num() - 1)];
	}
}

void ADoEGameMode::StrikeWithBarbarians()
{
	const TOptional<FPlayerStock> Penalty = BarbarianCard ? BarbarianCard->ToPenalty() : TOptional<FPlayerStock>();
	if (!Penalty.IsSet())
	{
		return;
	}
	FDoEBarbarianStrike Strike;
	Strike.Era = DoE::Data::FromRules(BarbarianCardEra);
	Strike.Card = BarbarianCard;
	for (const DoE::GAS::FBarbarianLoss& Struck : DoE::GAS::ApplyBarbarianPenalty(ToRawPtrTArrayUnsafe(Players), *this, Penalty.GetValue()))
	{
		FDoEBarbarianLoss& Loss = Strike.Losses.AddDefaulted_GetRef();
		Loss.Player = Struck.Player;
		Loss.Lost = FDoEStockAmounts::FromRules(Struck.Loss);
	}
	GetDoEGameState()->SetBarbarianStrike(Strike);
}

void ADoEGameMode::HandleTurnTimeout()
{
	if (!IsGameInProgress() || bInRollGathering)
	{
		return;
	}
	const int32 Active = Flow->GetActivePlayer();
	ADoEPlayerState* Player = Players[Active];
	if (Player->IsGoldenAgePending())
	{
		// A Golden Age choice that runs out of time is taken as Gold. It keeps the turn, whose action time starts now.
		FDoEActionTargetData Claim;
		Claim.GoldenAgeChoice = EDoEGoldenAgeChoice::Gold;
		if (!Player->HandleActionOnServer(DoE::Tags::Event_Action_ClaimGoldenAge, Claim.MakeHandle()).IsActivated())
		{
			// The default choice must never stall the game: without its Ability the Gold is given directly.
			UE_LOG(LogDynastyOfEras, Warning, TEXT("%s timed out and could not claim their Golden Age; giving its Gold directly"),
				*Player->GetPlayerName());
			DoE::GAS::ApplyStockChange(*Player->GetAbilitySystemComponent(), DoE::Rules::GoldenAgeGoldGain());
			Player->SetStateTag(DoE::Tags::State_GoldenAge_Pending, false);
			PublishProgress();
		}
		return;
	}
	if (!Flow->GetGreatPersonChoices(Active).IsEmpty())
	{
		// A choice that runs out of time spends the Great Person for Gold; each choice left gets its own time.
		FDoEActionTargetData Choice;
		Choice.GreatPersonChoice = EDoEGreatPersonChoice::Gold;
		if (!Player->HandleActionOnServer(DoE::Tags::Event_Action_ChooseGreatPerson, Choice.MakeHandle()).IsActivated())
		{
			// The default choice must never stall the game: without its Ability the Great Person is lost.
			UE_LOG(LogDynastyOfEras, Warning, TEXT("%s timed out and could not spend their Great Person for Gold; it is lost"),
				*Player->GetPlayerName());
			Flow->ResolveGreatPersonChoice(Active);
			EndTurnOrPublishProgress(*Player);
		}
		return;
	}
	if (Flow->GetTechnologyChoices(Active) > 0)
	{
		// A Technology choice that runs out of time learns one of those that can be chosen, at random; each choice left
		// gets its own time.
		const TArray<FName> Choosable = FindChoosableTechnologies(TechnologySpecs, Player->GetLearnedTechnologies(), Flow->GetEra());
		FDoEActionTargetData Choice;
		Choice.TechnologyId = Choosable.IsEmpty() ? NAME_None : Choosable[GameRandom.RandRange(0, Choosable.Num() - 1)];
		if (!Player->HandleActionOnServer(DoE::Tags::Event_Action_ChooseTechnology, Choice.MakeHandle()).IsActivated())
		{
			// The default choice must never stall the game: without its Ability the choices left are dropped.
			UE_LOG(LogDynastyOfEras, Warning, TEXT("%s timed out and could not learn a Technology; dropping the choices left"),
				*Player->GetPlayerName());
			Flow->DropTechnologyChoices(Active);
			EndTurnOrPublishProgress(*Player);
		}
		return;
	}
	if (Flow->DropFirstPendingAction(Active))
	{
		// A Free Action or limited action that runs out of time is lost, not turned into a Grow; each one left gets its own time.
		EndTurnOrPublishProgress(*Player);
		return;
	}
	const TOptional<int32> TimeoutDie = Flow->GetTimeoutDie(Player->GetUsedActionDice());
	if (!TimeoutDie.IsSet())
	{
		// Only Used Action Dice that no sequence of actions leaves behind get here. Set them to what the end of this
		// Lap's turn spends (Lap N: dice 1 to N), so the turn still ends and the game goes on.
		UE_LOG(LogDynastyOfEras, Warning, TEXT("%s timed out with unexpected Used Action Dice in Lap %d; ending the turn anyway"),
			*Player->GetPlayerName(), Flow->GetLap());
		for (int32 Die = 1; Die <= ActionDicePerPlayer; ++Die)
		{
			Player->SetStateTag(UDoEAttributeSet::FindActionDie(Die)->UsedTag, Die <= Flow->GetLap());
		}
		TryEndTurn(*Player);
		return;
	}
	FDoEActionTargetData Grow;
	Grow.ActionDie = TimeoutDie.GetValue();
	if (!Player->HandleActionOnServer(DoE::Tags::Event_Action_Grow, Grow.MakeHandle()).IsActivated())
	{
		// The default action must never stall the game: without a Grow Ability the turn still spends its Action Die.
		UE_LOG(LogDynastyOfEras, Warning, TEXT("%s timed out and could not Grow; spending Action Die %d without an action"),
			*Player->GetPlayerName(), TimeoutDie.GetValue());
		Player->MarkActionDieUsed(TimeoutDie.GetValue());
		TryEndTurn(*Player);
	}
}

void ADoEGameMode::PublishProgress(bool bWithMarket)
{
	ADoEGameState* DoEGameState = GetDoEGameState();
	FDoEGameProgress Progress;
	Progress.Phase = Flow->IsGameOver() ? EDoEGamePhase::GameOver : EDoEGamePhase::InProgress;
	Progress.Era = DoE::Data::FromRules(Flow->GetEra());
	Progress.Round = Flow->GetRound();
	Progress.Lap = Flow->GetLap();
	// During the Roll Gathering the Round's first Player is not active yet.
	const int32 Active = bInRollGathering ? INDEX_NONE : Flow->GetActivePlayer();
	Progress.ActivePlayer = Players.IsValidIndex(Active) ? Players[Active].Get() : nullptr;
	if (Progress.ActivePlayer)
	{
		for (const DoE::Rules::FPendingAction& Action : Flow->GetPendingActions(Active))
		{
			Progress.PendingActions.Add(FDoEPendingAction::FromRules(Action));
		}
		Progress.GreatPersonChoices = TArray<FName>(Flow->GetGreatPersonChoices(Active));
		Progress.TechnologyChoices = Flow->GetTechnologyChoices(Active);
	}
	const float TimeLimit = GetTurnTimeLimit();
	Progress.TurnDeadline = Progress.ActivePlayer ? DoEGameState->GetServerWorldTimeSeconds() + TimeLimit : 0.0;
	for (const int32 Index : Flow->GetRoundOrder())
	{
		Progress.RoundOrder.Add(Players[Index]);
	}
	const FPlayOrderTrack& Track = Flow->GetPlayOrderTrack();
	for (int32 Place = 0; Place < Track.NumPlaces(); ++Place)
	{
		FDoEPlayOrderPlace& Mirror = Progress.PlayOrderTrack.AddDefaulted_GetRef();
		for (const int32 Index : Track.GetPlayersAt(Place))
		{
			Mirror.Players.Add(Players[Index]);
		}
		const int32 KeptOnTop = Track.GetKeptOnTop(Place);
		Mirror.KeptOnTop = Players.IsValidIndex(KeptOnTop) ? Players[KeptOnTop].Get() : nullptr;
	}
	for (int32 Sector = 1; Sector <= FGameFlow::NumStorehouseSectors; ++Sector)
	{
		FDoEStorehouseSector& Mirror = Progress.Storehouse.AddDefaulted_GetRef();
		for (const FWare& Ware : Flow->GetStorehouseSector(Sector))
		{
			Mirror.Wares.Add(FDoEWare::FromRules(Ware));
		}
	}
	Progress.StorehousePlacedSector = Flow->GetStorehousePlacedSector();
	const int32 PlacedBy = Flow->GetStorehousePlacedBy();
	Progress.StorehousePlacedBy = Players.IsValidIndex(PlacedBy) ? Players[PlacedBy].Get() : nullptr;
	Progress.SellVictoryPointsPerWare = GetSellVictoryPointsPerWare();
	Progress.BarbarianCard = BarbarianCard;

	FTimerManager& Timers = GetWorldTimerManager();
	if (Progress.ActivePlayer)
	{
		Timers.SetTimer(TurnTimer, this, &ADoEGameMode::HandleTurnTimeout, TimeLimit, false);
	}
	else
	{
		Timers.ClearTimer(TurnTimer);
	}
	if (bWithMarket)
	{
		const TArray<FDoEMarketSector> Market = MakeMarket();
		const TArray<FName> BlackMarket = MakeBlackMarket();
		DoEGameState->SetProgress(Progress, &Market, &BlackMarket);
	}
	else
	{
		DoEGameState->SetProgress(Progress);
	}
}

float ADoEGameMode::GetTurnTimeLimit() const
{
	const int32 Active = bInRollGathering ? INDEX_NONE : Flow->GetActivePlayer();
	// The Golden Age is chosen first (no other action goes ahead before it), with its own, shorter time.
	return Players.IsValidIndex(Active) && Players[Active]->IsGoldenAgePending() ? GoldenAgeChoiceTimeLimitSeconds
		: ActionTimeLimitSeconds;
}

void ADoEGameMode::PublishMarket()
{
	GetDoEGameState()->SetMarket(MakeMarket());
}

TArray<FDoEMarketSector> ADoEGameMode::MakeMarket() const
{
	TArray<FDoEMarketSector> Market;
	for (int32 Sector = 1; Sector <= FGameFlow::NumMarketSectors; ++Sector)
	{
		Market.Add(FDoEMarketSector{ TArray<FName>(Flow->GetMarketSector(Sector)) });
	}
	return Market;
}

TArray<FName> ADoEGameMode::MakeBlackMarket() const
{
	return TArray<FName>(Flow->GetBlackMarket());
}

TConstArrayView<FName> ADoEGameMode::GetMarketSector(int32 Sector) const
{
	return Flow.IsSet() ? Flow->GetMarketSector(Sector) : TConstArrayView<FName>();
}

bool ADoEGameMode::TakeMarketTile(int32 Sector, FName TileId)
{
	if (!Flow.IsSet() || !Flow->TakeMarketTile(Sector, TileId))
	{
		return false;
	}
	PublishMarket();
	return true;
}

TConstArrayView<FName> ADoEGameMode::GetBlackMarket() const
{
	return Flow.IsSet() ? Flow->GetBlackMarket() : TConstArrayView<FName>();
}

bool ADoEGameMode::HasPurchasedThisRound(const ADoEPlayerState& Player) const
{
	const int32 Index = FindFlowPlayer(Player);
	return Index != INDEX_NONE && Flow->HasPurchasedThisRound(Index);
}

bool ADoEGameMode::TakeBlackMarketTile(const ADoEPlayerState& Player, FName TileId)
{
	const int32 Index = FindFlowPlayer(Player);
	if (Index == INDEX_NONE || !Flow->Purchase(Index, TileId))
	{
		return false;
	}
	Players[Index]->SetPurchasedThisRound(true);
	GetDoEGameState()->SetBlackMarket(MakeBlackMarket());
	return true;
}

TConstArrayView<FWare> ADoEGameMode::GetStorehouseSector(int32 Sector) const
{
	return Flow.IsSet() ? Flow->GetStorehouseSector(Sector) : TConstArrayView<FWare>();
}

TArray<FWare> ADoEGameMode::TakeStorehouseSector(int32 Sector)
{
	// The Storehouse mirror is published with the progress, which every action goes on to publish.
	return Flow.IsSet() ? Flow->TakeStorehouseSector(Sector) : TArray<FWare>();
}

const UDoEWareDefinition* ADoEGameMode::FindWareDefinition(FName WareId) const
{
	const UDoEGameRulesDefinition* RulesData = GameRules ? GameRules.Get() : GetDefault<UDoEGameRulesDefinition>();
	for (const UDoEWareDefinition* Ware : RulesData->WareTypes)
	{
		if (Ware && Ware->GetWareId() == WareId)
		{
			return Ware;
		}
	}
	return nullptr;
}

const UDoETileDefinition* ADoEGameMode::FindTileDefinition(FName TileId) const
{
	const TObjectPtr<UDoETileDefinition>* Found = TileDefinitions.Find(TileId);
	return Found ? Found->Get() : nullptr;
}

TArray<FTileSpec> ADoEGameMode::GetTileSpecs() const
{
	TArray<FTileSpec> Specs;
	for (const TPair<FName, TObjectPtr<UDoETileDefinition>>& Tile : TileDefinitions)
	{
		if (const TOptional<FTileSpec> Spec = Tile.Value->ToTileSpec())
		{
			Specs.Add(Spec.GetValue());
		}
	}
	return Specs;
}

EEra ADoEGameMode::GetEra() const
{
	return Flow.IsSet() ? Flow->GetEra() : EEra::Ancient;
}

int32 ADoEGameMode::RecordCityCompletion(int32 PlayerId)
{
	return EraPioneers.RecordCityCompletion(GetEra(), PlayerId, ScoringRules);
}

int32 ADoEGameMode::FindFlowPlayer(const ADoEPlayerState& Player) const
{
	return Flow.IsSet() ? Players.IndexOfByKey(&Player) : INDEX_NONE;
}

int32 ADoEGameMode::GetFreeActions(const ADoEPlayerState& Player) const
{
	const int32 Index = FindFlowPlayer(Player);
	return Index != INDEX_NONE ? Flow->GetFreeActions(Index) : 0;
}

void ADoEGameMode::GrantFreeActions(const ADoEPlayerState& Player, int32 Count)
{
	const int32 Index = FindFlowPlayer(Player);
	if (Index != INDEX_NONE)
	{
		Flow->GrantFreeActions(Index, Count);
	}
}

bool ADoEGameMode::SpendFreeAction(const ADoEPlayerState& Player)
{
	const int32 Index = FindFlowPlayer(Player);
	return Index != INDEX_NONE && Flow->SpendFreeAction(Index);
}

TArray<DoE::Rules::FPendingAction> ADoEGameMode::GetPendingActions(const ADoEPlayerState& Player) const
{
	const int32 Index = FindFlowPlayer(Player);
	return Index != INDEX_NONE ? TArray<DoE::Rules::FPendingAction>(Flow->GetPendingActions(Index)) : TArray<DoE::Rules::FPendingAction>();
}

int32 ADoEGameMode::CountPendingActions(const ADoEPlayerState& Player, DoE::Rules::EPendingActionKind Kind) const
{
	const int32 Index = FindFlowPlayer(Player);
	return Index != INDEX_NONE ? Flow->CountPendingActions(Index, Kind) : 0;
}

void ADoEGameMode::GrantPendingAction(const ADoEPlayerState& Player, const DoE::Rules::FPendingAction& Action)
{
	const int32 Index = FindFlowPlayer(Player);
	if (Index != INDEX_NONE)
	{
		Flow->GrantPendingAction(Index, Action);
	}
}

bool ADoEGameMode::SpendPendingAction(const ADoEPlayerState& Player, DoE::Rules::EPendingActionKind Kind)
{
	const int32 Index = FindFlowPlayer(Player);
	return Index != INDEX_NONE && Flow->SpendPendingAction(Index, Kind);
}

void ADoEGameMode::AdvanceOnPlayOrderTrack(const ADoEPlayerState& Player, bool bKeepOnTop)
{
	// The track mirror is published with the progress, which every action that advances goes on to publish.
	const int32 Index = FindFlowPlayer(Player);
	if (Index != INDEX_NONE)
	{
		Flow->AdvanceOnPlayOrderTrack(Index, bKeepOnTop);
	}
}

void ADoEGameMode::EarnGreatPeople(const ADoEPlayerState& Player, int32 Count)
{
	const int32 Index = FindFlowPlayer(Player);
	if (Index != INDEX_NONE)
	{
		// Every Great Person received stays visible, whatever the Player then chooses for it (#84).
		for (const FName GreatPersonId : Flow->EarnGreatPeople(Index, Count, GameRandom))
		{
			Players[Index]->AddReceivedGreatPerson(GreatPersonId);
		}
	}
}

FName ADoEGameMode::GetGreatPersonToChoose(const ADoEPlayerState& Player) const
{
	const int32 Index = FindFlowPlayer(Player);
	const TConstArrayView<FName> Choices = Index != INDEX_NONE ? Flow->GetGreatPersonChoices(Index) : TConstArrayView<FName>();
	return Choices.IsEmpty() ? NAME_None : Choices[0];
}

const UDoETechnologyDefinition* ADoEGameMode::FindTechnologyDefinition(FName TechnologyId) const
{
	const UDoEGameRulesDefinition* RulesData = GameRules ? GameRules.Get() : GetDefault<UDoEGameRulesDefinition>();
	for (const UDoETechnologyDefinition* Technology : RulesData->Technologies)
	{
		if (Technology && Technology->GetTechnologyId() == TechnologyId)
		{
			return Technology;
		}
	}
	return nullptr;
}

bool ADoEGameMode::ResolveGreatPersonChoice(const ADoEPlayerState& Player)
{
	const int32 Index = FindFlowPlayer(Player);
	return Index != INDEX_NONE && Flow->ResolveGreatPersonChoice(Index).IsSet();
}

int32 ADoEGameMode::GetTechnologyChoicesLeft(const ADoEPlayerState& Player) const
{
	const int32 Index = FindFlowPlayer(Player);
	return Index != INDEX_NONE ? Flow->GetTechnologyChoices(Index) : 0;
}

void ADoEGameMode::GrantTechnologyChoices(const ADoEPlayerState& Player, int32 Count)
{
	const int32 Index = FindFlowPlayer(Player);
	if (Index != INDEX_NONE)
	{
		Flow->GrantTechnologyChoices(Index, Count);
	}
}

bool ADoEGameMode::ResolveTechnologyChoice(const ADoEPlayerState& Player)
{
	const int32 Index = FindFlowPlayer(Player);
	return Index != INDEX_NONE && Flow->ResolveTechnologyChoice(Index);
}

void ADoEGameMode::DropTechnologyChoices(const ADoEPlayerState& Player)
{
	const int32 Index = FindFlowPlayer(Player);
	if (Index != INDEX_NONE)
	{
		Flow->DropTechnologyChoices(Index);
	}
}
