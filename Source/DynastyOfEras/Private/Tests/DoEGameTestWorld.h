#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "Data/DoEEraDefinition.h"
#include "Data/DoELeaderDefinition.h"
#include "Data/DoEPlayerColorsDefinition.h"
#include "Data/DoEGameRulesDefinition.h"
#include "Data/DoEScoringDefinition.h"
#include "Data/DoETechnologyDefinition.h"
#include "Data/DoETerritoryMapDefinition.h"
#include "Data/DoETileDefinition.h"
#include "Data/DoEWareDefinition.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "GameFramework/WorldSettings.h"
#include "Game/DoEGameMode.h"
#include "Game/DoEGameState.h"
#include "Game/DoEPlayerController.h"
#include "Game/DoEPlayerState.h"
#include "GAS/DoEActionEffects.h"
#include "GAS/DoEActionTargetData.h"
#include "GAS/DoEAttributeSet.h"
#include "GAS/DoEGameplayTags.h"

namespace DoE::Test
{
	/**
	 * A game world without networking, begun play, holding an ADoEGameMode (and so an ADoEGameState) with test content
	 * and one ADoEPlayerController per Player, each with the default ADoEPlayerState and its action Abilities. The world
	 * has no authority GameMode registered, so the engine's login path is not used: tests drive the GameMode directly.
	 */
	class FDoEGameTestWorld
	{
	public:
		/** Every Era brings this many copies of the Farm tile: enough to fill the Market for four Players. */
		static constexpr int32 TilesPerEra = 30;
		/** Every Era brings this many copies of the Shrine tile to its Black Market: one more than it deals. */
		static constexpr int32 BlackMarketTilesPerEra = 9;
		/** Copies of each of the twelve Ware kinds (Ware<Number>A and Ware<Number>B, two per number): 24, enough for every Round. */
		static constexpr int32 WareCopies = 2;

		/** The number of a test Ware kind, named Ware<Number>A or Ware<Number>B; 0 for any other name. */
		static int32 WareNumberOf(FName WareType)
		{
			const FString Name = WareType.ToString();
			return Name.Len() == 6 && Name.StartsWith(TEXT("Ware")) ? FCString::Atoi(*Name.Mid(4, 1)) : 0;
		}

		explicit FDoEGameTestWorld(int32 NumPlayers, int32 Seed = 7)
		{
			World = UWorld::CreateWorld(EWorldType::Game, false);
			FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
			WorldContext.SetCurrentWorld(World);

			const FURL URL;
			World->InitializeActorsForPlay(URL);
			World->BeginPlay();
			World->GetWorldSettings()->NotifyBeginPlay();

			GameMode = World->SpawnActorDeferred<ADoEGameMode>(ADoEGameMode::StaticClass(), FTransform::Identity);
			GameMode->Seed = Seed;
			AddContent();
			GameMode->FinishSpawning(FTransform::Identity);
			GameState = GameMode->GetGameState<ADoEGameState>();

			for (int32 Index = 0; Index < NumPlayers; ++Index)
			{
				AddController();
			}
		}

		~FDoEGameTestWorld()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}

		/** Spawns a PlayerController, which spawns its ADoEPlayerState and registers it with the GameState. */
		ADoEPlayerController* AddController()
		{
			ADoEPlayerController* Controller = World->SpawnActor<ADoEPlayerController>();
			Controllers.Add(Controller);
			return Controller;
		}

		static ADoEPlayerState* PlayerOf(const ADoEPlayerController* Controller) { return Controller->GetPlayerState<ADoEPlayerState>(); }

		ADoEPlayerState* Active() const { return GameState->GetProgress().ActivePlayer; }

		/** The Player who is not active, in a two-Player game. */
		ADoEPlayerState* Waiting() const
		{
			for (APlayerState* Player : GameState->PlayerArray)
			{
				if (Player != Active())
				{
					return Cast<ADoEPlayerState>(Player);
				}
			}
			return nullptr;
		}

