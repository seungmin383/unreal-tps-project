#pragma once

#include "CoreMinimal.h"
#include "TPSAOSTypes.generated.h"

class UStaticMesh;

UENUM(BlueprintType)
enum class ETeamType : uint8
{
	None    UMETA(DisplayName = "None"),
	Blue    UMETA(DisplayName = "Blue Team"),
	Red     UMETA(DisplayName = "Red Team"),
	Neutral UMETA(DisplayName = "Neutral")
};

UENUM(BlueprintType)
enum class ELaneType : uint8
{
	Top    UMETA(DisplayName = "Top Lane"),
	Bottom UMETA(DisplayName = "Bottom Lane"),
	Center UMETA(DisplayName = "Center")
};

UENUM(BlueprintType)
enum class EWeaponType : uint8
{
	AssaultRifle UMETA(DisplayName = "Assault Rifle"),
	Shotgun      UMETA(DisplayName = "Shotgun"),
	SniperRifle  UMETA(DisplayName = "Sniper Rifle"),
	Melee        UMETA(DisplayName = "Melee Weapon")
};

UENUM(BlueprintType)
enum class EWeaponFeelProfile : uint8
{
	AssaultRifle  UMETA(DisplayName = "Assault Rifle (M4)"),
	HeavyRifle    UMETA(DisplayName = "Heavy Rifle (MK-17)"),
	SMG           UMETA(DisplayName = "Tactical SMG (K-9)"),
	DMR           UMETA(DisplayName = "Marksman DMR (VX-7)"),
	LMG           UMETA(DisplayName = "Suppression LMG (M249)"),
	Shotgun       UMETA(DisplayName = "Breacher Shotgun (M88)"),
	SniperRifle   UMETA(DisplayName = "Precision Sniper (M24)"),
	LightPistol   UMETA(DisplayName = "Tactical Pistol (M9)"),
	HeavyHandgun  UMETA(DisplayName = "Heavy Handgun (.50 / DE-50)"),
	MachinePistol UMETA(DisplayName = "Machine Pistol (Micro Uzi)"),
	Melee         UMETA(DisplayName = "Combat Knife")
};

UENUM(BlueprintType)
enum class EPlayerMoveState : uint8
{
	Normal    UMETA(DisplayName = "Normal"),
	Sprinting UMETA(DisplayName = "Sprinting"),
	Crouching UMETA(DisplayName = "Crouching"),
	Firing    UMETA(DisplayName = "Firing"),
	Aiming    UMETA(DisplayName = "Aiming"),
	Sliding   UMETA(DisplayName = "Sliding"),
	Dashing   UMETA(DisplayName = "Dashing")
};

UENUM(BlueprintType)
enum class ETraitType : uint8
{
	Firepower UMETA(DisplayName = "Firepower (+10%p Damage)"),
	Mobility  UMETA(DisplayName = "Mobility (-20% Dash Cooldown)"),
	Survival  UMETA(DisplayName = "Survival (+15% Base Max HP)")
};

UENUM(BlueprintType)
enum class EMinionType : uint8
{
	MeleeInfantry UMETA(DisplayName = "Melee Infantry"),
	RangedSupport UMETA(DisplayName = "Ranged Support"),
	Siege         UMETA(DisplayName = "Siege Robot")
};

UENUM(BlueprintType)
enum class ENeutralRobotType : uint8
{
	Overload UMETA(DisplayName = "Overload Robot (+30% Attack Speed)"),
	Barrier  UMETA(DisplayName = "Barrier Robot (+30% MaxHP Shield)")
};

UENUM(BlueprintType)
enum class EMatchPhase : uint8
{
	Waiting      UMETA(DisplayName = "Waiting"),
	Preparing    UMETA(DisplayName = "Preparing"),
	InProgress   UMETA(DisplayName = "In Progress"),
	Ended        UMETA(DisplayName = "Ended"),
	Loading      UMETA(DisplayName = "Loading"),
	Introduction UMETA(DisplayName = "Introduction"),
	Countdown    UMETA(DisplayName = "Countdown")
};

