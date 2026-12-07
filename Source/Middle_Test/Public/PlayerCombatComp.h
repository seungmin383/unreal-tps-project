#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TPSAOSTypes.h"
#include "PlayerCombatComp.generated.h"

class ACharacter;
class UCameraComponent;
class UParticleSystem;
class UPlayerMovementComp;
class UPlayerStatComp;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnWeaponSwitched, int32, SlotIndex, const FWeaponData&, WeaponData);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnAmmoChanged, int32, SlotIndex, int32, CurrentAmmo, int32, MaxAmmo);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnReloadStateChanged, bool, bIsReloading);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnHitMarker, float, DamageDealt, bool, bIsHeadshot);

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class MIDDLE_TEST_API UPlayerCombatComp : public UActorComponent
{
	GENERATED_BODY()

public:
	UPlayerCombatComp();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

public:
	/** 3 weapon slots: [0]=Primary Firearm, [1]=Secondary Firearm, [2]=Melee */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Weapons")
	TArray<FWeaponData> WeaponSlots;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Damage")
	float HeadshotMultiplier = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Effects")
	UParticleSystem* ImpactEffect = nullptr;

	UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
	FOnWeaponSwitched OnWeaponSwitched;

	UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
	FOnAmmoChanged OnAmmoChanged;

	UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
	FOnReloadStateChanged OnReloadStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "Combat|Events")
	FOnHitMarker OnHitMarker;

public:
	void InitCombatReferences(UCameraComponent* InCamera, UStaticMeshComponent* InWeaponMesh);

	UFUNCTION(BlueprintCallable, Category = "Combat")
	void StartFire();

	UFUNCTION(BlueprintCallable, Category = "Combat")
	void StopFire();

	/** AI/Bot firing helper: fires active weapon from explicit world eye position and aim direction */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void FireAtDirection(const FVector& TraceStart, const FVector& TraceDir);

	UFUNCTION(BlueprintCallable, Category = "Combat")
	void StartReload();

	UFUNCTION(BlueprintCallable, Category = "Combat")
	void SwitchWeaponSlot(int32 NewSlotIndex);

	UFUNCTION(BlueprintCallable, Category = "Combat")
	void RefillAllAmmo();

	UFUNCTION(BlueprintPure, Category = "Combat")
	int32 GetActiveSlotIndex() const { return ActiveSlotIndex; }

	UFUNCTION(BlueprintPure, Category = "Combat")
	FWeaponData GetActiveWeaponData() const;

	UFUNCTION(BlueprintPure, Category = "Combat")
	int32 GetCurrentAmmo() const;

	UFUNCTION(BlueprintPure, Category = "Combat")
	int32 GetMaxAmmo() const;

	UFUNCTION(BlueprintPure, Category = "Combat")
	bool IsReloading() const { return bIsReloading; }

	UFUNCTION(BlueprintPure, Category = "Combat")
	bool UsesSniperScope() const;

	UFUNCTION(BlueprintPure, Category = "Combat")
	float GetCurrentAimFOV() const;

	float GetEffectiveFireInterval(const FWeaponData& Weapon) const;

protected:
	void FireOnce();

	UFUNCTION(Server, Reliable)
	void Server_PerformFire(FVector_NetQuantize TraceStart, FVector_NetQuantizeNormal TraceDir);

	UFUNCTION(Server, Reliable)
	void Server_StartReload();

	UFUNCTION(Server, Reliable)
	void Server_SwitchWeaponSlot(int32 NewSlotIndex);

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_PlayFireVisuals(FVector_NetQuantize HitLocation, bool bDidHit);

	UFUNCTION(Client, Unreliable)
	void Client_NotifyHitMarker(float DamageDealt, bool bIsHeadshot);

	void ExecuteHitscanFire(const FWeaponData& Weapon, const FVector& Start, const FVector& Dir);
	void ExecuteMeleeAttack(const FWeaponData& Weapon, const FVector& Start, const FVector& Dir);
	float ComputeFalloffDamage(const FWeaponData& Weapon, float Distance, float RawDamage) const;
	void FinishReload();
	void ApplyActiveWeaponMesh();

	UFUNCTION()
	void OnRep_ActiveSlotIndex();

	UFUNCTION()
	void OnRep_SlotAmmo();

	UFUNCTION()
	void OnRep_IsReloading();

protected:
	UPROPERTY(ReplicatedUsing = OnRep_ActiveSlotIndex)
	int32 ActiveSlotIndex = 0;

	UPROPERTY(ReplicatedUsing = OnRep_SlotAmmo)
	TArray<int32> SlotAmmo;

	UPROPERTY(ReplicatedUsing = OnRep_IsReloading)
	bool bIsReloading = false;

	bool bIsFiringHeld = false;
	float LastFireServerTime = -10.f;

	FTimerHandle AutoFireTimerHandle;
	FTimerHandle ReloadTimerHandle;

	UPROPERTY()
	ACharacter* OwnerCharacter = nullptr;

	UPROPERTY()
	UCameraComponent* OwnerCamera = nullptr;

	UPROPERTY()
	UStaticMeshComponent* OwnerWeaponMesh = nullptr;

	UPROPERTY()
	UPlayerStatComp* OwnerStatComp = nullptr;

	UPROPERTY()
	UPlayerMovementComp* OwnerMoveComp = nullptr;
};