		ADoEPlayerController* ControllerOf(const ADoEPlayerState* Player) const
		{
			for (ADoEPlayerController* Controller : Controllers)
			{
				if (PlayerOf(Controller) == Player)
				{
					return Controller;
				}
			}
			return nullptr;
		}

		/** Makes Controller the controller of a local player, as on the machine of the human it belongs to. */
		static void MakeLocal(ADoEPlayerController* Controller)
		{
			ULocalPlayer* LocalPlayer = NewObject<ULocalPlayer>(GEngine);
			Controller->Player = LocalPlayer;
			LocalPlayer->PlayerController = Controller;
		}

		/** Makes Controller the controller of a local player (MakeLocal) and returns its action composer. */
		static UDoEActionComposer* LocalComposerOf(ADoEPlayerController* Controller)
		{
			MakeLocal(Controller);
			return Controller->GetActionComposer();
		}

		static bool HasTag(const ADoEPlayerState* Player, const FGameplayTag& Tag)
		{
			return Player->GetAbilitySystemComponent()->HasMatchingGameplayTag(Tag);
		}

		static float Attribute(const ADoEPlayerState* Player, const FGameplayAttribute& InAttribute)
		{
			return Player->GetAbilitySystemComponent()->GetNumericAttribute(InAttribute);
		}

		static FDoEActionTargetData Die(int32 DieIndex)
		{
			FDoEActionTargetData Data;
			Data.ActionDie = DieIndex;
			return Data;
		}

		/** Lets Seconds pass on the world's timers. Each call counts as a new frame, since the timer manager ticks once per frame. */
		void AdvanceTimers(float Seconds) const
		{
			++GFrameCounter;
			World->GetTimerManager().Tick(Seconds);
		}

		/** Starts the game and lets its first Roll Gathering pass, so the first turn is running. Returns StartDynastyGame's result. */
		bool StartGame() const
		{
			const bool bStarted = GameMode->StartDynastyGame();
			FinishRollGathering();
			return bStarted;
		}

		/**
		 * If a Round was just rolled and its first turn has not started yet (a game in progress with nobody active), lets
		 * the GameMode's Roll Gathering delay pass on the timers, which starts that turn.
		 */
		void FinishRollGathering() const
		{
			const FDoEGameProgress& Progress = GameState->GetProgress();
			if (Progress.Phase == EDoEGamePhase::InProgress && Progress.ActivePlayer == nullptr)
			{
				// A timer set this frame starts counting on the timer manager's next tick, and fires only once its time
				// is passed, not when it is reached.
				AdvanceTimers(0.f);
				AdvanceTimers(GameMode->RollGatheringDelaySeconds + 0.1f);
			}
		}

		/**
		 * Takes the default action for the active Player, as their turn timer would, after any Roll Gathering in the way. A
		 * pending Golden Age choice times out first (taken as Gold), as its own shorter timer would.
		 */
		void TimeOutActive() const
		{
			FinishRollGathering();
			if (IsValid(Active()) && Active()->IsGoldenAgePending())
			{
				GameMode->HandleTurnTimeout();
			}
			GameMode->HandleTurnTimeout();
		}

		/**
		 * The active Player Grows with their lowest unused Action Die, after any Roll Gathering in the way. A pending Golden
		 * Age is taken as Gold first, since no action goes ahead before that choice.
		 */
		FDoEActionResult GrowActive() const
		{
			FinishRollGathering();
			ADoEPlayerState* Player = Active();
			ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
			const int32 DieIndex = HasTag(Player, DoE::Tags::State_ActionDie_1_Used) ? 2 : 1;
			return Player->HandleActionOnServer(DoE::Tags::Event_Action_Grow, Die(DieIndex).MakeHandle());
		}

		/** Takes the Player's pending Golden Age as Choice; does nothing without one. */
		static FDoEActionResult ClaimGoldenAge(ADoEPlayerState* Player, EDoEGoldenAgeChoice Choice)
		{
			if (!Player->IsGoldenAgePending())
			{
				return FDoEActionResult();
			}
			FDoEActionTargetData Claim;
			Claim.GoldenAgeChoice = Choice;
			return Player->HandleActionOnServer(DoE::Tags::Event_Action_ClaimGoldenAge, Claim.MakeHandle());
		}

