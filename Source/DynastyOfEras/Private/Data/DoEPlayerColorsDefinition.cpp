#include "Data/DoEPlayerColorsDefinition.h"

UDoEPlayerColorsDefinition::UDoEPlayerColorsDefinition()
{
	DefinitionType = TEXT("PlayerColors");
}

FLinearColor UDoEPlayerColorsDefinition::GetColorForSeat(int32 Seat) const
{
	return Colors.IsValidIndex(Seat) ? Colors[Seat] : FLinearColor::White;
}
