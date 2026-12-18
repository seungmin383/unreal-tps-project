#include "ArmoryCatalog.h"

static TArray<FArmoryCatalogItem> BuildArmoryCatalog()
{
	TArray<FArmoryCatalogItem> Items;

	auto AddWeapon = [&](FName Id, const TCHAR* Name, const TCHAR* Desc, EArmoryCategory Cat,
	                     int32 Price, int32 SlotIdx, const FWeaponData& Stats, const TCHAR* Icon, const TCHAR* Mesh = TEXT(""))
	{
		FArmoryCatalogItem It;
		It.ItemId = Id;
		It.DisplayName = Name;
		It.Description = Desc;
		It.Category = Cat;
		It.Price = Price;
		It.SellRatio = 0.70f;
		It.MaxStack = 1;
		It.CompatibleSlot = SlotIdx;
		It.WeaponStats = Stats;
		It.WeaponStats.WeaponName = FText::FromString(Name);
		It.IconPath = Icon;
		It.MeshPath = Mesh;
		Items.Add(It);
	};

	// =========================================================================
	// PRIMARY WEAPONS (Slot 0 / Key [1])
	// =========================================================================
	{
		FWeaponData W = FWeaponData::MakeDefault(EWeaponType::AssaultRifle);
		W.FeelProfile = EWeaponFeelProfile::AssaultRifle;
		AddWeapon(TEXT("W_AR_STD"), TEXT("M4 기본 돌격소총"),
			TEXT("균형 잡힌 성능의 범용 돌격소총입니다. 중거리 교전에 안정적입니다."),
			EArmoryCategory::PrimaryWeapon, 800, 0, W,
			TEXT("/Game/UI/Graphics/T_UI_Weapon_AR.T_UI_Weapon_AR"));
	}
	{
		FWeaponData W = FWeaponData::MakeDefault(EWeaponType::AssaultRifle);
		W.FeelProfile = EWeaponFeelProfile::SMG;
		W.BaseDamage = 14.f; W.RPM = 920.f; W.MaxAmmo = 36; W.ReloadTime = 1.4f;
		W.EffectiveRange = 2200.f; W.MaxRange = 6500.f; W.SpreadHalfAngleDeg = 1.45f; W.AimFOV = 76.f;
		AddWeapon(TEXT("W_SMG_TAC"), TEXT("K-9 전술 기관단총"),
			TEXT("높은 연사력과 빠른 재장전을 갖춘 근거리 특화 기관단총입니다."),
			EArmoryCategory::PrimaryWeapon, 900, 0, W,
			TEXT("/Game/UI/Armory/T_Armory_Wep_SMG.T_Armory_Wep_SMG"),
			TEXT("/Game/Meshes/Weapons/SM_Weapon_SMG_K9.SM_Weapon_SMG_K9"));
	}
	{
		FWeaponData W = FWeaponData::MakeDefault(EWeaponType::Shotgun);
		W.FeelProfile = EWeaponFeelProfile::Shotgun;
		W.BaseDamage = 13.f; W.PelletCount = 8; W.RPM = 82.f; W.MaxAmmo = 6; W.ReloadTime = 2.4f;
		W.EffectiveRange = 1250.f; W.MaxRange = 3600.f; W.SpreadHalfAngleDeg = 5.2f;
		AddWeapon(TEXT("W_SHOTGUN"), TEXT("M88 브리처 산탄총"),
			TEXT("근거리에서 8발의 산탄을 동시에 발사해 폭발적인 순간 피해를 입힙니다."),
			EArmoryCategory::PrimaryWeapon, 1100, 0, W,
			TEXT("/Game/UI/Armory/T_Armory_Wep_Shotgun.T_Armory_Wep_Shotgun"),
			TEXT("/Game/Meshes/Weapons/SM_Weapon_Shotgun_M88.SM_Weapon_Shotgun_M88"));
	}
	{
		FWeaponData W = FWeaponData::MakeDefault(EWeaponType::AssaultRifle);
		W.FeelProfile = EWeaponFeelProfile::HeavyRifle;
		W.BaseDamage = 24.f; W.RPM = 520.f; W.MaxAmmo = 28; W.ReloadTime = 1.9f;
		W.EffectiveRange = 5200.f; W.MaxRange = 14000.f; W.SpreadHalfAngleDeg = 0.55f; W.AimFOV = 66.f;
		AddWeapon(TEXT("W_AR_HVY"), TEXT("MK-17 강화 돌격소총"),
			TEXT("높은 단발 피해량과 정밀한 중거리 탄착군을 지닌 강화 전투소총입니다."),
			EArmoryCategory::PrimaryWeapon, 1200, 0, W,
			TEXT("/Game/UI/Graphics/T_UI_Weapon_AR.T_UI_Weapon_AR"),
			TEXT("/Game/Meshes/Weapons/SM_Weapon_Rifle_MK17.SM_Weapon_Rifle_MK17"));
	}
	{
		FWeaponData W = FWeaponData::MakeDefault(EWeaponType::AssaultRifle);
		W.FeelProfile = EWeaponFeelProfile::DMR;
		W.BaseDamage = 46.f; W.RPM = 210.f; W.MaxAmmo = 14; W.ReloadTime = 2.1f; W.bIsAutomatic = false;
		W.EffectiveRange = 7500.f; W.MaxRange = 24000.f; W.SpreadHalfAngleDeg = 0.2f; W.AimFOV = 56.f;
		AddWeapon(TEXT("W_DMR_MARK"), TEXT("VX-7 지정사수소총"),
			TEXT("중장거리 정밀 사격에 특화된 반자동 지정사수소총(DMR)입니다."),
			EArmoryCategory::PrimaryWeapon, 1600, 0, W,
			TEXT("/Game/UI/Armory/T_Armory_Wep_DMR.T_Armory_Wep_DMR"),
			TEXT("/Game/Meshes/Weapons/SM_Weapon_DMR_VX7.SM_Weapon_DMR_VX7"));
	}
	{
		FWeaponData W = FWeaponData::MakeDefault(EWeaponType::SniperRifle);
		W.FeelProfile = EWeaponFeelProfile::SniperRifle;
		W.BaseDamage = 110.f; W.RPM = 42.f; W.MaxAmmo = 5; W.ReloadTime = 2.6f;
		W.EffectiveRange = 12000.f; W.MaxRange = 40000.f; W.AimFOV = 38.f; W.bUsesSniperScope = true;
		AddWeapon(TEXT("W_SNP_STD"), TEXT("M24 정밀 저격소총"),
			TEXT("전술 스코프를 장착한 고위력 볼트액션 저격소총입니다."),
			EArmoryCategory::PrimaryWeapon, 2000, 0, W,
			TEXT("/Game/UI/Graphics/T_UI_Weapon_Sniper.T_UI_Weapon_Sniper"));
	}
	{
		FWeaponData W = FWeaponData::MakeDefault(EWeaponType::AssaultRifle);
		W.FeelProfile = EWeaponFeelProfile::LMG;
		W.BaseDamage = 20.f; W.RPM = 680.f; W.MaxAmmo = 75; W.ReloadTime = 3.2f;
		W.EffectiveRange = 4500.f; W.MaxRange = 12500.f; W.SpreadHalfAngleDeg = 1.35f; W.AimFOV = 72.f;
		AddWeapon(TEXT("W_LMG_SUPP"), TEXT("M249 SAW 경기관총"),
			TEXT("75발 대용량 탄창으로 지속적인 라인 제압 화력을 발휘하는 경기관총입니다."),
			EArmoryCategory::PrimaryWeapon, 2200, 0, W,
			TEXT("/Game/UI/Armory/T_Armory_Wep_LMG.T_Armory_Wep_LMG"),
			TEXT("/Game/Meshes/Weapons/SM_Weapon_LMG_M249.SM_Weapon_LMG_M249"));
	}

	// =========================================================================
	// SECONDARY SIDEARMS (Slot 1 / Key [2] — Pistols & Compact Machine Pistols)
	// =========================================================================
	{
		FWeaponData W = FWeaponData::MakeDefault(EWeaponType::AssaultRifle);
		W.FeelProfile = EWeaponFeelProfile::LightPistol;
		W.BaseDamage = 22.f; W.RPM = 340.f; W.MaxAmmo = 15; W.ReloadTime = 1.25f; W.bIsAutomatic = false;
		W.EffectiveRange = 2200.f; W.MaxRange = 6500.f; W.SpreadHalfAngleDeg = 0.65f; W.AimFOV = 78.f;
		AddWeapon(TEXT("W_PST_STD"), TEXT("M9 전술 권총"),
			TEXT("빠른 전환과 깔끔한 근거리 제어력을 갖춘 기본 지급 반자동 권총입니다."),
			EArmoryCategory::SecondaryWeapon, 0, 1, W,
			TEXT("/Game/UI/Armory/T_Armory_Wep_Pistol.T_Armory_Wep_Pistol"),
			TEXT("/Game/Meshes/Weapons/SM_Weapon_Pistol_M9.SM_Weapon_Pistol_M9"));
	}
	{
		FWeaponData W = FWeaponData::MakeDefault(EWeaponType::AssaultRifle);
		W.FeelProfile = EWeaponFeelProfile::HeavyHandgun;
		W.BaseDamage = 48.f; W.RPM = 135.f; W.MaxAmmo = 6; W.ReloadTime = 1.6f; W.bIsAutomatic = false;
		W.EffectiveRange = 3200.f; W.MaxRange = 9000.f; W.SpreadHalfAngleDeg = 0.35f; W.AimFOV = 72.f;
		AddWeapon(TEXT("W_REV_HVY"), TEXT("매그넘 .50 리볼버"),
			TEXT("강력한 단발 저지력을 자랑하는 대구경 6연발 리볼버입니다."),
			EArmoryCategory::SecondaryWeapon, 500, 1, W,
			TEXT("/Game/UI/Armory/T_Armory_Wep_Revolver.T_Armory_Wep_Revolver"),
			TEXT("/Game/Meshes/Weapons/SM_Weapon_Revolver_Mag50.SM_Weapon_Revolver_Mag50"));
	}
	{
		FWeaponData W = FWeaponData::MakeDefault(EWeaponType::AssaultRifle);
		W.FeelProfile = EWeaponFeelProfile::MachinePistol;
		W.BaseDamage = 13.f; W.RPM = 950.f; W.MaxAmmo = 28; W.ReloadTime = 1.3f; W.bIsAutomatic = true;
		W.EffectiveRange = 1700.f; W.MaxRange = 5200.f; W.SpreadHalfAngleDeg = 1.75f; W.AimFOV = 78.f;
		AddWeapon(TEXT("W_UZI_MICRO"), TEXT("마이크로 우지"),
			TEXT("분당 950발의 초고속 연사로 근접전을 제압하는 소형 자동권총입니다."),
			EArmoryCategory::SecondaryWeapon, 700, 1, W,
			TEXT("/Game/UI/Armory/T_Armory_Wep_SMG.T_Armory_Wep_SMG"),
			TEXT("/Game/Meshes/Weapons/SM_Weapon_Uzi_Micro.SM_Weapon_Uzi_Micro"));
	}
	{
		FWeaponData W = FWeaponData::MakeDefault(EWeaponType::AssaultRifle);
		W.FeelProfile = EWeaponFeelProfile::HeavyHandgun;
		W.BaseDamage = 58.f; W.RPM = 165.f; W.MaxAmmo = 7; W.ReloadTime = 1.65f; W.bIsAutomatic = false;
		W.EffectiveRange = 3600.f; W.MaxRange = 10000.f; W.SpreadHalfAngleDeg = 0.28f; W.AimFOV = 70.f;
		AddWeapon(TEXT("W_PST_HVY"), TEXT("DE-50 대구경 권총"),
			TEXT("중거리에서도 치명적인 단발 피해를 입히는 고위력 대구경 권총입니다."),
			EArmoryCategory::SecondaryWeapon, 900, 1, W,
			TEXT("/Game/UI/Armory/T_Armory_Wep_Pistol.T_Armory_Wep_Pistol"),
			TEXT("/Game/Meshes/Weapons/SM_Weapon_Pistol_DE50.SM_Weapon_Pistol_DE50"));
	}

	// =========================================================================
	// TACTICAL CONSUMABLES (4 Inventory Slots / Keys [4], [5], [6], [7])
	// =========================================================================
	auto AddConsumable = [&](FName Id, const TCHAR* Name, const TCHAR* Desc, EConsumableType Type,
	                         int32 Price, int32 MaxStack, float Val, float Dur, float UseT, float CD,
	                         const TCHAR* Icon, const TCHAR* Mesh)
	{
		FArmoryCatalogItem It;
		It.ItemId = Id;
		It.DisplayName = Name;
		It.Description = Desc;
		It.Category = EArmoryCategory::Consumable;
		It.Price = Price;
		It.SellRatio = 0.70f;
		It.MaxStack = MaxStack;
		It.CompatibleSlot = -1;
		It.ConsumableType = Type;
		It.EffectValue = Val;
		It.Duration = Dur;
		It.UseTime = UseT;
		It.Cooldown = CD;
		It.IconPath = Icon;
		It.MeshPath = Mesh;
		Items.Add(It);
	};

	AddConsumable(TEXT("C_MEDKIT"), TEXT("응급 치료 키트"),
		TEXT("2초간 사용하여 최대 체력의 30%를 회복합니다. 피격 시 취소됩니다."),
		EConsumableType::Medkit, 100, 3, 0.30f, 0.f, 2.0f, 1.5f,
		TEXT("/Game/UI/Armory/T_Armory_Icon_Medkit.T_Armory_Icon_Medkit"),
		TEXT("/Game/Meshes/Consumables/SM_Consumable_Medkit.SM_Consumable_Medkit"));

	AddConsumable(TEXT("C_SHIELD"), TEXT("보호막 배터리"),
		TEXT("15초간 유지되는 임시 보호막 40을 생성해 체력보다 먼저 피해를 흡수합니다."),
		EConsumableType::ShieldBattery, 150, 2, 40.f, 15.f, 0.f, 2.0f,
		TEXT("/Game/UI/Armory/T_Armory_Icon_Shield.T_Armory_Icon_Shield"),
		TEXT("/Game/Meshes/Consumables/SM_Consumable_ShieldBattery.SM_Consumable_ShieldBattery"));

	AddConsumable(TEXT("C_FRAG"), TEXT("세열 수류탄"),
		TEXT("투척 3초 후 폭발하여 반경 내 적에게 최대 80의 범위 피해를 입힙니다."),
		EConsumableType::FragGrenade, 200, 2, 80.f, 3.0f, 0.f, 1.5f,
		TEXT("/Game/UI/Armory/T_Armory_Icon_Frag.T_Armory_Icon_Frag"),
		TEXT("/Game/Meshes/Consumables/SM_Consumable_FragGrenade.SM_Consumable_FragGrenade"));

	AddConsumable(TEXT("C_SMOKE"), TEXT("연막탄"),
		TEXT("10초간 짙은 연막을 전개하여 일반 시야와 AI 시야를 차단합니다. (열화상 투시경 [N]으로 캐릭터 열원 탐지 가능)"),
		EConsumableType::SmokeGrenade, 150, 2, 460.f, 10.f, 0.f, 1.5f,
		TEXT("/Game/UI/Armory/T_Armory_Icon_Smoke.T_Armory_Icon_Smoke"),
		TEXT("/Game/Meshes/Consumables/SM_Consumable_SmokeGrenade.SM_Consumable_SmokeGrenade"));

	AddConsumable(TEXT("C_EMP"), TEXT("EMP 수류탄"),
		TEXT("전자기 펄스로 범위 내 적 일반 미니언을 3초간 무력화합니다(보스·포탑 제외)."),
		EConsumableType::EMPGrenade, 250, 2, 540.f, 3.0f, 0.f, 1.5f,
		TEXT("/Game/UI/Armory/T_Armory_Icon_EMP.T_Armory_Icon_EMP"),
		TEXT("/Game/Meshes/Consumables/SM_Consumable_EMPGrenade.SM_Consumable_EMPGrenade"));

	AddConsumable(TEXT("C_RECON"), TEXT("정찰 센서"),
		TEXT("설치 후 30초간 주변 적 플레이어를 아군 미니맵에 탐지합니다(최대 2개 설치)."),
		EConsumableType::ReconSensor, 150, 2, 1600.f, 30.f, 0.f, 1.5f,
		TEXT("/Game/UI/Armory/T_Armory_Icon_Recon.T_Armory_Icon_Recon"),
		TEXT("/Game/Meshes/Consumables/SM_Consumable_ReconSensor.SM_Consumable_ReconSensor"));

	return Items;
}

const TArray<FArmoryCatalogItem>& FArmoryCatalog::GetAllItems()
{
	static const TArray<FArmoryCatalogItem> Catalog = BuildArmoryCatalog();
	return Catalog;
}

const FArmoryCatalogItem* FArmoryCatalog::FindItemById(FName ItemId)
{
	for (const FArmoryCatalogItem& It : GetAllItems())
	{
		if (It.ItemId == ItemId)
		{
			return &It;
		}
	}
	return nullptr;
}

const FArmoryCatalogItem* FArmoryCatalog::FindConsumableItem(EConsumableType Type)
{
	for (const FArmoryCatalogItem& It : GetAllItems())
	{
		if (It.Category == EArmoryCategory::Consumable && It.ConsumableType == Type)
		{
			return &It;
		}
	}
	return nullptr;
}

FName FArmoryCatalog::GetDefaultWeaponIdForSlot(int32 SlotIndex)
{
	return (SlotIndex == 1) ? FName(TEXT("W_PST_STD")) : NAME_None;
}
