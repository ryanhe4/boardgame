#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Data/DoEBarbarianDefinition.h"
#include "Presentation/DoEResultWidget.h"

using DoE::Rules::FHex;
using DoE::Rules::FWare;
using DoE::Test::FDoEGameTestWorld;

namespace
{
	/** Grows until the game's last turn is about to be taken. */
	bool PlayToLastTurnOfGame(const FDoEGameTestWorld& Test, int32 NumPlayers)
	{
		Test.StartGame();
		// Five Eras of three Rounds of two Laps.
		for (int32 Turn = 0; Turn < 5 * 3 * 2 * NumPlayers - 1; ++Turn)
		{
			Test.GrowActive();
		}
		Test.FinishRollGathering();
		return Test.GameState->GetProgress().Phase == EDoEGamePhase::InProgress;
	}

	/**
	 * Plays a four-Player game to its end in which the first two Players of the play order, "Ann" and "Bo", tie on Victory Points
	 * (2), City Completions and Gold (7); "Cy" has their Victory Points but 5 Gold; "Di" has 50 Gold but no Victory Points.
	 */
	bool PlayToSharedWin(const FDoEGameTestWorld& Test, TFunctionRef<void()> BeforeLastTurn)
	{
		Test.ScoreOnlyPassives();
		UDoETileDefinition* Wonder = Test.AddTile(TEXT("Pyramid"), EDoETileCategory::Wonder);
		Wonder->Passive.Kind = EDoEPassiveKind::EndGameScore;
		Wonder->Passive.VictoryPoints = 2;
		if (!PlayToLastTurnOfGame(Test, 4))
		{
			return false;
		}
		const TArray<ADoEPlayerState*> Players = Test.GameState->GetPlayOrder();
		const TCHAR* Names[] = { TEXT("Ann"), TEXT("Bo"), TEXT("Cy"), TEXT("Di") };
		const int32 Gold[] = { 7, 7, 5, 50 };
		for (int32 Index = 0; Index < 4; ++Index)
		{
			Players[Index]->SetPlayerName(Names[Index]);
			FDoEGameTestWorld::GiveGold(Players[Index], Gold[Index] - FMath::RoundToInt32(FDoEGameTestWorld::GoldOf(Players[Index])));
			if (Index < 3)
			{
				FDoEGameTestWorld::Place(Players[Index], Wonder, FHex(1, 0));
			}
		}
		BeforeLastTurn();
		// The last Player's Golden Age, if they rolled one, was settled on their Lap 1 turn.
		Test.GrowActive();
		return Test.GameState->GetProgress().Phase == EDoEGamePhase::GameOver;
	}

	/** The result screen of Controller, made the controller of a local player. */
	UDoEResultWidget* MakeResultWidgetFor(ADoEPlayerController* Controller)
	{
		FDoEGameTestWorld::MakeLocal(Controller);
		return CreateWidget<UDoEResultWidget>(Controller, UDoEResultWidget::StaticClass());
	}

