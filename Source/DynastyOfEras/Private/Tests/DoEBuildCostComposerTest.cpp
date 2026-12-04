#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "GAS/DoEActionEffects.h"
#include "Presentation/DoEActionComposer.h"
#include "Presentation/DoEActionDiceWidget.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	/** Adds a Military tile that costs 3 Materials to Build, as Barracks and Walls do (#160). Call before StartGame. */
	UDoETileDefinition* BuildCostAddFort(const FDoEGameTestWorld& Test)
	{
		UDoETileDefinition* Fort = Test.AddTile(TEXT("Fort"), EDoETileCategory::Building);
		Fort->Military = 2;
		Fort->Cost.Materials = 3;
		return Fort;
	}

	/** Gives the Player exactly Materials Materials, after taking any Golden Age rolled by chance as Gold. */
	void BuildCostSetUp(ADoEPlayerState* Player, int32 Materials)
	{
		FDoEGameTestWorld::ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
		UAbilitySystemComponent& Asc = *Player->GetAbilitySystemComponent();
		DoE::Rules::FPlayerStock Change;
		Change.Resources.Materials = Materials - DoE::GAS::GetStock(Asc).Resources.Materials;
		DoE::GAS::ApplyStockChange(Asc, Change);
	}

	void BuildCostHold(ADoEPlayerState* Player, FName TileId)
	{
		Player->GetMutableHoldingArea().Add(TileId, Player->GetRuleModifiers().HoldingAreaSlots);
		Player->PublishPlayerMirrors();
	}

	float BuildCostMaterialsOf(const ADoEPlayerState* Player)
	{
		return FDoEGameTestWorld::Attribute(Player, UDoEAttributeSet::GetMaterialsAttribute());
	}

	bool BuildCostHasHangul(const FString& Text)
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
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBuildCostComposerPreviewTest, "DynastyOfEras.Presentation.ActionComposer.Build.ShowsTheMaterialsItCosts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBuildCostComposerPreviewTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Fort = BuildCostAddFort(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	ADoEPlayerController* Controller = Test.ControllerOf(Player);
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Controller);
	BuildCostSetUp(Player, 3);
	BuildCostHold(Player, Fort->GetTileId());
	BuildCostHold(Player, TEXT("Farm"));
	UDoEActionDiceWidget* Widget = CreateWidget<UDoEActionDiceWidget>(Controller, UDoEActionDiceWidget::StaticClass());
	Widget->SetActionComposer(Composer);

	Composer->ChooseDie(1);
	Composer->ChooseAction(EDoEComposedAction::Build);
	TestEqual(TEXT("Nothing to pay before a tile is chosen"), Composer->GetBuildCostPreview(), 0);
	TestTrue(TEXT("And nothing is shown"), Widget->GetShownBuildCostPreview().IsEmpty());

	TestTrue(TEXT("The Fort is chosen"), Composer->ChooseHoldingAreaSlot(1));
	TestEqual(TEXT("The Fort costs 3 Materials"), Composer->GetBuildCostPreview(), 3);
	const FString Shown = Widget->GetShownBuildCostPreview().ToString();
	TestTrue(TEXT("The preview shows the Materials"), Shown.Contains(TEXT("3")));
	TestTrue(TEXT("The preview is written in Korean"), BuildCostHasHangul(Shown));

	TestTrue(TEXT("The Farm is chosen"), Composer->ChooseHoldingAreaSlot(2));
	TestEqual(TEXT("A Farm costs nothing"), Composer->GetBuildCostPreview(), 0);
	TestTrue(TEXT("So no cost is shown"), Widget->GetShownBuildCostPreview().IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBuildCostComposerConfirmTest, "DynastyOfEras.Presentation.ActionComposer.Build.ConfirmIsOffWithTooFewMaterials",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBuildCostComposerConfirmTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Fort = BuildCostAddFort(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	UDoEActionComposer* Composer = FDoEGameTestWorld::LocalComposerOf(Test.ControllerOf(Player));
	BuildCostSetUp(Player, 2);
	BuildCostHold(Player, Fort->GetTileId());

	Composer->ChooseDie(1);
	Composer->ChooseAction(EDoEComposedAction::Build);
	TestTrue(TEXT("The Fort can still be chosen, to see what it costs"), Composer->ChooseHoldingAreaSlot(1));
	TestTrue(TEXT("A hex is chosen"), Composer->ChooseHex(0, 1));
	const FDoEComposerOption Short = Composer->GetConfirmOption();
	TestFalse(TEXT("Confirm is off with 2 Materials for a cost of 3"), Short.bEnabled);
	TestEqual(TEXT("Because the Player cannot pay"), Short.Rejection, EDoEActionRejection::CannotAfford);
	TestTrue(TEXT("The reason is shown in Korean"), BuildCostHasHangul(UDoEActionComposer::GetOptionReasonText(Short).ToString()));
	TestFalse(TEXT("Confirming sends nothing"), Composer->Confirm());
	TestNull(TEXT("Nothing is Built"), Player->GetTerritory()->GetTile(DoE::Rules::FHex(0, 1)));

	BuildCostSetUp(Player, 3);
	TestTrue(TEXT("Confirm is on with 3 Materials"), Composer->GetConfirmOption().bEnabled);
	TestTrue(TEXT("The request is sent"), Composer->Confirm());
	const DoE::Rules::FPlacedTile* Built = Player->GetTerritory()->GetTile(DoE::Rules::FHex(0, 1));
	if (TestNotNull(TEXT("The server Builds the Fort"), Built))
	{
		TestEqual(TEXT("It is the Fort"), Built->TileId, Fort->GetTileId());
	}
	TestEqual(TEXT("The 3 Materials are paid"), BuildCostMaterialsOf(Player), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBuildCostServerTest, "DynastyOfEras.Game.Build.RefusedWithTooFewMaterials",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBuildCostServerTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	const UDoETileDefinition* Fort = BuildCostAddFort(Test);
	Test.StartGame();
	ADoEPlayerState* Player = Test.Active();
	BuildCostSetUp(Player, 2);
	const float Gold = FDoEGameTestWorld::GoldOf(Player);
	BuildCostHold(Player, Fort->GetTileId());

	FDoEActionTargetData Request = FDoEGameTestWorld::Die(1);
	Request.HoldingAreaSlot = 1;
	Request.SetTargetHex(DoE::Rules::FHex(0, 1));
	TestEqual(TEXT("A Build without the Materials is refused, with the reason"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Request.MakeHandle()).Rejection, EDoEActionRejection::CannotAfford);
	TestNull(TEXT("Nothing is Built"), Player->GetTerritory()->GetTile(DoE::Rules::FHex(0, 1)));
	TestEqual(TEXT("The Fort stays in the Holding Area"), Player->GetHoldingArea().GetSlot(1), Fort->GetTileId());
	TestEqual(TEXT("Gold does not stand in for Materials"), FDoEGameTestWorld::GoldOf(Player), Gold);

	BuildCostSetUp(Player, 3);
	TestTrue(TEXT("With 3 Materials the Build goes through"),
		Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Request.MakeHandle()).IsActivated());
	TestEqual(TEXT("The Materials are paid"), BuildCostMaterialsOf(Player), 0.f);
	TestEqual(TEXT("And no Gold"), FDoEGameTestWorld::GoldOf(Player), Gold);
	return true;
}

#endif
