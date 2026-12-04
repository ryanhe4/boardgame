#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Data/DoEBarbarianDefinition.h"
#include "DoEGameTestWorld.h"
#include "DoETestGameEventRecorder.h"
#include "Presentation/DoEHudWidget.h"

using DoE::Rules::FHex;
using DoE::Test::FDoEGameTestWorld;

namespace
{
	/**
	 * Adds a Barbarian card to the Era at EraIndex (0 = Ancient) that takes Materials and Victory Points. Materials, not
	 * Gold: a Golden Age taken as Gold during the Era would blur a Gold loss. Call before StartDynastyGame.
	 */
	UDoEBarbarianDefinition* AddBarbarianCard(const FDoEGameTestWorld& Test, int32 EraIndex, const TCHAR* Name, int32 Materials,
		int32 VictoryPoints = 0)
	{
		UDoEBarbarianDefinition* Card = NewObject<UDoEBarbarianDefinition>(Test.GameMode, Name);
		Card->MaterialsLoss = Materials;
		Card->VictoryPointsLoss = VictoryPoints;
		Test.GameMode->Eras[EraIndex]->BarbarianCards.Add(Card);
		return Card;
	}

	/** Adds a Barracks type with Military 2 to the game. Call before StartDynastyGame. */
	UDoETileDefinition* AddBarracks(const FDoEGameTestWorld& Test)
	{
		UDoETileDefinition* Barracks = Test.AddTile(TEXT("Barracks"), EDoETileCategory::Building);
		Barracks->Military = 2;
		return Barracks;
	}

	/** Adds a Temple type with Culture 2 to the game. Call before StartDynastyGame. */
	UDoETileDefinition* AddTemple(const FDoEGameTestWorld& Test)
	{
		UDoETileDefinition* Temple = Test.AddTile(TEXT("Temple"), EDoETileCategory::Building);
		Temple->Culture = 2;
		return Temple;
	}

	float MaterialsOf(const ADoEPlayerState* Player)
	{
		return FDoEGameTestWorld::Attribute(Player, UDoEAttributeSet::GetMaterialsAttribute());
	}

	/** Gives the Player Materials more Materials. */
	void GiveMaterials(ADoEPlayerState* Player, int32 Materials)
	{
		DoE::Rules::FPlayerStock Change;
		Change.Resources.Materials = Materials;
		DoE::GAS::ApplyStockChange(*Player->GetAbilitySystemComponent(), Change);
	}

	float VictoryPointsOf(const ADoEPlayerState* Player)
	{
		return FDoEGameTestWorld::Attribute(Player, UDoEAttributeSet::GetVictoryPointsAttribute());
	}

	void SetVictoryPoints(ADoEPlayerState* Player, int32 VictoryPoints)
	{
		DoE::Rules::FPlayerStock Change;
		Change.VictoryPoints = VictoryPoints - FMath::RoundToInt32(VictoryPointsOf(Player));
		DoE::GAS::ApplyStockChange(*Player->GetAbilitySystemComponent(), Change);
	}

	/** Grows through the rest of the current Era (three Rounds of two Laps) of a game of NumPlayers, from its first turn. */
	void PlayOneEra(const FDoEGameTestWorld& Test, int32 NumPlayers)
	{
		for (int32 Turn = 0; Turn < 3 * 2 * NumPlayers; ++Turn)
		{
			Test.GrowActive();
		}
	}

	/** Times out turns until the game reaches Era. */
	void PlayUntilEra(const FDoEGameTestWorld& Test, EDoEEra Era)
	{
		for (int32 Turn = 0; Turn < 1000 && Test.GameState->GetProgress().Era != Era; ++Turn)
		{
			Test.TimeOutActive();
		}
		Test.FinishRollGathering();
	}

	bool HasHangul(const FString& Text)
	{
		for (const TCHAR Character : Text)
		{
			if (Character >= 0xAC00 && Character <= 0xD7A3)
			{
				return true;
			}
		}
		return false;
	}

