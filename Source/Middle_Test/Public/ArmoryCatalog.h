#pragma once

#include "CoreMinimal.h"
#include "ArmoryTypes.h"

/**
 * Central data-driven Tactical Armory catalog (weapons + 6 tactical consumables).
 * Single source of truth shared by server validation, UPlayerCombatComp, and UTacticalArmoryWidget.
 */
class MIDDLE_TEST_API FArmoryCatalog
{
public:
	static const TArray<FArmoryCatalogItem>& GetAllItems();
	static const FArmoryCatalogItem* FindItemById(FName ItemId);
	static const FArmoryCatalogItem* FindConsumableItem(EConsumableType Type);
	static FName GetDefaultWeaponIdForSlot(int32 SlotIndex);
};
