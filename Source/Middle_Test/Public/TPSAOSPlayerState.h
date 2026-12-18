#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "ArmoryTypes.h"
#include "TPSAOSTypes.h"
#include "TPSAOSPlayerState.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnArmoryResult, bool, bSuccess, const FString&, Message);

UCLASS()
class MIDDLE_TEST_API ATPSAOSPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	ATPSAOSPlayerState();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaTime) override;

public:
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match")
	ETeamType Team = ETeamType::None;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match")
	int32 Kills = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match")
	int32 Deaths = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match")
	int32 Assists = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match")
	float RespawnTimeRemaining = 0.f;

	UFUNCTION(BlueprintCallable, Category = "Match")
	void SetTeam(ETeamType NewTeam) { Team = NewTeam; }

	void AddKill() { Kills++; }
	void AddDeath() { Deaths++; CurrentKillStreak = 0; MultiKillCount = 0; CancelMedkitChannel(); }
	void AddAssist() { Assists++; }

	/** Kill streak (resets on death) & time-windowed multi-kill */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|Streak")
	int32 CurrentKillStreak = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Match|Streak")
	int32 MultiKillCount = 0;

	float LastPlayerKillTime = -100.f;

	// =========================================================================
	// Credit Economy, Persistent Purchased Loadout & 4-Slot Consumable Inventory
	// =========================================================================
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Armory|Economy")
	int32 Credits = 500;

	UPROPERTY(ReplicatedUsing = OnRep_EquippedWeapons, BlueprintReadOnly, Category = "Armory|Loadout")
	FName EquippedPrimaryItemId = NAME_None;

	UPROPERTY(ReplicatedUsing = OnRep_EquippedWeapons, BlueprintReadOnly, Category = "Armory|Loadout")
	FName EquippedSecondaryItemId = TEXT("W_PST_STD");

	/** Weapons purchased during the current match (can be freely equipped / unequipped in Supply Zone) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Armory|Loadout")
	TArray<FName> OwnedWeaponIds;

	bool OwnsWeapon(FName ItemId) const;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Armory|Inventory")
	TArray<FConsumableSlotData> ConsumableSlots;

	/** Temporary Shield Battery buffer (40 HP for 15s, independent of Barrier Robot buff) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Armory|Consumables")
	float TempBatteryShield = 0.f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Armory|Consumables")
	float TempBatteryShieldRemaining = 0.f;

	/** Active Medkit channel progress (> 0 while channeling 2.0s heal) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Armory|Consumables")
	float MedkitUseRemaining = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Armory|Consumables")
	float MedkitUseDuration = 2.0f;

	UPROPERTY(BlueprintAssignable, Category = "Armory|Events")
	FOnArmoryResult OnArmoryResult;

	/** Server-authoritative economy & inventory operations */
	void AddCredits(int32 Amount);
	bool SpendCredits(int32 Amount);
	void ResetEconomyForMatch(int32 StartingCredits);
	void ApplyOwnedWeaponsToPawn(class ATPS_Player* Pawn) const;
	float AbsorbTempBatteryShieldDamage(float IncomingDamage);
	void CancelMedkitChannel();
	bool IsChannelingMedkit() const { return MedkitUseRemaining > 0.f; }
	int32 GetConsumableCount(EConsumableType Type) const;

	UFUNCTION(Server, Reliable)
	void Server_RequestArmoryPurchase(FName ItemId);

	UFUNCTION(Server, Reliable)
	void Server_RequestArmorySell(int32 WeaponSlot);

	UFUNCTION(Server, Reliable)
	void Server_UseConsumableSlot(int32 SlotIndex);

	UFUNCTION(Client, Reliable)
	void Client_NotifyArmoryResult(bool bSuccess, const FString& Message);

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_PlayConsumableFeedback(FVector_NetQuantize Location, bool bIsShield, bool bCompleted, bool bCancelled);

protected:
	UFUNCTION()
	void OnRep_EquippedWeapons();

	float LastArmoryTxServerTime = -10.f;
	float LastConsumableUseServerTime = -10.f;
	int32 ActiveMedkitSlotIndex = -1;
	TArray<TWeakObjectPtr<class ATacticalConsumableActor>> ActiveReconSensors;
};