	/** Row's texts with " | " between them. */
	FString ShownRow(const UDoEResultWidget* Widget, int32 Row)
	{
		return FText::Join(FText::FromString(TEXT(" | ")), Widget->GetShownRow(Row)).ToString();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEFinalResultsBreakdownTest, "DynastyOfEras.Game.GameMode.FinalResults.BreakDownVictoryPointsBySource",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEFinalResultsBreakdownTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.GameMode->GameRules->SellVictoryPointsTwoPlayers = 3;
	Test.GameMode->Scoring->LeaderAdjacencyVictoryPoints = 0;
	Test.GameMode->Scoring->GoldPerVictoryPoint = 0;
	UDoEBarbarianDefinition* Card = NewObject<UDoEBarbarianDefinition>(Test.GameMode, TEXT("Huns"));
	Card->Loss.VictoryPoints = 2;
	Test.GameMode->Eras[0]->BarbarianCards.Add(Card);
	UDoETileDefinition* Farm = Test.GameMode->Eras[0]->MarketTiles[0].Tile;
	UDoETileDefinition* Village = Test.AddTile(TEXT("Village"), EDoETileCategory::Settlement);
	UDoETileDefinition* Manor = Test.AddTile(TEXT("Manor"), EDoETileCategory::Development);
	Manor->BaseVictoryPoints = 4;
	UDoETileDefinition* Workshop = Test.AddTile(TEXT("Workshop"), EDoETileCategory::Building);
	Workshop->Passive.Kind = EDoEPassiveKind::ActionBonus;
	Workshop->Passive.BonusAction = EDoEBonusAction::Build;
	Workshop->Passive.BonusVictoryPoints = 1;
	UDoETileDefinition* Temple = Test.AddTile(TEXT("Temple"), EDoETileCategory::Building);
	Temple->Culture = 2;
	UDoETileDefinition* Barracks = Test.AddTile(TEXT("Barracks"), EDoETileCategory::Building);
	Barracks->Military = 2;
	UDoETileDefinition* Wonder = Test.AddTile(TEXT("Pyramid"), EDoETileCategory::Wonder);
	Wonder->Passive.Kind = EDoEPassiveKind::EndGameScore;
	Wonder->Passive.VictoryPoints = 6;
	if (!TestTrue(TEXT("The game starts"), Test.StartGame()))
	{
		return false;
	}
	TestTrue(TEXT("No results before the game ends"), Test.GameState->GetFinalResults().IsEmpty());

	ADoEPlayerState* Builder = Test.Active();
	ADoEPlayerState* Seller = Test.Waiting();
	FDoEGameTestWorld::Place(Builder, Wonder, FHex(1, 0));
	FDoEGameTestWorld::Place(Builder, Temple, FHex(0, 1));
	FDoEGameTestWorld::Place(Builder, Barracks, FHex(-1, 0));
	FDoEGameTestWorld::Place(Builder, Workshop, FHex(0, -1));
	// A Village on the edge whose City Ring of three hexes lacks only (2, 1).
	FDoEGameTestWorld::Place(Builder, Village, FHex(3, 0));
	FDoEGameTestWorld::Place(Builder, Farm, FHex(2, 0));
	FDoEGameTestWorld::Place(Builder, Farm, FHex(3, -1));
	DoE::GAS::SetActionDie(*Builder->GetAbilitySystemComponent(), 1, 1);
	if (!TestTrue(TEXT("The Manor completes the City"), Test.BuildNextToCapital(Manor, false, FHex(2, 1)).IsActivated()))
	{
		return false;
	}
	FDoEGameTestWorld::ClaimGoldenAge(Seller, EDoEGoldenAgeChoice::Gold);
	const FWare Ware{ TEXT("Ware3A"), 3 };
	Seller->GetMutableStockpile() = DoE::Rules::FStockpile();
	Seller->GetMutableStockpile().Take({ Ware, Ware });
	DoE::GAS::SetActionDie(*Seller->GetAbilitySystemComponent(), 1, 3);
	FDoEActionTargetData Sell = FDoEGameTestWorld::Die(1);
	Sell.SoldWareKind = Ware.Type;
	if (!TestTrue(TEXT("Two Wares are Sold"), Seller->HandleActionOnServer(DoE::Tags::Event_Action_Sell, Sell.MakeHandle()).IsActivated()))
	{
		return false;
	}
	Test.PlayToGameEnd();

	const TArray<FDoEFinalResult>& Results = Test.GameState->GetFinalResults();
	if (!TestEqual(TEXT("One line per Player"), Results.Num(), 2))
	{
		return false;
	}
	const FDoEFinalResult& First = Results[0];
	TestTrue(TEXT("The Builder leads"), First.Player == Builder && First.Place == 1);
	TestEqual(TEXT("Build: the Manor's base 4"), First.Breakdown.Get(EDoEScoreSource::Build), 4);
	TestEqual(TEXT("City Completion in the Ancient Era: 10"), First.Breakdown.Get(EDoEScoreSource::CityCompletion), 10);
	TestEqual(TEXT("First Era Pioneer: 5"), First.Breakdown.Get(EDoEScoreSource::EraPioneer), 5);
	TestEqual(TEXT("The Workshop's bonus for the Build: 1"), First.Breakdown.Get(EDoEScoreSource::Action), 1);
	TestEqual(TEXT("Highest Culture in five Eras: 3 each"), First.Breakdown.Get(EDoEScoreSource::EraEnd), 15);
	TestEqual(TEXT("The Wonder's end-game score: 6"), First.Breakdown.Get(EDoEScoreSource::EndGame), 6);
	TestEqual(TEXT("The Barracks keep the Barbarians off"), First.Breakdown.Get(EDoEScoreSource::Barbarians), 0);
	TestEqual(TEXT("Victory Points: 4 + 10 + 5 + 1 + 15 + 6"), First.VictoryPoints, 41);
	TestEqual(TEXT("One City Completion"), First.CityCompletions, 1);
	TestEqual(TEXT("Leftover Gold"), First.Gold, FMath::RoundToInt32(FDoEGameTestWorld::GoldOf(Builder)));

	const FDoEFinalResult& Second = Results[1];
	TestTrue(TEXT("The Seller is second"), Second.Player == Seller && Second.Place == 2);
	TestEqual(TEXT("Two Wares at 3 each"), Second.Breakdown.Get(EDoEScoreSource::Action), 6);
	TestEqual(TEXT("The Ancient Era's Barbarians took 2"), Second.Breakdown.Get(EDoEScoreSource::Barbarians), -2);
	TestEqual(TEXT("Nothing from Builds"), Second.Breakdown.Get(EDoEScoreSource::Build), 0);
	TestEqual(TEXT("Victory Points: 6 - 2"), Second.VictoryPoints, 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEFinalResultsSharedWinTest, "DynastyOfEras.Game.GameMode.FinalResults.TiedPlayersShareThePlace",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEFinalResultsSharedWinTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(4);
	if (!TestTrue(TEXT("The game ends"), PlayToSharedWin(Test, [] {})))
	{
		return false;
	}
	const TArray<ADoEPlayerState*> Players = Test.GameState->GetPlayOrder();
	const TArray<FDoEFinalResult>& Results = Test.GameState->GetFinalResults();
	if (!TestEqual(TEXT("One line per Player"), Results.Num(), 4))
	{
		return false;
	}
	const int32 Places[] = { 1, 1, 3, 4 };
	const TCHAR* Names[] = { TEXT("Ann"), TEXT("Bo"), TEXT("Cy"), TEXT("Di") };
	for (int32 Index = 0; Index < 4; ++Index)
	{
		const int32 Line = Results.IndexOfByPredicate([&](const FDoEFinalResult& Result) { return Result.PlayerName == Names[Index]; });
		if (TestTrue(FString::Printf(TEXT("%s has a line"), Names[Index]), Line != INDEX_NONE))
		{
			TestEqual(FString::Printf(TEXT("%s's place"), Names[Index]), Results[Line].Place, Places[Index]);
			TestTrue(TEXT("The line names its Player"), Results[Line].Player == Players[Index]);
		}
		TestEqual(TEXT("Lines go from the best place down"), Results[Index].Place, Places[Index]);
	}
	const TArray<ADoEPlayerState*> Winners = Test.GameState->GetWinners();
	TestTrue(TEXT("Both tied Players win"), Winners.Num() == 2 && Winners.Contains(Players[0]) && Winners.Contains(Players[1]));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEResultWidgetSharedWinTest, "DynastyOfEras.Presentation.Result.ShowsPlacesBreakdownAndTieBreaks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEResultWidgetSharedWinTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(4);
	UDoEResultWidget* Widget = nullptr;
	const bool bGameOver = PlayToSharedWin(Test, [&]
	{
		Widget = MakeResultWidgetFor(Test.ControllerOf(Test.GameState->GetPlayOrder()[2]));
		TestFalse(TEXT("Nothing is shown while the game runs"), Widget->IsResultShown());
	});
	if (!TestTrue(TEXT("The game ends"), bGameOver))
	{
		return false;
	}
	TestTrue(TEXT("The results show once the game is over"), Widget->IsResultShown());
	TestEqual(TEXT("Both winners are named"), Widget->GetWinnerText().ToString(), FString(TEXT("공동 승리: Ann, Bo")));
	TestEqual(TEXT("The header"), ShownRow(Widget, 0),
		FString(TEXT("순위 | 플레이어 | 승점 | 건설 | 도시 완성 | 시대 선구자 | 판매·행동 보너스 | 시대 끝 | 게임 끝 | 야만족 | 완성 도시 수 | 남은 금")));
	// Ann and Bo tie in everything, so either may come first.
	const TSet<FString> First = { ShownRow(Widget, 1), ShownRow(Widget, 2) };
	TestTrue(TEXT("Ann shares first place"), First.Contains(TEXT("1위 | Ann | 2 | 0 | 0 | 0 | 0 | 0 | 2 | 0 | 0 | 7")));
	TestTrue(TEXT("Bo shares first place"), First.Contains(TEXT("1위 | Bo | 2 | 0 | 0 | 0 | 0 | 0 | 2 | 0 | 0 | 7")));
	TestEqual(TEXT("Cy has the same Victory Points but less Gold"), ShownRow(Widget, 3),
		FString(TEXT("3위 | Cy | 2 | 0 | 0 | 0 | 0 | 0 | 2 | 0 | 0 | 5")));
	TestEqual(TEXT("Di's Gold does not make up for Victory Points"), ShownRow(Widget, 4),
		FString(TEXT("4위 | Di | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 50")));
	TestTrue(TEXT("No row after the last Player"), Widget->GetShownRow(5).IsEmpty());

	const UDoEResultWidget* Late = MakeResultWidgetFor(Test.ControllerOf(Test.GameState->GetPlayOrder()[0]));
	TestTrue(TEXT("A screen put up after the game, as for a returning player, shows the results"), Late->IsResultShown());
	TestEqual(TEXT("with the same lines"), ShownRow(Late, 4), ShownRow(Widget, 4));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEResultWidgetQuitTest, "DynastyOfEras.Presentation.Result.OneWinnerAndQuit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEResultWidgetQuitTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.ScoreOnlyPassives();
	if (!TestTrue(TEXT("The last turn is reached"), PlayToLastTurnOfGame(Test, 2)))
	{
		return false;
	}
	const TArray<ADoEPlayerState*> Players = Test.GameState->GetPlayOrder();
	Players[1]->SetPlayerName(TEXT("Bo"));
	FDoEGameTestWorld::GiveGold(Players[1], 1000);
	Test.GrowActive();
	UDoEResultWidget* Widget = MakeResultWidgetFor(Test.ControllerOf(Players[0]));
	TestEqual(TEXT("The one winner is named"), Widget->GetWinnerText().ToString(), FString(TEXT("승리: Bo")));

	int32 NumRequests = 0;
	Widget->OnQuitRequested.AddLambda([&NumRequests] { ++NumRequests; });
	Widget->ClickQuit();
	TestEqual(TEXT("The quit button asks to quit the game"), NumRequests, 1);
	return true;
}

#endif
