#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TPSAOSTypes.h"
#include "TeamInterface.h"
#include "TurretActor.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;
class UDecalComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnStructureHealthChanged, float, CurrentHP, float, MaxHP);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTurretDestroyedEvent, ATurretActor*, DestroyedTurret);

UCLASS()
class MIDDLE_TEST_API ATurretActor : public AActor, public ITeamInterface
{
	GENERATED_BODY()

public:
	ATurretActor();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

public:
	virtual void Tick(float DeltaTime) override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent,
	                         class AController* EventInstigator, AActor* DamageCauser) override;

	/** ITeamInterface */
	virtual ETeamType GetTeam_Implementation() const override { return Team; }
	virtual bool IsAlive_Implementation() const override { return !bIsDestroyed; }

	UFUNCTION(BlueprintCallable, Category = "Turret")
	void SetTeam(ETeamType NewTeam) { Team = NewTeam; UpdateStatusText(); UpdateRangeIndicator(); }

	UFUNCTION(BlueprintPure, Category = "Turret")
	float GetCurrentHP() const { return CurrentHP; }

	UFUNCTION(BlueprintPure, Category = "Turret")
	float GetMaxHP() const { return MaxHP; }

	UFUNCTION(BlueprintPure, Category = "Turret")
	bool IsDestroyed() const { return bIsDestroyed; }

	UFUNCTION(BlueprintPure, Category = "Turret")
	bool HasEnemyMinionInRange() const;

public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UStaticMeshComponent* TurretMesh = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UStaticMeshComponent* TurretYawMesh = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UStaticMeshComponent* TurretHeadMesh = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UStaticMeshComponent* TurretBarrelMesh = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UTextRenderComponent* StatusText = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UDecalComponent* RangeIndicatorDecal = nullptr;

	/** Hexagonal energy shield dome flashed when attacked from outside AttackRange */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UStaticMeshComponent* OutOfRangeShieldMesh = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|UI")
	bool bShowRangeIndicator = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|UI")
	UMaterialInterface* RangeIndicatorMaterial = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|UI")
	UMaterialInterface* ShieldMaterial = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Turret")
	ETeamType Team = ETeamType::Blue;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret")
	ELaneType Lane = ELaneType::Top;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|Stats")
	float MaxHP = 1200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|Stats")
	float AttackDamage = 35.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|Stats")
	float AttackInterval = 1.0f;

	/** 20m = 2000 cm */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|Stats")
	float AttackRange = 2000.f;

	/** Players deal 35% weapon damage to structures */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|Stats")
	float PlayerDamageMultiplier = 0.35f;

	/** Extra 75% reduction (0.25x) when attacking without friendly minions in range -> 8.75% */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|Stats")
	float NoMinionProtectionMultiplier = 0.25f;

	/** Turret aiming & barrel recoil animation parameters */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|Animation")
	float TurretYawSpeed = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|Animation")
	float TurretPitchSpeed = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|Animation")
	float MinPitchAngle = -30.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|Animation")
	float MaxPitchAngle = 50.f;

	/** Recoil distance in turret-local mesh units (0.075 * 420 scale ~= 31.5 cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|Animation")
	float BarrelRecoilDistance = 0.075f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Turret|Animation")
	float BarrelRecoilRecoverySpeed = 10.f;

	UFUNCTION(BlueprintCallable, Category = "Turret|Animation")
	void TriggerBarrelRecoil();

	UPROPERTY(BlueprintAssignable, Category = "Turret|Events")
	FOnStructureHealthChanged OnHealthChanged;

	UPROPERTY(BlueprintAssignable, Category = "Turret|Events")
	FOnTurretDestroyedEvent OnTurretDestroyed;

protected:
	AActor* FindBestTarget() const;
	void PerformAttack(AActor* Target);

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_OnAttackVisual(FVector_NetQuantize TargetLocation);

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_TriggerOutOfRangeShield();

	UFUNCTION()
	void OnRep_Health();

	UFUNCTION()
	void OnRep_Destroyed();

	void UpdateStatusText();
	void UpdateRangeIndicator();
	void UpdateAimAndRecoil(float DeltaTime, AActor* AimTarget);

protected:
	UPROPERTY(Transient)
	UMaterialInstanceDynamic* RangeIndicatorMID = nullptr;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* ShieldMID = nullptr;

	float ShieldVisualAlpha = 0.f;
	bool bAlertRangeVisual = false;
	float CurrentTurretYaw = 0.f;
	float CurrentTurretPitch = 0.f;
	float CurrentRecoilOffset = 0.f;
	UPROPERTY(ReplicatedUsing = OnRep_Health, BlueprintReadOnly, Category = "Turret")
	float CurrentHP = 1200.f;

	UPROPERTY(ReplicatedUsing = OnRep_Destroyed, BlueprintReadOnly, Category = "Turret")
	bool bIsDestroyed = false;

	float AttackCooldown = 0.f;
};