USTRUCT(BlueprintType)
struct FWeaponData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	EWeaponType WeaponType = EWeaponType::AssaultRifle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	EWeaponFeelProfile FeelProfile = EWeaponFeelProfile::AssaultRifle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	FText WeaponName = FText::FromString(TEXT("Assault Rifle"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	float BaseDamage = 18.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	int32 PelletCount = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	float SpreadHalfAngleDeg = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	float RPM = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	int32 MaxAmmo = 30;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	float ReloadTime = 1.8f;

	/** Effective range in cm (1m = 100cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	float EffectiveRange = 4000.f;

	/** Maximum trace range in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	float MaxRange = 12000.f;

	/** Minimum damage ratio at MaxRange (e.g. 0.5 = 50% damage). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	float MinDamageFalloffRatio = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	bool bIsAutomatic = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	bool bIsMelee = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	float MeleeSweepRadius = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	bool bUsesSniperScope = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	float AimFOV = 70.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	UStaticMesh* WeaponMesh = nullptr;

	float GetFireInterval() const
	{
		return (RPM > 0.f) ? (60.f / RPM) : 0.5f;
	}

	static FWeaponData MakeDefault(EWeaponType Type)
	{
		FWeaponData Data;
		Data.WeaponType = Type;
		switch (Type)
		{
		case EWeaponType::AssaultRifle:
			Data.FeelProfile = EWeaponFeelProfile::AssaultRifle;
			Data.WeaponName = FText::FromString(TEXT("Assault Rifle"));
			Data.BaseDamage = 18.f;
			Data.PelletCount = 1;
			Data.SpreadHalfAngleDeg = 0.8f;
			Data.RPM = 600.f;
			Data.MaxAmmo = 30;
			Data.ReloadTime = 1.8f;
			Data.EffectiveRange = 4000.f;
			Data.MaxRange = 12000.f;
			Data.bIsAutomatic = true;
			Data.bIsMelee = false;
			Data.bUsesSniperScope = false;
			Data.AimFOV = 70.f;
			break;

		case EWeaponType::Shotgun:
			Data.FeelProfile = EWeaponFeelProfile::Shotgun;
			Data.WeaponName = FText::FromString(TEXT("Shotgun"));
			Data.BaseDamage = 12.f;
			Data.PelletCount = 8;
			Data.SpreadHalfAngleDeg = 5.5f;
			Data.RPM = 80.f;
			Data.MaxAmmo = 6;
			Data.ReloadTime = 2.5f;
			Data.EffectiveRange = 1200.f;
			Data.MaxRange = 3500.f;
			Data.MinDamageFalloffRatio = 0.35f;
			Data.bIsAutomatic = false;
			Data.bIsMelee = false;
			Data.bUsesSniperScope = false;
			Data.AimFOV = 75.f;
			break;

		case EWeaponType::SniperRifle:
			Data.FeelProfile = EWeaponFeelProfile::SniperRifle;
			Data.WeaponName = FText::FromString(TEXT("Sniper Rifle"));
			Data.BaseDamage = 85.f;
			Data.PelletCount = 1;
			Data.SpreadHalfAngleDeg = 0.0f;
			Data.RPM = 50.f;
			Data.MaxAmmo = 5;
			Data.ReloadTime = 2.8f;
			Data.EffectiveRange = 10000.f;
			Data.MaxRange = 50000.f;
			Data.MinDamageFalloffRatio = 0.8f;
			Data.bIsAutomatic = false;
			Data.bIsMelee = false;
			Data.bUsesSniperScope = true;
			Data.AimFOV = 45.f;
			break;

		case EWeaponType::Melee:
			Data.FeelProfile = EWeaponFeelProfile::Melee;
			Data.WeaponName = FText::FromString(TEXT("Combat Blade"));
			Data.BaseDamage = 55.f;
			Data.PelletCount = 1;
			Data.SpreadHalfAngleDeg = 0.0f;
			Data.RPM = 80.f;
			Data.MaxAmmo = 0; // Unlimited
			Data.ReloadTime = 0.f;
			Data.EffectiveRange = 250.f;
			Data.MaxRange = 250.f;
			Data.MinDamageFalloffRatio = 1.0f;
			Data.bIsAutomatic = false;
			Data.bIsMelee = true;
			Data.MeleeSweepRadius = 65.f;
			Data.bUsesSniperScope = false;
			Data.AimFOV = 90.f;
			break;
		}
		return Data;
	}
};

UENUM(BlueprintType)
enum class EKillTargetType : uint8
{
	Player          UMETA(DisplayName = "Player"),
	Minion          UMETA(DisplayName = "Minion"),
	NeutralOverload UMETA(DisplayName = "Overload Robot"),
	NeutralBarrier  UMETA(DisplayName = "Barrier Robot"),
	Turret          UMETA(DisplayName = "Turret"),
	CentralBoss     UMETA(DisplayName = "Central Boss")
};

UENUM(BlueprintType)
enum class EKillSourceType : uint8
{
	AssaultRifle UMETA(DisplayName = "AR"),
	SniperRifle  UMETA(DisplayName = "SNIPER"),
	Shotgun      UMETA(DisplayName = "SHOTGUN"),
	Melee        UMETA(DisplayName = "KNIFE"),
	Turret       UMETA(DisplayName = "TURRET"),
	Boss         UMETA(DisplayName = "TITAN"),
	Minion       UMETA(DisplayName = "MINION"),
	Environment  UMETA(DisplayName = "ENV")
};

UENUM(BlueprintType)
enum class ESpecialKillEvent : uint8
{
	None         UMETA(DisplayName = "None"),
	FirstBlood   UMETA(DisplayName = "FIRST BLOOD"),
	DoubleKill   UMETA(DisplayName = "DOUBLE KILL"),
	TripleKill   UMETA(DisplayName = "TRIPLE KILL"),
	QuadraKill   UMETA(DisplayName = "QUADRA KILL"),
	KillingSpree UMETA(DisplayName = "KILLING SPREE"),
	Rampage      UMETA(DisplayName = "RAMPAGE"),
	Unstoppable  UMETA(DisplayName = "UNSTOPPABLE"),
	Shutdown     UMETA(DisplayName = "SHUTDOWN")
};

USTRUCT(BlueprintType)
struct FKillFeedEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "KillFeed")
	FString KillerName;

	UPROPERTY(BlueprintReadOnly, Category = "KillFeed")
	ETeamType KillerTeam = ETeamType::None;

	UPROPERTY(BlueprintReadOnly, Category = "KillFeed")
	FString VictimName;

	UPROPERTY(BlueprintReadOnly, Category = "KillFeed")
	ETeamType VictimTeam = ETeamType::None;

	UPROPERTY(BlueprintReadOnly, Category = "KillFeed")
	EKillSourceType WeaponSource = EKillSourceType::AssaultRifle;

	UPROPERTY(BlueprintReadOnly, Category = "KillFeed")
	EKillTargetType TargetType = EKillTargetType::Player;

	UPROPERTY(BlueprintReadOnly, Category = "KillFeed")
	bool bIsHeadshot = false;

	UPROPERTY(BlueprintReadOnly, Category = "KillFeed")
	bool bIsShutdown = false;

	UPROPERTY(BlueprintReadOnly, Category = "KillFeed")
	int32 KillerPlayerId = -1;
};

USTRUCT(BlueprintType)
struct FKillConfirmData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "KillConfirm")
	EKillTargetType TargetType = EKillTargetType::Player;

	UPROPERTY(BlueprintReadOnly, Category = "KillConfirm")
	EKillSourceType WeaponSource = EKillSourceType::AssaultRifle;

	UPROPERTY(BlueprintReadOnly, Category = "KillConfirm")
	FString VictimName;

	UPROPERTY(BlueprintReadOnly, Category = "KillConfirm")
	int32 XPReward = 0;

	UPROPERTY(BlueprintReadOnly, Category = "KillConfirm")
	bool bIsHeadshot = false;

	UPROPERTY(BlueprintReadOnly, Category = "KillConfirm")
	ESpecialKillEvent MultiKillEvent = ESpecialKillEvent::None;

	UPROPERTY(BlueprintReadOnly, Category = "KillConfirm")
	ESpecialKillEvent StreakEvent = ESpecialKillEvent::None;

	UPROPERTY(BlueprintReadOnly, Category = "KillConfirm")
	bool bIsFirstBlood = false;

	UPROPERTY(BlueprintReadOnly, Category = "KillConfirm")
	bool bIsShutdown = false;
};

/** Replicated real participant profile for Pre-Battle Introduction 2v2 matchup UI */
USTRUCT(BlueprintType)
struct FIntroPlayerProfile
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Intro")
	FString PlayerName;

	UPROPERTY(BlueprintReadOnly, Category = "Intro")
	ETeamType Team = ETeamType::None;

	UPROPERTY(BlueprintReadOnly, Category = "Intro")
	EWeaponType PrimaryWeapon = EWeaponType::AssaultRifle;

	UPROPERTY(BlueprintReadOnly, Category = "Intro")
	EWeaponType SecondaryWeapon = EWeaponType::SniperRifle;

	UPROPERTY(BlueprintReadOnly, Category = "Intro")
	int32 PlayerId = -1;

	UPROPERTY(BlueprintReadOnly, Category = "Intro")
	bool bIsBot = false;

	UPROPERTY(BlueprintReadOnly, Category = "Intro")
	int32 TeamSlotIndex = 0;
};

/** Editable timeline configuration for Pre-Battle Introduction Cinematic (seconds from IntroStartServerTime) */
USTRUCT(BlueprintType)
struct FPreBattleIntroTiming
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Intro|Timing")
	float NoiseRevealEnd = 0.55f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Intro|Timing")
	float BlueProfileStart = 0.55f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Intro|Timing")
	float RedProfileStart = 1.05f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Intro|Timing")
	float ProfileExitStart = 3.05f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Intro|Timing")
	float ProfileExitEnd = 3.55f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Intro|Timing")
	float WeaponRaiseStart = 3.55f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Intro|Timing")
	float PrepareTextStart = 4.00f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Intro|Timing")
	float CountdownStart = 4.50f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Intro|Timing")
	float BattleStartTime = 7.50f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Intro|Timing")
	float HudFadeEnd = 8.15f;
};
