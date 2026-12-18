#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ArmoryTypes.h"
#include "TeamInterface.h"
#include "TacticalConsumableActor.generated.h"

class UPointLightComponent;
class USphereComponent;
class UStaticMeshComponent;

/**
 * Replicated world actor for thrown/deployed tactical consumables:
 * Frag Grenade, Smoke Grenade, EMP Grenade, and destructible Recon Sensor.
 */
UCLASS()
class MIDDLE_TEST_API ATacticalConsumableActor : public AActor, public ITeamInterface
{
	GENERATED_BODY()

public:
	ATacticalConsumableActor();

	virtual ETeamType GetTeam_Implementation() const override { return OwnerTeam; }
	virtual bool IsAlive_Implementation() const override { return (ConsumableType == EConsumableType::ReconSensor) ? (SensorHP > 0.f) : !bEffectDeployed; }

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent,
	                         class AController* EventInstigator, AActor* DamageCauser) override;

	void InitConsumable(EConsumableType InType, ETeamType InTeam, AController* InInstigator,
	                    const FVector& InThrowVelocity, float InEffectValue, float InDuration);

	UFUNCTION(BlueprintPure, Category = "Consumable")
	EConsumableType GetConsumableType() const { return ConsumableType; }

	UFUNCTION(BlueprintPure, Category = "Consumable")
	ETeamType GetOwnerTeam() const { return OwnerTeam; }

	UFUNCTION(BlueprintPure, Category = "Consumable")
	bool IsSmokeActive() const { return ConsumableType == EConsumableType::SmokeGrenade && bEffectDeployed; }

	UFUNCTION(BlueprintPure, Category = "Consumable")
	bool IsReconActive() const { return ConsumableType == EConsumableType::ReconSensor && bEffectDeployed && SensorHP > 0.f; }

	UFUNCTION(BlueprintPure, Category = "Consumable")
	float GetEffectRadius() const { return EffectValue; }

	/** Utility: checks if a line of sight segment intersects any active Smoke Grenade cloud in the world */
	static bool IsSightBlockedBySmoke(const UWorld* World, const FVector& Start, const FVector& End);

protected:
	void SetupVisualForType();
	void DeployEffectServer();

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_OnThrown(FVector_NetQuantize Location);

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_OnBounce(FVector_NetQuantize Location, float SpeedRatio);

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_OnEffectDeployed(FVector_NetQuantize Location);

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_OnSensorDestroyed(FVector_NetQuantize Location);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	USphereComponent* CollisionSphere = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UStaticMeshComponent* ItemMesh = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UStaticMeshComponent* SmokeCloudOuter = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UStaticMeshComponent* SmokeCloudInner = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UStaticMeshComponent* SmokePuffA = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UStaticMeshComponent* SmokePuffB = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UStaticMeshComponent* SmokePuffC = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UStaticMeshComponent* EffectDomeMesh = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UStaticMeshComponent* ShockwaveRingMesh = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UPointLightComponent* BeaconLight = nullptr;

	UPROPERTY(Transient)
	class UMaterialInstanceDynamic* SmokeMID = nullptr;

	UPROPERTY(Transient)
	class UMaterialInstanceDynamic* EffectDomeMID = nullptr;

	UPROPERTY(Transient)
	class UMaterialInstanceDynamic* ShockwaveRingMID = nullptr;

	UPROPERTY(ReplicatedUsing = OnRep_ConsumableType)
	EConsumableType ConsumableType = EConsumableType::None;

	UPROPERTY(Replicated)
	ETeamType OwnerTeam = ETeamType::None;

	UPROPERTY(Replicated)
	bool bEffectDeployed = false;

	UPROPERTY(Replicated)
	float EffectValue = 460.f;

	UPROPERTY(Replicated)
	float EffectDuration = 10.f;

	UPROPERTY(Replicated)
	float SensorHP = 40.f;

	UFUNCTION()
	void OnRep_ConsumableType();

	FVector ProjectileVelocity = FVector::ZeroVector;
	bool bProjectileGrounded = false;
	float FuseElapsed = 0.f;
	float FuseDelay = 1.2f;
	float DeployedElapsed = 0.f;
	float LastBounceSoundTime = -10.f;
	float NextSmokePuffTime = 0.f;
	float NextReconPingTime = 2.8f;
	float ReconPulseElapsed = 0.f;
	float ShockwaveBaseRadius = 100.f;
	float FlashLightDecay = 0.f;
	TWeakObjectPtr<AController> InstigatorController;
};
