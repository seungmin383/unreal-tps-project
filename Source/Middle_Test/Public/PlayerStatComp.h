#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TPSAOSTypes.h"
#include "PlayerStatComp.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnHealthChanged, float, CurrentHP, float, MaxHP);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnXPChanged, int32, CurrentXP, int32, NextLevelXP, int32, Level);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLevelUp, int32, NewLevel);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTraitPointsChanged, int32, PendingPoints);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPlayerDied, AActor*, Victim, AController*, KillerController);

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class MIDDLE_TEST_API UPlayerStatComp : public UActorComponent
{
	GENERATED_BODY()

public:
	UPlayerStatComp();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

public:
	/** Base max HP at Lv.1 without traits */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Config")
	float BaseMaxHP = 200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Config")
	float HPPerLevel = 25.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Config")
	float DamageBonusPerLevel = 0.08f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Config")
	int32 MaxLevel = 10;

	/** Cumulative XP thresholds for Lv.1..10 (1 standard minion wave / player kill = 72 XP) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Config")
	TArray<int32> LevelXPThresholds = { 0, 75, 175, 300, 450, 630, 840, 1080, 1360, 1680 };

	/** Assist window in seconds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Config")
	float AssistWindowSeconds = 10.f;

	/** Neutral robot short-term combat buff settings */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Buffs")
	float OverloadBuffDuration = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Buffs")
	float OverloadAttackSpeedBonus = 0.30f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Buffs")
	float BarrierBuffDuration = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Buffs")
	float BarrierShieldRatio = 0.30f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Buffs")
	float BarrierRechargeCooldown = 20.f;

	UPROPERTY(BlueprintAssignable, Category = "Stats|Events")
	FOnHealthChanged OnHealthChanged;

	UPROPERTY(BlueprintAssignable, Category = "Stats|Events")
	FOnXPChanged OnXPChanged;

	UPROPERTY(BlueprintAssignable, Category = "Stats|Events")
	FOnLevelUp OnLevelUp;

	UPROPERTY(BlueprintAssignable, Category = "Stats|Events")
	FOnTraitPointsChanged OnTraitPointsChanged;

	UPROPERTY(BlueprintAssignable, Category = "Stats|Events")
	FOnPlayerDied OnDied;

public:
	/** Server-only damage application */
	UFUNCTION(BlueprintCallable, Category = "Stats")
	float ApplyDamage(float DamageAmount, AController* EventInstigator, AActor* DamageCauser);

	UFUNCTION(BlueprintCallable, Category = "Stats")
	void Heal(float HealAmount);

	UFUNCTION(BlueprintCallable, Category = "Stats")
	void AddXP(int32 Amount);

	UFUNCTION(BlueprintCallable, Category = "Stats")
	void SelectTrait(ETraitType Trait);

	UFUNCTION(Server, Reliable)
	void Server_SelectTrait(ETraitType Trait);

	/** Respawn resets HP and dead flag while preserving Level, XP, Traits, and Neutral Buffs */
	UFUNCTION(BlueprintCallable, Category = "Stats")
	void ResetForRespawn();

	/** Grant Overload buff (+30% attack speed, persists through death) */
	UFUNCTION(BlueprintCallable, Category = "Stats|Buffs")
	void GrantOverloadBuff(float Duration = -1.f);

	/** Grant Barrier buff (+30% MaxHP shield, recharges after cooldown or on respawn) */
	UFUNCTION(BlueprintCallable, Category = "Stats|Buffs")
	void GrantBarrierBuff(float Duration = -1.f);

	UFUNCTION(BlueprintPure, Category = "Stats|Buffs")
	bool HasOverloadBuff() const { return OverloadBuffRemaining > 0.f; }

	UFUNCTION(BlueprintPure, Category = "Stats|Buffs")
	bool HasBarrierBuff() const { return BarrierBuffRemaining > 0.f; }

	UFUNCTION(BlueprintPure, Category = "Stats|Buffs")
	bool HasActiveBarrierShield() const { return BarrierBuffRemaining > 0.f && CurrentShield > 0.f; }

	UFUNCTION(BlueprintPure, Category = "Stats|Buffs")
	float GetAttackSpeedMultiplier() const;

	UFUNCTION(BlueprintPure, Category = "Stats|Buffs")
	float GetOverloadBuffRemaining() const { return OverloadBuffRemaining; }

	UFUNCTION(BlueprintPure, Category = "Stats|Buffs")
	float GetBarrierBuffRemaining() const { return BarrierBuffRemaining; }

	UFUNCTION(BlueprintPure, Category = "Stats|Buffs")
	float GetBarrierRechargeRemaining() const { return BarrierRechargeRemaining; }

	UFUNCTION(BlueprintPure, Category = "Stats|Buffs")
	float GetCurrentShield() const { return CurrentShield; }

	UFUNCTION(BlueprintPure, Category = "Stats|Buffs")
	float GetMaxShield() const { return MaxShield; }

	UFUNCTION(BlueprintPure, Category = "Stats|Buffs")
	float GetShieldRatio() const { return (MaxShield > 0.f) ? (CurrentShield / MaxShield) : 0.f; }

	/** Returns recent damage contributors (excluding killer) within AssistWindowSeconds */
	TArray<AController*> GetAssistControllers(AController* KillerController) const;

	UFUNCTION(BlueprintPure, Category = "Stats")
	float GetCurrentHP() const { return CurrentHP; }

	UFUNCTION(BlueprintPure, Category = "Stats")
	float GetMaxHP() const { return MaxHP; }

	UFUNCTION(BlueprintPure, Category = "Stats")
	float GetHealthRatio() const { return (MaxHP > 0.f) ? (CurrentHP / MaxHP) : 0.f; }

	UFUNCTION(BlueprintPure, Category = "Stats")
	bool IsDead() const { return bIsDead; }

	UFUNCTION(BlueprintPure, Category = "Stats")
	int32 GetLevel() const { return Level; }

	UFUNCTION(BlueprintPure, Category = "Stats")
	int32 GetCurrentXP() const { return CurrentXP; }

	UFUNCTION(BlueprintPure, Category = "Stats")
	int32 GetCurrentLevelStartXP() const;

	UFUNCTION(BlueprintPure, Category = "Stats")
	int32 GetNextLevelXP() const;

	UFUNCTION(BlueprintPure, Category = "Stats")
	int32 GetPendingTraitPoints() const { return PendingTraitPoints; }

	UFUNCTION(BlueprintPure, Category = "Stats|Traits")
	int32 GetFirepowerStacks() const { return FirepowerStacks; }

	UFUNCTION(BlueprintPure, Category = "Stats|Traits")
	int32 GetMobilityStacks() const { return MobilityStacks; }

	UFUNCTION(BlueprintPure, Category = "Stats|Traits")
	int32 GetSurvivalStacks() const { return SurvivalStacks; }

	/** Total weapon damage multiplier from Level + Firepower trait stacks */
	UFUNCTION(BlueprintPure, Category = "Stats")
	float GetDamageMultiplier() const;

	/** Dash cooldown multiplier from Mobility trait stacks (0.8 / 0.6) */
	UFUNCTION(BlueprintPure, Category = "Stats")
	float GetDashCooldownMultiplier() const;

protected:
	void RecalculateMaxHP(bool bHealAddedAmount);

	UFUNCTION()
	void OnRep_Health();

	UFUNCTION()
	void OnRep_Progression();

	UFUNCTION()
	void OnRep_PendingTraitPoints();

protected:
	UPROPERTY(ReplicatedUsing = OnRep_Health, BlueprintReadOnly, Category = "Stats")
	float CurrentHP = 200.f;

	UPROPERTY(ReplicatedUsing = OnRep_Health, BlueprintReadOnly, Category = "Stats")
	float MaxHP = 200.f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Stats")
	bool bIsDead = false;

	UPROPERTY(ReplicatedUsing = OnRep_Progression, BlueprintReadOnly, Category = "Stats")
	int32 Level = 1;

	UPROPERTY(ReplicatedUsing = OnRep_Progression, BlueprintReadOnly, Category = "Stats")
	int32 CurrentXP = 0;

	UPROPERTY(ReplicatedUsing = OnRep_PendingTraitPoints, BlueprintReadOnly, Category = "Stats")
	int32 PendingTraitPoints = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Stats|Traits")
	int32 FirepowerStacks = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Stats|Traits")
	int32 MobilityStacks = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Stats|Traits")
	int32 SurvivalStacks = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Stats|Buffs")
	float OverloadBuffRemaining = 0.f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Stats|Buffs")
	float BarrierBuffRemaining = 0.f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Stats|Buffs")
	float CurrentShield = 0.f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Stats|Buffs")
	float MaxShield = 0.f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Stats|Buffs")
	float BarrierRechargeRemaining = 0.f;

	/** Server-side map of attacker controller -> last damage timestamp */
	TMap<TWeakObjectPtr<AController>, float> RecentDamagers;

public:
	/** Attack speed bonus per level (+3% per level) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Config")
	float AttackSpeedBonusPerLevel = 0.03f;

	/** Simple stat-only leveling by default (no trait selection popup) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Config")
	bool bEnableTraitSelection = false;
};
