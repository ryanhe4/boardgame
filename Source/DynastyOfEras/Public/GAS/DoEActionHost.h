#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "UObject/Interface.h"
#include "Rules/DoEGameFlow.h"
#include "Rules/DoEGreatPeople.h"
#include "Rules/DoEScoring.h"
#include "Rules/DoETechnologies.h"
#include "Rules/DoEWares.h"
#include "DoEActionHost.generated.h"

class ADoEPlayerState;
class UDoETechnologyDefinition;
class UDoETileDefinition;

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UDoEActionHost : public UInterface
{
	GENERATED_BODY()
};

/**
 * What the action Abilities need from the running game beyond the acting Player's own state: the Market, the
 * tile definitions, the current Era, the scoring numbers, the active Player's Free Actions and the Great People they earn. The GameMode implements it over FGameFlow (#9); tests use a stand-in. A Player's
 * PlayerState is given its host with ADoEPlayerState::SetActionHost.
 */
class DYNASTYOFERAS_API IDoEActionHost
{
	GENERATED_BODY()

public:
	/** The tile ids in Market Sector 1 to 6; empty for any other Sector. */
	virtual TConstArrayView<FName> GetMarketSector(int32 Sector) const = 0;

	/** Removes one copy of TileId from the Sector. Returns false, changing nothing, if the Sector does not hold it. */
	virtual bool TakeMarketTile(int32 Sector, FName TileId) = 0;

	/** The tile ids in the Black Market. */
	virtual TConstArrayView<FName> GetBlackMarket() const = 0;

	/** Whether Player has Purchased from the Black Market this Round. */
	virtual bool HasPurchasedThisRound(const ADoEPlayerState& Player) const = 0;

	/**
	 * Player, whose turn it is, Purchases TileId: one copy leaves the Black Market and they have Purchased this Round.
	 * Returns false, changing nothing, if they already Purchased this Round or the Black Market does not hold the tile.
	 */
	virtual bool TakeBlackMarketTile(const ADoEPlayerState& Player, FName TileId) = 0;

	/** The Wares in Storehouse Sector 1 to 6, oldest first; empty for any other Sector. */
	virtual TConstArrayView<DoE::Rules::FWare> GetStorehouseSector(int32 Sector) const = 0;

	/** Empties Storehouse Sector 1 to 6 and returns its Wares, for a Ship's Build Effect; empty for any other Sector. */
	virtual TArray<DoE::Rules::FWare> TakeStorehouseSector(int32 Sector) = 0;

	/** The Victory Points one Ware sold gives in this game, for its number of Players, from the game's rules data. */
	virtual int32 GetSellVictoryPointsPerWare() const = 0;

	/** The definition of the tile type with this id, or null if there is none. */
	virtual const UDoETileDefinition* FindTileDefinition(FName TileId) const = 0;

	/** The rules of the tile type with this id, from its definition; unset if there is none or it is invalid. */
	TOptional<DoE::Rules::FTileSpec> FindTileSpec(FName TileId) const;

	/** The rules of every tile type the game knows, whether or not the Market holds it now. Invalid definitions are left out. */
	virtual TArray<DoE::Rules::FTileSpec> GetTileSpecs() const = 0;

	/** The game's random stream, seeded from the game's seed, for draws such as a Wonder's Upgrade marks: the same seed draws the same. */
	virtual FRandomStream& GetGameRandom() = 0;

	/** The Era being played. */
	virtual DoE::Rules::EEra GetEra() const = 0;

	/** The game's scoring numbers, from its ScoringDefinition. */
	virtual const DoE::Rules::FScoringRules& GetScoringRules() const = 0;

	/**
	 * Records a City Completion by the Player with this PlayerId in the current Era and returns their Era Pioneer
	 * bonus (DoE::Rules::FEraPioneers): non-zero only for their first completion of the Era, among the first few Players.
	 */
	virtual int32 RecordCityCompletion(int32 PlayerId) = 0;

