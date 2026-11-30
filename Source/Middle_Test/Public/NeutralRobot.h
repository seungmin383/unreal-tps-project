#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "TPSAOSTypes.h"
#include "TeamInterface.h"
#include "NeutralRobot.generated.h"

class UTextRenderComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnNeutralHealthChanged, float, CurrentHP, float, MaxHP);

UCLASS()
class MIDDLE_TEST_API ANeutralRobot : public ACharacter, public ITeamInterface
{
	GENERATED_BODY()

public:
	ANeutralRobot();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

public:
	virtual void Tick(float DeltaTime) override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent,
	                         class AController* EventInstigator, AActor* DamageCauser) override;

	/** ITeamInterface */
	virtual ETeamType GetTeam_Implementation() const override { return ETeamType::Neutral; }
	virtual bool IsAlive_Implementation() const override { return !bIsDead; }

public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UTextRenderComponent* StatusText = nullptr;

	/** Design doc 10.2 defaults */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neutral|Stats")
	float MaxHP = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neutral|Stats")
	float AttackDamage = 25.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neutral|Stats")
	float AttackInterval = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neutral|Stats")
	float AttackRange = 800.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neutral|Stats")
	float AggroRadius = 900.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neutral|Stats")
	float LeashRadius = 1600.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neutral|Reward")
	int32 XPReward = 60;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neutral|Reward")
	float KillerHealAmount = 40.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neutral|Respawn")
	float RespawnTime = 45.f;

	UPROPERTY(BlueprintAssignable, Category = "Neutral|Events")
	FOnNeutralHealthChanged OnHealthChanged;

protected:
	void RespawnCamp();
	void ReturnHomeAndReset(float DeltaTime);

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_SetCampActive(bool bActive);

	UFUNCTION()
	void OnRep_Health();

	void UpdateStatusText();

protected:
	UPROPERTY(ReplicatedUsing = OnRep_Health, BlueprintReadOnly, Category = "Neutral")
	float CurrentHP = 300.f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Neutral")
	bool bIsDead = false;

	FVector HomeLocation = FVector::ZeroVector;
	TWeakObjectPtr<AActor> CurrentTarget;
	float AttackCooldown = 0.f;
	FTimerHandle RespawnTimerHandle;
};
