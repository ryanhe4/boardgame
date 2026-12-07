#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "GAS/DoEActionEffects.h"
#include "GAS/DoEGameScoring.h"
#include "Rules/DoETechnologies.h"

using DoE::Rules::FHex;
using DoE::Test::FDoEGameTestWorld;

namespace
{
	/** A Technology effect adding Amount of Stat to the Territory for each placed tile of Category. */
	FDoETechnologyEffect TileValueEffect(EDoETerritoryStat Stat, int32 Amount, EDoETileCategory Category = EDoETileCategory::Development)
	{
		FDoETechnologyEffect Effect;
		Effect.Kind = EDoETechnologyEffectKind::TileValue;
		Effect.Condition = EDoETechnologyCondition::TileCategory;
		Effect.ConditionCategory = Category;
		Effect.Stat = Stat;
		Effect.Amount = Amount;
		return Effect;
	}

	/** A Technology effect of a kind that needs only an amount (more Chop Materials, more Ship Storehouse Sectors). */
	FDoETechnologyEffect AmountEffect(EDoETechnologyEffectKind Kind, int32 Amount)
	{
		FDoETechnologyEffect Effect;
		Effect.Kind = Kind;
		Effect.Amount = Amount;
		return Effect;
	}

	/** Takes any Golden Age as Gold, so a Golden Age rolled by chance holds no action back. */
	void NoGoldenAge(ADoEPlayerState* Player)
	{
		FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
	}

	float MaterialsOf(const ADoEPlayerState* Player)
	{
		return FDoEGameTestWorld::Attribute(Player, UDoEAttributeSet::GetMaterialsAttribute());
	}

