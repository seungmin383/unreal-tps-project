#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "TPSAOSTypes.h"
#include "TeamInterface.h"
#include "NeutralRobot.generated.h"

class UAnimSequence;
class USkeletalMesh;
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

	UFUNCTION(BlueprintCallable, Category = "Neutral|Config")
	void SetRobotType(ENeutralRobotType NewType);

	void ApplyDayNightScaling(float HPMultiplier, float AttackMultiplier);

	UFUNCTION(BlueprintPure, Category = "Neutral")
	ENeutralRobotType GetRobotType() const { return RobotType; }

	UFUNCTION(BlueprintPure, Category = "Neutral")
	float GetCurrentHP() const { return CurrentHP; }

	UFUNCTION(BlueprintPure, Category = "Neutral")
	float GetMaxHP() const { return MaxHP; }

	UFUNCTION(BlueprintPure, Category = "Neutral|Animation")
	bool IsWalking() const { return bIsWalking; }

	UFUNCTION(BlueprintPure, Category = "Neutral|Animation")
	bool IsPlayingAttackAnim() const { return bIsPlayingAttackAnim; }

	UFUNCTION(BlueprintPure, Category = "Neutral|Animation")
	bool IsRobotDead() const { return bIsDead; }

public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UTextRenderComponent* StatusText = nullptr;

	UPROPERTY(ReplicatedUsing = OnRep_RobotType, EditAnywhere, BlueprintReadWrite, Category = "Neutral|Config")
	ENeutralRobotType RobotType = ENeutralRobotType::Overload;

	/** Design doc 10.2 defaults */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Neutral|Stats")
	float MaxHP = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neutral|Stats")
	float AttackDamage = 25.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neutral|Stats")
	float AttackInterval = 1.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neutral|Stats")
	float AttackRange = 280.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neutral|Stats")
	float AggroRadius = 900.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neutral|Stats")
	float LeashRadius = 1600.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neutral|Reward")
	int32 XPReward = 60;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neutral|Reward")
	float KillerHealAmount = 40.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neutral|Reward")
	float BuffDuration = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neutral|Respawn")
	float RespawnTime = 45.f;

	/** Overload robot assets */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neutral|Assets|Overload")
	USkeletalMesh* OverloadMesh = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neutral|Assets|Overload")
	UAnimSequence* OverloadIdleAnim = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neutral|Assets|Overload")
	UAnimSequence* OverloadWalkAnim = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neutral|Assets|Overload")
	UAnimSequence* OverloadAttackAnim = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neutral|Assets|Overload")
	UAnimSequence* OverloadDeathAnim = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neutral|Assets|Overload")
	TSubclassOf<UAnimInstance> OverloadAnimBPClass;

	/** Barrier robot assets */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neutral|Assets|Barrier")
	USkeletalMesh* BarrierMesh = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neutral|Assets|Barrier")
	UAnimSequence* BarrierIdleAnim = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neutral|Assets|Barrier")
	UAnimSequence* BarrierWalkAnim = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neutral|Assets|Barrier")
	UAnimSequence* BarrierAttackAnim = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neutral|Assets|Barrier")
	UAnimSequence* BarrierDeathAnim = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Neutral|Assets|Barrier")
	TSubclassOf<UAnimInstance> BarrierAnimBPClass;

	UPROPERTY(BlueprintAssignable, Category = "Neutral|Events")
	FOnNeutralHealthChanged OnHealthChanged;

protected:
	void RespawnCamp();
	void ReturnHomeAndReset(float DeltaTime);
	void ApplyRobotVisuals();
	void SetWalkingState(bool bNewWalking);
	void ApplyLocomotionAnim(bool bWalking);
	void OnAttackAnimFinished();
	void HideDeadCampMesh();

	UAnimSequence* GetIdleAnim() const;
	UAnimSequence* GetWalkAnim() const;
	UAnimSequence* GetAttackAnim() const;
	UAnimSequence* GetDeathAnim() const;

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_SetCampActive(bool bActive);

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_PlayAttackAnim();

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_PlayDeathAnim();

	UFUNCTION()
	void OnRep_Health();

	UFUNCTION()
	void OnRep_RobotType();

	UFUNCTION()
	void OnRep_IsWalking();

	void UpdateStatusText();

protected:
	UPROPERTY(ReplicatedUsing = OnRep_Health, BlueprintReadOnly, Category = "Neutral")
	float CurrentHP = 300.f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Neutral")
	bool bIsDead = false;

	UPROPERTY(ReplicatedUsing = OnRep_IsWalking, BlueprintReadOnly, Category = "Neutral")
	bool bIsWalking = false;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Neutral")
	bool bIsPlayingAttackAnim = false;
	FVector HomeLocation = FVector::ZeroVector;
	TWeakObjectPtr<AActor> CurrentTarget;
	float AttackCooldown = 0.f;
	FTimerHandle RespawnTimerHandle;
	FTimerHandle AttackAnimTimerHandle;
	FTimerHandle DeathHideTimerHandle;

	// Death collapse & M_DeathDissolve fade state (original materials restored on camp respawn)
	bool bDeathDissolveActive = false;
	bool bDissolveMaterialApplied = false;
	float DeathDissolveElapsed = 0.f;
	float DeathDissolveStartDelay = 0.90f;
	TArray<TWeakObjectPtr<UMaterialInterface>> CachedOriginalMaterials;
	TWeakObjectPtr<UMaterialInstanceDynamic> DeathDissolveMID;

	float BaseMaxHP = 300.f;
	float BaseAttackDamage = 25.f;
	bool bBaseStatsCached = false;
};
