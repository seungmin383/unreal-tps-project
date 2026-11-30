#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TPSAOSTypes.h"
#include "TeamInterface.h"
#include "ProductionCore.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCoreHealthChanged, float, CurrentHP, float, MaxHP);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCoreImmunityChanged, bool, bIsImmune);

UCLASS()
class MIDDLE_TEST_API AProductionCore : public AActor, public ITeamInterface
{
	GENERATED_BODY()

public:
	AProductionCore();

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

public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UStaticMeshComponent* CoreMesh = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UTextRenderComponent* StatusText = nullptr;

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

	void UpdateStatusText();

protected:
	UPROPERTY(ReplicatedUsing = OnRep_Health, BlueprintReadOnly, Category = "Core")
	float CurrentHP = 1800.f;

	UPROPERTY(ReplicatedUsing = OnRep_Immune, BlueprintReadOnly, Category = "Core")
	bool bIsImmune = true;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Core")
	bool bIsDestroyed = false;
};