	float TechnologyVictoryPointsOf(const ADoEPlayerState* Player)
	{
		return FDoEGameTestWorld::Attribute(Player, UDoEAttributeSet::GetVictoryPointsAttribute());
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETechnologyChopEffectTest, "DynastyOfEras.Game.GameMode.Technology.Effect.ChopGainsMoreMaterials",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETechnologyChopEffectTest::RunTest(const FString& Parameters)
{
	const FHex Forest(0, 1);
	FDoEGameTestWorld Test(2);
	for (FDoEMapHex& Hex : Test.GameMode->TerritoryMap->Hexes)
	{
		if (Hex.Q == Forest.Q && Hex.R == Forest.R)
		{
			Hex.Terrain = EDoETerrain::Forest;
		}
	}
	Test.AddTechnologyWith(TEXT("BronzeWorking"), AmountEffect(EDoETechnologyEffectKind::ChopMaterials, 1));
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	NoGoldenAge(Player);
	if (!TestTrue(TEXT("Bronze Working is learned"), FDoEGameTestWorld::Learn(Player, TEXT("BronzeWorking")).IsActivated()))
	{
		return false;
	}
	DoE::GAS::SetActionDie(*Player->GetAbilitySystemComponent(), 1, Player->GetTerritory()->GetChopNumber(Forest).Get(0));
	const float Before = MaterialsOf(Player);
	FDoEActionTargetData Chop = FDoEGameTestWorld::Die(1);
	Chop.SetTargetHex(Forest);
	if (!TestTrue(TEXT("The Forest is Chopped"), Player->HandleActionOnServer(DoE::Tags::Event_Action_Chop, Chop.MakeHandle()).IsActivated()))
	{
		return false;
	}
	TestEqual(TEXT("The Chop gains its 2 Materials and the Technology's 1 more"), MaterialsOf(Player), Before + 3.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETechnologyShipEffectTest, "DynastyOfEras.Game.GameMode.Technology.Effect.ShipTakesTheNextSectorToo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETechnologyShipEffectTest::RunTest(const FString& Parameters)
{
	const FHex River(1, 0);
	FDoEGameTestWorld Test(2);
	for (FDoEMapHex& Hex : Test.GameMode->TerritoryMap->Hexes)
	{
		if (Hex.Q == River.Q && Hex.R == River.R)
		{
			Hex.Terrain = EDoETerrain::River;
		}
	}
	UDoETileDefinition* Ship = Test.AddTile(TEXT("Ship"), EDoETileCategory::Ship);
	Ship->AllowedTerrain = { EDoETerrain::River };
	Test.AddTechnologyWith(TEXT("Sailing"), AmountEffect(EDoETechnologyEffectKind::ShipStorehouseSectors, 1));
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	NoGoldenAge(Player);
	FDoEGameTestWorld::Learn(Player, TEXT("Sailing"));

	// The game's start placed one Ware; the Ship is sent to the Sector just before it.
	const int32 WareSector = Test.GameState->GetProgress().StorehousePlacedSector;
	const FDoEWare Ware = Test.GameState->GetStorehouseSector(WareSector)[0];
	const int32 Chosen = WareSector == 1 ? 6 : WareSector - 1;
	Player->GetMutableHoldingArea().Add(Ship->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);
	FDoEActionTargetData Build = FDoEGameTestWorld::Die(1);
	Build.HoldingAreaSlot = 1;
	Build.SetTargetHex(River);
	Build.StorehouseSector = static_cast<uint8>(Chosen);
	if (!TestTrue(TEXT("The Ship is Built"), Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Build.MakeHandle()).IsActivated()))
	{
		return false;
	}
	TestTrue(TEXT("The Sector after the chosen one, wrapping 6 to 1, is taken too"), Test.GameState->GetStorehouseSector(WareSector).IsEmpty());
	FDoEStockpileSlot Expected;
	Expected.WareType = Ware.WareType;
	Expected.Number = Ware.Number;
	Expected.Count = 1;
	TestTrue(TEXT("Its Ware is in the Player's Stockpile"), Player->GetStockpileSlots().Contains(Expected));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETechnologyMilitaryEffectTest, "DynastyOfEras.Game.GameMode.Technology.Effect.MilitaryPerTileKeepsBarbariansAway",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETechnologyMilitaryEffectTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.AddTechnologyWith(TEXT("Archery"), TileValueEffect(EDoETerritoryStat::Military, 1));
	Test.StartGame();
	ADoEPlayerState* Learner = Test.Active();
	ADoEPlayerState* Other = Test.Waiting();
	const UDoETileDefinition* Farm = Test.GameMode->FindTileDefinition(TEXT("Farm"));
	for (ADoEPlayerState* Player : { Learner, Other })
	{
		FDoEGameTestWorld::Place(Player, Farm, FHex(0, 1));
		FDoEGameTestWorld::Place(Player, Farm, FHex(0, -1));
		Player->PublishPlayerMirrors();
	}
	NoGoldenAge(Learner);
	TestTrue(TEXT("Archery is learned"), FDoEGameTestWorld::Learn(Learner, TEXT("Archery")).IsActivated());
	TestEqual(TEXT("Each of the learner's two Developments adds 1 Military"), Learner->GetMilitary(), 2);
	TestEqual(TEXT("The other Player has none"), Other->GetMilitary(), 0);

	DoE::Rules::FPlayerStock Penalty;
	Penalty.VictoryPoints = 1;
	const TArray<ADoEPlayerState*> Both = { Learner, Other };
	const TArray<DoE::GAS::FBarbarianLoss> Struck = DoE::GAS::ApplyBarbarianPenalty(Both, *Test.GameMode, Penalty);
	if (TestEqual(TEXT("The Barbarians strike one Player"), Struck.Num(), 1))
	{
		TestTrue(TEXT("The one without the Technology's Military"), Struck[0].Player == Other);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETechnologyCultureEffectTest, "DynastyOfEras.Game.GameMode.Technology.Effect.CulturePerTileScoresAtEraEnd",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETechnologyCultureEffectTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.GameMode->Scoring->CultureRankVictoryPoints = { 3, 2, 1 };
	Test.AddTechnologyWith(TEXT("Philosophy"), TileValueEffect(EDoETerritoryStat::Culture, 1));
	Test.StartGame();
	ADoEPlayerState* Learner = Test.Active();
	ADoEPlayerState* Other = Test.Waiting();
	FDoEGameTestWorld::Place(Learner, Test.GameMode->FindTileDefinition(TEXT("Farm")), FHex(0, 1));
	NoGoldenAge(Learner);
	FDoEGameTestWorld::Learn(Learner, TEXT("Philosophy"));

	const float LearnerBefore = TechnologyVictoryPointsOf(Learner);
	const float OtherBefore = TechnologyVictoryPointsOf(Other);
	const TArray<ADoEPlayerState*> Both = { Learner, Other };
	DoE::GAS::ApplyEraEndScoring(Both, *Test.GameMode);
	TestEqual(TEXT("The learner's Farm gives them Culture and the first place"), TechnologyVictoryPointsOf(Learner) - LearnerBefore, 3.f);
	TestEqual(TEXT("A Player without Culture scores nothing"), TechnologyVictoryPointsOf(Other) - OtherBefore, 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETechnologyScienceEffectTest, "DynastyOfEras.Game.GameMode.Technology.Effect.SciencePerTileCountsTowardThresholds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETechnologyScienceEffectTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	// One more Science for each Building: the Libraries' 1 each and the Technology's 1 each.
	Test.AddTechnologyWith(TEXT("Writing"), TileValueEffect(EDoETerritoryStat::Science, 1, EDoETileCategory::Building));
	Test.AddTechnology(TEXT("Pottery"));
	UDoETileDefinition* Library = Test.AddTile(TEXT("Library"), EDoETileCategory::Building);
	Library->Science = 1;
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	// Outside the Capital's City Ring, so a second Library may be Built in it.
	FDoEGameTestWorld::Place(Player, Library, FHex(0, 2));
	Player->PublishPlayerMirrors();
	TestEqual(TEXT("One Library: Science 1"), Player->GetScience(), 1);
	NoGoldenAge(Player);
	TestTrue(TEXT("Writing is learned"), FDoEGameTestWorld::Learn(Player, TEXT("Writing")).IsActivated());
	TestEqual(TEXT("The Technology adds 1 Science for the Library"), Player->GetScience(), 2);
	TestEqual(TEXT("Science 2 reaches no threshold"), Test.GameMode->GetTechnologyChoicesLeft(*Player), 0);

	if (TestTrue(TEXT("A second Library is Built"), Test.BuildNextToCapital(Library).IsActivated()))
	{
		TestEqual(TEXT("It adds its own Science and the Technology's"), Player->GetScience(), 4);
		TestEqual(TEXT("Science 4 reaches the first threshold, 3"), Test.GameMode->GetTechnologyChoicesLeft(*Player), 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETechnologyLearnReachesThresholdTest, "DynastyOfEras.Game.GameMode.Technology.Effect.LearningScienceCanReachAThreshold",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETechnologyLearnReachesThresholdTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.AddTechnologyWith(TEXT("Writing"), TileValueEffect(EDoETerritoryStat::Science, 1, EDoETileCategory::Building));
	Test.AddTechnology(TEXT("Pottery"));
	UDoETileDefinition* Library = Test.AddTile(TEXT("Library"), EDoETileCategory::Building);
	Library->Science = 1;
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	FDoEGameTestWorld::Place(Player, Library, FHex(0, 1));
	FDoEGameTestWorld::Place(Player, Library, FHex(0, -1));
	Player->PublishPlayerMirrors();
	NoGoldenAge(Player);
	TestTrue(TEXT("Writing is learned"), FDoEGameTestWorld::Learn(Player, TEXT("Writing")).IsActivated());
	TestEqual(TEXT("Two Libraries with Writing: Science 4"), Player->GetScience(), 4);
	TestEqual(TEXT("The Science Writing adds reaches the first threshold, 3, and leaves one more choice"),
		Test.GameMode->GetTechnologyChoicesLeft(*Player), 1);
	TestTrue(TEXT("Pottery is learned with it"), FDoEGameTestWorld::ChooseTechnology(Player, TEXT("Pottery")).IsActivated());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETechnologyNeverBlocksBuildTest, "DynastyOfEras.Game.GameMode.Technology.Effect.NeverBlocksABuild",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETechnologyNeverBlocksBuildTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	// One Technology of every kind, each counting Plains, where the Farm goes.
	FDoETechnologyEffect Production;
	Production.Condition = EDoETechnologyCondition::Terrain;
	Production.ConditionTerrain = EDoETerrain::Plains;
	Production.Production.Food = 1;
	Test.AddTechnologyWith(TEXT("Agriculture"), Production);
	FDoETechnologyEffect Value = TileValueEffect(EDoETerritoryStat::Military, 1);
	Value.Condition = EDoETechnologyCondition::Terrain;
	Value.ConditionTerrain = EDoETerrain::Plains;
	Test.AddTechnologyWith(TEXT("Archery"), Value);
	Test.AddTechnologyWith(TEXT("BronzeWorking"), AmountEffect(EDoETechnologyEffectKind::ChopMaterials, 1));
	Test.AddTechnologyWith(TEXT("Sailing"), AmountEffect(EDoETechnologyEffectKind::ShipStorehouseSectors, 1));
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	NoGoldenAge(Player);
	for (const TCHAR* Name : { TEXT("Agriculture"), TEXT("Archery"), TEXT("BronzeWorking"), TEXT("Sailing") })
	{
		TestTrue(FString::Printf(TEXT("%s is learned"), Name), FDoEGameTestWorld::Learn(Player, Name).IsActivated());
	}
	TestTrue(TEXT("A Farm is still Built next to the Capital"),
		Test.BuildNextToCapital(Test.GameMode->FindTileDefinition(TEXT("Farm"))).IsActivated());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETechnologyClientModifiersTest, "DynastyOfEras.Game.GameMode.Technology.Effect.ClientRulesSeeLearnedTechnologies",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETechnologyClientModifiersTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.AddTechnologyWith(TEXT("Masonry"), AmountEffect(EDoETechnologyEffectKind::ChopMaterials, 2));
	Test.AddTechnologyWith(TEXT("Cartography"), AmountEffect(EDoETechnologyEffectKind::ShipStorehouseSectors, 1));
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	NoGoldenAge(Player);
	TestTrue(TEXT("Masonry is learned"), FDoEGameTestWorld::Learn(Player, TEXT("Masonry")).IsActivated());
	TestTrue(TEXT("Cartography is learned"), FDoEGameTestWorld::Learn(Player, TEXT("Cartography")).IsActivated());

	// A client's copy of the Player, as its net driver makes it: no action host, the learned Technologies as replicated.
	ADoEPlayerState* Client = Test.World->SpawnActorDeferred<ADoEPlayerState>(ADoEPlayerState::StaticClass(), FTransform::Identity);
	Client->SwapRoles();
	Client->FinishSpawning(FTransform::Identity);
	const FProperty* Learned = ADoEPlayerState::StaticClass()->FindPropertyByName(TEXT("LearnedTechnologies"));
	if (!TestNotNull(TEXT("The learned Technologies are a property"), Learned)
		|| !TestTrue(TEXT("That replicates"), Learned->HasAnyPropertyFlags(CPF_Net)))
	{
		return false;
	}
	Learned->CopyCompleteValue(Learned->ContainerPtrToValuePtr<void>(Client), Learned->ContainerPtrToValuePtr<void>(Player));
	Client->ProcessEvent(Client->FindFunctionChecked(Learned->RepNotifyFunc), nullptr);

	TestTrue(TEXT("The client has no action host"), Client->GetActionHost() == nullptr);
	TestEqual(TEXT("The client knows what was learned"), Client->GetLearnedTechnologies(), TArray<FName>({ TEXT("Masonry"), TEXT("Cartography") }));
	const DoE::Rules::FRuleModifiers Modifiers = Client->GetRuleModifiers();
	TestEqual(TEXT("A client's Chop preview gains the Technology's Materials"), Modifiers.ChopExtraMaterials, 2);
	TestEqual(TEXT("A client's Ship preview takes the next Sector too"), Modifiers.ExtraStorehouseSectors, 1);
	return true;
}

#endif
