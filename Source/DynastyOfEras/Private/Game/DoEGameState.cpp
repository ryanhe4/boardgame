#include "Game/DoEGameState.h"

#include "Algo/Count.h"
#include "Data/DoEBarbarianDefinition.h"
#include "Data/DoELeaderDefinition.h"
#include "Game/DoEPlayerState.h"
#include "Net/UnrealNetwork.h"
#include "Rules/DoEGameFlow.h"

DoE::Rules::EPendingActionKind DoE::Data::ToRules(EDoEPendingActionKind Kind)
{
	using DoE::Rules::EPendingActionKind;
	switch (Kind)
	{
	case EDoEPendingActionKind::LimitedBuild: return EPendingActionKind::LimitedBuild;
	case EDoEPendingActionKind::LimitedSell: return EPendingActionKind::LimitedSell;
	case EDoEPendingActionKind::LimitedAcquire: return EPendingActionKind::LimitedAcquire;
	case EDoEPendingActionKind::FreeAction: return EPendingActionKind::FreeAction;
	}
	checkNoEntry();
	return EPendingActionKind::FreeAction;
}

EDoEPendingActionKind DoE::Data::FromRules(DoE::Rules::EPendingActionKind Kind)
{
	using DoE::Rules::EPendingActionKind;
	switch (Kind)
	{
	case EPendingActionKind::LimitedBuild: return EDoEPendingActionKind::LimitedBuild;
	case EPendingActionKind::LimitedSell: return EDoEPendingActionKind::LimitedSell;
	case EPendingActionKind::LimitedAcquire: return EDoEPendingActionKind::LimitedAcquire;
	case EPendingActionKind::FreeAction: return EDoEPendingActionKind::FreeAction;
	}
	checkNoEntry();
	return EDoEPendingActionKind::FreeAction;
}

FDoEPendingAction FDoEPendingAction::FromRules(const DoE::Rules::FPendingAction& Action)
{
	FDoEPendingAction Mirror;
	Mirror.Kind = DoE::Data::FromRules(Action.Kind);
	for (const DoE::Rules::FTileCondition& Target : Action.Targets)
	{
		if (const DoE::Rules::ETileCategory* Category = Target.TryGet<DoE::Rules::ETileCategory>())
		{
			Mirror.TargetCategories.Add(DoE::Data::FromRules(*Category));
		}
		else if (const DoE::Rules::FTileTypeRef* TileType = Target.TryGet<DoE::Rules::FTileTypeRef>())
		{
			Mirror.TargetTileIds.Add(TileType->TileId);
		}
		else if (const DoE::Rules::FTileTrait* Trait = Target.TryGet<DoE::Rules::FTileTrait>())
		{
			Mirror.TargetTraits.Add(Trait->Tag);
		}
	}
	Mirror.ExcludedTraits = Action.ExcludedTraits;
	return Mirror;
}

DoE::Rules::FPendingAction FDoEPendingAction::ToRules() const
{
	using namespace DoE::Rules;
	FPendingAction Action;
	Action.Kind = DoE::Data::ToRules(Kind);
	for (const EDoETileCategory Category : TargetCategories)
	{
		Action.Targets.Add(FTileCondition(TInPlaceType<ETileCategory>(), DoE::Data::ToRules(Category)));
	}
	for (const FName TileId : TargetTileIds)
	{
		Action.Targets.Add(FTileCondition(TInPlaceType<FTileTypeRef>(), FTileTypeRef{ TileId }));
	}
	for (const FName Trait : TargetTraits)
	{
		Action.Targets.Add(FTileCondition(TInPlaceType<FTileTrait>(), FTileTrait{ Trait }));
	}
	Action.ExcludedTraits = ExcludedTraits;
	return Action;
}

int32 FDoEGameProgress::CountPendingActions(EDoEPendingActionKind Kind) const
{
	return Algo::CountIf(PendingActions, [Kind](const FDoEPendingAction& Action) { return Action.Kind == Kind; });
}

ADoEGameState::ADoEGameState()
{
	Market.SetNum(DoE::Rules::FGameFlow::NumMarketSectors);
}

void ADoEGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADoEGameState, Progress);
	DOREPLIFETIME(ADoEGameState, PlayOrder);
	DOREPLIFETIME(ADoEGameState, FinalResults);
	DOREPLIFETIME(ADoEGameState, Market);
	DOREPLIFETIME(ADoEGameState, BlackMarket);
	DOREPLIFETIME(ADoEGameState, LeaderDefinition);
	DOREPLIFETIME(ADoEGameState, BarbarianStrike);
	DOREPLIFETIME(ADoEGameState, Technologies);
}

TArray<FName> ADoEGameState::GetMarketSector(int32 Sector) const
{
	return Market.IsValidIndex(Sector - 1) ? Market[Sector - 1].Tiles : TArray<FName>();
}

TArray<FDoEWare> ADoEGameState::GetStorehouseSector(int32 Sector) const
{
	return Progress.Storehouse.IsValidIndex(Sector - 1) ? Progress.Storehouse[Sector - 1].Wares : TArray<FDoEWare>();
}

float ADoEGameState::GetTurnSecondsRemaining() const
{
	if (Progress.TurnDeadline <= 0.0)
	{
		return 0.f;
	}
	return static_cast<float>(FMath::Max(0.0, Progress.TurnDeadline - GetServerWorldTimeSeconds()));
}

void ADoEGameState::SetPlayOrder(const TArray<ADoEPlayerState*>& InPlayOrder)
{
	PlayOrder = InPlayOrder;
	ForceNetUpdate();
	// The listen server's own player gets no OnRep, so the server fires the event itself.
	OnPlayOrderChanged.Broadcast();
}