	const FDoEBarbarianLoss* FindLoss(const FDoEBarbarianStrike& Strike, const ADoEPlayerState* Player)
	{
		return Strike.Losses.FindByPredicate([Player](const FDoEBarbarianLoss& Loss) { return Loss.Player == Player; });
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBarbarianCardRevealedTest, "DynastyOfEras.Game.Barbarian.CardRevealedEachEra",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBarbarianCardRevealedTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoEBarbarianDefinition* Raiders = AddBarbarianCard(Test, 0, TEXT("Raiders"), 2);
	const UDoEBarbarianDefinition* Horde = AddBarbarianCard(Test, 1, TEXT("Horde"), 3);
	Test.StartGame();
	TestTrue(TEXT("The Ancient Era reveals its Barbarian card to everyone"), Test.GameState->GetProgress().BarbarianCard.Get() == Raiders);

	PlayOneEra(Test, 2);
	if (!TestEqual(TEXT("The Classical Era has started"), Test.GameState->GetProgress().Era, EDoEEra::Classical))
	{
		return false;
	}
	TestTrue(TEXT("The Classical Era reveals one of its own cards"), Test.GameState->GetProgress().BarbarianCard.Get() == Horde);

	PlayOneEra(Test, 2);
	TestNull(TEXT("An Era with no cards reveals none"), Test.GameState->GetProgress().BarbarianCard.Get());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBarbarianCardDrawnFromCandidatesTest, "DynastyOfEras.Game.Barbarian.CardDrawnFromTheErasCandidates",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBarbarianCardDrawnFromCandidatesTest::RunTest(const FString& Parameters)
{
	TSet<FName> Seen;
	for (int32 Seed = 1; Seed <= 16; ++Seed)
	{
		FDoEGameTestWorld Test(2, Seed);
		AddBarbarianCard(Test, 0, TEXT("Raiders"), 2);
		AddBarbarianCard(Test, 0, TEXT("Pirates"), 1);
		Test.StartGame();
		const UDoEBarbarianDefinition* Card = Test.GameState->GetProgress().BarbarianCard;
		if (!TestNotNull(TEXT("A card is revealed"), Card))
		{
			return false;
		}
		Seen.Add(Card->GetBarbarianId());
	}
	TestEqual(TEXT("Over many seeds both candidates come up, and nothing else"), Seen.Num(), 2);
	TestTrue(TEXT("Raiders is a candidate"), Seen.Contains(TEXT("Raiders")));
	TestTrue(TEXT("Pirates is a candidate"), Seen.Contains(TEXT("Pirates")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBarbarianLowestMilitaryLosesTest, "DynastyOfEras.Game.Barbarian.LowestMilitaryLosesAtEraEnd",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBarbarianLowestMilitaryLosesTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.ScoreOnlyPassives();
	const UDoETileDefinition* Barracks = AddBarracks(Test);
	AddBarbarianCard(Test, 0, TEXT("Raiders"), 2);
	Test.StartGame();
	ADoEPlayerState* Defended = Test.GameState->GetPlayOrder()[0];
	ADoEPlayerState* Weak = Test.GameState->GetPlayOrder()[1];
	FDoEGameTestWorld::Place(Defended, Barracks, FHex(1, 0));
	GiveMaterials(Defended, 5);
	GiveMaterials(Weak, 5);
	const float DefendedMaterials = MaterialsOf(Defended);
	const float WeakMaterials = MaterialsOf(Weak);

	PlayOneEra(Test, 2);
	TestEqual(TEXT("The Era is over"), Test.GameState->GetProgress().Era, EDoEEra::Classical);
	TestEqual(TEXT("The Player with the lowest Military loses the card's Materials"), MaterialsOf(Weak), WeakMaterials - 2.f);
	TestEqual(TEXT("A Player with more Military loses nothing"), MaterialsOf(Defended), DefendedMaterials);
	TestTrue(TEXT("No tile is lost"), Defended->GetTerritory()->GetTile(FHex(1, 0)) != nullptr);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBarbarianTiedLowestAllLoseTest, "DynastyOfEras.Game.Barbarian.TiedLowestAllLose",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBarbarianTiedLowestAllLoseTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(3);
	Test.ScoreOnlyPassives();
	const UDoETileDefinition* Barracks = AddBarracks(Test);
	AddBarbarianCard(Test, 0, TEXT("Raiders"), 2);
	Test.StartGame();
	const TArray<ADoEPlayerState*>& Players = Test.GameState->GetPlayOrder();
	// Military 4, 2 and 2: the two with 2 are tied for the lowest.
	FDoEGameTestWorld::Place(Players[0], Barracks, FHex(1, 0));
	FDoEGameTestWorld::Place(Players[0], Barracks, FHex(-1, 0));
	FDoEGameTestWorld::Place(Players[1], Barracks, FHex(1, 0));
	FDoEGameTestWorld::Place(Players[2], Barracks, FHex(1, 0));
	float Materials[3];
	for (int32 Index = 0; Index < 3; ++Index)
	{
		GiveMaterials(Players[Index], 5);
		Materials[Index] = MaterialsOf(Players[Index]);
	}

	PlayOneEra(Test, 3);
	TestEqual(TEXT("The Era is over"), Test.GameState->GetProgress().Era, EDoEEra::Classical);
	TestEqual(TEXT("The strongest loses nothing"), MaterialsOf(Players[0]), Materials[0]);
	TestEqual(TEXT("The first of the tied loses the Materials"), MaterialsOf(Players[1]), Materials[1] - 2.f);
	TestEqual(TEXT("The second of the tied loses the Materials too"), MaterialsOf(Players[2]), Materials[2] - 2.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBarbarianAllZeroAllLoseTest, "DynastyOfEras.Game.Barbarian.NoMilitaryAnywhereAllLose",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBarbarianAllZeroAllLoseTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.ScoreOnlyPassives();
	AddBarbarianCard(Test, 0, TEXT("Raiders"), 2);
	Test.StartGame();
	ADoEPlayerState* First = Test.GameState->GetPlayOrder()[0];
	ADoEPlayerState* Second = Test.GameState->GetPlayOrder()[1];
	GiveMaterials(First, 5);
	GiveMaterials(Second, 5);
	const float FirstMaterials = MaterialsOf(First);
	const float SecondMaterials = MaterialsOf(Second);

	PlayOneEra(Test, 2);
	TestEqual(TEXT("With no Military anywhere, the first Player loses"), MaterialsOf(First), FirstMaterials - 2.f);
	TestEqual(TEXT("and so does the second"), MaterialsOf(Second), SecondMaterials - 2.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBarbarianBeforeCultureTest, "DynastyOfEras.Game.Barbarian.StrikesBeforeCultureScoringAndStopsAtZero",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBarbarianBeforeCultureTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.ScoreOnlyPassives();
	// Both Players have the same Culture, so both share the first place: 3 Victory Points each.
	Test.GameMode->Scoring->CultureRankVictoryPoints = { 3, 2, 1 };
	const UDoETileDefinition* Temple = AddTemple(Test);
	AddBarbarianCard(Test, 0, TEXT("Raiders"), 100, 2);
	Test.StartGame();
	ADoEPlayerState* First = Test.GameState->GetPlayOrder()[0];
	ADoEPlayerState* Second = Test.GameState->GetPlayOrder()[1];
	FDoEGameTestWorld::Place(First, Temple, FHex(1, 0));
	FDoEGameTestWorld::Place(Second, Temple, FHex(1, 0));
	SetVictoryPoints(First, 0);
	SetVictoryPoints(Second, 1);

	PlayOneEra(Test, 2);
	// Struck before the Culture points: 0 - 0 + 3 and 1 - 1 + 3. Struck after them, they would have 1 and 2.
	TestEqual(TEXT("Victory Points lost stop at 0, and the Culture points come after"), VictoryPointsOf(First), 3.f);
	TestEqual(TEXT("A Player with 1 Victory Point loses only that 1"), VictoryPointsOf(Second), 3.f);
	TestEqual(TEXT("Materials lost stop at 0"), MaterialsOf(First), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBarbarianLastEraTest, "DynastyOfEras.Game.Barbarian.LastEraStrikesBeforeFinalScoring",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBarbarianLastEraTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.ScoreOnlyPassives();
	Test.GameMode->Scoring->CultureRankVictoryPoints = { 3, 2, 1 };
	const UDoETileDefinition* Barracks = AddBarracks(Test);
	const UDoETileDefinition* Temple = AddTemple(Test);
	const UDoEBarbarianDefinition* Horde = AddBarbarianCard(Test, 4, TEXT("Horde"), 0, 3);
	Test.StartGame();
	ADoEPlayerState* Defended = Test.GameState->GetPlayOrder()[0];
	ADoEPlayerState* Weak = Test.GameState->GetPlayOrder()[1];
	FDoEGameTestWorld::Place(Defended, Barracks, FHex(1, 0));
	FDoEGameTestWorld::Place(Defended, Temple, FHex(-1, 0));
	FDoEGameTestWorld::Place(Weak, Temple, FHex(-1, 0));

	PlayUntilEra(Test, EDoEEra::Industrial);
	TestTrue(TEXT("The last Era reveals its card"), Test.GameState->GetProgress().BarbarianCard.Get() == Horde);
	SetVictoryPoints(Defended, 0);
	SetVictoryPoints(Weak, 0);

	Test.PlayToGameEnd();
	if (!TestEqual(TEXT("The game is over"), Test.GameState->GetProgress().Phase, EDoEGamePhase::GameOver))
	{
		return false;
	}
	// Both have the same Culture, so both share the first place: 3 each. Weak is struck first, from 0, so loses none of them.
	TestEqual(TEXT("The last Era strikes before its Culture and final scoring"), VictoryPointsOf(Weak), 3.f);
	TestEqual(TEXT("The defended Player is not struck"), VictoryPointsOf(Defended), 3.f);
	const FDoEBarbarianStrike& Strike = Test.GameState->GetBarbarianStrike();
	TestEqual(TEXT("The last strike is the Industrial Era's"), Strike.Era, EDoEEra::Industrial);
	TestTrue(TEXT("by its card"), Strike.Card.Get() == Horde);
	TestNotNull(TEXT("It struck the weak Player"), FindLoss(Strike, Weak));
	TestNull(TEXT("and not the defended one"), FindLoss(Strike, Defended));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBarbarianStrikePublishedTest, "DynastyOfEras.Game.Barbarian.StrikeTellsWhoLostWhat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBarbarianStrikePublishedTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.ScoreOnlyPassives();
	const UDoETileDefinition* Barracks = AddBarracks(Test);
	const UDoEBarbarianDefinition* Raiders = AddBarbarianCard(Test, 0, TEXT("Raiders"), 3, 2);
	Test.StartGame();
	ADoEPlayerState* Defended = Test.GameState->GetPlayOrder()[0];
	ADoEPlayerState* Weak = Test.GameState->GetPlayOrder()[1];
	FDoEGameTestWorld::Place(Defended, Barracks, FHex(1, 0));
	GiveMaterials(Weak, 10 - FMath::RoundToInt32(MaterialsOf(Weak)));
	SetVictoryPoints(Weak, 1);

	UDoETestGameEventRecorder* Recorder = NewObject<UDoETestGameEventRecorder>();
	Recorder->Listen(Test.GameState);
	TestTrue(TEXT("Nobody is struck before the Era ends"), Test.GameState->GetBarbarianStrike().Losses.IsEmpty());

	PlayOneEra(Test, 2);
	const FDoEBarbarianStrike& Strike = Test.GameState->GetBarbarianStrike();
	TestEqual(TEXT("The strike is announced once"), Recorder->BarbarianStrikes, 1);
	TestEqual(TEXT("It names the Era that ended"), Strike.Era, EDoEEra::Ancient);
	TestTrue(TEXT("and its card"), Strike.Card.Get() == Raiders);
	if (!TestEqual(TEXT("Only the weak Player is struck"), Strike.Losses.Num(), 1))
	{
		return false;
	}
	const FDoEBarbarianLoss& Loss = Strike.Losses[0];
	TestTrue(TEXT("The weak Player is named"), Loss.Player.Get() == Weak);
	TestEqual(TEXT("with the Materials they lost"), Loss.Materials, 3);
	TestEqual(TEXT("and the Victory Points they lost, stopped at 0"), Loss.VictoryPoints, 1);
	TestEqual(TEXT("and nothing else"), Loss.Gold + Loss.Food + Loss.Luxuries, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEHudShowsBarbarianCardTest, "DynastyOfEras.Presentation.Hud.ShowsTheErasBarbarianCard",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEHudShowsBarbarianCardTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	UDoEBarbarianDefinition* Raiders = AddBarbarianCard(Test, 0, TEXT("Raiders"), 2, 3);
	Raiders->DisplayName = FText::FromString(TEXT("Raiders of the Steppe"));
	UDoEBarbarianDefinition* Horde = AddBarbarianCard(Test, 1, TEXT("Horde"), 4);
	Horde->DisplayName = FText::FromString(TEXT("The Great Horde"));
	Test.StartGame();
	ADoEPlayerController* ViewerController = Test.ControllerOf(Test.Active());
	FDoEGameTestWorld::MakeLocal(ViewerController);
	const UDoEHudWidget* Hud = CreateWidget<UDoEHudWidget>(ViewerController, UDoEHudWidget::StaticClass());

	const FString Shown = Hud->GetBarbarianCardText().ToString();
	TestTrue(TEXT("The HUD names this Era's Barbarian card"), Shown.Contains(TEXT("Raiders of the Steppe")));
	TestTrue(TEXT("and the Materials it takes"), Shown.Contains(TEXT("2")));
	TestTrue(TEXT("and the Victory Points it takes"), Shown.Contains(TEXT("3")));
	TestTrue(TEXT("in Korean"), HasHangul(Shown));

	PlayOneEra(Test, 2);
	TestTrue(TEXT("A new Era shows its own card"), Hud->GetBarbarianCardText().ToString().Contains(TEXT("The Great Horde")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEHudShowsBarbarianStrikeTest, "DynastyOfEras.Presentation.Hud.TellsWhoTheBarbariansStruck",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEHudShowsBarbarianStrikeTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.ScoreOnlyPassives();
	const UDoETileDefinition* Barracks = AddBarracks(Test);
	UDoEBarbarianDefinition* Raiders = AddBarbarianCard(Test, 0, TEXT("Raiders"), 7);
	Raiders->DisplayName = FText::FromString(TEXT("Raiders of the Steppe"));
	Test.StartGame();
	ADoEPlayerState* Defended = Test.GameState->GetPlayOrder()[0];
	ADoEPlayerState* Weak = Test.GameState->GetPlayOrder()[1];
	Defended->SetPlayerName(TEXT("Defender"));
	Weak->SetPlayerName(TEXT("Victim"));
	FDoEGameTestWorld::Place(Defended, Barracks, FHex(1, 0));
	GiveMaterials(Weak, 20);
	ADoEPlayerController* ViewerController = Test.ControllerOf(Defended);
	FDoEGameTestWorld::MakeLocal(ViewerController);
	const UDoEHudWidget* Hud = CreateWidget<UDoEHudWidget>(ViewerController, UDoEHudWidget::StaticClass());
	TestTrue(TEXT("No notice before any strike"), Hud->GetBarbarianStrikeText().IsEmpty());

	PlayOneEra(Test, 2);
	const FString Shown = Hud->GetBarbarianStrikeText().ToString();
	TestTrue(TEXT("Every Player sees the notice, naming the card"), Shown.Contains(TEXT("Raiders of the Steppe")));
	TestTrue(TEXT("the struck Player"), Shown.Contains(TEXT("Victim")));
	TestTrue(TEXT("and what they lost"), Shown.Contains(TEXT("7")));
	TestFalse(TEXT("but not a Player who was not struck"), Shown.Contains(TEXT("Defender")));
	TestTrue(TEXT("in Korean"), HasHangul(Shown));
	return true;
}

#endif
