#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "GameFramework/WorldSettings.h"
#include "GameMapsSettings.h"
#include "Data/DoEGameRulesDefinition.h"
#include "Game/DoEGameMode.h"
#include "Game/DoEPlayerController.h"
#include "Presentation/DoEBoardView.h"
#include "Presentation/DoEMarketBoard.h"
#include "Presentation/DoERollGatheringDie.h"
#include "Presentation/DoETerritoryBoard.h"

namespace
{
	const TCHAR* const BoardLevel = TEXT("/Game/Maps/L_Board.L_Board");
	const TCHAR* const GameModeBlueprint = TEXT("/Game/Game/BP_DoEGameMode.BP_DoEGameMode_C");
	const TCHAR* const PlayerControllerBlueprint = TEXT("/Game/Game/BP_DoEPlayerController.BP_DoEPlayerController_C");
	const TCHAR* const BoardViewBlueprint = TEXT("/Game/Board/BP_DoEBoardView.BP_DoEBoardView_C");
	const TCHAR* const TerritoryBoardBlueprint = TEXT("/Game/Board/BP_DoETerritoryBoard.BP_DoETerritoryBoard_C");
	const TCHAR* const MarketBoardBlueprint = TEXT("/Game/Board/BP_DoEMarketBoard.BP_DoEMarketBoard_C");
	const TCHAR* const RollGatheringDieBlueprint = TEXT("/Game/Board/BP_DoERollGatheringDie.BP_DoERollGatheringDie_C");

	FString PathOf(const UClass* Class)
	{
		return Class ? Class->GetPathName() : FString(TEXT("None"));
	}
}