void ADoEGameState::SetLeaderDefinition(UDoELeaderDefinition* InLeaderDefinition)
{
	LeaderDefinition = InLeaderDefinition;
	ForceNetUpdate();
	// The listen server's own player gets no OnRep, so the server fires the event itself.
	OnLeaderDefinitionChanged.Broadcast();
}

void ADoEGameState::SetTechnologies(const TArray<FName>& InTechnologies)
{
	Technologies = InTechnologies;
	ForceNetUpdate();
}

void ADoEGameState::OnRep_LeaderDefinition()
{
	OnLeaderDefinitionChanged.Broadcast();
}

void ADoEGameState::SetProgress(const FDoEGameProgress& InProgress, const TArray<FDoEMarketSector>* NewMarket,
	const TArray<FName>* NewBlackMarket)
{
	const FDoEGameProgress OldProgress = Progress;
	Progress = InProgress;
	if (NewMarket)
	{
		Market = *NewMarket;
	}
	if (NewBlackMarket)
	{
		BlackMarket = *NewBlackMarket;
	}
	ForceNetUpdate();
	// The listen server's own player gets no OnRep, so the server fires the events itself, once all are set.
	if (NewMarket)
	{
		OnMarketChanged.Broadcast();
	}
	if (NewBlackMarket)
	{
		OnBlackMarketChanged.Broadcast();
	}
	NotifyProgressChanged(OldProgress);
}

void ADoEGameState::SetMarket(const TArray<FDoEMarketSector>& InMarket)
{
	Market = InMarket;
	ForceNetUpdate();
	OnMarketChanged.Broadcast();
}

void ADoEGameState::SetBlackMarket(const TArray<FName>& InBlackMarket)
{
	BlackMarket = InBlackMarket;
	ForceNetUpdate();
	OnBlackMarketChanged.Broadcast();
}

TArray<ADoEPlayerState*> ADoEGameState::GetWinners() const
{
	TArray<ADoEPlayerState*> Winners;
	for (const FDoEFinalResult& Result : FinalResults)
	{
		if (Result.Place == 1 && Result.Player)
		{
			Winners.Add(Result.Player);
		}
	}
	return Winners;
}

void ADoEGameState::SetFinalResults(const TArray<FDoEFinalResult>& InFinalResults)
{
	FinalResults = InFinalResults;
	ForceNetUpdate();
}

void ADoEGameState::SetBarbarianStrike(const FDoEBarbarianStrike& InStrike)
{
	BarbarianStrike = InStrike;
	ForceNetUpdate();
	// The listen server's own player gets no OnRep, so the server fires the event itself.
	OnBarbariansStruck.Broadcast();
}

void ADoEGameState::OnRep_BarbarianStrike()
{
	OnBarbariansStruck.Broadcast();
}

void ADoEGameState::PostNetInit()
{
	Super::PostNetInit();
	bJoined = true;
}

void ADoEGameState::OnRep_Progress(const FDoEGameProgress& OldProgress)
{
	// The net driver applies the first bunch, and calls its RepNotifies, before PostNetInit. A client that joined
	// before the game started gets no Progress in it (still the default), so the game's start arrives after joining;
	// a client whose login started the game finds the first Round in it.
	NotifyProgressChanged(OldProgress, /*bFoundOnJoining*/ !bJoined);
}

void ADoEGameState::OnRep_PlayOrder()
{
	OnPlayOrderChanged.Broadcast();
}

void ADoEGameState::OnRep_Market()
{
	OnMarketChanged.Broadcast();
}

void ADoEGameState::OnRep_BlackMarket()
{
	OnBlackMarketChanged.Broadcast();
}

void ADoEGameState::NotifyProgressChanged(const FDoEGameProgress& OldProgress, bool bFoundOnJoining)
{
	const bool bStarted = OldProgress.Phase != EDoEGamePhase::InProgress && Progress.Phase == EDoEGamePhase::InProgress;
	if (Progress.Phase == EDoEGamePhase::InProgress && (bStarted || OldProgress.Era != Progress.Era))
	{
		OnEraStarted.Broadcast(Progress.Era);
	}
	// The Roll Gathering signal (#104): a new (Era, Round) published before its first turn starts. Found on joining,
	// only the game's first Round is new to the client: the last Player's login starts the game, so every client can
	// find it in its first bunch. Any later Round was rolled before the client came back.
	const bool bFirstRound = Progress.Era == EDoEEra::Ancient && Progress.Round == 1;
	if ((!bFoundOnJoining || bFirstRound) && Progress.Phase == EDoEGamePhase::InProgress && !Progress.ActivePlayer
		&& (bStarted || OldProgress.Era != Progress.Era || OldProgress.Round != Progress.Round))
	{
		OnRoundRolled.Broadcast();
	}
	if (Progress.Phase == EDoEGamePhase::InProgress && Progress.ActivePlayer
		&& (bStarted || OldProgress.ActivePlayer != Progress.ActivePlayer || OldProgress.Round != Progress.Round
			|| OldProgress.Lap != Progress.Lap || OldProgress.TurnDeadline != Progress.TurnDeadline))
	{
		OnTurnStarted.Broadcast(Progress.ActivePlayer);
	}
	if (OldProgress.Phase != EDoEGamePhase::GameOver && Progress.Phase == EDoEGamePhase::GameOver)
	{
		OnGameOver.Broadcast();
	}
	OnProgressChanged.Broadcast();
}
