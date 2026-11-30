#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "TPSAOSTypes.h"
#include "TeamInterface.h"
#include "CentralBoss.generated.h"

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
	virtual bool IsAlive_Implementation() const override { return bIsActive; }

public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UTextRenderComponent* StatusText = nullptr;

	/** Design doc 11.2 defaults */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Config")
	float InitialActivationTime = 180.f; // 3 minutes into match

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Config")
	float MaxHP = 1800.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Config")
	float RespawnTime = 120.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Config")
	float AggroRadius = 1800.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boss|Config")
	float PatternInterval = 4.0f;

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

protected:
	void ActivateBoss();
	void StartNextAttackPattern(AActor* PrimaryTarget);
	void ExecutePendingPattern();
	AActor* FindNearestPlayerInArena() const;

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_SetBossActive(bool bActive);

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_NotifyTelegraph(EBossAttackPattern Pattern, FVector_NetQuantize TargetLocation, float Radius);

	UFUNCTION()
	void OnRep_Health();

	void UpdateStatusText();

protected:
	UPROPERTY(ReplicatedUsing = OnRep_Health, BlueprintReadOnly, Category = "Boss")
	float CurrentHP = 1800.f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Boss")
	bool bIsActive = false;

	bool bInitialActivationDone = false;
	int32 NextPatternIndex = 0;
	float PatternCooldown = 2.f;

	EBossAttackPattern PendingPattern = EBossAttackPattern::MachineGunCone;
	FVector PendingTargetLoc = FVector::ZeroVector;
	FVector HomeLocation = FVector::ZeroVector;

	FTimerHandle TelegraphTimerHandle;
	FTimerHandle RespawnTimerHandle;
};
