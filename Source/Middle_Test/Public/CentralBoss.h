#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "TPSAOSTypes.h"
#include "TeamInterface.h"
#include "CentralBoss.generated.h"

class UAnimSequence;
class USphereComponent;
class UTextRenderComponent;
class UDecalComponent;
class UStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UParticleSystem;
class USoundBase;
class UNiagaraSystem;

UENUM(BlueprintType)
enum class EBossAttackPattern : uint8
{
	MachineGunCone  UMETA(DisplayName = "Machine Gun Cone"),
	GroundShockwave UMETA(DisplayName = "Ground Shockwave"),
	ArtilleryStrike UMETA(DisplayName = "Artillery Strike")
};

UENUM(BlueprintType)
enum class EBossState : uint8
{
	NeutralStandby UMETA(DisplayName = "Neutral Standby"),
	NeutralActive  UMETA(DisplayName = "Neutral Active"),
	AlliedLanePush UMETA(DisplayName = "Allied Lane Push"),
	DeadRespawning UMETA(DisplayName = "Dead Respawning")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnBossHealthChanged, float, CurrentHP, float, MaxHP);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnBossPatternTelegraph, EBossAttackPattern, Pattern, FVector, TargetLocation, float, Radius);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnBossWeakpointHit, FVector, HitLocation, float, FinalDamage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnBossCaptured, ETeamType, CapturingTeam, ELaneType, PushLane);

UCLASS()
class MIDDLE_TEST_API ACentralBoss : public ACharacter, public ITeamInterface
{
	GENERATED_BODY()

public:
	ACentralBoss();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

public:
	virtual void Tick(float DeltaTime) override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent,
	                         class AController* EventInstigator, AActor* DamageCauser) override;

	/** ITeamInterface */
	virtual ETeamType GetTeam_Implementation() const override { return Team; }
	virtual bool IsAlive_Implementation() const override { return bIsAlive; }

	UFUNCTION(BlueprintPure, Category = "Boss")
	float GetCurrentHP() const { return CurrentHP; }

	UFUNCTION(BlueprintPure, Category = "Boss")
	float GetMaxHP() const { return (BossState == EBossState::AlliedLanePush) ? FMath::Max(1.f, AlliedMaxHP) : MaxHP; }

	UFUNCTION(BlueprintPure, Category = "Boss")
	bool IsBossActive() const { return bIsActive; }

	UFUNCTION(BlueprintPure, Category = "Boss")
	bool IsAlliedLanePush() const { return BossState == EBossState::AlliedLanePush; }

	UFUNCTION(BlueprintPure, Category = "Boss")
	EBossState GetBossState() const { return BossState; }

	UFUNCTION(BlueprintPure, Category = "Boss")
	ELaneType GetAssignedPushLane() const { return AssignedPushLane; }

	void ApplyDayNightScaling(float HPMultiplier, float AttackMultiplier);

