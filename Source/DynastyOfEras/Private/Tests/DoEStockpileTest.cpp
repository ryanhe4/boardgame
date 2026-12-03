#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Rules/DoEWares.h"

using DoE::Rules::FStockpile;
using DoE::Rules::FStockpileSlot;
using DoE::Rules::FWare;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEStockpileOneSectorOfManyKindsTest, "DynastyOfEras.Rules.Stockpile.OneSectorOfFourKindsKeepsThree",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEStockpileOneSectorOfManyKindsTest::RunTest(const FString& Parameters)
{
	// An empty Stockpile and one Storehouse Sector holding four kinds, one of them twice.
	const FWare Salt{ TEXT("Salt"), 3 };
	const FWare Silk{ TEXT("Silk"), 5 };
	const FWare Wine{ TEXT("Wine"), 4 };
	const FWare Gems{ TEXT("Gems"), 6 };
	const TArray<FWare> Sector = { Salt, Silk, Salt, Wine, Gems };
	FStockpile Stockpile;

	TestTrue(TEXT("Four kinds from one Sector are more than an empty Stockpile holds"), Stockpile.MustChooseKept(Sector));
	TestFalse(TEXT("Keeping none is not a choice"), Stockpile.IsValidKept(Sector, {}));
	TestFalse(TEXT("Keeping all four is not a choice"), Stockpile.IsValidKept(Sector, { TEXT("Salt"), TEXT("Silk"), TEXT("Wine"), TEXT("Gems") }));
	TestFalse(TEXT("Keeping a kind twice is not a choice"), Stockpile.IsValidKept(Sector, { TEXT("Salt"), TEXT("Salt"), TEXT("Wine") }));
	TestFalse(TEXT("Taking without a valid choice is refused"), Stockpile.Take(Sector, { TEXT("Salt") }));
	TestTrue(TEXT("and changes nothing"), Stockpile.GetSlot(1).IsEmpty());

	TestTrue(TEXT("Keeping three of the incoming kinds is taken"), Stockpile.Take(Sector, { TEXT("Wine"), TEXT("Salt"), TEXT("Gems") }));
	TestTrue(TEXT("Kept kinds fill the slots in the order they arrive: Salt, both of them, first"),
		Stockpile.GetSlot(1) == FStockpileSlot{ TEXT("Salt"), 3, 2 });
	TestTrue(TEXT("then Wine"), Stockpile.GetSlot(2) == FStockpileSlot{ TEXT("Wine"), 4, 1 });
	TestTrue(TEXT("then Gems"), Stockpile.GetSlot(3) == FStockpileSlot{ TEXT("Gems"), 6, 1 });
	TestEqual(TEXT("The Silk is dropped"), Stockpile.CountOfKind(TEXT("Silk")), 0);
	return true;
}

#endif
