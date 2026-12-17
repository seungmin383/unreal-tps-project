#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TPSAOSTypes.h"
#include "TeamInterface.h"
#include "ProductionCore.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCoreHealthChanged, float, CurrentHP, float, MaxHP);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCoreImmunityChanged, bool, bIsImmune);

UCLASS()
class MIDDLE_TEST_API AProductionCore : public AActor, public ITeamInterface
{
	GENERATED_BODY()

public:
	AProductionCore();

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

	UFUNCTION(BlueprintCallable, Category = "Core")
	void SetTeam(ETeamType NewTeam) { Team = NewTeam; UpdateStatusText(); }

	UFUNCTION(BlueprintCallable, Category = "Core")
	void SetImmune(bool bNewImmune);

	UFUNCTION(BlueprintPure, Category = "Core")
	bool IsImmune() const { return bIsImmune; }

	UFUNCTION(BlueprintPure, Category = "Core")
	float GetCurrentHP() const { return CurrentHP; }

	UFUNCTION(BlueprintPure, Category = "Core")
	float GetMaxHP() const { return MaxHP; }

	UFUNCTION(BlueprintPure, Category = "Core")
	float GetHealthRatio() const { return (MaxHP > 0.f) ? (CurrentHP / MaxHP) : 0.f; }

	UFUNCTION(BlueprintPure, Category = "Core")
	bool IsDestroyed() const { return bIsDestroyed; }

	UFUNCTION(BlueprintPure, Category = "Core|SupplyZone")
	float GetSupplyZoneRadius() const { return FMath::Max(ShieldRadius, BaseHealRadius); }

	UFUNCTION(BlueprintPure, Category = "Core|SupplyZone")
	bool IsActorInSupplyZone(const AActor* Actor) const
	{
		if (Actor == nullptr || bIsDestroyed) return false;
		return FVector::DistSquared2D(GetActorLocation(), Actor->GetActorLocation()) <= FMath::Square(GetSupplyZoneRadius());
	}

	UFUNCTION(BlueprintPure, Category = "Core|Cinematic")
	FVector GetLastHitImpactPoint() const;

	void TriggerCinematicOverloadVisual(float Intensity, const FVector& ImpactPos);
	void TriggerCinematicExplosionVisual();

public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UStaticMeshComponent* CoreMesh = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UTextRenderComponent* StatusText = nullptr;

	/** Hexagonal energy shield dome displayed while Core is immune (until required turrets are destroyed) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UStaticMeshComponent* ImmunityShieldMesh = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Core|Shield")
	UMaterialInterface* ShieldMaterial = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Core|Shield")
	float ShieldRadius = 560.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Core|Shield")
	float ShieldIdleOpacity = 0.42f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Core|Shield")
	float ShieldIdleEmissive = 2.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Core")
	ETeamType Team = ETeamType::Blue;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Core|Stats")
	float MaxHP = 1800.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Core|Stats")
	float PlayerDamageMultiplier = 0.35f;

	/** Base healing zone around friendly core */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Core|BaseHeal")
	float BaseHealRadius = 900.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Core|BaseHeal")
	float BaseHealPerSecond = 40.f;

	UPROPERTY(BlueprintAssignable, Category = "Core|Events")
	FOnCoreHealthChanged OnHealthChanged;

	UPROPERTY(BlueprintAssignable, Category = "Core|Events")
	FOnCoreImmunityChanged OnImmunityChanged;

protected:
	UFUNCTION()
	void OnRep_Health();

	UFUNCTION()
	void OnRep_Immune();

	UFUNCTION()
	void OnRep_Destroyed();

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_OnImmuneHit();

	void UpdateStatusText();
	void EnsureShieldSetup();
	void UpdateShieldVisual(float DeltaTime);

protected:
	UPROPERTY(Transient)
	UMaterialInstanceDynamic* ShieldMID = nullptr;

	float ShieldFadeAlpha = 1.f;
	float ShieldHitFlash = 0.f;
	UPROPERTY(ReplicatedUsing = OnRep_Health, BlueprintReadOnly, Category = "Core")
	float CurrentHP = 1800.f;

	UPROPERTY(ReplicatedUsing = OnRep_Immune, BlueprintReadOnly, Category = "Core")
	bool bIsImmune = true;

	UPROPERTY(ReplicatedUsing = OnRep_Destroyed, BlueprintReadOnly, Category = "Core")
	bool bIsDestroyed = false;

	FVector LastHitImpactPoint = FVector::ZeroVector;
	bool bHasValidLastImpact = false;
	bool bCinematicExplodedVisual = false;
};
