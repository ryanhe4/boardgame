#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Presentation/DoEActionComposer.h"
#include "Presentation/DoEMarketBoard.h"
#include "Rules/DoEWares.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	/** A River hex next to the Capital in the test Territory, once ShipComposerWorld has made it River. */
	const FIntPoint ShipComposerRiverHex(1, 0);

	/** Adds a Ship type, allowed on River only, and makes ShipComposerRiverHex River. Call before StartDynastyGame. */
	UDoETileDefinition* ShipComposerAddShip(const FDoEGameTestWorld& Test)
	{
		UDoETileDefinition* Ship = Test.AddTile(TEXT("Ship"), EDoETileCategory::Ship);
		Ship->AllowedTerrain = { EDoETerrain::River };
		Ship->bAdvancesOnPlayOrderTrack = true;
		for (FDoEMapHex& Hex : Test.GameMode->TerritoryMap->Hexes)
		{
			if (Hex.Q == ShipComposerRiverHex.X && Hex.R == ShipComposerRiverHex.Y)
			{
				Hex.Terrain = EDoETerrain::River;
			}
		}
		return Ship;
	}

	/** Puts TileId into the Player's lowest empty Holding Area slot and publishes it, as an Acquire does. */
	void ShipComposerHold(ADoEPlayerState* Player, FName TileId)
	{
		Player->GetMutableHoldingArea().Add(TileId, Player->GetRuleModifiers().HoldingAreaSlots);
		Player->PublishTerritoryAndHoldingArea();
	}

	/** Chooses Action Die 1, Build, the tile in Holding Area slot 1 and Hex. */
	void ShipComposerChooseBuild(UDoEActionComposer& Composer, const FIntPoint& Hex)
	{
		Composer.ChooseDie(1);
		Composer.ChooseAction(EDoEComposedAction::Build);
		Composer.ChooseHoldingAreaSlot(1);
		Composer.ChooseHex(Hex.X, Hex.Y);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionComposerShipSectorStepTest, "DynastyOfEras.Presentation.ActionComposer.Ship.AsksForAStorehouseSectorAfterTheHex",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionComposerShipSectorStepTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Ship = ShipComposerAddShip(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(Player));
	TArray<FDoEActionTargetData> Sent;
	Composer->SetRequestSender([&Sent](FGameplayTag EventTag, const FGameplayAbilityTargetDataHandle& TargetData)
	{
		Sent.Add(*FDoEActionTargetData::FromHandle(TargetData));
	});
	ShipComposerHold(Player, Ship->GetTileId());

	Composer->ChooseDie(1);
	Composer->ChooseAction(EDoEComposedAction::Build);
	Composer->ChooseHoldingAreaSlot(1);
	TestTrue(TEXT("A Ship needs a Storehouse Sector"), Composer->NeedsStorehouseSector());
	TestEqual(TEXT("The Sector waits for the hex"), Composer->GetStorehouseSectorOption(1).Block, EDoEComposerBlock::NoHexChosen);
	TestFalse(TEXT("So it cannot be chosen yet"), Composer->ChooseStorehouseSector(1));
	TestTrue(TEXT("The River hex is chosen"), Composer->ChooseHex(ShipComposerRiverHex.X, ShipComposerRiverHex.Y));

	const FDoEComposerOption Waiting = Composer->GetConfirmOption();
	TestFalse(TEXT("Confirm waits for the Sector"), Waiting.bEnabled);
	TestEqual(TEXT("Because none is chosen"), Waiting.Block, EDoEComposerBlock::NoStorehouseSectorChosen);
	TestFalse(TEXT("Confirm is refused"), Composer->Confirm());
	TestFalse(TEXT("There is no Sector 0"), Composer->ChooseStorehouseSector(0));
	TestEqual(TEXT("nor Sector 7"), Composer->GetStorehouseSectorOption(7).Rejection, EDoEActionRejection::InvalidStorehouseSector);

	const int32 Sector = Test.GameState->GetProgress().StorehousePlacedSector;
	TestTrue(TEXT("The Sector holding a Ware is chosen"), Composer->ChooseStorehouseSector(Sector));
	TestEqual(TEXT("It is the chosen Sector"), Composer->GetChosenStorehouseSector(), Sector);
	TestTrue(TEXT("Confirm is on"), Composer->GetConfirmOption().bEnabled);

	Composer->Back();
	TestEqual(TEXT("Back drops the Sector first"), Composer->GetChosenStorehouseSector(), 0);
	TestEqual(TEXT("and keeps the hex"), Composer->GetChosenHex(), ShipComposerRiverHex);
	Composer->ChooseStorehouseSector(Sector);
	if (TestTrue(TEXT("The Build is sent"), Composer->Confirm()) && TestEqual(TEXT("One request"), Sent.Num(), 1))
	{
		TestEqual(TEXT("It names the chosen Sector"), static_cast<int32>(Sent[0].StorehouseSector), Sector);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionComposerShipKeepStepTest, "DynastyOfEras.Presentation.ActionComposer.Ship.AsksForThreeKeptTypesWhenTheStockpileOverflows",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionComposerShipKeepStepTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Ship = ShipComposerAddShip(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(Player));
	TArray<FDoEActionTargetData> Sent;
	Composer->SetRequestSender([&Sent](FGameplayTag EventTag, const FGameplayAbilityTargetDataHandle& TargetData)
	{
		Sent.Add(*FDoEActionTargetData::FromHandle(TargetData));
	});
	const int32 Sector = Test.GameState->GetProgress().StorehousePlacedSector;
	const FDoEWare Ware = Test.GameState->GetStorehouseSector(Sector)[0];
	TArray<DoE::Rules::FWare> Others;
	for (int32 Number = 1; Number <= 6 && Others.Num() < 3; ++Number)
	{
		if (Number != Ware.Number)
		{
			Others.Add({ FName(*FString::Printf(TEXT("Ware%dA"), Number)), Number });
		}
	}
	// Two of the first held type, one each of the others.
	Player->GetMutableStockpile().Take({ Others[0], Others[0], Others[1], Others[2] });
	Player->PublishTerritoryAndHoldingArea();
	ShipComposerHold(Player, Ship->GetTileId());
	ShipComposerChooseBuild(*Composer, ShipComposerRiverHex);

	TestFalse(TEXT("No kept types are asked before the Sector"), Composer->NeedsKeptWareTypes());
	TestTrue(TEXT("A Sector bringing a fourth type can be chosen"), Composer->ChooseStorehouseSector(Sector));
	TestTrue(TEXT("Then three types to keep are asked"), Composer->NeedsKeptWareTypes());

	const TArray<FDoEWareKeepChoice> Choices = Composer->GetWareKeepChoices();
	if (TestEqual(TEXT("The held and the incoming types are listed together"), Choices.Num(), 4))
	{
		TestEqual(TEXT("Held types first"), Choices[0].WareType, Others[0].Type);
		TestEqual(TEXT("with how many are held"), Choices[0].HeldCount, 2);
		TestEqual(TEXT("and none incoming"), Choices[0].IncomingCount, 0);
		TestEqual(TEXT("The incoming type last"), Choices[3].WareType, Ware.WareType);
		TestEqual(TEXT("with its number"), Choices[3].Number, Ware.Number);
		TestEqual(TEXT("none held"), Choices[3].HeldCount, 0);
		TestEqual(TEXT("and one incoming"), Choices[3].IncomingCount, 1);
	}

	FDoEComposerOption Confirm = Composer->GetConfirmOption();
	TestFalse(TEXT("Confirm waits for the kept types"), Confirm.bEnabled);
	TestEqual(TEXT("Because none are chosen"), Confirm.Block, EDoEComposerBlock::KeptWareTypesNotChosen);
	TestTrue(TEXT("The incoming type is kept"), Composer->ToggleKeptWareType(Ware.WareType));
	TestTrue(TEXT("and a held one"), Composer->ToggleKeptWareType(Others[1].Type));
	TestEqual(TEXT("Two are not enough"), Composer->GetConfirmOption().Block, EDoEComposerBlock::KeptWareTypesNotChosen);
	TestFalse(TEXT("A type neither held nor incoming cannot be kept"), Composer->ToggleKeptWareType(TEXT("NotAWare")));
	TestTrue(TEXT("A third type is kept"), Composer->ToggleKeptWareType(Others[0].Type));
	TestTrue(TEXT("Confirm is on with exactly three"), Composer->GetConfirmOption().bEnabled);
	TestFalse(TEXT("A fourth cannot be kept"), Composer->ToggleKeptWareType(Others[2].Type));
	const TArray<FDoEStockpileSlot> Dropped = Composer->GetDroppedWares();
	if (TestEqual(TEXT("One type would be dropped"), Dropped.Num(), 1))
	{
		TestEqual(TEXT("the one not kept"), Dropped[0].WareType, Others[2].Type);
		TestEqual(TEXT("with how many"), Dropped[0].Count, 1);
	}

	TestTrue(TEXT("A kept type can be let go"), Composer->ToggleKeptWareType(Others[0].Type));
	TestFalse(TEXT("Confirm is off again"), Composer->GetConfirmOption().bEnabled);
	TestEqual(TEXT("and nothing is shown dropped while the choice is unfinished"), Composer->GetDroppedWares().Num(), 0);
	Composer->Back();
	TestTrue(TEXT("Back drops the kept types first"), Composer->GetKeptWareTypes().IsEmpty());
	TestEqual(TEXT("and keeps the Sector"), Composer->GetChosenStorehouseSector(), Sector);

	for (const FName Type : { Others[2].Type, Others[1].Type, Others[0].Type })
	{
		Composer->ToggleKeptWareType(Type);
	}
	if (TestTrue(TEXT("The Build keeping the held types is sent"), Composer->Confirm()) && TestEqual(TEXT("One request"), Sent.Num(), 1))
	{
		TestEqual(TEXT("It names the Sector"), static_cast<int32>(Sent[0].StorehouseSector), Sector);
		TestTrue(TEXT("and the kept types"), Sent[0].KeptWareTypes == TArray<FName>{ Others[2].Type, Others[1].Type, Others[0].Type });
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionComposerShipNoKeepStepTest, "DynastyOfEras.Presentation.ActionComposer.Ship.AsksForNoKeptTypesWhenAllFit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionComposerShipNoKeepStepTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Ship = ShipComposerAddShip(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(Player));
	TArray<FDoEActionTargetData> Sent;
	Composer->SetRequestSender([&Sent](FGameplayTag EventTag, const FGameplayAbilityTargetDataHandle& TargetData)
	{
		Sent.Add(*FDoEActionTargetData::FromHandle(TargetData));
	});
	const int32 Sector = Test.GameState->GetProgress().StorehousePlacedSector;
	const FDoEWare Ware = Test.GameState->GetStorehouseSector(Sector)[0];
	// Two held types of numbers other than the incoming Ware's: three with it.
	TArray<DoE::Rules::FWare> Held;
	for (int32 Number = 1; Number <= 6 && Held.Num() < 2; ++Number)
	{
		if (Number != Ware.Number)
		{
			Held.Add({ FName(*FString::Printf(TEXT("Ware%dA"), Number)), Number });
		}
	}
	Player->GetMutableStockpile().Take(Held);
	Player->PublishTerritoryAndHoldingArea();
	ShipComposerHold(Player, Ship->GetTileId());
	ShipComposerChooseBuild(*Composer, ShipComposerRiverHex);

	TestTrue(TEXT("The Sector is chosen"), Composer->ChooseStorehouseSector(Sector));
	TestFalse(TEXT("Three types fit, so none are asked to keep"), Composer->NeedsKeptWareTypes());
	TestFalse(TEXT("and none can be chosen"), Composer->ToggleKeptWareType(Ware.WareType));
	TestEqual(TEXT("Nothing would be dropped"), Composer->GetDroppedWares().Num(), 0);
	if (TestTrue(TEXT("The Build is sent"), Composer->Confirm()) && TestEqual(TEXT("One request"), Sent.Num(), 1))
	{
		TestTrue(TEXT("naming no kept types"), Sent[0].KeptWareTypes.IsEmpty());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionComposerShipOnlyTest, "DynastyOfEras.Presentation.ActionComposer.Ship.OtherTilesNeedNoSector",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionComposerShipOnlyTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(Player));
	ShipComposerHold(Player, TEXT("Farm"));
	ShipComposerChooseBuild(*Composer, FIntPoint(0, 1));

	TestFalse(TEXT("A Farm needs no Storehouse Sector"), Composer->NeedsStorehouseSector());
	TestFalse(TEXT("So none can be chosen"), Composer->ChooseStorehouseSector(1));
	TestTrue(TEXT("Its Build confirms without one"), Composer->GetConfirmOption().bEnabled);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEMarketBoardStorehousePickTest, "DynastyOfEras.Presentation.MarketBoard.FindsTheStorehouseSectorOfAPlate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEMarketBoardStorehousePickTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.StartGame();
	ADoEMarketBoard* Board = Test.World->SpawnActor<ADoEMarketBoard>();
	Board->ShowMarketOf(Test.GameState);

	TSet<int32> Found;
	TInlineComponentArray<UStaticMeshComponent*> Meshes(Board);
	for (const UStaticMeshComponent* Mesh : Meshes)
	{
		int32 Sector = 0;
		if (Board->FindStorehouseSectorOfComponent(Mesh, Sector))
		{
			Found.Add(Sector);
			TestEqual(FString::Printf(TEXT("Sector %d's plate can be clicked"), Sector), Mesh->GetCollisionResponseToChannel(ECC_Visibility),
				ECR_Block);
		}
	}
	TestEqual(TEXT("Each of the six Storehouse Sectors has one plate to click"), Found.Num(), 6);
	int32 Sector = 0;
	TestFalse(TEXT("Nothing is no Sector"), Board->FindStorehouseSectorOfComponent(nullptr, Sector));
	return true;
}

#endif
