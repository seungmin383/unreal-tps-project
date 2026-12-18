#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "TPSAOSTypes.h"
#include "TeamInterface.h"
#include "RobotMinion.generated.h"

class UTextRenderComponent;
class UAnimSequence;
class UMaterialInstanceDynamic;
class UParticleSystem;
class USoundBase;
class UCapsuleComponent;
class USphereComponent;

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
	void ApplyDayNightScaling(float HPMultiplier, float AttackMultiplier);
	void ApplyEMPStun(float DurationSeconds);
	bool IsEMPStunned() const { return EMPStunRemaining > 0.f; }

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

	/** Dedicated head hitbox sphere attached to the 'head' bone for reliable headshot detection */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	USphereComponent* HeadHitboxSphere = nullptr;

	/** Dedicated larger bullet/hitscan hitbox capsule (QueryOnly, ECC_Visibility) separate from smaller physics collision capsule */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UCapsuleComponent* BulletHitboxCapsule = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, ReplicatedUsing = OnRep_VisualProfile, Category = "Minion")
	ETeamType Team = ETeamType::Blue;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, ReplicatedUsing = OnRep_VisualProfile, Category = "Minion")
	EMinionType MinionType = EMinionType::MeleeInfantry;

	/** Skeletal meshes per minion type (Tripo3D UE5 Mannequin rigged assets) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Minion|Visuals")
	USkeletalMesh* MeleeMesh = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Minion|Visuals")
	USkeletalMesh* RangedMesh = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Minion|Visuals")
	USkeletalMesh* SiegeMesh = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Minion|Visuals")
	UAnimSequence* IdleAnim = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Minion|Visuals")
	UAnimSequence* WalkAnim = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Minion|Visuals")
	UAnimSequence* MeleeAttackAnim = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Minion|Visuals")
	UAnimSequence* RangedAttackAnim = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Minion|Visuals")
	UAnimSequence* DeathAnim = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Minion|Visuals")
	UParticleSystem* DeathExplosionEffect = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Minion|Visuals")
	USoundBase* DeathExplosionSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Minion|Stats")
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
	void MoveTowardsLocation(const FVector& Dest, float RepathInterval = 0.45f);
	void PerformAttack(AActor* Target);
	void HandleDeath();

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_OnAttackVisual(FVector_NetQuantize TargetLoc);

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_OnDeathCollapse();

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_OnDeathExplosion();

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_OnEMPStunned(float DurationSeconds);

	void TriggerDeathExplosion();

	UFUNCTION()
	void OnRep_Health();

	UFUNCTION()
	void OnRep_VisualProfile();

	void ApplyMinionVisuals();
	void UpdateAnimationState(float DeltaTime);
	void UpdateStatusText();

protected:
	UPROPERTY(ReplicatedUsing = OnRep_Health, BlueprintReadOnly, Category = "Minion")
	float CurrentHP = 120.f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Minion")
	bool bIsDead = false;

	UPROPERTY(ReplicatedUsing = OnRep_VisualProfile, BlueprintReadOnly, Category = "Minion")
	bool bIsBossEmpowered = false;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* TeamMID = nullptr;

	bool bPlayingWalkAnim = false;
	bool bPlayingAttackAnim = false;
	bool bVisualsInitialized = false;
	float AttackAnimLockUntil = 0.f;
	float PrevActorYaw = 0.f;
	float CurrentTurnBank = 0.f;
	bool bPrevYawInitialized = false;
	FTimerHandle DeathExplosionTimerHandle;

	TArray<FVector> LaneWaypoints;
	int32 CurrentWaypointIndex = 0;

	TWeakObjectPtr<AActor> CurrentTarget;
	TWeakObjectPtr<AActor> AggroAttacker;
	float AggroExpireTime = 0.f;
	float AttackCooldown = 0.f;

	// Throttled target scan & NavMesh repathing state
	float TargetScanTimer = 0.f;
	FVector LastNavDest = FVector::ZeroVector;
	float NextRepathTime = 0.f;
	bool bHasNavMoveGoal = false;

	float BaseMaxHP = 120.f;
	float BaseAttackDamage = 12.f;
	bool bBaseStatsCached = false;

	// Death collapse & M_DeathDissolve fade state
	bool bDeathDissolveActive = false;
	bool bDissolveMaterialApplied = false;
	float DeathDissolveElapsed = 0.f;
	FVector DeathMeshStartLoc = FVector::ZeroVector;
	FRotator DeathMeshStartRot = FRotator::ZeroRotator;
	TWeakObjectPtr<UMaterialInstanceDynamic> DeathDissolveMID;
	float EMPStunRemaining = 0.f;
	float EMPVisualRemaining = 0.f;
	float NextEMPSparkTime = 0.f;
};
