#include "Data/DoELeaderDefinition.h"

#include "Engine/StaticMesh.h"

UDoELeaderDefinition::UDoELeaderDefinition()
{
	DefinitionType = TEXT("LeaderDefinition");
}

TSoftObjectPtr<UStaticMesh> UDoELeaderDefinition::GetWeaponMeshFor(EDoEEra Era) const
{
	for (int32 Index = static_cast<int32>(Era); Index >= 0; --Index)
	{
		const TSoftObjectPtr<UStaticMesh>* Weapon = WeaponMeshByEra.Find(static_cast<EDoEEra>(Index));
		if (Weapon && !Weapon->IsNull())
		{
			return *Weapon;
		}
	}
	return nullptr;
}