/**
 * Pressing Play shows the board (#78): the game opens on the board level, the default GameMode starts a game once two
 * Players have joined, and the board presentation it puts up is made of the Blueprint children, not the bare C++ bases.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBoardLevelTest, "DynastyOfEras.Content.BoardLevel.PlayShowsTheBoard",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBoardLevelTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("The game opens on the board level"), UGameMapsSettings::GetGameDefaultMap(), FPackageName::ObjectPathToPackageName(FString(BoardLevel)));

	const UWorld* Level = LoadObject<UWorld>(nullptr, BoardLevel);
	if (TestNotNull(TEXT("The board level loads"), Level) && TestNotNull(TEXT("It has World Settings"), Level->GetWorldSettings()))
	{
		TestNull(TEXT("It keeps the project's default GameMode"), Level->GetWorldSettings()->DefaultGameMode.Get());
	}

	TestEqual(TEXT("The default GameMode is the Blueprint one"), UGameMapsSettings::GetGlobalDefaultGameMode(), FString(GameModeBlueprint));
	const UClass* GameModeClass = LoadClass<ADoEGameMode>(nullptr, GameModeBlueprint);
	if (!TestNotNull(TEXT("The GameMode Blueprint loads"), GameModeClass))
	{
		return false;
	}
	const ADoEGameMode* GameMode = GetDefault<ADoEGameMode>(const_cast<UClass*>(GameModeClass));
	TestEqual(TEXT("A game starts once two Players have joined"), GameMode->AutoStartPlayerCount, 2);
	TestEqual(TEXT("Players get the Blueprint PlayerController"), PathOf(GameMode->PlayerControllerClass), FString(PlayerControllerBlueprint));
	TestEqual(TEXT("The game plays by the standard game rules, which list the Ware kinds"),
		GameMode->GameRules ? GameMode->GameRules->GetPathName() : FString(),
		FString(TEXT("/Game/Data/Rules/DA_GameRules_Standard.DA_GameRules_Standard")));
	TestNull(TEXT("No pawn is spawned, since the board view is the camera"), GameMode->DefaultPawnClass.Get());

	const UClass* ControllerClass = LoadClass<ADoEPlayerController>(nullptr, PlayerControllerBlueprint);
	if (!TestNotNull(TEXT("The PlayerController Blueprint loads"), ControllerClass))
	{
		return false;
	}
	const ADoEPlayerController* Controller = GetDefault<ADoEPlayerController>(const_cast<UClass*>(ControllerClass));
	TestEqual(TEXT("It puts up the Blueprint board view"), PathOf(Controller->BoardViewClass), FString(BoardViewBlueprint));

	const UClass* BoardViewClass = LoadClass<ADoEBoardView>(nullptr, BoardViewBlueprint);
	if (!TestNotNull(TEXT("The board view Blueprint loads"), BoardViewClass))
	{
		return false;
	}
	const ADoEBoardView* BoardView = GetDefault<ADoEBoardView>(const_cast<UClass*>(BoardViewClass));
	TestEqual(TEXT("It draws Territories with the Blueprint board"), PathOf(BoardView->TerritoryBoardClass), FString(TerritoryBoardBlueprint));
	TestEqual(TEXT("It draws the Market with the Blueprint board"), PathOf(BoardView->MarketBoardClass), FString(MarketBoardBlueprint));
	TestEqual(TEXT("It outlines the chosen Market tile"), GetPathNameSafe(BoardView->ChosenOutlineMaterial),
		FString(TEXT("/Game/Board/M_PP_ChosenOutline.M_PP_ChosenOutline")));
	const IConsoleVariable* CustomDepth = IConsoleManager::Get().FindConsoleVariable(TEXT("r.CustomDepth"));
	TestTrue(TEXT("The Custom Stencil the outline reads is drawn"), CustomDepth && CustomDepth->GetInt() == 3);

	if (const UClass* TerritoryBoardClass = BoardView->TerritoryBoardClass.Get())
	{
		const ADoETerritoryBoard* TerritoryBoard = GetDefault<ADoETerritoryBoard>(const_cast<UClass*>(TerritoryBoardClass));
		const FString HexMesh = TEXT("/Game/Board/SM_HexTile.SM_HexTile");
		TestEqual(TEXT("Hexes are drawn as hexagons"), GetPathNameSafe(TerritoryBoard->DefaultTerrainLook.Mesh), HexMesh);
		for (const TPair<EDoETerrain, FDoEMeshLook>& Terrain : TerritoryBoard->TerrainLooks)
		{
			TestEqual(TEXT("Every Terrain's hex is a hexagon"), GetPathNameSafe(Terrain.Value.Mesh), HexMesh);
		}
	}
	return true;
}

/**
 * The server holds the first turn of a Round about as long as the board view's Roll Gathering lasts (ADR-0008), so the
 * scene ends and the first turn starts within a second of each other (#110).
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBoardLevelRollGatheringDelayTest, "DynastyOfEras.Content.BoardLevel.RollGatheringEndsAsTheFirstTurnStarts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBoardLevelRollGatheringDelayTest::RunTest(const FString& Parameters)
{
	const UClass* GameModeClass = LoadClass<ADoEGameMode>(nullptr, GameModeBlueprint);
	const UClass* BoardViewClass = LoadClass<ADoEBoardView>(nullptr, BoardViewBlueprint);
	if (!TestNotNull(TEXT("The GameMode Blueprint loads"), GameModeClass) || !TestNotNull(TEXT("The board view Blueprint loads"), BoardViewClass))
	{
		return false;
	}
	const float Delay = GetDefault<ADoEGameMode>(const_cast<UClass*>(GameModeClass))->RollGatheringDelaySeconds;
	const float Scene = GetDefault<ADoEBoardView>(const_cast<UClass*>(BoardViewClass))->RollGathering.GetTotalSeconds();
	TestTrue(FString::Printf(TEXT("The first turn starts within a second of the scene's end (scene %.2f s, delay %.2f s)"), Scene, Delay),
		FMath::Abs(Scene - Delay) < 1.f);
	return true;
}


/**
 * The Roll Gathering's dice have their looks on the die Blueprint (ADR-0002): SM_Dice, whose faces it names, and the
 * dissolve parameter of its committed dissolve materials (#107, #108).
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBoardLevelRollGatheringDieTest, "DynastyOfEras.Content.BoardLevel.RollGatheringDiceAreSMDice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBoardLevelRollGatheringDieTest::RunTest(const FString& Parameters)
{
	const UClass* BoardViewClass = LoadClass<ADoEBoardView>(nullptr, BoardViewBlueprint);
	const UClass* DieClass = LoadClass<ADoERollGatheringDie>(nullptr, RollGatheringDieBlueprint);
	if (!TestNotNull(TEXT("The board view Blueprint loads"), BoardViewClass) || !TestNotNull(TEXT("The die Blueprint loads"), DieClass))
	{
		return false;
	}
	TestEqual(TEXT("The board view rolls the die Blueprint"), PathOf(GetDefault<ADoEBoardView>(const_cast<UClass*>(BoardViewClass))->RollGathering.DieClass.Get()), PathOf(DieClass));

	const ADoERollGatheringDie* Die = GetDefault<ADoERollGatheringDie>(const_cast<UClass*>(DieClass));
	// Path only: SM_Dice is third-party, so a clone without that folder cannot load it.
	TestEqual(TEXT("The die draws SM_Dice"), Die->DieMesh.ToSoftObjectPath(), FSoftObjectPath(TEXT("/Game/Assets/Dice/SM_Dice.SM_Dice")));
	TestEqual(TEXT("The die dissolves through DissolveAmount"), Die->DissolveParameter, FName(TEXT("DissolveAmount")));
	// SM_Dice's faces, read off the mesh in PIE with each axis turned up in turn (#107).
	const TArray<FVector> SMDiceFaces = { -FVector::YAxisVector, -FVector::XAxisVector, FVector::ZAxisVector, -FVector::ZAxisVector,
		FVector::XAxisVector, FVector::YAxisVector };
	if (TestEqual(TEXT("The die names a direction for each of its 6 faces"), Die->FaceDirections.Num(), SMDiceFaces.Num()))
	{
		for (int32 Index = 0; Index < SMDiceFaces.Num(); ++Index)
		{
			TestTrue(*FString::Printf(TEXT("The %d face points where SM_Dice has it"), Index + 1), Die->FaceDirections[Index].Equals(SMDiceFaces[Index], 1.e-3));
		}
	}
	return true;
}

#endif
