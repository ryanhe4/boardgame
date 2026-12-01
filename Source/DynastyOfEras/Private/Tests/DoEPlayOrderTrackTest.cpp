#include "Misc/AutomationTest.h"
#include "Rules/DoEPlayOrderTrack.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace DoE::Rules;

namespace
{
	/** The Players on every place, first place first, each top first, as text: "[2 0 1] [] []"; a Player kept on top is starred. */
	FString Describe(const FPlayOrderTrack& Track)
	{
		TArray<FString> Places;
		for (int32 Place = 0; Place < Track.NumPlaces(); ++Place)
		{
			TArray<FString> Players;
			for (const int32 Player : Track.GetPlayersAt(Place))
			{
				Players.Add(FString::FromInt(Player) + (Track.GetKeptOnTop(Place) == Player ? TEXT("*") : TEXT("")));
			}
			Places.Add(TEXT("[") + FString::Join(Players, TEXT(" ")) + TEXT("]"));
		}
		return FString::Join(Places, TEXT(" "));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPlayOrderTrackStartTest, "DynastyOfEras.Rules.PlayOrderTrack.Start",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPlayOrderTrackStartTest::RunTest(const FString& Parameters)
{
	const TOptional<FPlayOrderTrack> Track = FPlayOrderTrack::Start(3, { 2, 0, 1 });
	if (!TestTrue(TEXT("A track of 3 places starts"), Track.IsSet()))
	{
		return false;
	}
	TestEqual(TEXT("Every Player starts on the first place, in the given order"), Describe(Track.GetValue()), FString(TEXT("[2 0 1] [] []")));
	TestEqual(TEXT("The order starts as the stack, top first"), Track->GetOrder(), TArray<int32>({ 2, 0, 1 }));

	TestFalse(TEXT("A track needs a place"), FPlayOrderTrack::Start(0, { 0, 1 }).IsSet());
	TestFalse(TEXT("A track needs a Player"), FPlayOrderTrack::Start(3, {}).IsSet());
	TestFalse(TEXT("A Player is on the track only once"), FPlayOrderTrack::Start(3, { 0, 0 }).IsSet());
	TestTrue(TEXT("A single place is a track"), FPlayOrderTrack::Start(1, { 0, 1 }).IsSet());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPlayOrderTrackAdvanceTest, "DynastyOfEras.Rules.PlayOrderTrack.Advance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPlayOrderTrackAdvanceTest::RunTest(const FString& Parameters)
{
	FPlayOrderTrack Track = FPlayOrderTrack::Start(3, { 2, 0, 1, 3 }).GetValue();

	TestTrue(TEXT("A Player advances"), Track.Advance(1));
	TestEqual(TEXT("Onto an empty place"), Describe(Track), FString(TEXT("[2 0 3] [1] []")));

	TestTrue(TEXT("Another Player advances"), Track.Advance(3));
	TestEqual(TEXT("Onto the top of an occupied place"), Describe(Track), FString(TEXT("[2 0] [3 1] []")));

	Track.Advance(1);
	Track.Advance(3);
	TestEqual(TEXT("Both reach the last place, the later on top"), Describe(Track), FString(TEXT("[2 0] [] [3 1]")));

	TestTrue(TEXT("A Player on the last place can still advance"), Track.Advance(1));
	TestEqual(TEXT("To the top of the last place"), Describe(Track), FString(TEXT("[2 0] [] [1 3]")));
	TestTrue(TEXT("The top Player of the last place can advance"), Track.Advance(1));
	TestEqual(TEXT("And stays on top"), Describe(Track), FString(TEXT("[2 0] [] [1 3]")));

	TestFalse(TEXT("A Player not on the track cannot advance"), Track.Advance(4));
	TestFalse(TEXT("Nor can Player -1"), Track.Advance(-1));
	TestEqual(TEXT("Rejected advances change nothing"), Describe(Track), FString(TEXT("[2 0] [] [1 3]")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPlayOrderTrackOrderTest, "DynastyOfEras.Rules.PlayOrderTrack.Order",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPlayOrderTrackOrderTest::RunTest(const FString& Parameters)
{
	FPlayOrderTrack Track = FPlayOrderTrack::Start(4, { 0, 1, 2, 3 }).GetValue();
	Track.Advance(2);
	Track.Advance(2);
	Track.Advance(3);
	Track.Advance(1);
	TestEqual(TEXT("The track"), Describe(Track), FString(TEXT("[0] [1 3] [2] []")));
	TestEqual(TEXT("Further places first, top first within a place"), Track.GetOrder(), TArray<int32>({ 2, 1, 3, 0 }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEPlayOrderTrackKeepOnTopTest, "DynastyOfEras.Rules.PlayOrderTrack.KeepOnTop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEPlayOrderTrackKeepOnTopTest::RunTest(const FString& Parameters)
{
	FPlayOrderTrack Track = FPlayOrderTrack::Start(3, { 0, 1, 2, 3 }).GetValue();

	TestTrue(TEXT("A Player advances and is kept on top"), Track.AdvanceAndKeepOnTop(1));
	TestEqual(TEXT("One place ahead, kept on top"), Describe(Track), FString(TEXT("[0 2 3] [1*] []")));

	Track.Advance(2);
	TestEqual(TEXT("A later Player stands just below the kept Player"), Describe(Track), FString(TEXT("[0 3] [1* 2] []")));
	Track.AdvanceAndKeepOnTop(3);
	TestEqual(TEXT("Even a later Player using a Great Person stands just below, and is not kept"), Describe(Track),
		FString(TEXT("[0] [1* 3 2] []")));
	TestEqual(TEXT("The kept Player goes first on their place"), Track.GetOrder(), TArray<int32>({ 1, 3, 2, 0 }));

	Track.Advance(1);
	TestEqual(TEXT("Leaving the place ends the keeping"), Describe(Track), FString(TEXT("[0] [3 2] [1]")));
	Track.Advance(0);
	TestEqual(TEXT("So the next Player onto that place goes on top"), Describe(Track), FString(TEXT("[] [0 3 2] [1]")));

	Track.AdvanceAndKeepOnTop(2);
	Track.Advance(0);
	TestEqual(TEXT("A Player kept on top of the last place stays on top"), Describe(Track), FString(TEXT("[] [3] [2* 0 1]")));
	Track.Advance(2);
	TestEqual(TEXT("The kept Player's next advance ends the keeping, on the last place too"), Describe(Track),
		FString(TEXT("[] [3] [2 0 1]")));
	Track.Advance(3);
	TestEqual(TEXT("So a later Player goes on top again"), Describe(Track), FString(TEXT("[] [] [3 2 0 1]")));

	TestFalse(TEXT("A Player not on the track cannot advance"), Track.AdvanceAndKeepOnTop(4));
	TestEqual(TEXT("The rejected advance changes nothing"), Describe(Track), FString(TEXT("[] [] [3 2 0 1]")));
	return true;
}

#endif
