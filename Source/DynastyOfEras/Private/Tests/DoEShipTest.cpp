#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "GAS/DoEActionEffects.h"
#include "Rules/DoEWares.h"

using DoE::Rules::FHex;
using DoE::Rules::FWare;
using DoE::Test::FDoEGameTestWorld;

namespace
{
	/** Next to the Capital, so any Tile Value connects: a River hex and a Coast hex in the test Territory (ShipTerritory). */
	const FHex RiverHex(1, 0);
	const FHex CoastHex(-1, 0);
	/** Next to the Capital too, but Plains. */
	const FHex PlainsHex(0, 1);

	/** Makes RiverHex River and CoastHex Coast in the test Territory map, which is otherwise all Plains. Call before StartDynastyGame. */
	void ShipTerritory(const FDoEGameTestWorld& Test)
	{
		for (FDoEMapHex& Hex : Test.GameMode->TerritoryMap->Hexes)
		{
			if (Hex.Q == RiverHex.Q && Hex.R == RiverHex.R)
			{
				Hex.Terrain = EDoETerrain::River;
			}
			else if (Hex.Q == CoastHex.Q && Hex.R == CoastHex.R)
			{
				Hex.Terrain = EDoETerrain::Coast;
			}
		}
	}

	/** Adds a Ship type, allowed on River and Coast, whose Build Effect advances on the Play Order Track, and water to Build it on. Call before StartDynastyGame. */
	UDoETileDefinition* AddShip(const FDoEGameTestWorld& Test)
	{
		UDoETileDefinition* Ship = Test.AddTile(TEXT("Ship"), EDoETileCategory::Ship);
		Ship->AllowedTerrain = { EDoETerrain::River, EDoETerrain::Coast };
		Ship->bAdvancesOnPlayOrderTrack = true;
		ShipTerritory(Test);
		return Ship;
	}

