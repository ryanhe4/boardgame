#pragma once

#include "CoreMinimal.h"
#include "Data/DoETileDefinition.h"
#include "Algo/Count.h"
#include "GAS/DoEActionHost.h"
#include "DoETestActionHost.generated.h"

/** Test-only action host: a Market the test fills by hand, tile definitions it creates, and scoring numbers it sets. */
UCLASS(NotBlueprintable, HideDropdown)
class UDoETestActionHost : public UObject, public IDoEActionHost
{
	GENERATED_BODY()

public:
	virtual TConstArrayView<FName> GetMarketSector(int32 Sector) const override
	{
		return Sector >= 1 && Sector <= 6 ? TConstArrayView<FName>(Market[Sector - 1]) : TConstArrayView<FName>();
	}

	virtual bool TakeMarketTile(int32 Sector, FName TileId) override
	{
		return Sector >= 1 && Sector <= 6 && Market[Sector - 1].RemoveSingle(TileId) == 1;
	}

	virtual TConstArrayView<FName> GetBlackMarket() const override { return BlackMarket; }

	/** One flag for whoever acts: the action tests have a single Player. */
	virtual bool HasPurchasedThisRound(const ADoEPlayerState& Player) const override { return bPurchasedThisRound; }

	virtual bool TakeBlackMarketTile(const ADoEPlayerState& Player, FName TileId) override
	{
		if (bPurchasedThisRound || BlackMarket.RemoveSingle(TileId) != 1)
		{
			return false;
		}
		bPurchasedThisRound = true;
		return true;
	}

	virtual TConstArrayView<DoE::Rules::FWare> GetStorehouseSector(int32 Sector) const override
	{
		return Sector >= 1 && Sector <= 6 ? TConstArrayView<DoE::Rules::FWare>(Storehouse[Sector - 1]) : TConstArrayView<DoE::Rules::FWare>();
	}

	virtual TArray<DoE::Rules::FWare> TakeStorehouseSector(int32 Sector) override
	{
		return Sector >= 1 && Sector <= 6 ? MoveTemp(Storehouse[Sector - 1]) : TArray<DoE::Rules::FWare>();
	}

	virtual int32 GetSellVictoryPointsPerWare() const override { return SellVictoryPointsPerWare; }

	virtual const UDoETileDefinition* FindTileDefinition(FName TileId) const override
	{
		const TObjectPtr<UDoETileDefinition>* Found = Tiles.Find(TileId);
		return Found ? Found->Get() : nullptr;
	}

	virtual TArray<DoE::Rules::FTileSpec> GetTileSpecs() const override
	{
		TArray<DoE::Rules::FTileSpec> Specs;
		for (const TPair<FName, TObjectPtr<UDoETileDefinition>>& Tile : Tiles)
		{
			if (const TOptional<DoE::Rules::FTileSpec> Spec = Tile.Value->ToTileSpec())
			{
				Specs.Add(Spec.GetValue());
			}
		}
		return Specs;
	}

	virtual FRandomStream& GetGameRandom() override { return Random; }

	virtual DoE::Rules::EEra GetEra() const override { return Era; }

	virtual const DoE::Rules::FScoringRules& GetScoringRules() const override { return ScoringRules; }

	virtual int32 RecordCityCompletion(int32 PlayerId) override { return EraPioneers.RecordCityCompletion(Era, PlayerId, ScoringRules); }

	/** One count for whoever acts: the action tests have a single Player. */
	virtual int32 GetFreeActions(const ADoEPlayerState& Player) const override { return FreeActions; }
	virtual void GrantFreeActions(const ADoEPlayerState& Player, int32 Count) override { FreeActions += Count; }
	virtual bool SpendFreeAction(const ADoEPlayerState& Player) override
	{
		if (FreeActions <= 0)
		{
			return false;
		}
		--FreeActions;
		return true;
	}