		/** Gives the Player a Golden Age roll of two Value dice, as if the Round's roll had brought it. */
		static void RollGoldenAge(ADoEPlayerState* Player, int32 Value = 4)
		{
			DoE::Rules::FActionDiceRoll Doubles;
			Doubles[0] = Value;
			Doubles[1] = Value;
			Player->ApplyActionDiceRoll(Doubles);
		}

		/**
		 * Starts a two-Player game in which the first Player rolls a Golden Age and takes it as a Bonus Lap, then plays Lap
		 * 1 and Lap 2 of both Players with Grow. OnChoosersLap2Turn, if set, runs at the start of the first Player's Lap 2
		 * turn; returning false stops there. Returns the first Player, now on their Bonus Lap turn, or nullptr if the game
		 * did not get there.
		 */
		ADoEPlayerState* PlayToBonusLap(TFunction<bool(ADoEPlayerState*)> OnChoosersLap2Turn = nullptr) const
		{
			StartGame();
			ADoEPlayerState* Chooser = Active();
			RollGoldenAge(Chooser);
			ClaimGoldenAge(Chooser, EDoEGoldenAgeChoice::BonusLap);
			for (int32 Turn = 0; Turn < 4; ++Turn)
			{
				// Turn 2 is the first Player's Lap 2 turn.
				if (Turn == 2 && OnChoosersLap2Turn && !OnChoosersLap2Turn(Chooser))
				{
					return nullptr;
				}
				GrowActive();
			}
			return Active() == Chooser && Chooser->IsBonusLapTurn() ? Chooser : nullptr;
		}

		/** Gives the Player Gold more Gold (takes it, if negative). */
		static void GiveGold(ADoEPlayerState* Player, int32 Gold)
		{
			DoE::Rules::FPlayerStock Change;
			Change.Resources.Gold = Gold;
			DoE::GAS::ApplyStockChange(*Player->GetAbilitySystemComponent(), Change);
		}

		static float GoldOf(const ADoEPlayerState* Player)
		{
			return Attribute(Player, UDoEAttributeSet::GetGoldAttribute());
		}

		/** Fills every Holding Area slot of the Player with a Farm and publishes it. */
		static void FillHoldingArea(ADoEPlayerState* Player)
		{
			const int32 Slots = Player->GetRuleModifiers().HoldingAreaSlots;
			for (int32 Slot = 1; Slot <= Slots; ++Slot)
			{
				Player->GetMutableHoldingArea().Add(TEXT("Farm"), Slots);
			}
			Player->PublishPlayerMirrors();
		}

		/**
		 * Adds a tile type to the Ancient Era's Market, one copy, so the game knows its rules. Call before
		 * StartDynastyGame.
		 */
		UDoETileDefinition* AddTile(const TCHAR* Name, EDoETileCategory Category) const
		{
			UDoETileDefinition* Tile = NewObject<UDoETileDefinition>(GameMode, Name);
			Tile->Category = Category;
			Tile->AllowedTerrain = { EDoETerrain::Plains };
			GameMode->Eras[0]->MarketTiles.Add(FDoEEraMarketEntry{ Tile, 1 });
			return Tile;
		}

		/**
		 * Registers a Great Person type with the game, outside every Market, with a Passive of this kind (so it can be
		 * kept in a Pantheon) unless None. Call before StartDynastyGame.
		 */
		UDoETileDefinition* AddGreatPerson(const TCHAR* Name, EDoEGreatPersonPassiveKind Passive = EDoEGreatPersonPassiveKind::None) const
		{
			UDoETileDefinition* GreatPerson = NewObject<UDoETileDefinition>(GameMode, Name);
			GreatPerson->Category = EDoETileCategory::GreatPerson;
			GreatPerson->AllowedTerrain = { EDoETerrain::Plains };
			GreatPerson->GreatPersonPassive.Kind = Passive;
			GameMode->GreatPeople.Add(GreatPerson);
			return GreatPerson;
		}

