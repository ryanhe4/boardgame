#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Data/DoEWareDefinition.h"
#include "DoEGameTestWorld.h"
#include "Presentation/DoEMarketBoard.h"
#include "Rules/DoEGameFlow.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	int32 CountStorehouseWares(const ADoEGameState* GameState)
	{
		int32 Count = 0;
		for (int32 Sector = 1; Sector <= 6; ++Sector)
		{
			Count += GameState->GetStorehouseSector(Sector).Num();
		}
		return Count;
	}

	/** What one Era's start placed in the Storehouse: the Sector, and the Ware last in it (none if nothing was placed). */
	struct FPlacement
	{
		int32 Sector = 0;
		FDoEWare Ware;

		bool operator==(const FPlacement& Other) const { return Sector == Other.Sector && Ware == Other.Ware; }
	};

	FPlacement CurrentPlacement(const ADoEGameState* GameState)
	{
		FPlacement Placement;
		Placement.Sector = GameState->GetProgress().StorehousePlacedSector;
		const TArray<FDoEWare> Wares = GameState->GetStorehouseSector(Placement.Sector);
		if (!Wares.IsEmpty())
		{
			Placement.Ware = Wares.Last();
		}
		return Placement;
	}

	/** Plays a whole game by timeouts, recording each Era's placement as it starts, and the first Round's Market and Action Dice. */
	struct FRecordedGame
	{
		TArray<FPlacement> Placements;
		TArray<FName> FirstMarketSector1;
		TArray<float> FirstActionDice;
	};

	FRecordedGame RecordGame(int32 Seed)
	{
		FRecordedGame Record;
		FDoEGameTestWorld Test(2, Seed);
		Test.GameMode->StartDynastyGame();
		Record.FirstMarketSector1 = Test.GameState->GetMarketSector(1);
		for (const ADoEPlayerState* Player : Test.GameState->GetPlayOrder())
		{
			Record.FirstActionDice.Add(Test.Attribute(Player, UDoEAttributeSet::GetActionDie1Attribute()));
			Record.FirstActionDice.Add(Test.Attribute(Player, UDoEAttributeSet::GetActionDie2Attribute()));
		}
		Record.Placements.Add(CurrentPlacement(Test.GameState));
		EDoEEra LastEra = Test.GameState->GetProgress().Era;
		for (int32 Turn = 0; Turn < 1000 && Test.GameState->GetProgress().Phase == EDoEGamePhase::InProgress; ++Turn)
		{
			Test.TimeOutActive();
			const FDoEGameProgress& Progress = Test.GameState->GetProgress();
			if (Progress.Phase == EDoEGamePhase::InProgress && Progress.Era != LastEra)
			{
				LastEra = Progress.Era;
				Record.Placements.Add(CurrentPlacement(Test.GameState));
			}
		}
		return Record;
	}

	/** Eras whose Markets hold enough of one tile for any game, for driving a bare FGameFlow. */
	TArray<DoE::Rules::FEraSpec> PlainEras()
	{
		using namespace DoE::Rules;
		TArray<FEraSpec> Eras;
		for (int32 Index = 0; Index < FGameFlow::NumEras; ++Index)
		{
			FEraSpec& Era = Eras.AddDefaulted_GetRef();
			Era.Era = static_cast<EEra>(Index);
			Era.MarketTiles.Add({ TEXT("Farm"), 40 });
			Era.BlackMarketTiles.Add({ TEXT("Shrine"), 9 });
		}
		return Eras;
	}

	int32 CountFlowStorehouseWares(const DoE::Rules::FGameFlow& Flow)
	{
		int32 Total = 0;
		for (int32 Sector = 1; Sector <= DoE::Rules::FGameFlow::NumStorehouseSectors; ++Sector)
		{
			Total += Flow.GetStorehouseSector(Sector).Num();
		}
		return Total;
	}

	/** Rolls the flow's current Round if it is not rolled yet, then ends every turn of it with no Bonus Lap. */
	void PlayFlowRound(DoE::Rules::FGameFlow& Flow)
	{
		using namespace DoE::Rules;
		Flow.RollActionDice();
		const int32 Round = Flow.GetRound();
		const EEra Era = Flow.GetEra();
		while (!Flow.IsGameOver() && Flow.GetRound() == Round && Flow.GetEra() == Era)
		{
			Flow.EndTurn(Flow.GetActivePlayer(), Flow.GetLap() >= 2 ? FUsedActionDice(true, true) : FUsedActionDice(true, false));
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEStorehouseEraStartTest, "DynastyOfEras.Game.Storehouse.EachEraStartPlacesOneWare",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEStorehouseEraStartTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	TestEqual(TEXT("Before the game the Storehouse is empty"), CountStorehouseWares(Test.GameState), 0);
	Test.GameMode->StartDynastyGame();

	// The Storehouse starts empty; the Ancient Era's first Round places the first Ware.
	TestEqual(TEXT("The first Era's first Round places one Ware"), CountStorehouseWares(Test.GameState), 1);
	const int32 FirstSector = Test.GameState->GetProgress().StorehousePlacedSector;
	if (!TestTrue(TEXT("The placed Sector is 1 to 6"), FirstSector >= 1 && FirstSector <= 6))
	{
		return false;
	}
	TestEqual(TEXT("That Sector holds the Ware"), Test.GameState->GetStorehouseSector(FirstSector).Num(), 1);
	const FDoEWare First = Test.GameState->GetStorehouseSector(FirstSector)[0];
	TestTrue(TEXT("The Ware is one of the game's Ware kinds"), First.WareType.ToString().StartsWith(TEXT("Ware")));
	TestTrue(TEXT("It carries its own number"), First.Number >= 1 && First.Number <= 6);
	TestEqual(TEXT("A Ware kind keeps its number in the Storehouse"), First.Number, FDoEGameTestWorld::WareNumberOf(First.WareType));

	Test.FinishRollGathering();
	TestEqual(TEXT("The placed Sector stays shown during the Round's turns"), Test.GameState->GetProgress().StorehousePlacedSector, FirstSector);

	// Two Players, two Laps: four turns end each Round. The Era's other Rounds place nothing.
	for (int32 Round = 2; Round <= 3; ++Round)
	{
		for (int32 Turn = 0; Turn < 4; ++Turn)
		{
			Test.GrowActive();
		}
		TestEqual(FString::Printf(TEXT("Round %d has started"), Round), Test.GameState->GetProgress().Round, Round);
		TestEqual(FString::Printf(TEXT("Round %d places no Ware"), Round), CountStorehouseWares(Test.GameState), 1);
		TestEqual(FString::Printf(TEXT("In Round %d the Era's placed Sector is still shown"), Round),
			Test.GameState->GetProgress().StorehousePlacedSector, FirstSector);
	}

	while (Test.GameState->GetProgress().Era == EDoEEra::Ancient)
	{
		Test.GrowActive();
	}
	TestEqual(TEXT("The Era's end keeps every Ware; the Classical Era's first Round adds one"), CountStorehouseWares(Test.GameState), 2);
	const int32 ClassicalSector = Test.GameState->GetProgress().StorehousePlacedSector;
	TestTrue(TEXT("The Classical Era has its own placed Sector"), ClassicalSector >= 1 && ClassicalSector <= 6);

	Test.PlayToGameEnd();
	TestEqual(TEXT("Five Eras place five Wares, all still there at the end"), CountStorehouseWares(Test.GameState), 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEStorehouseSeedTest, "DynastyOfEras.Game.Storehouse.SameSeedPlacesTheSameWares",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEStorehouseSeedTest::RunTest(const FString& Parameters)
{
	const FRecordedGame A = RecordGame(42);
	const FRecordedGame B = RecordGame(42);
	if (!TestEqual(TEXT("A game records five Era starts"), A.Placements.Num(), 5) || !TestEqual(TEXT("So does its replay"), B.Placements.Num(), 5))
	{
		return false;
	}
	for (int32 Era = 0; Era < 5; ++Era)
	{
		TestTrue(FString::Printf(TEXT("Era %d: the same seed places the same Ware in the same Sector"), Era + 1), A.Placements[Era] == B.Placements[Era]);
	}
	TestEqual(TEXT("The same seed deals the same Market"), A.FirstMarketSector1, B.FirstMarketSector1);
	TestEqual(TEXT("The same seed rolls the same Action Dice"), A.FirstActionDice, B.FirstActionDice);

	// Another seed plays another game; the Sectors and Ware kinds vary across its Eras.
	const FRecordedGame C = RecordGame(43);
	bool bDiffers = false;
	TSet<int32> Sectors;
	TSet<FName> Types;
	for (int32 Era = 0; Era < FMath::Min(A.Placements.Num(), C.Placements.Num()); ++Era)
	{
		bDiffers |= !(A.Placements[Era] == C.Placements[Era]);
		Sectors.Add(A.Placements[Era].Sector);
		Types.Add(A.Placements[Era].Ware.WareType);
	}
	TestTrue(TEXT("Another seed places other Wares"), bDiffers);
	TestTrue(TEXT("Wares land in more than one Sector"), Sectors.Num() > 1);
	TestTrue(TEXT("More than one Ware kind is drawn"), Types.Num() > 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEStorehouseReplicatesTest, "DynastyOfEras.Game.Storehouse.ReplicatesWithTheProgress",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEStorehouseReplicatesTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();

	const FStructProperty* Progress = FindFProperty<FStructProperty>(ADoEGameState::StaticClass(), TEXT("Progress"));
	if (!TestNotNull(TEXT("The GameState holds the progress"), Progress))
	{
		return false;
	}
	TestTrue(TEXT("The progress replicates"), Progress->HasAnyPropertyFlags(CPF_Net));
	for (const TCHAR* Name : { TEXT("Storehouse"), TEXT("StorehousePlacedSector") })
	{
		const FProperty* Field = FindFProperty<FProperty>(FDoEGameProgress::StaticStruct(), Name);
		if (TestNotNull(FString::Printf(TEXT("The progress holds %s"), Name), Field))
		{
			TestFalse(FString::Printf(TEXT("%s replicates with it"), Name), Field->HasAnyPropertyFlags(CPF_RepSkip));
		}
	}

	// A client GameState receives the progress as the net driver delivers it: the property, then its RepNotify.
	ADoEGameState* Client = Test.World->SpawnActorDeferred<ADoEGameState>(ADoEGameState::StaticClass(), FTransform::Identity);
	Client->SwapRoles();
	Client->FinishSpawning(FTransform::Identity);
	const FDoEGameProgress Published = Test.GameState->GetProgress();
	Progress->CopyCompleteValue(Progress->ContainerPtrToValuePtr<void>(Client), &Published);
	const int32 Sector = Published.StorehousePlacedSector;
	TestEqual(TEXT("The client sees the placed Sector"), Client->GetProgress().StorehousePlacedSector, Sector);
	TestEqual(TEXT("The client sees the Storehouse's Wares"), Client->GetStorehouseSector(Sector), Test.GameState->GetStorehouseSector(Sector));
	TestEqual(TEXT("A Sector out of range holds nothing"), Client->GetStorehouseSector(7).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEStorehouseBadWareTypesTest, "DynastyOfEras.Game.Storehouse.BadWareTypesStopTheStart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEStorehouseBadWareTypesTest::RunTest(const FString& Parameters)
{
	struct FCase
	{
		const TCHAR* What;
		TFunction<void(UDoEGameRulesDefinition&)> Break;
	};
	const FCase Cases[] = {
		{ TEXT("eleven Ware kinds"), [](UDoEGameRulesDefinition& Rules) { Rules.WareTypes.Pop(); } },
		{ TEXT("thirteen Ware kinds"), [](UDoEGameRulesDefinition& Rules)
			{
				UDoEWareDefinition* Extra = NewObject<UDoEWareDefinition>(&Rules, TEXT("WareExtra"));
				Extra->Number = 1;
				Extra->Count = 1;
				Rules.WareTypes.Add(Extra);
			} },
		{ TEXT("three Ware kinds on number 1 and one on number 2"), [](UDoEGameRulesDefinition& Rules)
			{
				for (UDoEWareDefinition* Ware : Rules.WareTypes)
				{
					if (Ware->Number == 2)
					{
						Ware->Number = 1;
						break;
					}
				}
			} },
		{ TEXT("a Ware kind numbered 7"), [](UDoEGameRulesDefinition& Rules) { Rules.WareTypes[0]->Number = 7; } },
		{ TEXT("a Ware kind with no copies"), [](UDoEGameRulesDefinition& Rules) { Rules.WareTypes[0]->Count = 0; } },
		{ TEXT("a missing Ware kind"), [](UDoEGameRulesDefinition& Rules) { Rules.WareTypes[0] = nullptr; } },
		{ TEXT("the same Ware kind twice"), [](UDoEGameRulesDefinition& Rules)
			{
				// Number 1's two types become one type listed twice: still two per number and twelve entries.
				UDoEWareDefinition* FirstOfNumber1 = nullptr;
				for (TObjectPtr<UDoEWareDefinition>& Ware : Rules.WareTypes)
				{
					if (Ware->Number == 1)
					{
						if (FirstOfNumber1 == nullptr)
						{
							FirstOfNumber1 = Ware;
						}
						else
						{
							Ware = FirstOfNumber1;
						}
					}
				}
			} },
	};
	for (const FCase& Case : Cases)
	{
		FDoEGameTestWorld Test(2);
		Case.Break(*Test.GameMode->GameRules);
		TestFalse(FString::Printf(TEXT("A game with %s does not start"), Case.What), Test.GameMode->StartDynastyGame());
		TestEqual(FString::Printf(TEXT("With %s nothing is in progress"), Case.What), Test.GameState->GetProgress().Phase, EDoEGamePhase::WaitingToStart);
	}

	FDoEGameTestWorld Valid(2);
	TestTrue(TEXT("Twelve Ware kinds, two per number, each with copies, start a game"), Valid.GameMode->StartDynastyGame());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEStorehousePlacedByTest, "DynastyOfEras.Game.Storehouse.TheEraFirstPlayerRollsTheSector",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEStorehousePlacedByTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(3);
	TestNull(TEXT("Before the game nobody has rolled for the Storehouse"), Test.GameState->GetProgress().StorehousePlacedBy.Get());
	Test.GameMode->StartDynastyGame();
	ADoEPlayerState* AncientFirst = Test.GameState->GetPlayOrder()[0];
	TestTrue(TEXT("The Ancient Era's Ware is rolled by its first Round's first Player"),
		Test.GameState->GetProgress().StorehousePlacedBy.Get() == AncientFirst);

	// Grow through the Era's other Rounds: the roller stays shown for the whole Era.
	while (Test.GameState->GetProgress().Round < 3)
	{
		Test.GrowActive();
	}
	TestTrue(TEXT("In the Era's last Round the same Player is still shown"), Test.GameState->GetProgress().StorehousePlacedBy.Get() == AncientFirst);

	while (Test.GameState->GetProgress().Era == EDoEEra::Ancient)
	{
		Test.GrowActive();
	}
	TestTrue(TEXT("The Classical Era's Ware is rolled by its first Round's first Player"),
		Test.GameState->GetProgress().StorehousePlacedBy.Get() == Test.GameState->GetPlayOrder()[0]);

	Test.PlayToGameEnd();
	TestNull(TEXT("Once the game is over nobody is shown"), Test.GameState->GetProgress().StorehousePlacedBy.Get());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEStorehouseFlowStartsEmptyTest, "DynastyOfEras.Rules.GameFlow.Storehouse.StartsEmptyAndFillsAtEraStart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEStorehouseFlowStartsEmptyTest::RunTest(const FString& Parameters)
{
	using namespace DoE::Rules;
	const TArray<FWareSpec> Wares = { { TEXT("Spices"), 3, 4 } };
	TOptional<FGameFlow> Flow = FGameFlow::Start(2, PlainEras(), 5, 4, {}, Wares);
	if (!TestTrue(TEXT("The flow starts"), Flow.IsSet()))
	{
		return false;
	}
	for (int32 Sector = 1; Sector <= FGameFlow::NumStorehouseSectors; ++Sector)
	{
		TestEqual(FString::Printf(TEXT("Storehouse Sector %d starts empty"), Sector), Flow->GetStorehouseSector(Sector).Num(), 0);
	}
	TestEqual(TEXT("Nothing is placed before the Era's first Round is rolled"), Flow->GetStorehousePlacedSector(), 0);

	Flow->RollActionDice();
	const int32 Placed = Flow->GetStorehousePlacedSector();
	if (TestTrue(TEXT("Rolling the Era's first Round places a Ware"), Placed >= 1 && Placed <= 6))
	{
		const TConstArrayView<FWare> Sector = Flow->GetStorehouseSector(Placed);
		if (TestEqual(TEXT("One Ware"), Sector.Num(), 1))
		{
			TestEqual(TEXT("Of the only type"), Sector[0].Type, FName(TEXT("Spices")));
			TestEqual(TEXT("With its number"), Sector[0].Number, 3);
		}
	}
	Flow->RollActionDice();
	TestEqual(TEXT("A second roll in the same Round places nothing"), CountFlowStorehouseWares(*Flow), 1);

	PlayFlowRound(*Flow);
	TestEqual(TEXT("Round 2 of the Era has started"), Flow->GetRound(), 2);
	PlayFlowRound(*Flow);
	TestEqual(TEXT("Round 3 of the Era has started"), Flow->GetRound(), 3);
	Flow->RollActionDice();
	TestEqual(TEXT("The Era's later Rounds place nothing"), CountFlowStorehouseWares(*Flow), 1);
	TestEqual(TEXT("The Era's placed Sector stays for the whole Era"), Flow->GetStorehousePlacedSector(), Placed);

	PlayFlowRound(*Flow);
	TestTrue(TEXT("The next Era has started"), Flow->GetEra() == EEra::Classical);
	TestEqual(TEXT("Nothing is placed in the new Era before its first Round is rolled"), Flow->GetStorehousePlacedSector(), 0);
	Flow->RollActionDice();
	TestEqual(TEXT("The next Era's first Round places one more Ware, keeping the first"), CountFlowStorehouseWares(*Flow), 2);
	TestTrue(TEXT("The new Era has its own placed Sector"), Flow->GetStorehousePlacedSector() >= 1 && Flow->GetStorehousePlacedSector() <= 6);

	TestEqual(TEXT("Sector 0 holds nothing"), Flow->GetStorehouseSector(0).Num(), 0);
	TestEqual(TEXT("Sector 7 holds nothing"), Flow->GetStorehouseSector(7).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEStorehouseEmptyPileTest, "DynastyOfEras.Rules.GameFlow.Storehouse.NothingIsPlacedOnceThePileRunsOut",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEStorehouseEmptyPileTest::RunTest(const FString& Parameters)
{
	using namespace DoE::Rules;
	// Two Wares in the pile: three Eras fewer than the game has. (A game's twelve Ware kinds never run out in five Eras.)
	const TArray<FWareSpec> Wares = { { TEXT("Spices"), 3, 1 }, { TEXT("Silk"), 5, 1 } };
	TOptional<FGameFlow> Flow = FGameFlow::Start(2, PlainEras(), 7, 4, {}, Wares);
	if (!TestTrue(TEXT("The flow starts"), Flow.IsSet()))
	{
		return false;
	}
	TArray<int32> PlacedSectors;
	while (!Flow->IsGameOver() && PlacedSectors.Num() < FGameFlow::NumEras)
	{
		Flow->RollActionDice();
		PlacedSectors.Add(Flow->GetStorehousePlacedSector());
		for (int32 Round = 0; Round < FGameFlow::RoundsPerEra; ++Round)
		{
			PlayFlowRound(*Flow);
		}
	}
	TestTrue(TEXT("The game is over"), Flow->IsGameOver());
	TestEqual(TEXT("Both Wares are placed, then nothing more"), CountFlowStorehouseWares(*Flow), 2);
	if (TestEqual(TEXT("Five Eras were played"), PlacedSectors.Num(), FGameFlow::NumEras))
	{
		TestTrue(TEXT("Era 1 places a Ware"), PlacedSectors[0] >= 1);
		TestTrue(TEXT("Era 2 places a Ware"), PlacedSectors[1] >= 1);
		for (int32 Era = 2; Era < FGameFlow::NumEras; ++Era)
		{
			TestEqual(FString::Printf(TEXT("Era %d places nothing"), Era + 1), PlacedSectors[Era], 0);
		}
	}
	TestEqual(TEXT("Once the game is over no Sector is shown as placed"), Flow->GetStorehousePlacedSector(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEStorehouseFlowKeepsOtherDrawsTest, "DynastyOfEras.Rules.GameFlow.Storehouse.LeavesMarketAndActionDiceAsTheyWere",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEStorehouseFlowKeepsOtherDrawsTest::RunTest(const FString& Parameters)
{
	using namespace DoE::Rules;
	TArray<FEraSpec> Eras;
	for (int32 Index = 0; Index < FGameFlow::NumEras; ++Index)
	{
		FEraSpec& Era = Eras.AddDefaulted_GetRef();
		Era.Era = static_cast<EEra>(Index);
		Era.MarketTiles.Add({ TEXT("Farm"), 20 });
		Era.MarketTiles.Add({ TEXT("Mine"), 20 });
		Era.BlackMarketTiles.Add({ TEXT("Shrine"), 5 });
		Era.BlackMarketTiles.Add({ TEXT("Temple"), 5 });
	}
	TArray<FWareSpec> Wares;
	for (int32 Number = 1; Number <= 6; ++Number)
	{
		Wares.Add({ FName(*FString::Printf(TEXT("Ware%dA"), Number)), Number, 2 });
		Wares.Add({ FName(*FString::Printf(TEXT("Ware%dB"), Number)), Number, 2 });
	}

	// Everything the stream decides outside the Storehouse: play order, every Round's Action Dice and every Era's Markets.
	auto Record = [&Eras](const TArray<FWareSpec>& WareTypes)
	{
		TArray<FString> Draws;
		TOptional<FGameFlow> Flow = FGameFlow::Start(3, Eras, 11, 4, {}, WareTypes);
		while (Flow.IsSet() && !Flow->IsGameOver())
		{
			if (Flow->GetLap() == 1 && Flow->GetActivePlayer() == Flow->GetRoundOrder()[0])
			{
				for (const FActionDiceRoll& Roll : Flow->RollActionDice())
				{
					Draws.Add(FString::Printf(TEXT("%d%d"), Roll[0], Roll[1]));
				}
				for (int32 Sector = 1; Sector <= FGameFlow::NumMarketSectors; ++Sector)
				{
					for (const FName Tile : Flow->GetMarketSector(Sector))
					{
						Draws.Add(Tile.ToString());
					}
				}
				for (const FName Tile : Flow->GetBlackMarket())
				{
					Draws.Add(Tile.ToString());
				}
			}
			Flow->EndTurn(Flow->GetActivePlayer(), Flow->GetLap() >= 2 ? FUsedActionDice(true, true) : FUsedActionDice(true, false));
		}
		return Draws;
	};
	const TArray<FString> Without = Record({});
	TestEqual(TEXT("Fifteen Rounds of dice and Markets are recorded"), Without.Num() > 15 * 3, true);
	TestEqual(TEXT("Stocking the Storehouse changes no Action Die roll, Market or Black Market of the same seed"), Record(Wares), Without);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEStorehouseBoardTest, "DynastyOfEras.Presentation.MarketBoard.ShowsTheStorehouse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEStorehouseBoardTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	ADoEMarketBoard* Board = Test.World->SpawnActor<ADoEMarketBoard>();
	Board->ShowMarketOf(Test.GameState);
	for (int32 Sector = 1; Sector <= 6; ++Sector)
	{
		TestEqual(FString::Printf(TEXT("Storehouse Sector %d is drawn empty before the game"), Sector), Board->GetStorehouseWaresShown(Sector).Num(), 0);
		TestTrue(FString::Printf(TEXT("Storehouse Sector %d shows its number"), Sector),
			Board->GetStorehouseLabelText(Sector).ToString().Contains(FString::FromInt(Sector)));
	}
	TestEqual(TEXT("No Storehouse Sector is highlighted before the game"), Board->GetHighlightedStorehouseSector(), 0);

	Test.StartGame();
	const int32 Placed = Test.GameState->GetProgress().StorehousePlacedSector;
	TestEqual(TEXT("The board shows the placed Ware"), Board->GetStorehouseWaresShown(Placed), Test.GameState->GetStorehouseSector(Placed));
	TestEqual(TEXT("It highlights the Sector the Era placed it in"), Board->GetHighlightedStorehouseSector(), Placed);
	const FDoEWare Ware = Test.GameState->GetStorehouseSector(Placed)[0];
	const FString Label = Board->GetStorehouseLabelText(Placed).ToString();
	TestTrue(FString::Printf(TEXT("The label names the Ware's type (%s)"), *Label), Label.Contains(Ware.WareType.ToString()));
	TestTrue(FString::Printf(TEXT("The label shows the Ware's number (%s)"), *Label), Label.Contains(FString::FromInt(Ware.Number)));

	// Two Players, two Laps: four turns end Round 1. The highlight stays on for the Era's next Round.
	for (int32 Turn = 0; Turn < 4; ++Turn)
	{
		Test.GrowActive();
	}
	TestEqual(TEXT("Round 2 has started"), Test.GameState->GetProgress().Round, 2);
	TestEqual(TEXT("The Era's placed Sector stays highlighted in Round 2"), Board->GetHighlightedStorehouseSector(), Placed);

	// The Storehouse stands beside the Market, clear of every Market Sector and the Black Market, and within the Market's
	// footprint, which the Roll Gathering stands around.
	FBox Market = Board->GetBlackMarketWorldBounds();
	for (int32 Sector = 1; Sector <= 6; ++Sector)
	{
		Market += Board->GetSectorWorldBounds(Sector);
	}
	for (int32 Sector = 1; Sector <= 6; ++Sector)
	{
		const FBox Bounds = Board->GetStorehouseWorldBounds(Sector);
		TestTrue(FString::Printf(TEXT("Storehouse Sector %d stands within the Market's footprint"), Sector),
			Market.IsInsideXY(Bounds.Min) && Market.IsInsideXY(Bounds.Max));
		if (Sector < 6)
		{
			TestTrue(FString::Printf(TEXT("Storehouse Sector %d stands beyond Sector %d, read from the south"), Sector, Sector + 1),
				Bounds.GetCenter().X > Board->GetStorehouseWorldBounds(Sector + 1).GetCenter().X);
		}
		for (int32 MarketSector = 1; MarketSector <= 6; ++MarketSector)
		{
			TestFalse(FString::Printf(TEXT("Storehouse Sector %d does not overlap Market Sector %d"), Sector, MarketSector),
				Board->GetStorehouseWorldBounds(Sector).Intersect(Board->GetSectorWorldBounds(MarketSector)));
		}
		TestFalse(FString::Printf(TEXT("Storehouse Sector %d does not overlap the Black Market"), Sector),
			Board->GetStorehouseWorldBounds(Sector).Intersect(Board->GetBlackMarketWorldBounds()));
	}
	return true;
}

#endif