	/** The Free Actions Player has left this turn; 0 unless it is their turn. */
	virtual int32 GetFreeActions(const ADoEPlayerState& Player) const = 0;

	/** Gives Player, whose turn it is, Count more Free Actions (a Build Effect). */
	virtual void GrantFreeActions(const ADoEPlayerState& Player, int32 Count) = 0;

	/** Spends one of Player's Free Actions. Returns false, changing nothing, if they have none left. */
	virtual bool SpendFreeAction(const ADoEPlayerState& Player) = 0;

	/** The pending actions of kind Kind Player has left this turn (ADR-0010); 0 unless it is their turn. */
	virtual int32 CountPendingActions(const ADoEPlayerState& Player, DoE::Rules::EPendingActionKind Kind) const { return 0; }

	/** Leaves Action waiting in the turn of Player, whose turn it is (a Build Effect). */
	virtual void GrantPendingAction(const ADoEPlayerState& Player, const DoE::Rules::FPendingAction& Action) {}

	/** Spends one of Player's pending actions of kind Kind. Returns false, changing nothing, if they have none left. */
	virtual bool SpendPendingAction(const ADoEPlayerState& Player, DoE::Rules::EPendingActionKind Kind) { return false; }

	/**
	 * The actions Build Effects left waiting in Player's turn (DoE::Rules::FGameFlow::GetPendingActions), Free Actions and
	 * limited actions (ADR-0010), in the order granted; empty unless it is their turn.
	 */
	virtual TArray<DoE::Rules::FPendingAction> GetPendingActions(const ADoEPlayerState& Player) const { return {}; }

	/**
	 * Advances Player one place on the Play Order Track, onto the top of that place (a Build Effect, ADR-0007), and if
	 * bKeepOnTop keeps them on top of it until they leave it (a Great Person's one-time effect). The new place counts
	 * from the next Round's play order on.
	 */
	virtual void AdvanceOnPlayOrderTrack(const ADoEPlayerState& Player, bool bKeepOnTop) = 0;

	/** Player, whose turn it is, earns a Great Person for each of Count City Completions, while any is left to earn. */
	virtual void EarnGreatPeople(const ADoEPlayerState& Player, int32 Count) = 0;

	/** The Great Person Player has to choose for now; None unless it is their turn and a choice is left. */
	virtual FName GetGreatPersonToChoose(const ADoEPlayerState& Player) const = 0;

	/** Records Player's choice for GetGreatPersonToChoose. Returns false, changing nothing, if no choice is left. */
	virtual bool ResolveGreatPersonChoice(const ADoEPlayerState& Player) = 0;

	/** How many Technologies Player still has to choose this turn (DoE::Rules::FGameFlow::GetTechnologyChoices); 0 unless it is their turn. */
	virtual int32 GetTechnologyChoicesLeft(const ADoEPlayerState& Player) const = 0;

	/** Leaves Player, whose turn it is, Count more Technologies to choose. */
	virtual void GrantTechnologyChoices(const ADoEPlayerState& Player, int32 Count) = 0;

	/** Records one of Player's Technology choices as made. Returns false, changing nothing, if none is left. */
	virtual bool ResolveTechnologyChoice(const ADoEPlayerState& Player) = 0;

	/** Drops every Technology choice Player has left, for when nothing is left to learn. */
	virtual void DropTechnologyChoices(const ADoEPlayerState& Player) = 0;

	/** The fixed amounts a spent Great Person gives, from the game's rules data. */
	virtual const DoE::Rules::FGreatPersonRules& GetGreatPersonRules() const = 0;

	/** The game's Technologies (ADR-0009), in the game rules' order; empty for a game without any. */
	virtual TConstArrayView<DoE::Rules::FTechnologySpec> GetTechnologySpecs() const = 0;

	/** The definition of the game's Technology with this id, or null if there is none. */
	virtual const UDoETechnologyDefinition* FindTechnologyDefinition(FName TechnologyId) const = 0;
};