	/** One list for whoever acts, apart from FreeActions: the action tests have a single Player. */
	virtual TArray<DoE::Rules::FPendingAction> GetPendingActions(const ADoEPlayerState& Player) const override { return PendingActions; }
	virtual void GrantPendingAction(const ADoEPlayerState& Player, const DoE::Rules::FPendingAction& Action) override { PendingActions.Add(Action); }
	virtual int32 CountPendingActions(const ADoEPlayerState& Player, DoE::Rules::EPendingActionKind Kind) const override
	{
		return Algo::CountIf(PendingActions, [Kind](const DoE::Rules::FPendingAction& Action) { return Action.Kind == Kind; });
	}
	virtual bool SpendPendingAction(const ADoEPlayerState& Player, DoE::Rules::EPendingActionKind Kind) override
	{
		const int32 Index = PendingActions.IndexOfByPredicate([Kind](const DoE::Rules::FPendingAction& Action) { return Action.Kind == Kind; });
		if (Index == INDEX_NONE)
		{
			return false;
		}
		PendingActions.RemoveAt(Index);
		return true;
	}

	/** The action tests have no Play Order Track. */
	virtual void AdvanceOnPlayOrderTrack(const ADoEPlayerState& Player, bool bKeepOnTop) override {}

	/** Earned Great People are named GreatPerson_1, GreatPerson_2, ... in order; one choice list for whoever acts. */
	virtual void EarnGreatPeople(const ADoEPlayerState& Player, int32 Count) override
	{
		for (int32 Index = 0; Index < Count; ++Index)
		{
			GreatPersonChoices.Add(FName(TEXT("GreatPerson"), ++GreatPeopleEarned));
		}
	}
	virtual FName GetGreatPersonToChoose(const ADoEPlayerState& Player) const override
	{
		return GreatPersonChoices.IsEmpty() ? NAME_None : GreatPersonChoices[0];
	}
	virtual bool ResolveGreatPersonChoice(const ADoEPlayerState& Player) override
	{
		if (GreatPersonChoices.IsEmpty())
		{
			return false;
		}
		GreatPersonChoices.RemoveAt(0);
		return true;
	}
	/** One count for whoever acts: the action tests have a single Player. */
	virtual int32 GetTechnologyChoicesLeft(const ADoEPlayerState& Player) const override { return TechnologyChoices; }
	virtual void GrantTechnologyChoices(const ADoEPlayerState& Player, int32 Count) override { TechnologyChoices += FMath::Max(Count, 0); }
	virtual bool ResolveTechnologyChoice(const ADoEPlayerState& Player) override
	{
		if (TechnologyChoices <= 0)
		{
			return false;
		}
		--TechnologyChoices;
		return true;
	}
	virtual void DropTechnologyChoices(const ADoEPlayerState& Player) override { TechnologyChoices = 0; }
	virtual const DoE::Rules::FGreatPersonRules& GetGreatPersonRules() const override { return GreatPersonRules; }
	virtual TConstArrayView<DoE::Rules::FTechnologySpec> GetTechnologySpecs() const override { return Technologies; }
	virtual const UDoETechnologyDefinition* FindTechnologyDefinition(FName TechnologyId) const override { return nullptr; }

	/** Creates a tile definition allowed on Plains, owned by this host. */
	UDoETileDefinition& AddTile(FName TileId, EDoETileCategory Category = EDoETileCategory::Development)
	{
		UDoETileDefinition* Tile = NewObject<UDoETileDefinition>(this, TileId);
		Tile->Category = Category;
		Tile->AllowedTerrain = { EDoETerrain::Plains };
		Tiles.Add(TileId, Tile);
		return *Tile;
	}

	TArray<FName> Market[6];
	TArray<FName> BlackMarket;
	TArray<DoE::Rules::FWare> Storehouse[6];
	int32 SellVictoryPointsPerWare = 0;
	bool bPurchasedThisRound = false;
	DoE::Rules::EEra Era = DoE::Rules::EEra::Ancient;
	/** No scoring numbers by default, so a Build scores only its tile's own Victory Points. */
	DoE::Rules::FScoringRules ScoringRules;
	DoE::Rules::FEraPioneers EraPioneers;
	int32 FreeActions = 0;
	/** Limited actions only; the Free Actions are counted in FreeActions. */
	TArray<DoE::Rules::FPendingAction> PendingActions;
	TArray<FName> GreatPersonChoices;
	int32 GreatPeopleEarned = 0;
	int32 TechnologyChoices = 0;
	DoE::Rules::FGreatPersonRules GreatPersonRules;
	TArray<DoE::Rules::FTechnologySpec> Technologies;
	FRandomStream Random{ 1 };

private:
	UPROPERTY()
	TMap<FName, TObjectPtr<UDoETileDefinition>> Tiles;
};
