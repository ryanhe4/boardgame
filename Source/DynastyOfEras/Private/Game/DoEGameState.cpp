#include "Game/DoEGameState.h"

#include "Data/DoELeaderDefinition.h"
#include "Game/DoEPlayerState.h"
#include "Net/UnrealNetwork.h"
#include "Rules/DoEGameFlow.h"

ADoEGameState::ADoEGameState()
{
	Market.SetNum(DoE::Rules::FGameFlow::NumMarketSectors);
}

void ADoEGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADoEGameState, Progress);
	DOREPLIFETIME(ADoEGameState, PlayOrder);
	DOREPLIFETIME(ADoEGameState, Winners);
	DOREPLIFETIME(ADoEGameState, Market);
	DOREPLIFETIME(ADoEGameState, LeaderDefinition);
}

TArray<FName> ADoEGameState::GetMarketSector(int32 Sector) const
{
	return Market.IsValidIndex(Sector - 1) ? Market[Sector - 1].Tiles : TArray<FName>();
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

void ADoEGameState::OnRep_LeaderDefinition()
{
	OnLeaderDefinitionChanged.Broadcast();
}

void ADoEGameState::SetProgress(const FDoEGameProgress& InProgress, const TArray<FDoEMarketSector>* NewMarket)
{
	const FDoEGameProgress OldProgress = Progress;
	Progress = InProgress;
	if (NewMarket)
	{
		Market = *NewMarket;
	}
	ForceNetUpdate();
	// The listen server's own player gets no OnRep, so the server fires the events itself, once both are set.
	if (NewMarket)
	{
		OnMarketChanged.Broadcast();
	}
	NotifyProgressChanged(OldProgress);
}

void ADoEGameState::SetMarket(const TArray<FDoEMarketSector>& InMarket)
{
	Market = InMarket;
	ForceNetUpdate();
	OnMarketChanged.Broadcast();
}

void ADoEGameState::SetWinners(const TArray<ADoEPlayerState*>& InWinners)
{
	Winners = InWinners;
	ForceNetUpdate();
}

void ADoEGameState::OnRep_Progress(const FDoEGameProgress& OldProgress)
{
	NotifyProgressChanged(OldProgress);
}

void ADoEGameState::OnRep_PlayOrder()
{
	OnPlayOrderChanged.Broadcast();
}

void ADoEGameState::OnRep_Market()
{
	OnMarketChanged.Broadcast();
}

void ADoEGameState::NotifyProgressChanged(const FDoEGameProgress& OldProgress)
{
	const bool bStarted = OldProgress.Phase != EDoEGamePhase::InProgress && Progress.Phase == EDoEGamePhase::InProgress;
	if (Progress.Phase == EDoEGamePhase::InProgress && (bStarted || OldProgress.Era != Progress.Era))
	{
		OnEraStarted.Broadcast(Progress.Era);
	}
	// The Roll Gathering signal (#104): a new (Era, Round) published before its first turn starts.
	if (Progress.Phase == EDoEGamePhase::InProgress && !Progress.ActivePlayer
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
}
