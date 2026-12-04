#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "TPSAOSTypes.h"
#include "TeamInterface.h"
#include "CentralBoss.generated.h"

class UAnimSequence;
class USphereComponent;
class UTextRenderComponent;

UENUM(BlueprintType)
enum class EBossAttackPattern : uint8
{
	MachineGunCone  UMETA(DisplayName = "Machine Gun Cone"),
	GroundShockwave UMETA(DisplayName = "Ground Shockwave"),
	ArtilleryStrike UMETA(DisplayName = "Artillery Strike")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnBossHealthChanged, float, CurrentHP, float, MaxHP);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnBossPatternTelegraph, EBossAttackPattern, Pattern, FVector, TargetLocation, float, Radius);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnBossWeakpointHit, FVector, HitLocation, float, FinalDamage);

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
	virtual ETeamType GetTeam_Implementation() const override { return ETeamType::Neutral; }
	virtual bool IsAlive_Implementation() const override { return bIsAlive; }

	UFUNCTION(BlueprintPure, Category = "Boss")
	float GetCurrentHP() const { return CurrentHP; }

	UFUNCTION(BlueprintPure, Category = "Boss")
	float GetMaxHP() const { return MaxHP; }

	UFUNCTION(BlueprintPure, Category = "Boss")
	bool IsBossActive() const { return bIsActive; }

public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UTextRenderComponent* StatusText = nullptr;

	/** Chest orange power-core weakpoint collider */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	USphereComponent* CoreWeakpointSphere = nullptr;

	/** SIEGE-01 : TITAN configuration */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Config")
	bool bActivateOnFirstHit = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Config")
	float InitialActivationTime = 180.f; // Used only if bActivateOnFirstHit is false

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Config")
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

	/** Heavy armor & weakpoint damage modifiers */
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

protected:
	void RespawnBossStandby();
	void ActivateBoss();
	void ReturnToStandby();
	bool IsWeakpointHit(FDamageEvent const& DamageEvent, FVector& OutHitLocation) const;
	void StartNextAttackPattern(AActor* PrimaryTarget);
	void ExecutePendingPattern();
	AActor* FindNearestPlayerInArena() const;

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_SetBossActive(bool bAliveVisible);

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_NotifyTelegraph(EBossAttackPattern Pattern, FVector_NetQuantize TargetLocation, float Radius);

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_NotifyWeakpointHit(FVector_NetQuantize HitLocation, float FinalDamage);

	UFUNCTION()
	void OnRep_Health();

	UFUNCTION()
	void OnRep_IsWalking();

	void SetWalkingState(bool bNewWalking);
	void ApplyLocomotionAnim(bool bWalking);
	void UpdateStatusText();

protected:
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
	int32 NextPatternIndex = 0;
	float PatternCooldown = 2.f;

	EBossAttackPattern PendingPattern = EBossAttackPattern::MachineGunCone;
	FVector PendingTargetLoc = FVector::ZeroVector;
	FVector HomeLocation = FVector::ZeroVector;

	FTimerHandle TelegraphTimerHandle;
	FTimerHandle RespawnTimerHandle;
	FTimerHandle WeakpointFlashTimerHandle;
};