public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UTextRenderComponent* StatusText = nullptr;

	/** Chest orange power-core weakpoint collider */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	USphereComponent* CoreWeakpointSphere = nullptr;

	/** Ground telegraph decal (Circle for Shockwave/Artillery, Cone for MachineGun) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|VFX")
	UDecalComponent* TelegraphDecal = nullptr;

	/** 3D impact VFX mesh (Blender SM_Boss_ShockwaveRing / ArtilleryBlast / ConeBarrage) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|VFX")
	UStaticMeshComponent* PatternVFXMesh = nullptr;

	/** Dynamic flash light for pattern impacts */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|VFX")
	UPointLightComponent* PatternFlashLight = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boss|VFX")
	UStaticMesh* ShockwaveRingMesh = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boss|VFX")
	UStaticMesh* ArtilleryBlastMesh = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boss|VFX")
	UStaticMesh* ConeBarrageMesh = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boss|VFX")
	UMaterialInterface* CircleTelegraphMaterial = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boss|VFX")
	UMaterialInterface* ConeTelegraphMaterial = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boss|VFX")
	UMaterialInterface* PatternEnergyMaterial = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boss|VFX")
	UParticleSystem* ImpactExplosionFX = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boss|VFX")
	USoundBase* ImpactExplosionSound = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boss|VFX")
	UNiagaraSystem* MachineGunMuzzleFlashFX = nullptr;

	/** SIEGE-01 : TITAN configuration */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Config")
	bool bActivateOnFirstHit = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Config")
	float InitialActivationTime = 180.f; // Used only if bActivateOnFirstHit is false

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Boss|Config")
	float MaxHP = 1800.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Config")
	float RespawnTime = 120.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Config")
	float AggroRadius = 1800.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Config")
	float PatternInterval = 4.0f;

	/** Chase movement & locomotion animation */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Movement")
	float ChaseStopDistance = 750.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Movement")
	float MaxLeashDistance = 1500.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Movement")
	float ChaseWalkSpeed = 240.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Animation")
	UAnimSequence* IdleAnim = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Animation")
	UAnimSequence* WalkAnim = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Animation")
	UAnimSequence* HeavyFireAnim = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Animation")
	UAnimSequence* GroundSmashAnim = nullptr;

	/** Allied Lane Push (minion-like siege behavior after being defeated while neutral) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|LanePush")
	bool bConvertToAlliedPushOnDeath = true;

	/** Center = Auto-select lane closest to killer; Top/Bottom = force specific lane */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|LanePush")
	ELaneType PreferredPushLane = ELaneType::Center;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Boss|LanePush")
	float AlliedMaxHP = 1800.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|LanePush")
	float LaneWalkSpeed = 360.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|LanePush")
	float LaneAttackDamage = 65.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|LanePush")
	float LaneAttackInterval = 1.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|LanePush")
	float LaneAttackRange = 750.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|LanePush")
	float LaneDetectionRange = 1400.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|LanePush")
	float LaneChaseRange = 1800.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|LanePush")
	float LaneStructureDamageMultiplier = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|LanePush")
	int32 AlliedKillXPReward = 100;

	/** Heavy armor & weakpoint damage modifiers */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Weakpoint")
	bool bEnableCoreWeakpointDamage = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Weakpoint")
	float HeavyArmorDamageMultiplier = 0.65f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Weakpoint")
	float WeakpointDamageMultiplier = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Weakpoint")
	float WeakpointCoreWorldRadius = 135.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Patterns")
	float MachineGunDamage = 28.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Patterns")
	float ShockwaveDamage = 45.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Patterns")
	float ShockwaveRadius = 900.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Patterns")
	float ArtilleryDamage = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Patterns")
	float ArtilleryRadius = 450.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Patterns")
	float PatternTelegraphDelay = 1.2f;

	UPROPERTY(BlueprintAssignable, Category = "Boss|Events")
	FOnBossHealthChanged OnHealthChanged;

	UPROPERTY(BlueprintAssignable, Category = "Boss|Events")
	FOnBossPatternTelegraph OnPatternTelegraph;

	UPROPERTY(BlueprintAssignable, Category = "Boss|Events")
	FOnBossWeakpointHit OnWeakpointHit;

	UPROPERTY(BlueprintAssignable, Category = "Boss|Events")
	FOnBossCaptured OnBossCaptured;

protected:
	void RespawnBossStandby();
	void ActivateBoss();
	void ReturnToStandby();
	void ConvertToAlliedTeam(ETeamType NewTeam, AActor* KillerActor);
	void BuildLanePushPath(ETeamType PushTeam, AActor* KillerActor);
	void TickAlliedLanePush(float DeltaTime);
	AActor* AcquireLaneTarget() const;
	void MoveTowardsLocation(const FVector& Dest, float AcceptanceRadius = 150.f);
	void PerformLaneAttack(AActor* Target);
	void HandleFinalDeath();
	bool IsWeakpointHit(FDamageEvent const& DamageEvent, FVector& OutHitLocation) const;
	void StartNextAttackPattern(AActor* PrimaryTarget);
	void ExecutePendingPattern();
	AActor* FindNearestPlayerInArena() const;

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_SetBossActive(bool bAliveVisible);

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_NotifyTelegraph(EBossAttackPattern Pattern, FVector_NetQuantize TargetLocation, float Radius);

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_PlayPatternImpact(EBossAttackPattern Pattern, FVector_NetQuantize TargetLocation, float Radius);

	void EnsureVFXComponents();
	void UpdateTelegraphAndVFX(float DeltaTime);
	void TriggerNearbyCameraShake(const FVector& Epicenter, float MaxRadius, float MaxIntensity, float Duration) const;

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_NotifyWeakpointHit(FVector_NetQuantize HitLocation, float FinalDamage);

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_OnLaneAttackVisual(FVector_NetQuantize TargetLocation, bool bCloseRange);

	UFUNCTION()
	void OnRep_Health();

	UFUNCTION()
	void OnRep_IsWalking();

	UFUNCTION()
	void OnRep_TeamState();

	void SetWalkingState(bool bNewWalking);
	void ApplyLocomotionAnim(bool bWalking);
	void SyncOutlineStencil();
	void UpdateStatusText();

