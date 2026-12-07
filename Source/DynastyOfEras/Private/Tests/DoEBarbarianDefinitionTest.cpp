#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Data/DoEBarbarianDefinition.h"
#include "Data/DoEEraDefinition.h"
#include "UObject/Package.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBarbarianDefinitionToPenaltyTest, "DynastyOfEras.Data.BarbarianDefinition.ToPenalty",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBarbarianDefinitionToPenaltyTest::RunTest(const FString& Parameters)
{
	UDoEBarbarianDefinition* Card = NewObject<UDoEBarbarianDefinition>(GetTransientPackage(), TEXT("Raiders"));
	Card->Loss.Resources.Gold = 1;
	Card->Loss.Resources.Food = 2;
	Card->Loss.Resources.Materials = 3;
	Card->Loss.Resources.Luxuries = 4;
	Card->Loss.VictoryPoints = 5;
	const TOptional<DoE::Rules::FPlayerStock> Penalty = Card->ToPenalty();
	if (!TestTrue(TEXT("A card with losses converts"), Penalty.IsSet()))
	{
		return false;
	}
	TestEqual(TEXT("Gold"), Penalty->Resources.Gold, 1);
	TestEqual(TEXT("Food"), Penalty->Resources.Food, 2);
	TestEqual(TEXT("Materials"), Penalty->Resources.Materials, 3);
	TestEqual(TEXT("Luxuries"), Penalty->Resources.Luxuries, 4);
	TestEqual(TEXT("Victory Points"), Penalty->VictoryPoints, 5);
	TestEqual(TEXT("No Population"), Penalty->Population, 0);

	UDoEBarbarianDefinition* Negative = NewObject<UDoEBarbarianDefinition>(GetTransientPackage(), TEXT("Gift"));
	Negative->Loss.Resources.Gold = -2;
	TestFalse(TEXT("A negative loss (a gain) is invalid"), Negative->ToPenalty().IsSet());

	UDoEBarbarianDefinition* Empty = NewObject<UDoEBarbarianDefinition>(GetTransientPackage(), TEXT("Nothing"));
	TestFalse(TEXT("A card that takes nothing is invalid"), Empty->ToPenalty().IsSet());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEEraBarbarianCardsTest, "DynastyOfEras.Data.EraDefinition.BarbarianCards",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEEraBarbarianCardsTest::RunTest(const FString& Parameters)
{
	UDoEEraDefinition* Era = NewObject<UDoEEraDefinition>(GetTransientPackage());
	TestTrue(TEXT("An Era without Barbarian cards is valid: no card is revealed in it"), Era->ToEraSpec().IsSet());

	UDoEBarbarianDefinition* Raiders = NewObject<UDoEBarbarianDefinition>(GetTransientPackage(), TEXT("Raiders"));
	Raiders->Loss.Resources.Gold = 2;
	Era->BarbarianCards = { Raiders };
	TestTrue(TEXT("An Era with a valid Barbarian card is valid"), Era->ToEraSpec().IsSet());

	Era->BarbarianCards = { Raiders, nullptr };
	TestFalse(TEXT("A missing Barbarian card makes the Era invalid"), Era->ToEraSpec().IsSet());

	UDoEBarbarianDefinition* Empty = NewObject<UDoEBarbarianDefinition>(GetTransientPackage(), TEXT("Nothing"));
	Era->BarbarianCards = { Empty };
	TestFalse(TEXT("An invalid Barbarian card makes the Era invalid"), Era->ToEraSpec().IsSet());
	return true;
}

#endif
