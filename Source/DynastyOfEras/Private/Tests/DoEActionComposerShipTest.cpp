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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEActionComposerShipOverflowTest, "DynastyOfEras.Presentation.ActionComposer.Ship.RefusesASectorThatOverflowsTheStockpile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEActionComposerShipOverflowTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Ship = ShipComposerAddShip(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(Player));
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
	Player->GetMutableStockpile().Take(Others);
	ShipComposerHold(Player, Ship->GetTileId());
	ShipComposerChooseBuild(*Composer, ShipComposerRiverHex);

	TestEqual(TEXT("A Sector bringing a fourth type is off"), Composer->GetStorehouseSectorOption(Sector).Rejection,
		EDoEActionRejection::StockpileOverflow);
	TestFalse(TEXT("and cannot be chosen"), Composer->ChooseStorehouseSector(Sector));
	TestEqual(TEXT("Its reason is shown"), Composer->GetReasonText().ToString(),
		UDoEActionComposer::GetRejectionText(EDoEActionRejection::StockpileOverflow).ToString());
	const int32 Empty = Sector == 1 ? 2 : 1;
	TestTrue(TEXT("An empty Sector can still be chosen"), Composer->ChooseStorehouseSector(Empty));
	TestTrue(TEXT("and confirmed"), Composer->GetConfirmOption().bEnabled);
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