	/** Puts the Ship into the Player's Holding Area and asks to Build it on Hex, taking Storehouse Sector Sector (0 for none), with Request. */
	FDoEActionResult BuildShip(ADoEPlayerState* Player, const UDoETileDefinition* Ship, const FHex& Hex, int32 Sector,
		FDoEActionTargetData Request)
	{
		// A Golden Age rolled by chance would hold every action back.
		FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
		const TOptional<int32> Slot = Player->GetMutableHoldingArea().Add(Ship->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);
		Request.HoldingAreaSlot = static_cast<uint8>(Slot.Get(0));
		Request.SetTargetHex(Hex);
		Request.StorehouseSector = static_cast<uint8>(Sector);
		return Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Request.MakeHandle());
	}

	FDoEStockpileSlot SlotOf(FName WareType, int32 Number, int32 Count)
	{
		FDoEStockpileSlot Slot;
		Slot.WareType = WareType;
		Slot.Number = Number;
		Slot.Count = Count;
		return Slot;
	}

	/** The replicated Stockpile: Expected's slots first, the rest empty. */
	bool StockpileIs(const ADoEPlayerState* Player, TArray<FDoEStockpileSlot> Expected)
	{
		Expected.SetNum(DoE::Rules::FStockpile::NumSlots);
		return Player->GetStockpileSlots() == Expected;
	}

	/** A Storehouse Sector without Wares at the start of the game, which places one Ware in one Sector. */
	int32 EmptySector(const FDoEGameTestWorld& Test)
	{
		for (int32 Sector = 1; Sector <= 6; ++Sector)
		{
			if (Test.GameState->GetStorehouseSector(Sector).IsEmpty())
			{
				return Sector;
			}
		}
		return 0;
	}

	/** The test Ware kinds of a number other than Ware's, all different: Ware<N>A for three numbers N. */
	TArray<FWare> ThreeOtherWares(const FDoEWare& Ware)
	{
		TArray<FWare> Others;
		for (int32 Number = 1; Number <= 6 && Others.Num() < 3; ++Number)
		{
			if (Number != Ware.Number)
			{
				Others.Add({ FName(*FString::Printf(TEXT("Ware%dA"), Number)), Number });
			}
		}
		return Others;
	}

	/** The place on the Play Order Track (0 for the first) of Player, from the replicated track. */
	int32 PlaceOf(const FDoEGameTestWorld& Test, const ADoEPlayerState* Player)
	{
		const TArray<FDoEPlayOrderPlace>& Track = Test.GameState->GetProgress().PlayOrderTrack;
		for (int32 Place = 0; Place < Track.Num(); ++Place)
		{
			if (Track[Place].Players.Contains(Player))
			{
				return Place;
			}
		}
		return INDEX_NONE;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEShipTakesSectorTest, "DynastyOfEras.Game.Ship.TakesTheChosenSectorIntoTheStockpile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEShipTakesSectorTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Ship = AddShip(Test);
	if (!TestTrue(TEXT("The game starts"), Test.StartGame()))
	{
		return false;
	}
	ADoEPlayerState* Player = Test.Active();
	const int32 Sector = Test.GameState->GetProgress().StorehousePlacedSector;
	const FDoEWare Ware = Test.GameState->GetStorehouseSector(Sector)[0];
	TestTrue(TEXT("The Stockpile starts empty"), StockpileIs(Player, {}));

	if (!TestTrue(TEXT("The Ship is Built on River"), BuildShip(Player, Ship, RiverHex, Sector, FDoEGameTestWorld::Die(1)).IsActivated()))
	{
		return false;
	}
	TestEqual(TEXT("The chosen Sector is empty"), Test.GameState->GetStorehouseSector(Sector).Num(), 0);
	TestTrue(TEXT("Its Ware is in the Player's Stockpile"), StockpileIs(Player, { SlotOf(Ware.WareType, Ware.Number, 1) }));
	TestTrue(TEXT("The Ship stands on the Territory"), Player->GetTerritory()->GetTile(RiverHex) != nullptr);
	TestEqual(TEXT("as a Ship"), Player->GetTerritory()->GetTile(RiverHex)->Category, DoE::Rules::ETileCategory::Ship);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEShipStacksTest, "DynastyOfEras.Game.Ship.StacksTheSameKindInOneSlot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEShipStacksTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Ship = AddShip(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	const int32 Sector = Test.GameState->GetProgress().StorehousePlacedSector;
	const FDoEWare Ware = Test.GameState->GetStorehouseSector(Sector)[0];
	const TArray<FWare> Others = ThreeOtherWares(Ware);
	// Slot 1 holds another type; slot 2 already holds one of the Sector's type.
	Player->GetMutableStockpile().Take({ Others[0], FWare{ Ware.WareType, Ware.Number } });

	if (!TestTrue(TEXT("The Ship is Built on Coast"), BuildShip(Player, Ship, CoastHex, Sector, FDoEGameTestWorld::Die(1)).IsActivated()))
	{
		return false;
	}
	TestTrue(TEXT("The Ware stacks on the slot of its type"), StockpileIs(Player,
		{ SlotOf(Others[0].Type, Others[0].Number, 1), SlotOf(Ware.WareType, Ware.Number, 2) }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEShipEmptySectorTest, "DynastyOfEras.Game.Ship.EmptySectorOnlyAdvances",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEShipEmptySectorTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Ship = AddShip(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	const int32 Sector = EmptySector(Test);
	const int32 PlaceBefore = PlaceOf(Test, Player);

	if (!TestTrue(TEXT("A Ship taking an empty Sector is Built"), BuildShip(Player, Ship, RiverHex, Sector, FDoEGameTestWorld::Die(1)).IsActivated()))
	{
		return false;
	}
	TestTrue(TEXT("The Stockpile stays empty"), StockpileIs(Player, {}));
	TestEqual(TEXT("The Player still advances one place"), PlaceOf(Test, Player), PlaceBefore + 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEShipAdvancesTest, "DynastyOfEras.Game.Ship.AdvancesOncePerShipFromTheNextRound",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEShipAdvancesTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Ship = AddShip(Test);
	Test.StartGame();
	const TArray<ADoEPlayerState*> FirstOrder = ToRawPtrTArrayUnsafe(Test.GameState->GetProgress().RoundOrder);
	ADoEPlayerState* First = FirstOrder[0];
	ADoEPlayerState* Second = FirstOrder[1];

	Test.GrowActive();
	TestTrue(TEXT("The second Player Builds a Ship in Lap 1"), BuildShip(Second, Ship, RiverHex, 1, FDoEGameTestWorld::Die(1)).IsActivated());
	TestEqual(TEXT("One place ahead"), PlaceOf(Test, Second), 1);
	TestTrue(TEXT("This Round's order stays"), ToRawPtrTArrayUnsafe(Test.GameState->GetProgress().RoundOrder) == FirstOrder);
	Test.GrowActive();
	TestTrue(TEXT("And another in Lap 2"), BuildShip(Second, Ship, CoastHex, 2, FDoEGameTestWorld::Die(2)).IsActivated());
	TestEqual(TEXT("Two Ships, two places ahead"), PlaceOf(Test, Second), 2);

	TestEqual(TEXT("Round 2 has started"), Test.GameState->GetProgress().Round, 2);
	const TArray<ADoEPlayerState*> NextOrder = { Second, First };
	TestTrue(TEXT("Round 2's order puts the Ship's Player first"), ToRawPtrTArrayUnsafe(Test.GameState->GetProgress().RoundOrder) == NextOrder);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEShipRefusedTest, "DynastyOfEras.Game.Ship.RefusedWithReasonAndNoChange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEShipRefusedTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Ship = AddShip(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	const int32 Sector = Test.GameState->GetProgress().StorehousePlacedSector;
	const FDoEWare Ware = Test.GameState->GetStorehouseSector(Sector)[0];
	const int32 PlaceBefore = PlaceOf(Test, Player);

	TestEqual(TEXT("A Ship on Plains is refused"), BuildShip(Player, Ship, PlainsHex, Sector, FDoEGameTestWorld::Die(1)).Rejection,
		EDoEActionRejection::TerrainNotAllowed);
	Player->GetMutableHoldingArea().Remove(1);
	TestEqual(TEXT("A Ship naming no Storehouse Sector is refused"), BuildShip(Player, Ship, RiverHex, 0, FDoEGameTestWorld::Die(1)).Rejection,
		EDoEActionRejection::InvalidStorehouseSector);
	Player->GetMutableHoldingArea().Remove(1);
	TestEqual(TEXT("A Sector out of range is refused"), BuildShip(Player, Ship, RiverHex, 7, FDoEGameTestWorld::Die(1)).Rejection,
		EDoEActionRejection::InvalidStorehouseSector);
	Player->GetMutableHoldingArea().Remove(1);

	const TArray<FWare> Others = ThreeOtherWares(Ware);
	Player->GetMutableStockpile().Take(Others);
	Player->PublishTerritoryAndHoldingArea();
	const TArray<FDoEStockpileSlot> StockpileBefore = Player->GetStockpileSlots();
	TestEqual(TEXT("A Ship that would bring a fourth type is refused"), BuildShip(Player, Ship, RiverHex, Sector, FDoEGameTestWorld::Die(1)).Rejection,
		EDoEActionRejection::InvalidKeptWareTypes);

	TestTrue(TEXT("The refusals left the Stockpile alone"), Player->GetStockpileSlots() == StockpileBefore);
	TestEqual(TEXT("and the Storehouse"), Test.GameState->GetStorehouseSector(Sector).Num(), 1);
	TestEqual(TEXT("and the Play Order Track"), PlaceOf(Test, Player), PlaceBefore);
	TestTrue(TEXT("and the Territory"), Player->GetTerritory()->GetTile(RiverHex) == nullptr);
	TestEqual(TEXT("and the Ship is still held"), Player->GetHoldingArea().GetSlot(1), Ship->GetTileId());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEShipKeepsChosenTypesTest, "DynastyOfEras.Game.Ship.Overflow.KeepsTheThreeChosenTypes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEShipKeepsChosenTypesTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Ship = AddShip(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	const int32 Sector = Test.GameState->GetProgress().StorehousePlacedSector;
	const FDoEWare Ware = Test.GameState->GetStorehouseSector(Sector)[0];
	const TArray<FWare> Others = ThreeOtherWares(Ware);
	// Two of the first held type, one each of the others.
	Player->GetMutableStockpile().Take({ Others[0], Others[0], Others[1], Others[2] });

	FDoEActionTargetData Request = FDoEGameTestWorld::Die(1);
	Request.KeptWareTypes = { Others[2].Type, Ware.WareType, Others[0].Type };
	if (!TestTrue(TEXT("The Ship keeping three of the four types is Built"), BuildShip(Player, Ship, RiverHex, Sector, Request).IsActivated()))
	{
		return false;
	}
	TestTrue(TEXT("Only the kept types are left: the new one takes the dropped type's slot"), StockpileIs(Player,
		{ SlotOf(Others[0].Type, Others[0].Number, 2), SlotOf(Ware.WareType, Ware.Number, 1), SlotOf(Others[2].Type, Others[2].Number, 1) }));
	TestEqual(TEXT("The Sector is empty"), Test.GameState->GetStorehouseSector(Sector).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEShipKeepsHeldTypesTest, "DynastyOfEras.Game.Ship.Overflow.CanDropTheIncomingTypeAndStillEmptiesTheSector",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEShipKeepsHeldTypesTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Ship = AddShip(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	const int32 Sector = Test.GameState->GetProgress().StorehousePlacedSector;
	const FDoEWare Ware = Test.GameState->GetStorehouseSector(Sector)[0];
	const TArray<FWare> Others = ThreeOtherWares(Ware);
	Player->GetMutableStockpile().Take(Others);

	FDoEActionTargetData Request = FDoEGameTestWorld::Die(1);
	Request.KeptWareTypes = { Others[0].Type, Others[1].Type, Others[2].Type };
	if (!TestTrue(TEXT("The Ship keeping the three held types is Built"), BuildShip(Player, Ship, RiverHex, Sector, Request).IsActivated()))
	{
		return false;
	}
	TestTrue(TEXT("The held types stay as they were"), StockpileIs(Player, { SlotOf(Others[0].Type, Others[0].Number, 1),
		SlotOf(Others[1].Type, Others[1].Number, 1), SlotOf(Others[2].Type, Others[2].Number, 1) }));
	TestEqual(TEXT("The Sector is empty all the same: its Ware is dropped"), Test.GameState->GetStorehouseSector(Sector).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEShipWrongKeptTypesTest, "DynastyOfEras.Game.Ship.Overflow.WrongKeptTypesAreRefusedWithNoChange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEShipWrongKeptTypesTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Ship = AddShip(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	const int32 Sector = Test.GameState->GetProgress().StorehousePlacedSector;
	const FDoEWare Ware = Test.GameState->GetStorehouseSector(Sector)[0];
	const TArray<FWare> Others = ThreeOtherWares(Ware);
	Player->GetMutableStockpile().Take(Others);
	Player->PublishTerritoryAndHoldingArea();
	const TArray<FDoEStockpileSlot> StockpileBefore = Player->GetStockpileSlots();
	const int32 PlaceBefore = PlaceOf(Test, Player);
	// A type of a number none of the four have: neither held nor in the Sector.
	FName Unlisted;
	for (int32 Number = 1; Number <= 6; ++Number)
	{
		if (Number != Ware.Number && !Others.ContainsByPredicate([Number](const FWare& Other) { return Other.Number == Number; }))
		{
			Unlisted = FName(*FString::Printf(TEXT("Ware%dA"), Number));
		}
	}

	struct FWrongCase
	{
		const TCHAR* What;
		TArray<FName> Kept;
	};
	const FWrongCase Wrong[] = {
		{ TEXT("Two types"), { Ware.WareType, Others[0].Type } },
		{ TEXT("Four types"), { Ware.WareType, Others[0].Type, Others[1].Type, Others[2].Type } },
		{ TEXT("A type neither held nor incoming"), { Ware.WareType, Others[0].Type, Unlisted } },
		{ TEXT("The same type twice"), { Ware.WareType, Others[0].Type, Others[0].Type } },
	};
	for (const FWrongCase& Case : Wrong)
	{
		FDoEActionTargetData Request = FDoEGameTestWorld::Die(1);
		Request.KeptWareTypes = Case.Kept;
		TestEqual(FString(Case.What) + TEXT(" are refused"), BuildShip(Player, Ship, RiverHex, Sector, Request).Rejection,
			EDoEActionRejection::InvalidKeptWareTypes);
		Player->GetMutableHoldingArea().Remove(1);
	}

	TestTrue(TEXT("The refusals left the Stockpile alone"), Player->GetStockpileSlots() == StockpileBefore);
	TestEqual(TEXT("and the Storehouse"), Test.GameState->GetStorehouseSector(Sector).Num(), 1);
	TestEqual(TEXT("and the Play Order Track"), PlaceOf(Test, Player), PlaceBefore);
	TestTrue(TEXT("and the Territory"), Player->GetTerritory()->GetTile(RiverHex) == nullptr);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEShipKeptTypesWithoutOverflowTest, "DynastyOfEras.Game.Ship.Overflow.KeptTypesWithoutOverflowAreRefused",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEShipKeptTypesWithoutOverflowTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Ship = AddShip(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	const int32 Sector = Test.GameState->GetProgress().StorehousePlacedSector;
	const FDoEWare Ware = Test.GameState->GetStorehouseSector(Sector)[0];
	const TArray<FWare> Others = ThreeOtherWares(Ware);
	// Two held types and the incoming one make three: all fit.
	Player->GetMutableStockpile().Take({ Others[0], Others[1] });

	FDoEActionTargetData Request = FDoEGameTestWorld::Die(1);
	Request.KeptWareTypes = { Ware.WareType, Others[0].Type, Others[1].Type };
	TestEqual(TEXT("Naming types to keep when all three fit is refused"), BuildShip(Player, Ship, RiverHex, Sector, Request).Rejection,
		EDoEActionRejection::InvalidKeptWareTypes);
	TestEqual(TEXT("The Sector keeps its Ware"), Test.GameState->GetStorehouseSector(Sector).Num(), 1);
	Player->GetMutableHoldingArea().Remove(1);

	TestTrue(TEXT("Without them the Ship is Built"), BuildShip(Player, Ship, RiverHex, Sector, FDoEGameTestWorld::Die(1)).IsActivated());
	TestTrue(TEXT("and every type is taken"), StockpileIs(Player, { SlotOf(Others[0].Type, Others[0].Number, 1),
		SlotOf(Others[1].Type, Others[1].Number, 1), SlotOf(Ware.WareType, Ware.Number, 1) }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEShipFreeActionTest, "DynastyOfEras.Game.Ship.FreeActionShipTakesTheSector",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEShipFreeActionTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	UDoETileDefinition* Village = Test.AddTile(TEXT("Village"), EDoETileCategory::Settlement);
	Village->FreeActions = 1;
	const UDoETileDefinition* Ship = AddShip(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	const int32 Sector = Test.GameState->GetProgress().StorehousePlacedSector;
	const FDoEWare Ware = Test.GameState->GetStorehouseSector(Sector)[0];
	const int32 PlaceBefore = PlaceOf(Test, Player);

	// A Settlement three hexes from the Capital, next to a Farm with Tile Value 1, gives a Free Action.
	FDoEGameTestWorld::Place(Player, Test.GameMode->Eras[0]->MarketTiles[0].Tile, FHex(2, 0));
	FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
	DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, 1);
	Player->GetMutableHoldingArea().Add(Village->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);
	FDoEActionTargetData BuildVillage = FDoEGameTestWorld::Die(1);
	BuildVillage.HoldingAreaSlot = 1;
	BuildVillage.SetTargetHex(FHex(3, 0));
	if (!TestTrue(TEXT("The Village is Built"), Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, BuildVillage.MakeHandle()).IsActivated()))
	{
		return false;
	}
	FDoEActionTargetData FreeAction;
	FreeAction.bFreeAction = true;
	FreeAction.FreeActionValue = 3;
	if (!TestTrue(TEXT("The Free Action Builds the Ship"), BuildShip(Player, Ship, CoastHex, Sector, FreeAction).IsActivated()))
	{
		return false;
	}
	TestTrue(TEXT("The Sector's Ware is in the Stockpile"), StockpileIs(Player, { SlotOf(Ware.WareType, Ware.Number, 1) }));
	TestEqual(TEXT("The Sector is empty"), Test.GameState->GetStorehouseSector(Sector).Num(), 0);
	TestEqual(TEXT("The Player advances"), PlaceOf(Test, Player), PlaceBefore + 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEShipBonusLapTest, "DynastyOfEras.Game.Ship.BonusLapShipTakesTheSector",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEShipBonusLapTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Ship = AddShip(Test);
	Test.StartGame();
	ADoEPlayerState* Chooser = Test.Active();
	const int32 Sector = Test.GameState->GetProgress().StorehousePlacedSector;
	const FDoEWare Ware = Test.GameState->GetStorehouseSector(Sector)[0];
	FDoEGameTestWorld::RollGoldenAge(Chooser);
	FDoEGameTestWorld::ClaimGoldenAge(Chooser, EDoEGoldenAgeChoice::BonusLap);
	for (int32 Turn = 0; Turn < 4; ++Turn)
	{
		Test.GrowActive();
	}
	if (!TestTrue(TEXT("The Player takes the Bonus Lap turn"), Test.Active() == Chooser && Chooser->IsBonusLapTurn()))
	{
		return false;
	}
	const int32 PlaceBefore = PlaceOf(Test, Chooser);

	if (!TestTrue(TEXT("The Bonus Lap turn Builds the Ship"), BuildShip(Chooser, Ship, RiverHex, Sector, FDoEGameTestWorld::Die(1)).IsActivated()))
	{
		return false;
	}
	TestTrue(TEXT("The Sector's Ware is in the Stockpile"), StockpileIs(Chooser, { SlotOf(Ware.WareType, Ware.Number, 1) }));
	TestEqual(TEXT("The Player advances"), PlaceOf(Test, Chooser), PlaceBefore + 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEShipStockpileReplicatesTest, "DynastyOfEras.Game.Ship.StockpileReplicates",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEShipStockpileReplicatesTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Ship = AddShip(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	const int32 Sector = Test.GameState->GetProgress().StorehousePlacedSector;
	BuildShip(Player, Ship, RiverHex, Sector, FDoEGameTestWorld::Die(1));

	const FArrayProperty* Property = FindFProperty<FArrayProperty>(ADoEPlayerState::StaticClass(), TEXT("StockpileSlots"));
	if (!TestNotNull(TEXT("The PlayerState holds the Stockpile's slots"), Property))
	{
		return false;
	}
	TestTrue(TEXT("They replicate, so every client and a reconnecting one sees them"), Property->HasAnyPropertyFlags(CPF_Net));

	// A client PlayerState receives the slots as the net driver delivers them: the property, then its RepNotify.
	ADoEPlayerState* Client = Test.World->SpawnActorDeferred<ADoEPlayerState>(ADoEPlayerState::StaticClass(), FTransform::Identity);
	Client->SwapRoles();
	Client->FinishSpawning(FTransform::Identity);
	const TArray<FDoEStockpileSlot> Published = Player->GetStockpileSlots();
	Property->CopyCompleteValue(Property->ContainerPtrToValuePtr<void>(Client), &Published);
	if (UFunction* OnRep = Client->FindFunction(TEXT("OnRep_StockpileSlots")))
	{
		Client->ProcessEvent(OnRep, nullptr);
	}
	TestTrue(TEXT("The client sees the Stockpile"), Client->GetStockpileSlots() == Published);
	TestEqual(TEXT("and rebuilds it for the rules"), Client->GetStockpile().GetSlot(1).Count, 1);
	return true;
}

#endif