protected:
	UPROPERTY(ReplicatedUsing = OnRep_TeamState, BlueprintReadOnly, Category = "Boss")
	ETeamType Team = ETeamType::Neutral;

	UPROPERTY(ReplicatedUsing = OnRep_TeamState, BlueprintReadOnly, Category = "Boss")
	EBossState BossState = EBossState::NeutralStandby;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Boss")
	ELaneType AssignedPushLane = ELaneType::Top;

	UPROPERTY(ReplicatedUsing = OnRep_Health, BlueprintReadOnly, Category = "Boss")
	float CurrentHP = 1800.f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Boss")
	bool bIsAlive = true;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Boss")
	bool bIsActive = false;

	UPROPERTY(ReplicatedUsing = OnRep_IsWalking, BlueprintReadOnly, Category = "Boss")
	bool bIsWalking = false;

	bool bInitialActivationDone = false;
	bool bShowWeakpointFlash = false;
	bool bWasLockedForAttackAnim = false;
	float NeutralMaxHP = 1800.f;
	float BaseNeutralMaxHP = 1800.f;
	float BaseAlliedMaxHP = 1800.f;
	float BaseMachineGunDamage = 28.f;
	float BaseShockwaveDamage = 45.f;
	float BaseArtilleryDamage = 60.f;
	float BaseLaneAttackDamage = 65.f;
	bool bBaseStatsCached = false;
	float AttackAnimLockUntil = 0.f;
	int32 NextPatternIndex = 0;
	float PatternCooldown = 2.f;
	float LaneAttackCooldown = 0.f;

	TArray<FVector> LaneWaypoints;
	int32 CurrentWaypointIndex = 0;
	TWeakObjectPtr<AActor> CurrentLaneTarget;
	TWeakObjectPtr<AActor> AggroAttacker;
	float AggroExpireTime = 0.f;

	// Throttled lane target scan & NavMesh repathing state
	float LaneTargetScanTimer = 0.f;
	FVector LastNavDest = FVector::ZeroVector;
	float NextRepathTime = 0.f;
	bool bHasNavMoveGoal = false;

	EBossAttackPattern PendingPattern = EBossAttackPattern::MachineGunCone;
	FVector PendingTargetLoc = FVector::ZeroVector;
	FVector HomeLocation = FVector::ZeroVector;

	FTimerHandle TelegraphTimerHandle;
	FTimerHandle RespawnTimerHandle;
	FTimerHandle WeakpointFlashTimerHandle;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* TelegraphDecalMID = nullptr;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* PatternVFXMID = nullptr;

	bool bTelegraphVisualActive = false;
	float TelegraphElapsed = 0.f;
	float TelegraphDuration = 1.2f;

	bool bImpactVFXActive = false;
	float ImpactVFXElapsed = 0.f;
	float ImpactVFXDuration = 0.55f;
	float ImpactVFXStartScale = 1.f;
	float ImpactVFXEndScale = 5.f;
	float ImpactVFXBaseLightIntensity = 0.f;
	EBossAttackPattern ActiveImpactPattern = EBossAttackPattern::GroundShockwave;

	// Heavy mechanical collapse & M_DeathDissolve fade on final death (restored cleanly on respawn)
	bool bBossDeathDissolveActive = false;
	bool bBossDissolveApplied = false;
	float BossDeathDissolveElapsed = 0.f;
	bool bBossDeathTransformCached = false;
	FVector BossMeshDefaultRelLoc = FVector::ZeroVector;
	FRotator BossMeshDefaultRelRot = FRotator::ZeroRotator;
	TArray<TWeakObjectPtr<UMaterialInterface>> BossCachedOriginalMaterials;
	TWeakObjectPtr<UMaterialInstanceDynamic> BossDeathDissolveMID;
};
