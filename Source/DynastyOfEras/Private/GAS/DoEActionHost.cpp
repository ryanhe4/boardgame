#include "GAS/DoEActionHost.h"

#include "Data/DoETileDefinition.h"

TOptional<DoE::Rules::FTileSpec> IDoEActionHost::FindTileSpec(FName TileId) const
{
	const UDoETileDefinition* Definition = FindTileDefinition(TileId);
	return Definition ? Definition->ToTileSpec() : TOptional<DoE::Rules::FTileSpec>();
}

TOptional<DoE::Rules::FPendingAction> IDoEActionHost::FindFirstPendingAction(const ADoEPlayerState& Player, DoE::Rules::EPendingActionKind Kind) const
{
	const TArray<DoE::Rules::FPendingAction> Pending = GetPendingActions(Player);
	const DoE::Rules::FPendingAction* First = Pending.FindByPredicate([Kind](const DoE::Rules::FPendingAction& Action) { return Action.Kind == Kind; });
	return First ? *First : TOptional<DoE::Rules::FPendingAction>();
}
