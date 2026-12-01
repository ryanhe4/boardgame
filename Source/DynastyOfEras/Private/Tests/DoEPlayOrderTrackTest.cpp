#include "Misc/AutomationTest.h"
#include "Rules/DoEPlayOrderTrack.h"

#if WITH_DEV_AUTOMATION_TESTS

using namespace DoE::Rules;

namespace
{
	/** The Players on every place, first place first, each top first, as text: "[2 0 1] [] []". */
	FString Describe(const FPlayOrderTrack& Track)
	{
		TArray<FString> Places;
		for (int32 Place = 0; Place < Track.NumPlaces(); ++Place)
		{
			TArray<FString> Players;
			for (const int32 Player : Track.GetPlayersAt(Place))
			{
				Players.Add(FString::FromInt(Player));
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

#endif
