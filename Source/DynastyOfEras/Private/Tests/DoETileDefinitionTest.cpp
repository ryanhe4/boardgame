#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Data/DoETileDefinition.h"
#include "GAS/DoEGameplayTags.h"
#include "Misc/DataValidation.h"
#include "Rules/DoEActions.h"
#include "UObject/Package.h"

using DoE::Rules::ETerrain;
using DoE::Rules::ETileCategory;
using DoE::Rules::FAdjacencyBonus;
using DoE::Rules::FResources;
using DoE::Rules::FTileSpec;
using DoE::Rules::FTileTypeRef;

namespace
{
	/** A tile that converts: it may be Built on Plains and has nothing else set. */
	UDoETileDefinition* MakePlainsTile()
	{
		UDoETileDefinition* Tile = NewObject<UDoETileDefinition>(GetTransientPackage());
		Tile->AllowedTerrain = { EDoETerrain::Plains };
		return Tile;
	}

	FDoEAdjacencyBonus TileBonus(UDoETileDefinition* Neighbor, int32 VictoryPointsEach)
	{
		FDoEAdjacencyBonus Bonus;
		Bonus.NeighborKind = EDoEAdjacencyNeighbor::TileType;
		Bonus.NeighborTile = Neighbor;
		Bonus.VictoryPointsEach = VictoryPointsEach;
		return Bonus;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETileDefinitionToSpecTest, "DynastyOfEras.Data.TileDefinition.ToTileSpec",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETileDefinitionToSpecTest::RunTest(const FString& Parameters)
{
	UDoETileDefinition* Library = NewObject<UDoETileDefinition>(GetTransientPackage(), TEXT("Library"));
	Library->Category = EDoETileCategory::Building;
	Library->AllowedTerrain = { EDoETerrain::Plains, EDoETerrain::River };
	Library->BaseVictoryPoints = 3;
	Library->Cost.Materials = 2;
	Library->Production.Luxuries = 1;
	Library->Culture = 1;
	Library->Science = 2;
	Library->Military = 3;

	FDoEAdjacencyBonus NextToRiver;
	NextToRiver.NeighborKind = EDoEAdjacencyNeighbor::Terrain;
	NextToRiver.NeighborTerrain = EDoETerrain::River;
	NextToRiver.VictoryPointsEach = 1;
	FDoEAdjacencyBonus NextToWonder;
	NextToWonder.NeighborKind = EDoEAdjacencyNeighbor::TileCategory;
	NextToWonder.NeighborCategory = EDoETileCategory::Wonder;
	NextToWonder.VictoryPointsEach = 2;
	UDoETileDefinition* Colosseum = NewObject<UDoETileDefinition>(GetTransientPackage(), TEXT("Colosseum"));
	Library->AdjacencyBonuses = { NextToRiver, NextToWonder, TileBonus(Colosseum, 3) };

	const TOptional<FTileSpec> Converted = Library->ToTileSpec();
	if (!TestTrue(TEXT("A complete tile asset converts"), Converted.IsSet()))
	{
		return false;
	}
	const FTileSpec& Spec = Converted.GetValue();

	TestEqual(TEXT("The tile id is the asset name"), Spec.TileId, FName(TEXT("Library")));
	TestEqual(TEXT("Category is carried"), Spec.Category, ETileCategory::Building);
	TestTrue(TEXT("Plains is allowed"), Spec.AllowsTerrain(ETerrain::Plains));
	TestTrue(TEXT("River is allowed"), Spec.AllowsTerrain(ETerrain::River));
	TestFalse(TEXT("Hills is not allowed"), Spec.AllowsTerrain(ETerrain::Hills));
	TestFalse(TEXT("Mountain is not allowed"), Spec.AllowsTerrain(ETerrain::Mountain));
	TestEqual(TEXT("Base Victory Points are carried"), Spec.BaseVictoryPoints, 3);
	TestTrue(TEXT("Cost is carried"), Spec.Cost == FResources{ 0, 0, 2, 0 });
	TestTrue(TEXT("Production is carried"), Spec.Production == FResources{ 0, 0, 0, 1 });
	TestEqual(TEXT("Culture is carried"), Spec.Culture, 1);
	TestEqual(TEXT("Science is carried"), Spec.Science, 2);
	TestEqual(TEXT("Military is carried"), Spec.Military, 3);

	if (TestEqual(TEXT("All three Adjacency Bonuses are carried"), Spec.AdjacencyBonuses.Num(), 3))
	{
		const FAdjacencyBonus& River = Spec.AdjacencyBonuses[0];
		if (TestTrue(TEXT("The first bonus counts Terrain"), River.Neighbor.IsType<ETerrain>()))
		{
			TestEqual(TEXT("The first bonus counts River"), River.Neighbor.Get<ETerrain>(), ETerrain::River);
		}
		TestEqual(TEXT("The first bonus is 1 each"), River.VictoryPointsEach, 1);

		const FAdjacencyBonus& Wonder = Spec.AdjacencyBonuses[1];
		if (TestTrue(TEXT("The second bonus counts a tile category"), Wonder.Neighbor.IsType<ETileCategory>()))
		{
			TestEqual(TEXT("The second bonus counts Wonders"), Wonder.Neighbor.Get<ETileCategory>(), ETileCategory::Wonder);
		}
		TestEqual(TEXT("The second bonus is 2 each"), Wonder.VictoryPointsEach, 2);

		const FAdjacencyBonus& NextToColosseum = Spec.AdjacencyBonuses[2];
		if (TestTrue(TEXT("The third bonus counts one tile type"), NextToColosseum.Neighbor.IsType<FTileTypeRef>()))
		{
			TestEqual(TEXT("The third bonus counts the Colosseum by tile id"),
				NextToColosseum.Neighbor.Get<FTileTypeRef>().TileId, FName(TEXT("Colosseum")));
		}
		TestEqual(TEXT("The third bonus is 3 each"), NextToColosseum.VictoryPointsEach, 3);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETileDefinitionPlayOrderAdvanceTest, "DynastyOfEras.Data.TileDefinition.CarriesPlayOrderAdvance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETileDefinitionPlayOrderAdvanceTest::RunTest(const FString& Parameters)
{
	UDoETileDefinition* Tile = MakePlainsTile();
	const TOptional<FTileSpec> Plain = Tile->ToTileSpec();
	if (TestTrue(TEXT("A tile without the advance converts"), Plain.IsSet()))
	{
		TestFalse(TEXT("By default a Build Effect does not advance on the Play Order Track"), Plain->bAdvancesOnPlayOrderTrack);
	}

	Tile->bAdvancesOnPlayOrderTrack = true;
	const TOptional<FTileSpec> Advancing = Tile->ToTileSpec();
	if (TestTrue(TEXT("A tile with the advance converts"), Advancing.IsSet()))
	{
		TestTrue(TEXT("The Build Effect's Play Order Track advance is carried"), Advancing->bAdvancesOnPlayOrderTrack);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETileDefinitionRejectsBonusWithoutTileTest, "DynastyOfEras.Data.TileDefinition.RejectsBonusWithoutTile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETileDefinitionRejectsBonusWithoutTileTest::RunTest(const FString& Parameters)
{
	UDoETileDefinition* Tile = MakePlainsTile();
	Tile->AdjacencyBonuses = { TileBonus(nullptr, 2) };
	TestFalse(TEXT("A tile-type Adjacency Bonus that names no tile is rejected"), Tile->ToTileSpec().IsSet());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETileDefinitionRejectsWorthlessBonusTest, "DynastyOfEras.Data.TileDefinition.RejectsWorthlessBonus",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETileDefinitionRejectsWorthlessBonusTest::RunTest(const FString& Parameters)
{
	UDoETileDefinition* Neighbor = MakePlainsTile();

	UDoETileDefinition* Zero = MakePlainsTile();
	Zero->AdjacencyBonuses = { TileBonus(Neighbor, 0) };
	TestFalse(TEXT("An Adjacency Bonus worth 0 Victory Points is rejected"), Zero->ToTileSpec().IsSet());

	UDoETileDefinition* Negative = MakePlainsTile();
	Negative->AdjacencyBonuses = { TileBonus(Neighbor, -1) };
	TestFalse(TEXT("An Adjacency Bonus worth negative Victory Points is rejected"), Negative->ToTileSpec().IsSet());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETileDefinitionNeighborTerrainValuesTest, "DynastyOfEras.Data.TileDefinition.NeighborTerrainValues",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETileDefinitionNeighborTerrainValuesTest::RunTest(const FString& Parameters)
{
	FDoENeighborTerrainValue PerMountain;
	PerMountain.Terrain = EDoETerrain::Mountain;
	PerMountain.Stat = EDoETerritoryStat::Science;
	PerMountain.AmountEach = 1;
	FDoENeighborTerrainValue PerRiver;
	PerRiver.Terrain = EDoETerrain::River;
	PerRiver.Stat = EDoETerritoryStat::Culture;
	PerRiver.AmountEach = 2;
	FDoENeighborTerrainValue PerHills;
	PerHills.Terrain = EDoETerrain::Hills;
	PerHills.Stat = EDoETerritoryStat::Military;
	PerHills.AmountEach = 3;

	UDoETileDefinition* Observatory = MakePlainsTile();
	Observatory->NeighborTerrainValues = { PerMountain, PerRiver, PerHills };
	const TOptional<FTileSpec> Spec = Observatory->ToTileSpec();
	if (TestTrue(TEXT("A tile with values per neighboring Terrain converts"), Spec.IsSet())
		&& TestEqual(TEXT("Every value is carried"), Spec->NeighborTerrainValues.Num(), 3))
	{
		const DoE::Rules::FNeighborTerrainValue& Science = Spec->NeighborTerrainValues[0];
		TestEqual(TEXT("The first counts Mountain"), Science.Terrain, ETerrain::Mountain);
		TestEqual(TEXT("The first adds Science"), Science.Stat, DoE::Rules::ETerritoryStat::Science);
		TestEqual(TEXT("The first adds 1 each"), Science.AmountEach, 1);
		TestEqual(TEXT("The second counts River"), Spec->NeighborTerrainValues[1].Terrain, ETerrain::River);
		TestEqual(TEXT("The second adds Culture"), Spec->NeighborTerrainValues[1].Stat, DoE::Rules::ETerritoryStat::Culture);
		TestEqual(TEXT("The second adds 2 each"), Spec->NeighborTerrainValues[1].AmountEach, 2);
		TestEqual(TEXT("The third adds Military"), Spec->NeighborTerrainValues[2].Stat, DoE::Rules::ETerritoryStat::Military);
	}

	FDoENeighborTerrainValue Zero = PerMountain;
	Zero.AmountEach = 0;
	UDoETileDefinition* Worthless = MakePlainsTile();
	Worthless->NeighborTerrainValues = { Zero };
	TestFalse(TEXT("A value of 0 per neighboring Terrain is rejected"), Worthless->ToTileSpec().IsSet());

	FDoENeighborTerrainValue Negative = PerMountain;
	Negative.AmountEach = -1;
	UDoETileDefinition* Losing = MakePlainsTile();
	Losing->NeighborTerrainValues = { Negative };
	TestFalse(TEXT("A negative value per neighboring Terrain is rejected"), Losing->ToTileSpec().IsSet());

	UDoETileDefinition* Twice = MakePlainsTile();
	Twice->NeighborTerrainValues = { PerMountain, PerMountain };
	TestFalse(TEXT("The same Terrain and total listed twice is rejected"), Twice->ToTileSpec().IsSet());

	UDoETileDefinition* Ship = MakePlainsTile();
	Ship->Category = EDoETileCategory::Ship;
	Ship->NeighborTerrainValues = { PerMountain };
	if (const TOptional<FTileSpec> ShipSpec = Ship->ToTileSpec(); TestTrue(TEXT("A Ship converts"), ShipSpec.IsSet()))
	{
		TestTrue(TEXT("A Ship adds nothing per neighboring Terrain, whatever its asset says"), ShipSpec->NeighborTerrainValues.IsEmpty());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETileDefinitionRejectsBadTerrainTest, "DynastyOfEras.Data.TileDefinition.RejectsBadTerrainList",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETileDefinitionRejectsBadTerrainTest::RunTest(const FString& Parameters)
{
	UDoETileDefinition* Nowhere = MakePlainsTile();
	Nowhere->AllowedTerrain.Reset();
	TestFalse(TEXT("A tile with no allowed Terrain is rejected"), Nowhere->ToTileSpec().IsSet());

	UDoETileDefinition* Twice = MakePlainsTile();
	Twice->AllowedTerrain = { EDoETerrain::Plains, EDoETerrain::Hills, EDoETerrain::Plains };
	TestFalse(TEXT("A tile listing the same Terrain twice is rejected"), Twice->ToTileSpec().IsSet());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETileDefinitionUpgradeMarksTest, "DynastyOfEras.Data.TileDefinition.WonderUpgradeMarks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETileDefinitionUpgradeMarksTest::RunTest(const FString& Parameters)
{
	UDoETileDefinition* Wonder = MakePlainsTile();
	Wonder->Category = EDoETileCategory::Wonder;
	const TOptional<FTileSpec> Default = Wonder->ToTileSpec();
	TestTrue(TEXT("A Wonder marks one hex unless set otherwise"), Default.IsSet() && Default->UpgradeMarks == 1);

	Wonder->UpgradeMarks = 2;
	const TOptional<FTileSpec> Two = Wonder->ToTileSpec();
	TestTrue(TEXT("A Wonder's Upgrade marks are carried"), Two.IsSet() && Two->UpgradeMarks == 2);

	Wonder->UpgradeMarks = 0;
	TestFalse(TEXT("A Wonder marking no hex is rejected"), Wonder->ToTileSpec().IsSet());
	Wonder->UpgradeMarks = 3;
	TestFalse(TEXT("A Wonder marking more than two hexes is rejected"), Wonder->ToTileSpec().IsSet());

	UDoETileDefinition* Farm = MakePlainsTile();
	Farm->UpgradeMarks = 2;
	const TOptional<FTileSpec> FarmSpec = Farm->ToTileSpec();
	TestTrue(TEXT("Only a Wonder marks hexes: other tiles ignore the setting"), FarmSpec.IsSet() && FarmSpec->UpgradeMarks == 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETileDefinitionGreatPersonPassiveTest, "DynastyOfEras.Data.TileDefinition.GreatPersonPassive",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETileDefinitionGreatPersonPassiveTest::RunTest(const FString& Parameters)
{
	UDoETileDefinition* GreatPerson = MakePlainsTile();
	GreatPerson->Category = EDoETileCategory::GreatPerson;
	const TOptional<FTileSpec> Without = GreatPerson->ToTileSpec();
	TestTrue(TEXT("A Great Person has no Passive unless set"), Without.IsSet() && !Without->GreatPersonPassive.IsSet());

	const EDoEGreatPersonPassiveKind PlainKinds[] = { EDoEGreatPersonPassiveKind::AcquireFromNeighboringSector,
		EDoEGreatPersonPassiveKind::ExtraHoldingAreaSlot, EDoEGreatPersonPassiveKind::GoldenAgeOnNeighboringDice,
		EDoEGreatPersonPassiveKind::SettlementsTwoApart };
	for (const EDoEGreatPersonPassiveKind Kind : PlainKinds)
	{
		GreatPerson->GreatPersonPassive.Kind = Kind;
		const TOptional<FTileSpec> With = GreatPerson->ToTileSpec();
		TestTrue(FString::Printf(TEXT("A Great Person's Passive of kind %d is carried"), static_cast<int32>(Kind)),
			With.IsSet() && With->GreatPersonPassive.IsSet());
	}
	GreatPerson->GreatPersonPassive.Kind = EDoEGreatPersonPassiveKind::AcquireFromNeighboringSector;
	const TOptional<FTileSpec> Acquire = GreatPerson->ToTileSpec();
	TestTrue(TEXT("Its kind is carried"), Acquire.IsSet() && Acquire->GreatPersonPassive.IsSet()
		&& Acquire->GreatPersonPassive->Kind.IsType<DoE::Rules::FAcquireFromNeighboringSector>());
	GreatPerson->GreatPersonPassive.Kind = EDoEGreatPersonPassiveKind::SettlementsTwoApart;
	const TOptional<FTileSpec> Settlements = GreatPerson->ToTileSpec();
	TestTrue(TEXT("Another kind is carried as itself"), Settlements.IsSet() && Settlements->GreatPersonPassive.IsSet()
		&& Settlements->GreatPersonPassive->Kind.IsType<DoE::Rules::FSettlementsTwoApart>());

	GreatPerson->GreatPersonPassive.Kind = EDoEGreatPersonPassiveKind::TerrainException;
	GreatPerson->GreatPersonPassive.TerrainExceptionCategory = EDoETileCategory::Building;
	GreatPerson->GreatPersonPassive.TerrainExceptionTerrain = EDoETerrain::Hills;
	const TOptional<FTileSpec> Terrain = GreatPerson->ToTileSpec();
	const DoE::Rules::FTerrainException* Exception = Terrain.IsSet() && Terrain->GreatPersonPassive.IsSet()
		? Terrain->GreatPersonPassive->Kind.TryGet<DoE::Rules::FTerrainException>() : nullptr;
	if (TestNotNull(TEXT("A Terrain exception is carried"), Exception))
	{
		TestTrue(TEXT("With its category and Terrain"),
			*Exception == DoE::Rules::FTerrainException{ DoE::Rules::ETileCategory::Building, DoE::Rules::ETerrain::Hills });
	}
	GreatPerson->GreatPersonPassive.TerrainExceptionCategory = EDoETileCategory::GreatPerson;
	TestFalse(TEXT("A Terrain exception for Great People, which are never Built, is invalid"), GreatPerson->ToTileSpec().IsSet());

	UDoETileDefinition* Farm = MakePlainsTile();
	Farm->GreatPersonPassive.Kind = EDoEGreatPersonPassiveKind::ExtraHoldingAreaSlot;
	const TOptional<FTileSpec> FarmSpec = Farm->ToTileSpec();
	TestTrue(TEXT("Only a Great Person has a Great Person Passive: other tiles ignore the setting"),
		FarmSpec.IsSet() && !FarmSpec->GreatPersonPassive.IsSet());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETileDefinitionGreatPersonOneShotTest, "DynastyOfEras.Data.TileDefinition.GreatPersonOneShot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETileDefinitionGreatPersonOneShotTest::RunTest(const FString& Parameters)
{
	UDoETileDefinition* GreatPerson = MakePlainsTile();
	GreatPerson->Category = EDoETileCategory::GreatPerson;
	const TOptional<FTileSpec> Without = GreatPerson->ToTileSpec();
	TestTrue(TEXT("A Great Person has no one-time effect unless set"), Without.IsSet() && !Without->GreatPersonOneShot.IsSet());

	GreatPerson->GreatPersonOneShot = EDoEGreatPersonOneShot::AdvanceAndKeepOnTop;
	const TOptional<FTileSpec> With = GreatPerson->ToTileSpec();
	TestTrue(TEXT("A Great Person's one-time effect is carried"),
		With.IsSet() && With->GreatPersonOneShot == DoE::Rules::EGreatPersonOneShot::AdvanceAndKeepOnTop);

	UDoETileDefinition* Farm = MakePlainsTile();
	Farm->GreatPersonOneShot = EDoEGreatPersonOneShot::AdvanceAndKeepOnTop;
	const TOptional<FTileSpec> FarmSpec = Farm->ToTileSpec();
	TestTrue(TEXT("Only a Great Person has a one-time effect: other tiles ignore the setting"),
		FarmSpec.IsSet() && !FarmSpec->GreatPersonOneShot.IsSet());
	return true;
}

#if WITH_EDITOR
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETileDefinitionGreatPersonEffectValidationTest, "DynastyOfEras.Data.TileDefinition.GreatPersonHasExactlyOneEffect",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETileDefinitionGreatPersonEffectValidationTest::RunTest(const FString& Parameters)
{
	const auto IsInvalid = [](const UDoETileDefinition* Tile)
	{
		FDataValidationContext Context;
		return Tile->IsDataValid(Context) == EDataValidationResult::Invalid;
	};
	UDoETileDefinition* GreatPerson = MakePlainsTile();
	GreatPerson->Category = EDoETileCategory::GreatPerson;
	TestTrue(TEXT("A Great Person with neither a Passive nor a one-time effect is invalid"), IsInvalid(GreatPerson));

	GreatPerson->GreatPersonPassive.Kind = EDoEGreatPersonPassiveKind::ExtraHoldingAreaSlot;
	TestFalse(TEXT("A Great Person with only a Passive is valid"), IsInvalid(GreatPerson));

	GreatPerson->GreatPersonOneShot = EDoEGreatPersonOneShot::AdvanceAndKeepOnTop;
	TestTrue(TEXT("A Great Person with both is invalid"), IsInvalid(GreatPerson));

	GreatPerson->GreatPersonPassive.Kind = EDoEGreatPersonPassiveKind::None;
	TestFalse(TEXT("A Great Person with only a one-time effect is valid"), IsInvalid(GreatPerson));

	TestFalse(TEXT("Other tiles need neither"), IsInvalid(MakePlainsTile()));
	return true;
}

/** Only a Settlement gives Free Actions (ADR-0010, #181): any other tile with one is invalid. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETileDefinitionFreeActionOnlySettlementTest, "DynastyOfEras.Data.TileDefinition.FreeActionOnlyOnSettlement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETileDefinitionFreeActionOnlySettlementTest::RunTest(const FString& Parameters)
{
	const auto IsInvalid = [](const UDoETileDefinition* Tile)
	{
		FDataValidationContext Context;
		return Tile->IsDataValid(Context) == EDataValidationResult::Invalid;
	};
	UDoETileDefinition* Village = MakePlainsTile();
	Village->Category = EDoETileCategory::Settlement;
	Village->FreeActions = 1;
	TestFalse(TEXT("A Settlement with a Free Action is valid"), IsInvalid(Village));

	for (const EDoETileCategory Category : { EDoETileCategory::Development, EDoETileCategory::Building, EDoETileCategory::Wonder,
		EDoETileCategory::Ship })
	{
		UDoETileDefinition* Tile = MakePlainsTile();
		Tile->Category = Category;
		TestFalse(FString::Printf(TEXT("Category %d without a Free Action is valid"), static_cast<int32>(Category)), IsInvalid(Tile));
		Tile->FreeActions = 1;
		TestTrue(FString::Printf(TEXT("Category %d with a Free Action is invalid"), static_cast<int32>(Category)), IsInvalid(Tile));
	}
	return true;
}
#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETileDefinitionShipMilitaryTest, "DynastyOfEras.Data.TileDefinition.ShipHasNoMilitary",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETileDefinitionShipMilitaryTest::RunTest(const FString& Parameters)
{
	UDoETileDefinition* Ship = MakePlainsTile();
	Ship->Category = EDoETileCategory::Ship;
	Ship->Military = 2;
	TestEqual(TEXT("A Ship adds no Military, whatever its asset says"), Ship->ToTileSpec()->Military, 0);
	return true;
}

/** An animal Trait brings the Livestock Trait above it (#173), so rules and Passives can name Livestock alone. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETileDefinitionLivestockTraitTest, "DynastyOfEras.Data.TileDefinition.AnimalTraitIsLivestock",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETileDefinitionLivestockTraitTest::RunTest(const FString& Parameters)
{
	for (const TCHAR* Animal : { TEXT("Tile.Trait.Livestock.Cattle"), TEXT("Tile.Trait.Livestock.Sheep"), TEXT("Tile.Trait.Livestock.Horse") })
	{
		UDoETileDefinition* Tile = MakePlainsTile();
		Tile->TraitTags.AddTag(FGameplayTag::RequestGameplayTag(Animal));
		const TOptional<DoE::Rules::FTileSpec> Spec = Tile->ToTileSpec();
		if (!TestTrue(FString::Printf(TEXT("A tile with %s converts"), Animal), Spec.IsSet()))
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("%s is a Livestock"), Animal), Spec->IsLivestock());
		TestTrue(FString::Printf(TEXT("%s keeps its own Trait"), Animal), Spec->Traits.Contains(FName(Animal)));
		TestFalse(TEXT("Tile.Trait itself is no Trait"), Spec->Traits.Contains(FName(TEXT("Tile.Trait"))));
	}

	UDoETileDefinition* Mine = MakePlainsTile();
	Mine->TraitTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Tile.Trait.Mining")));
	TestFalse(TEXT("A Mining tile is no Livestock"), Mine->ToTileSpec()->IsLivestock());
	TestEqual(TEXT("A Mining tile has only its own Trait"), Mine->ToTileSpec()->Traits, TArray<FName>{ TEXT("Tile.Trait.Mining") });
	return true;
}

/** A limited Acquire's categories and Traits become its targets (#176); one that can never take a tile makes the tile invalid. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETileDefinitionLimitedAcquireTest, "DynastyOfEras.Data.TileDefinition.LimitedAcquireTargets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETileDefinitionLimitedAcquireTest::RunTest(const FString& Parameters)
{
	using namespace DoE::Rules;
	UDoETileDefinition* Tile = MakePlainsTile();
	TestTrue(TEXT("A tile without a limited Acquire grants none"), Tile->ToTileSpec()->LimitedAcquireTargets.IsEmpty());

	Tile->LimitedAcquireCategories = { EDoETileCategory::Building, EDoETileCategory::Wonder };
	Tile->LimitedAcquireTraits.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Tile.Trait.Livestock")));
	const TOptional<FTileSpec> Spec = Tile->ToTileSpec();
	if (!TestTrue(TEXT("A tile with a limited Acquire converts"), Spec.IsSet())
		|| !TestEqual(TEXT("Each category and Trait is one target"), Spec->LimitedAcquireTargets.Num(), 3))
	{
		return false;
	}
	FTileSpec Building;
	Building.Category = ETileCategory::Building;
	FTileSpec Cattle;
	Cattle.Traits = { LivestockTrait, TEXT("Tile.Trait.Livestock.Cattle") };
	FTileSpec Farm;
	auto Allows = [&Spec](const FTileSpec& Target)
	{
		return Spec->LimitedAcquireTargets.ContainsByPredicate([&Target](const FTileCondition& Condition) { return MatchesTileCondition(Target, Condition); });
	};
	TestTrue(TEXT("It allows a Building"), Allows(Building));
	TestTrue(TEXT("It allows a Livestock animal by the Livestock Trait"), Allows(Cattle));
	TestFalse(TEXT("It allows no Development"), Allows(Farm));

	// "A production Development": the Development category without Livestock (the Diocese, #169).
	Tile->LimitedAcquireCategories = { EDoETileCategory::Development };
	Tile->LimitedAcquireTraits.Reset();
	Tile->LimitedAcquireExcludedTraits.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Tile.Trait.Livestock")));
	const TOptional<FTileSpec> Production = Tile->ToTileSpec();
	if (!TestTrue(TEXT("A limited Acquire leaving out a Trait converts"), Production.IsSet()))
	{
		return false;
	}
	FTileSpec Sheep;
	Sheep.Traits = { LivestockTrait, TEXT("Tile.Trait.Livestock.Sheep") };
	TestTrue(TEXT("It allows a Farm"), AllowsLimitedAcquire(Farm, Production->LimitedAcquireTargets, Production->LimitedAcquireExcludedTraits));
	TestFalse(TEXT("but not Livestock, a Development with the excluded Trait"),
		AllowsLimitedAcquire(Sheep, Production->LimitedAcquireTargets, Production->LimitedAcquireExcludedTraits));
	Tile->LimitedAcquireExcludedTraits.AddTag(FGameplayTag::RequestGameplayTag(TEXT("Tile.Trait")));
	TestFalse(TEXT("Leaving out the Tile.Trait root, no Trait at all, is invalid"), Tile->ToTileSpec().IsSet());
	Tile->LimitedAcquireExcludedTraits.Reset();

	Tile->LimitedAcquireCategories.Add(EDoETileCategory::GreatPerson);
	TestFalse(TEXT("A limited Acquire of Great People, which cannot be Acquired, is invalid"), Tile->ToTileSpec().IsSet());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETileDefinitionCategoryTest,"DynastyOfEras.Data.TileDefinition.EveryCategoryConverts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETileDefinitionCategoryTest::RunTest(const FString& Parameters)
{
	struct FCase
	{
		EDoETileCategory Asset;
		ETileCategory Rules;
		FGameplayTag Tag;
	};
	const FCase Cases[] = {
		{ EDoETileCategory::Settlement, ETileCategory::Settlement, DoE::Tags::Tile_Category_Settlement },
		{ EDoETileCategory::Development, ETileCategory::Development, DoE::Tags::Tile_Category_Development },
		{ EDoETileCategory::Building, ETileCategory::Building, DoE::Tags::Tile_Category_Building },
		{ EDoETileCategory::Wonder, ETileCategory::Wonder, DoE::Tags::Tile_Category_Wonder },
		{ EDoETileCategory::GreatPerson, ETileCategory::GreatPerson, DoE::Tags::Tile_Category_GreatPerson },
	};

	UDoETileDefinition* Tile = MakePlainsTile();
	for (const FCase& Case : Cases)
	{
		Tile->Category = Case.Asset;
		const FString Name = UEnum::GetValueAsString(Case.Asset);
		TestEqual(FString::Printf(TEXT("%s converts to the rule-core category"), *Name), Tile->ToTileSpec()->Category, Case.Rules);
		TestEqual(FString::Printf(TEXT("%s has its Tile.Category tag"), *Name), Tile->GetCategoryTag(), Case.Tag);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoETileDefinitionTerrainTest, "DynastyOfEras.Data.TileDefinition.EveryTerrainConverts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoETileDefinitionTerrainTest::RunTest(const FString& Parameters)
{

	const struct
	{
		EDoETerrain Asset;
		ETerrain Rules;
	} TerrainCases[] = {
		{ EDoETerrain::Plains, ETerrain::Plains },
		{ EDoETerrain::Hills, ETerrain::Hills },
		{ EDoETerrain::River, ETerrain::River },
		{ EDoETerrain::Coast, ETerrain::Coast },
		{ EDoETerrain::Mountain, ETerrain::Mountain },
		{ EDoETerrain::Forest, ETerrain::Forest },
	};
	for (const auto& Case : TerrainCases)
	{
		TestEqual(FString::Printf(TEXT("%s converts to the rule-core Terrain"), *UEnum::GetValueAsString(Case.Asset)),
			DoE::Data::ToRules(Case.Asset), Case.Rules);
	}
	return true;
}

#endif
