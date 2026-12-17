#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ArmoryTypes.h"
#include "TacticalConsumableActor.generated.h"

class UPointLightComponent;
class USphereComponent;
class UStaticMeshComponent;

/**
 * Replicated world actor for thrown/deployed tactical consumables:
 * Frag Grenade, Smoke Grenade, EMP Grenade, and destructible Recon Sensor.
 */
UCLASS()
class MIDDLE_TEST_API ATacticalConsumableActor : public AActor
{
	GENERATED_BODY()

public:
	ATacticalConsumableActor();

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
	UPointLightComponent* BeaconLight = nullptr;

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
	TWeakObjectPtr<AController> InstigatorController;
};