		/** Registers a Great Person type with the game whose one-time effect advances and keeps on top. Call before StartDynastyGame. */
		UDoETileDefinition* AddOneShotGreatPerson(const TCHAR* Name) const
		{
			UDoETileDefinition* GreatPerson = AddGreatPerson(Name);
			GreatPerson->GreatPersonOneShot = EDoEGreatPersonOneShot::AdvanceAndKeepOnTop;
			return GreatPerson;
		}

		/**
		 * Registers a Technology with the game, of Era, after Prerequisite (if any), whose effect gives FoodEach more Food
		 * at the end of every Era for each placed Development. Call before StartDynastyGame.
		 */
		UDoETechnologyDefinition* AddTechnology(const TCHAR* Name, EDoEEra Era = EDoEEra::Ancient, UDoETechnologyDefinition* Prerequisite = nullptr,
			int32 FoodEach = 1) const
		{
			UDoETechnologyDefinition* Technology = NewObject<UDoETechnologyDefinition>(GameMode, Name);
			Technology->Era = Era;
			Technology->Prerequisite = Prerequisite;
			Technology->Effect.Condition = EDoETechnologyCondition::TileCategory;
			Technology->Effect.ConditionCategory = EDoETileCategory::Development;
			Technology->Effect.Production.Food = FoodEach;
			GameMode->GameRules->Technologies.Add(Technology);
			return Technology;
		}

		/**
		 * The active Player Builds a tile of this type from their Holding Area next to the Capital (at Hex, by default the
		 * hex east of it), with Action Die 1, or with a Free Action of value 1 when bFreeAction. Returns the Build's result.
		 */
		FDoEActionResult BuildNextToCapital(const UDoETileDefinition* Tile, bool bFreeAction = false,
			const DoE::Rules::FHex& Hex = DoE::Rules::FHex(1, 0)) const
		{
			ADoEPlayerState* Player = Active();
			ClaimGoldenAge(Player, EDoEGoldenAgeChoice::Gold);
			Player->GetMutableHoldingArea().Add(Tile->GetTileId(), Player->GetRuleModifiers().HoldingAreaSlots);
			Player->PublishPlayerMirrors();
			FDoEActionTargetData Build = Die(1);
			if (bFreeAction)
			{
				Build.bFreeAction = true;
				Build.FreeActionValue = 1;
			}
			Build.HoldingAreaSlot = 1;
			Build.SetTargetHex(Hex);
			return Player->HandleActionOnServer(DoE::Tags::Event_Action_Build, Build.MakeHandle());
		}

		/** Registers an Ancient Technology with the game, without prerequisite, that does Effect. Call before StartDynastyGame. */
		UDoETechnologyDefinition* AddTechnologyWith(const TCHAR* Name, const FDoETechnologyEffect& Effect) const
		{
			UDoETechnologyDefinition* Technology = AddTechnology(Name);
			Technology->Effect = Effect;
			return Technology;
		}

		/** The active Player learns TechnologyId, as if a Science threshold had left them the choice. Returns the choice's result. */
		static FDoEActionResult Learn(ADoEPlayerState* Player, FName TechnologyId)
		{
			Player->GetActionHost()->GrantTechnologyChoices(*Player, 1);
			return ChooseTechnology(Player, TechnologyId);
		}

		/** The Player chooses to learn TechnologyId. */
		static FDoEActionResult ChooseTechnology(ADoEPlayerState* Player, FName TechnologyId)
		{
			FDoEActionTargetData Choice;
			Choice.TechnologyId = TechnologyId;
			return Player->HandleActionOnServer(DoE::Tags::Event_Action_ChooseTechnology, Choice.MakeHandle());
		}

		/** Places a tile of this type on the Player's Territory at Hex, as if Built there with Tile Value 1. */
		static void Place(ADoEPlayerState* Player, const UDoETileDefinition* Tile, const DoE::Rules::FHex& Hex)
		{
			Player->GetMutableTerritory()->PlaceTile(Hex, DoE::Rules::FPlacedTile(Tile->GetTileId(), DoE::Data::ToRules(Tile->Category), 1));
		}

