#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "TPSAOSTypes.h"
#include "TeamInterface.h"
#include "RobotMinion.generated.h"

class UTextRenderComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMinionHealthChanged, float, CurrentHP, float, MaxHP);

UCLASS()
class MIDDLE_TEST_API ARobotMinion : public ACharacter, public ITeamInterface
{
	GENERATED_BODY()

public:
	ARobotMinion();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

public:
	virtual void Tick(float DeltaTime) override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent,
	                         class AController* EventInstigator, AActor* DamageCauser) override;

	/** ITeamInterface */
	virtual ETeamType GetTeam_Implementation() const override { return Team; }
	virtual bool IsAlive_Implementation() const override { return !bIsDead; }

	void InitMinion(ETeamType InTeam, EMinionType InType, const TArray<FVector>& InWaypoints, bool bEmpoweredByBoss);

	UFUNCTION(BlueprintPure, Category = "Minion")
	float GetCurrentHP() const { return CurrentHP; }

	UFUNCTION(BlueprintPure, Category = "Minion")
	float GetMaxHP() const { return MaxHP; }

	UFUNCTION(BlueprintPure, Category = "Minion")
	EMinionType GetMinionType() const { return MinionType; }

	UFUNCTION(BlueprintPure, Category = "Minion")
	bool IsEmpowered() const { return bIsBossEmpowered; }

public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UTextRenderComponent* StatusText = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Minion")
	ETeamType Team = ETeamType::Blue;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Minion")
	EMinionType MinionType = EMinionType::MeleeInfantry;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minion|Stats")
	float MaxHP = 120.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minion|Stats")
	float AttackDamage = 12.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minion|Stats")
	float AttackInterval = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minion|Stats")
	float AttackRange = 220.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minion|Stats")
	float DetectionRange = 1200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minion|Stats")
	float ChaseRange = 1600.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minion|Stats")
	float StructureDamageMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Minion|Stats")
	int32 XPReward = 12;

	UPROPERTY(BlueprintAssignable, Category = "Minion|Events")
	FOnMinionHealthChanged OnHealthChanged;

protected:
	AActor* AcquireBestTarget() const;
	void MoveTowardsLocation(const FVector& Dest);
	void PerformAttack(AActor* Target);
	void HandleDeath();

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_OnAttackVisual(FVector_NetQuantize TargetLoc);

	UFUNCTION()
	void OnRep_Health();

	void UpdateStatusText();

protected:
	UPROPERTY(ReplicatedUsing = OnRep_Health, BlueprintReadOnly, Category = "Minion")
	float CurrentHP = 120.f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Minion")
	bool bIsDead = false;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Minion")
	bool bIsBossEmpowered = false;

	TArray<FVector> LaneWaypoints;
	int32 CurrentWaypointIndex = 0;

	TWeakObjectPtr<AActor> CurrentTarget;
	TWeakObjectPtr<AActor> AggroAttacker;
	float AggroExpireTime = 0.f;
	float AttackCooldown = 0.f;
};
