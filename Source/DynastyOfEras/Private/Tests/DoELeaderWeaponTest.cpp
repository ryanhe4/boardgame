#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DoEGameTestWorld.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/DoELeaderDefinition.h"
#include "Engine/StaticMesh.h"
#include "Presentation/DoELeaderView.h"
#include "Presentation/DoETerritoryBoard.h"
#include "UObject/Package.h"

using DoE::Test::FDoEGameTestWorld;

namespace
{
	const TCHAR* CubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* ConePath = TEXT("/Engine/BasicShapes/Cone.Cone");

	TSoftObjectPtr<UStaticMesh> EngineMesh(const TCHAR* Path)
	{
		return TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(Path));
	}

	/** The mesh the Leader's weapon shows; null when the Leader holds none. */
	const UStaticMesh* HeldWeapon(const ADoELeaderView& Leader)
	{
		const UStaticMeshComponent* Weapon = Leader.GetWeapon();
		return Weapon && Weapon->IsVisible() ? Weapon->GetStaticMesh() : nullptr;
	}

	/** Publishes Era as the current Era, as the GameMode does when a new Era starts. */
	void StartEra(const FDoEGameTestWorld& Test, EDoEEra Era)
	{
		FDoEGameProgress Progress = Test.GameState->GetProgress();
		Progress.Era = Era;
		Test.GameState->SetProgress(Progress);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoELeaderWeaponFallbackTest, "DynastyOfEras.Data.LeaderDefinition.WeaponFallsBackToTheNearestEarlierEra",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoELeaderWeaponFallbackTest::RunTest(const FString& Parameters)
{
	UDoELeaderDefinition* Look = NewObject<UDoELeaderDefinition>(GetTransientPackage());
	TestTrue(TEXT("A look with no weapons gives no weapon"), Look->GetWeaponMeshFor(EDoEEra::Medieval).IsNull());

	Look->WeaponMeshByEra.Add(EDoEEra::Classical, EngineMesh(CubePath));
	Look->WeaponMeshByEra.Add(EDoEEra::Renaissance, EngineMesh(ConePath));
	// An entry left empty in the editor counts as no weapon for that Era.
	Look->WeaponMeshByEra.Add(EDoEEra::Medieval, TSoftObjectPtr<UStaticMesh>());

	TestTrue(TEXT("No weapon before the first Era that has one"), Look->GetWeaponMeshFor(EDoEEra::Ancient).IsNull());
	TestEqual(TEXT("An Era with a weapon gives its own"), Look->GetWeaponMeshFor(EDoEEra::Classical).ToSoftObjectPath(), FSoftObjectPath(CubePath));
	TestEqual(TEXT("An Era without one keeps the previous Era's"), Look->GetWeaponMeshFor(EDoEEra::Medieval).ToSoftObjectPath(), FSoftObjectPath(CubePath));
	TestEqual(TEXT("A later Era's own weapon replaces it"), Look->GetWeaponMeshFor(EDoEEra::Renaissance).ToSoftObjectPath(), FSoftObjectPath(ConePath));
	TestEqual(TEXT("The nearest earlier Era's weapon is used"), Look->GetWeaponMeshFor(EDoEEra::Industrial).ToSoftObjectPath(), FSoftObjectPath(ConePath));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBoardViewLeaderWeaponFollowsEraTest, "DynastyOfEras.Presentation.BoardView.LeaderWeaponFollowsTheEra",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBoardViewLeaderWeaponFollowsEraTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(4);
	UDoELeaderDefinition* Look = NewObject<UDoELeaderDefinition>(Test.GameMode);
	Look->WeaponMeshByEra.Add(EDoEEra::Ancient, EngineMesh(CubePath));
	Look->WeaponMeshByEra.Add(EDoEEra::Medieval, EngineMesh(ConePath));
	Look->WeaponSocket = TEXT("hand_r");
	Test.GameMode->LeaderDefinition = Look;
	Test.GameMode->StartDynastyGame();

	TArray<const ADoELeaderView*> Leaders;
	for (const ADoEPlayerController* Controller : Test.Controllers)
	{
		ADoETerritoryBoard* Board = Test.World->SpawnActor<ADoETerritoryBoard>();
		Board->ShowTerritoryOf(FDoEGameTestWorld::PlayerOf(Controller));
		if (!TestNotNull(TEXT("Each Territory has a Leader"), Board->GetLeaderView()))
		{
			return false;
		}
		Leaders.Add(Board->GetLeaderView());
	}

	const UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, CubePath);
	const UStaticMesh* Cone = LoadObject<UStaticMesh>(nullptr, ConePath);
	for (const ADoELeaderView* Leader : Leaders)
	{
		TestTrue(TEXT("The Leader holds the Ancient Era's weapon"), HeldWeapon(*Leader) == Cube);
		const UStaticMeshComponent* Weapon = Leader->GetWeapon();
		TestTrue(TEXT("The weapon is attached to the Leader's mesh"), Weapon->GetAttachParent() == Leader->GetMesh());
		TestEqual(TEXT("The weapon is attached at the look's socket"), Weapon->GetAttachSocketName(), FName(TEXT("hand_r")));
	}

	StartEra(Test, EDoEEra::Classical);
	for (const ADoELeaderView* Leader : Leaders)
	{
		TestTrue(TEXT("An Era with no weapon keeps the previous Era's"), HeldWeapon(*Leader) == Cube);
	}

	StartEra(Test, EDoEEra::Medieval);
	for (const ADoELeaderView* Leader : Leaders)
	{
		TestTrue(TEXT("Every Leader takes the new Era's weapon"), HeldWeapon(*Leader) == Cone);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDoEBoardViewLeaderWithoutWeaponTest, "DynastyOfEras.Presentation.BoardView.LeaderWithoutWeapon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDoEBoardViewLeaderWithoutWeaponTest::RunTest(const FString& Parameters)
{
	FDoEGameTestWorld Test(2);
	Test.GameMode->LeaderDefinition = nullptr;
	Test.GameMode->StartDynastyGame();
	ADoETerritoryBoard* Board = Test.World->SpawnActor<ADoETerritoryBoard>();
	Board->ShowTerritoryOf(Test.Active());
	const ADoELeaderView* Leader = Board->GetLeaderView();
	if (!TestNotNull(TEXT("A Leader is shown"), Leader))
	{
		return false;
	}
	TestNull(TEXT("A game with no Leader look gives the Leader no weapon"), HeldWeapon(*Leader));

	// As on a client that gets the Leader look after the Era.
	Test.GameState->SetLeaderDefinition(NewObject<UDoELeaderDefinition>(Test.GameMode));
	TestNull(TEXT("A look with no weapon for any Era up to now gives none"), HeldWeapon(*Leader));

	UDoELeaderDefinition* ArmedLook = NewObject<UDoELeaderDefinition>(Test.GameMode);
	ArmedLook->WeaponMeshByEra.Add(EDoEEra::Ancient, EngineMesh(CubePath));
	Test.GameState->SetLeaderDefinition(ArmedLook);
	TestTrue(TEXT("A look that arrives later arms the Leader shown"), HeldWeapon(*Leader) == LoadObject<UStaticMesh>(nullptr, CubePath));
	return true;
}

#endif