		/** Turns off every other source of Victory Points, so a game's points come only from Passives. Call before StartDynastyGame. */
		void ScoreOnlyPassives() const
		{
			UDoEScoringDefinition* Rules = GameMode->Scoring;
			Rules->CityCompletionVictoryPoints.Reset();
			Rules->EraPioneerVictoryPoints.Reset();
			Rules->CultureRankVictoryPoints.Reset();
			Rules->LeaderAdjacencyVictoryPoints = 0;
			Rules->GoldPerVictoryPoint = 0;
		}

		/** Times out every remaining turn until the game is over. */
		void PlayToGameEnd() const
		{
			for (int32 Turn = 0; Turn < 1000 && GameState->GetProgress().Phase != EDoEGamePhase::GameOver; ++Turn)
			{
				TimeOutActive();
			}
		}

		UWorld* World = nullptr;
		ADoEGameMode* GameMode = nullptr;
		ADoEGameState* GameState = nullptr;
		TArray<ADoEPlayerController*> Controllers;

	private:
		void AddContent()
		{
			UDoETileDefinition* Farm = NewObject<UDoETileDefinition>(GameMode, TEXT("Farm"));
			Farm->Category = EDoETileCategory::Development;
			Farm->AllowedTerrain = { EDoETerrain::Plains };
			UDoETileDefinition* Shrine = NewObject<UDoETileDefinition>(GameMode, TEXT("Shrine"));
			Shrine->Category = EDoETileCategory::Building;
			Shrine->AllowedTerrain = { EDoETerrain::Plains };

			const EDoEEra AllEras[] = { EDoEEra::Ancient, EDoEEra::Classical, EDoEEra::Medieval, EDoEEra::Renaissance, EDoEEra::Industrial };
			for (const EDoEEra Era : AllEras)
			{
				UDoEEraDefinition* Definition = NewObject<UDoEEraDefinition>(GameMode);
				Definition->Era = Era;
				Definition->MarketTiles.Add(FDoEEraMarketEntry{ Farm, TilesPerEra });
				Definition->BlackMarketTiles.Add(FDoEEraMarketEntry{ Shrine, BlackMarketTilesPerEra });
				GameMode->Eras.Add(Definition);
			}

			UDoETerritoryMapDefinition* Map = NewObject<UDoETerritoryMapDefinition>(GameMode);
			for (int32 Q = -3; Q <= 3; ++Q)
			{
				for (int32 R = -3; R <= 3; ++R)
				{
					if (FMath::Abs(Q + R) <= 3)
					{
						Map->Hexes.Add(FDoEMapHex{ Q, R, EDoETerrain::Plains });
					}
				}
			}
			GameMode->TerritoryMap = Map;
			GameMode->Scoring = NewObject<UDoEScoringDefinition>(GameMode);
			// No mesh, as in a clone without the third-party Leader assets.
			GameMode->LeaderDefinition = NewObject<UDoELeaderDefinition>(GameMode);
			GameMode->GameRules = NewObject<UDoEGameRulesDefinition>(GameMode);
			for (int32 Number = 1; Number <= 6; ++Number)
			{
				for (const TCHAR* Suffix : { TEXT("A"), TEXT("B") })
				{
					UDoEWareDefinition* Ware = NewObject<UDoEWareDefinition>(GameMode, *FString::Printf(TEXT("Ware%d%s"), Number, Suffix));
					Ware->Number = Number;
					Ware->Count = WareCopies;
					GameMode->GameRules->WareTypes.Add(Ware);
				}
			}
			GameMode->PlayerColors = NewObject<UDoEPlayerColorsDefinition>(GameMode);
			GameMode->PlayerColors->Colors = { FLinearColor::Red, FLinearColor::Green, FLinearColor::Blue, FLinearColor::Yellow };
		}
	};
}

#endif
