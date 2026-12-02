#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "GameMapsSettings.h"
#include "Game/DoEGameMode.h"
#include "Game/DoEPlayerController.h"
#include "Presentation/DoEBoardView.h"
#include "Presentation/DoEMarketBoard.h"
#include "Presentation/DoETerritoryBoard.h"

namespace
{
	const TCHAR* const BoardLevel = TEXT("/Game/Maps/L_Board.L_Board");
	const TCHAR* const GameModeBlueprint = TEXT("/Game/Game/BP_DoEGameMode.BP_DoEGameMode_C");
	const TCHAR* const PlayerControllerBlueprint = TEXT("/Game/Game/BP_DoEPlayerController.BP_DoEPlayerController_C");
	const TCHAR* const BoardViewBlueprint = TEXT("/Game/Board/BP_DoEBoardView.BP_DoEBoardView_C");
	const TCHAR* const TerritoryBoardBlueprint = TEXT("/Game/Board/BP_DoETerritoryBoard.BP_DoETerritoryBoard_C");
	const TCHAR* const MarketBoardBlueprint = TEXT("/Game/Board/BP_DoEMarketBoard.BP_DoEMarketBoard_C");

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

#endif
