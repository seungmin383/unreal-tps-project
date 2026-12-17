#pragma once

#include "CoreMinimal.h"
#include "TPSAOSTypes.h"
#include "ArmoryTypes.generated.h"

UENUM(BlueprintType)
enum class EArmoryCategory : uint8
{
	PrimaryWeapon   UMETA(DisplayName = "Primary Weapons"),
	SecondaryWeapon UMETA(DisplayName = "Secondary Weapons"),
	Consumable      UMETA(DisplayName = "Consumables")
};

UENUM(BlueprintType)
enum class EConsumableType : uint8
{
	None          UMETA(DisplayName = "None"),
	Medkit        UMETA(DisplayName = "Medkit"),
	ShieldBattery UMETA(DisplayName = "Shield Battery"),
	FragGrenade   UMETA(DisplayName = "Frag Grenade"),
	SmokeGrenade  UMETA(DisplayName = "Smoke Grenade"),
	EMPGrenade    UMETA(DisplayName = "EMP Grenade"),
	ReconSensor   UMETA(DisplayName = "Recon Sensor")
};

USTRUCT(BlueprintType)
struct FConsumableSlotData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Armory")
	EConsumableType Type = EConsumableType::None;

	UPROPERTY(BlueprintReadOnly, Category = "Armory")
	int32 Count = 0;

	bool IsEmpty() const { return Type == EConsumableType::None || Count <= 0; }
};

USTRUCT(BlueprintType)
struct FCreditRewardConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy") int32 StartingCredits = 500;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy") int32 MeleeMinionKill = 20;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy") int32 RangedMinionKill = 15;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy") int32 SiegeMinionKill = 35;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy") int32 PlayerKill = 300;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy") int32 PlayerAssist = 150;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy") int32 OverloadRobotKill = 120;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy") int32 BarrierRobotKill = 120;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy") int32 TurretDestroyTeam = 200;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy") int32 BossKillTeam = 300;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy") float PassiveCreditsPerSecond = 2.0f;
};

USTRUCT(BlueprintType)
struct FArmoryCatalogItem
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Armory") FName ItemId = NAME_None;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Armory") FString DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Armory") FString Description;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Armory") EArmoryCategory Category = EArmoryCategory::PrimaryWeapon;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Armory") int32 Price = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Armory") float SellRatio = 0.70f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Armory") int32 MaxStack = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Armory") bool bPurchasable = true;

	/** Compatible weapon slot (0 = Primary [1], 1 = Secondary [2], -1 = Consumable) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Armory|Weapon") int32 CompatibleSlot = -1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Armory|Weapon") FWeaponData WeaponStats;

	/** Consumable config */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Armory|Consumable") EConsumableType ConsumableType = EConsumableType::None;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Armory|Consumable") float EffectValue = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Armory|Consumable") float Duration = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Armory|Consumable") float UseTime = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Armory|Consumable") float Cooldown = 1.0f;

	/** Visual & mesh asset paths */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Armory|Assets") FString IconPath;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Armory|Assets") FString MeshPath;

	int32 GetSellValue() const
	{
		return (Price > 0) ? FMath::RoundToInt(static_cast<float>(Price) * SellRatio) : 0;
	}
};
