#include "TPSAOSPlayerState.h"

#include "ArmoryCatalog.h"
#include "Camera/CameraComponent.h"
#include "Net/UnrealNetwork.h"
#include "PlayerCombatComp.h"
#include "PlayerStatComp.h"
#include "TPSAOSFeel.h"
#include "TPSAOSGameState.h"
#include "TPS_Player.h"
#include "TacticalConsumableActor.h"

ATPSAOSPlayerState::ATPSAOSPlayerState()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	ConsumableSlots.SetNum(4);
	OwnedWeaponIds.Add(TEXT("W_PST_STD"));
}

void ATPSAOSPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATPSAOSPlayerState, Team);
	DOREPLIFETIME(ATPSAOSPlayerState, Kills);
	DOREPLIFETIME(ATPSAOSPlayerState, Deaths);
	DOREPLIFETIME(ATPSAOSPlayerState, Assists);
	DOREPLIFETIME(ATPSAOSPlayerState, RespawnTimeRemaining);
	DOREPLIFETIME(ATPSAOSPlayerState, CurrentKillStreak);
	DOREPLIFETIME(ATPSAOSPlayerState, Credits);
	DOREPLIFETIME(ATPSAOSPlayerState, EquippedPrimaryItemId);
	DOREPLIFETIME(ATPSAOSPlayerState, EquippedSecondaryItemId);
	DOREPLIFETIME(ATPSAOSPlayerState, OwnedWeaponIds);
	DOREPLIFETIME(ATPSAOSPlayerState, ConsumableSlots);
	DOREPLIFETIME(ATPSAOSPlayerState, TempBatteryShield);
	DOREPLIFETIME(ATPSAOSPlayerState, TempBatteryShieldRemaining);
	DOREPLIFETIME(ATPSAOSPlayerState, MedkitUseRemaining);
}

void ATPSAOSPlayerState::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!HasAuthority())
	{
		return;
	}

	// Temporary Shield Battery decay (15s duration)
	if (TempBatteryShieldRemaining > 0.f)
	{
		TempBatteryShieldRemaining = FMath::Max(0.f, TempBatteryShieldRemaining - DeltaTime);
		if (TempBatteryShieldRemaining <= 0.f)
		{
			TempBatteryShield = 0.f;
		}
	}

	// Active Medkit 2.0s channel completion
	if (MedkitUseRemaining > 0.f)
	{
		ATPS_Player* OwnerPawn = Cast<ATPS_Player>(GetPawn());
		const ATPSAOSGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATPSAOSGameState>() : nullptr;
		if (OwnerPawn == nullptr || !OwnerPawn->IsAlive_Implementation() || (GS != nullptr && GS->IsCombatDisabled()))
		{
			CancelMedkitChannel();
			return;
		}

		MedkitUseRemaining = FMath::Max(0.f, MedkitUseRemaining - DeltaTime);
		if (MedkitUseRemaining <= 0.f)
		{
			// Deduct 1 Medkit & heal 30% MaxHP
			if (ConsumableSlots.IsValidIndex(ActiveMedkitSlotIndex) &&
				ConsumableSlots[ActiveMedkitSlotIndex].Type == EConsumableType::Medkit &&
				ConsumableSlots[ActiveMedkitSlotIndex].Count > 0)
			{
				ConsumableSlots[ActiveMedkitSlotIndex].Count--;
				if (ConsumableSlots[ActiveMedkitSlotIndex].Count <= 0)
				{
					ConsumableSlots[ActiveMedkitSlotIndex] = FConsumableSlotData();
				}
				if (OwnerPawn->playerStatComponent != nullptr)
				{
					const float HealAmt = OwnerPawn->playerStatComponent->GetMaxHP() * 0.30f;
					OwnerPawn->playerStatComponent->Heal(HealAmt);
				}
				Multicast_PlayConsumableFeedback(OwnerPawn->GetActorLocation(), false, true, false);
				Client_NotifyArmoryResult(true, TEXT("MEDKIT APPLIED (+30% HP)"));
			}
			ActiveMedkitSlotIndex = -1;
		}
	}
}

void ATPSAOSPlayerState::AddCredits(int32 Amount)
{
	if (!HasAuthority() || Amount <= 0) return;
	Credits = FMath::Clamp(Credits + Amount, 0, 99999);
}

bool ATPSAOSPlayerState::SpendCredits(int32 Amount)
{
	if (!HasAuthority() || Amount < 0 || Credits < Amount) return false;
	Credits -= Amount;
	return true;
}

void ATPSAOSPlayerState::ResetEconomyForMatch(int32 StartingCredits)
{
	if (!HasAuthority()) return;
	Credits = FMath::Max(0, StartingCredits);
	EquippedPrimaryItemId = FArmoryCatalog::GetDefaultWeaponIdForSlot(0);
	EquippedSecondaryItemId = FArmoryCatalog::GetDefaultWeaponIdForSlot(1);
	OwnedWeaponIds.Reset();
	if (!EquippedPrimaryItemId.IsNone())   OwnedWeaponIds.Add(EquippedPrimaryItemId);
	if (!EquippedSecondaryItemId.IsNone()) OwnedWeaponIds.Add(EquippedSecondaryItemId);
	ConsumableSlots.SetNum(4);
	for (FConsumableSlotData& S : ConsumableSlots)
	{
		S = FConsumableSlotData();
	}
	TempBatteryShield = 0.f;
	TempBatteryShieldRemaining = 0.f;
	CancelMedkitChannel();

	if (ATPS_Player* P = Cast<ATPS_Player>(GetPawn()))
	{
		ApplyOwnedWeaponsToPawn(P);
	}
}

void ATPSAOSPlayerState::ApplyOwnedWeaponsToPawn(ATPS_Player* Pawn) const
{
	if (Pawn == nullptr || Pawn->playerCombatComponent == nullptr) return;
	auto ApplyItem = [&](int32 SlotIdx, FName ItemId)
	{
		if (ItemId.IsNone())
		{
			FWeaponData EmptyWep = FWeaponData::MakeDefault(EWeaponType::AssaultRifle);
			EmptyWep.WeaponName = FText::FromString(TEXT("주무기 없음"));
			EmptyWep.BaseDamage = 0.f;
			EmptyWep.MaxAmmo = 0;
			EmptyWep.WeaponMesh = nullptr;
			Pawn->playerCombatComponent->EquipArmoryWeapon(SlotIdx, EmptyWep);
			return;
		}
		if (const FArmoryCatalogItem* Item = FArmoryCatalog::FindItemById(ItemId))
		{
			FWeaponData W = Item->WeaponStats;
			if (!Item->MeshPath.IsEmpty())
			{
				W.WeaponMesh = LoadObject<UStaticMesh>(nullptr, *Item->MeshPath);
			}
			else
			{
				W.WeaponMesh = nullptr;
			}
			Pawn->playerCombatComponent->EquipArmoryWeapon(SlotIdx, W);
		}
	};
	ApplyItem(0, EquippedPrimaryItemId);
	ApplyItem(1, EquippedSecondaryItemId);
}

void ATPSAOSPlayerState::OnRep_EquippedWeapons()
{
	if (ATPS_Player* P = Cast<ATPS_Player>(GetPawn()))
	{
		ApplyOwnedWeaponsToPawn(P);
	}
}

float ATPSAOSPlayerState::AbsorbTempBatteryShieldDamage(float IncomingDamage)
{
	if (!HasAuthority() || IncomingDamage <= 0.f || TempBatteryShield <= 0.f)
	{
		return IncomingDamage;
	}
	const float Absorbed = FMath::Min(TempBatteryShield, IncomingDamage);
	TempBatteryShield -= Absorbed;
	if (TempBatteryShield <= 0.f)
	{
		TempBatteryShield = 0.f;
		TempBatteryShieldRemaining = 0.f;
	}
	return IncomingDamage - Absorbed;
}

void ATPSAOSPlayerState::CancelMedkitChannel()
{
	if (MedkitUseRemaining > 0.f)
	{
		MedkitUseRemaining = 0.f;
		ActiveMedkitSlotIndex = -1;
		if (HasAuthority())
		{
			if (const APawn* OwnerPawn = GetPawn())
			{
				Multicast_PlayConsumableFeedback(OwnerPawn->GetActorLocation(), false, false, true);
			}
		}
	}
}

bool ATPSAOSPlayerState::OwnsWeapon(FName ItemId) const
{
	if (ItemId.IsNone())
	{
		return false;
	}
	const FName Def0 = FArmoryCatalog::GetDefaultWeaponIdForSlot(0);
	const FName Def1 = FArmoryCatalog::GetDefaultWeaponIdForSlot(1);
	if ((!Def0.IsNone() && ItemId == Def0) || (!Def1.IsNone() && ItemId == Def1))
	{
		return true;
	}
	return OwnedWeaponIds.Contains(ItemId);
}

int32 ATPSAOSPlayerState::GetConsumableCount(EConsumableType Type) const
{
	int32 Total = 0;
	for (const FConsumableSlotData& S : ConsumableSlots)
	{
		if (S.Type == Type && S.Count > 0)
		{
			Total += S.Count;
		}
	}
	return Total;
}

void ATPSAOSPlayerState::Server_RequestArmoryPurchase_Implementation(FName ItemId)
{
	UWorld* World = GetWorld();
	if (World == nullptr) return;

	// Anti-spam rapid click guard
	const float Now = World->GetTimeSeconds();
	if ((Now - LastArmoryTxServerTime) < 0.14f)
	{
		return;
	}
	LastArmoryTxServerTime = Now;

	const ATPSAOSGameState* GS = World->GetGameState<ATPSAOSGameState>();
	if (GS == nullptr || GS->MatchPhase != EMatchPhase::InProgress || GS->bEndCinematicActive)
	{
		Client_NotifyArmoryResult(false, TEXT("PURCHASE UNAVAILABLE"));
		return;
	}

	ATPS_Player* Pawn = Cast<ATPS_Player>(GetPawn());
	if (Pawn == nullptr || !Pawn->IsAlive_Implementation())
	{
		Client_NotifyArmoryResult(false, TEXT("PURCHASE UNAVAILABLE"));
		return;
	}

	if (!GS->IsPlayerInFriendlySupplyZone(Pawn))
	{
		Client_NotifyArmoryResult(false, TEXT("OUTSIDE SUPPLY ZONE"));
		return;
	}

	const FArmoryCatalogItem* Item = FArmoryCatalog::FindItemById(ItemId);
	if (Item == nullptr || !Item->bPurchasable)
	{
		Client_NotifyArmoryResult(false, TEXT("PURCHASE UNAVAILABLE"));
		return;
	}

	// Weapon Purchase / Equip / Unequip Transaction
	if (Item->Category == EArmoryCategory::PrimaryWeapon || Item->Category == EArmoryCategory::SecondaryWeapon)
	{
		const int32 TargetSlot = (Item->CompatibleSlot == 1) ? 1 : 0;
		FName& CurrentSlotId = (TargetSlot == 1) ? EquippedSecondaryItemId : EquippedPrimaryItemId;
		const FName DefaultSlotId = FArmoryCatalog::GetDefaultWeaponIdForSlot(TargetSlot);

		// 1) Already equipped -> Unequip back to standard issue (keeping ownership!)
		if (CurrentSlotId == Item->ItemId)
		{
			if (Item->ItemId == DefaultSlotId)
			{
				Client_NotifyArmoryResult(false, TEXT("ALREADY EQUIPPED"));
				return;
			}
			CurrentSlotId = DefaultSlotId;
			ApplyOwnedWeaponsToPawn(Pawn);
			Client_NotifyArmoryResult(true, FString::Printf(TEXT("장착 해제 // %s"), *Item->DisplayName));
			return;
		}

		// 2) Already owned -> Equip immediately for 0 CR!
		if (OwnsWeapon(Item->ItemId))
		{
			CurrentSlotId = Item->ItemId;
			ApplyOwnedWeaponsToPawn(Pawn);
			if (Pawn->playerCombatComponent != nullptr)
			{
				Pawn->playerCombatComponent->SwitchWeaponSlot(TargetSlot);
			}
			Client_NotifyArmoryResult(true, FString::Printf(TEXT("장착 완료 // %s"), *Item->DisplayName));
			return;
		}

		// 3) New purchase -> deduct full price, add to OwnedWeaponIds, and equip
		if (Item->Price > 0 && Credits < Item->Price)
		{
			Client_NotifyArmoryResult(false, TEXT("크레딧이 부족합니다"));
			return;
		}

		Credits = FMath::Clamp(Credits - Item->Price, 0, 99999);
		OwnedWeaponIds.AddUnique(Item->ItemId);
		CurrentSlotId = Item->ItemId;
		ApplyOwnedWeaponsToPawn(Pawn);
		if (Pawn->playerCombatComponent != nullptr)
		{
			Pawn->playerCombatComponent->SwitchWeaponSlot(TargetSlot);
		}
		Client_NotifyArmoryResult(true, FString::Printf(TEXT("구매 완료 // %s"), *Item->DisplayName));
		return;
	}

	// Consumable Purchase Transaction
	if (Item->Category == EArmoryCategory::Consumable)
	{
		if (Credits < Item->Price)
		{
			Client_NotifyArmoryResult(false, TEXT("INSUFFICIENT CREDIT"));
			return;
		}

		if (ConsumableSlots.Num() < 4)
		{
			ConsumableSlots.SetNum(4);
		}

		const int32 ExistingCount = GetConsumableCount(Item->ConsumableType);
		if (ExistingCount >= Item->MaxStack)
		{
			Client_NotifyArmoryResult(false, TEXT("MAXIMUM QUANTITY"));
			return;
		}

		// Stack into existing slot of same type, or first empty slot
		int32 TargetSlotIdx = -1;
		for (int32 i = 0; i < 4; ++i)
		{
			if (ConsumableSlots[i].Type == Item->ConsumableType && ConsumableSlots[i].Count > 0)
			{
				TargetSlotIdx = i;
				break;
			}
		}
		if (TargetSlotIdx < 0)
		{
			for (int32 i = 0; i < 4; ++i)
			{
				if (ConsumableSlots[i].IsEmpty())
				{
					TargetSlotIdx = i;
					break;
				}
			}
		}

		if (TargetSlotIdx < 0)
		{
			Client_NotifyArmoryResult(false, TEXT("INVENTORY FULL"));
			return;
		}

		Credits -= Item->Price;
		ConsumableSlots[TargetSlotIdx].Type = Item->ConsumableType;
		ConsumableSlots[TargetSlotIdx].Count++;
		Client_NotifyArmoryResult(true, FString::Printf(TEXT("구매 완료 // %s"), *Item->DisplayName));
	}
}

void ATPSAOSPlayerState::Server_RequestArmorySell_Implementation(int32 WeaponSlot)
{
	UWorld* World = GetWorld();
	if (World == nullptr) return;
	const ATPSAOSGameState* GS = World->GetGameState<ATPSAOSGameState>();
	ATPS_Player* Pawn = Cast<ATPS_Player>(GetPawn());
	if (GS == nullptr || GS->MatchPhase != EMatchPhase::InProgress || Pawn == nullptr || !Pawn->IsAlive_Implementation())
	{
		Client_NotifyArmoryResult(false, TEXT("PURCHASE UNAVAILABLE"));
		return;
	}
	if (!GS->IsPlayerInFriendlySupplyZone(Pawn))
	{
		Client_NotifyArmoryResult(false, TEXT("OUTSIDE SUPPLY ZONE"));
		return;
	}

	const int32 SlotIdx = (WeaponSlot == 1) ? 1 : 0;
	FName& CurrentSlotId = (SlotIdx == 1) ? EquippedSecondaryItemId : EquippedPrimaryItemId;
	const FName DefaultId = FArmoryCatalog::GetDefaultWeaponIdForSlot(SlotIdx);
	if (CurrentSlotId == DefaultId)
	{
		Client_NotifyArmoryResult(false, TEXT("CANNOT SELL STANDARD ISSUE"));
		return;
	}

	int32 Refund = 0;
	if (const FArmoryCatalogItem* Existing = FArmoryCatalog::FindItemById(CurrentSlotId))
	{
		Refund = Existing->GetSellValue();
	}

	OwnedWeaponIds.Remove(CurrentSlotId);
	CurrentSlotId = DefaultId;
	AddCredits(Refund);
	ApplyOwnedWeaponsToPawn(Pawn);
	Client_NotifyArmoryResult(true, FString::Printf(TEXT("SOLD WEAPON (+%d CR)"), Refund));
}

void ATPSAOSPlayerState::Server_UseConsumableSlot_Implementation(int32 SlotIndex)
{
	UWorld* World = GetWorld();
	if (World == nullptr || !ConsumableSlots.IsValidIndex(SlotIndex)) return;

	const float Now = World->GetTimeSeconds();
	if ((Now - LastConsumableUseServerTime) < 0.35f || IsChannelingMedkit())
	{
		return;
	}

	const ATPSAOSGameState* GS = World->GetGameState<ATPSAOSGameState>();
	ATPS_Player* Pawn = Cast<ATPS_Player>(GetPawn());
	if (GS == nullptr || GS->IsCombatDisabled() || Pawn == nullptr || !Pawn->IsAlive_Implementation())
	{
		return;
	}

	FConsumableSlotData& Slot = ConsumableSlots[SlotIndex];
	if (Slot.IsEmpty()) return;

	const FArmoryCatalogItem* Item = FArmoryCatalog::FindConsumableItem(Slot.Type);
	if (Item == nullptr) return;

	// 1. Medkit: 2.0s channel, cannot use at full HP, deducted ONLY upon completion!
	if (Slot.Type == EConsumableType::Medkit)
	{
		if (Pawn->playerStatComponent == nullptr || Pawn->playerStatComponent->GetCurrentHP() >= Pawn->playerStatComponent->GetMaxHP() - 0.5f)
		{
			Client_NotifyArmoryResult(false, TEXT("HP ALREADY FULL"));
			return;
		}
		LastConsumableUseServerTime = Now;
		MedkitUseDuration = FMath::Max(0.5f, Item->UseTime);
		MedkitUseRemaining = MedkitUseDuration;
		ActiveMedkitSlotIndex = SlotIndex;
		Multicast_PlayConsumableFeedback(Pawn->GetActorLocation(), false, false, false);
		return;
	}

	// 2. Shield Battery: 40 temporary shield for 15s (non-stacking)
	if (Slot.Type == EConsumableType::ShieldBattery)
	{
		if (TempBatteryShieldRemaining > 0.f && TempBatteryShield >= Item->EffectValue - 0.5f)
		{
			Client_NotifyArmoryResult(false, TEXT("SHIELD BATTERY ACTIVE"));
			return;
		}
		LastConsumableUseServerTime = Now;
		Slot.Count--;
		if (Slot.Count <= 0) Slot = FConsumableSlotData();
		TempBatteryShield = Item->EffectValue;
		TempBatteryShieldRemaining = Item->Duration;
		Multicast_PlayConsumableFeedback(Pawn->GetActorLocation(), true, true, false);
		Client_NotifyArmoryResult(true, TEXT("SHIELD BATTERY ACTIVATED (+40)"));
		return;
	}

	// 3. Frag / Smoke / EMP Grenade throw
	if (Slot.Type == EConsumableType::FragGrenade || Slot.Type == EConsumableType::SmokeGrenade || Slot.Type == EConsumableType::EMPGrenade)
	{
		LastConsumableUseServerTime = Now;
		const EConsumableType UsedType = Slot.Type;
		Slot.Count--;
		if (Slot.Count <= 0) Slot = FConsumableSlotData();

		FVector AimDir = Pawn->GetActorForwardVector();
		if (const AController* Ctrl = Pawn->GetController())
		{
			AimDir = Ctrl->GetControlRotation().Vector();
		}
		const FVector SpawnLoc = Pawn->GetActorLocation() + FVector(0.f, 0.f, 64.f) + AimDir * 55.f;
		const FVector ThrowVel = AimDir * 1250.f + FVector(0.f, 0.f, 340.f);

		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ATacticalConsumableActor* Proj = World->SpawnActor<ATacticalConsumableActor>(ATacticalConsumableActor::StaticClass(), SpawnLoc, AimDir.Rotation(), SP))
		{
			Proj->InitConsumable(UsedType, Pawn->GetTeam_Implementation(), Pawn->GetController(), ThrowVel, Item->EffectValue, Item->Duration);
		}
		return;
	}

	// 4. Recon Sensor deployable ward (max 2 active per player)
	if (Slot.Type == EConsumableType::ReconSensor)
	{
		LastConsumableUseServerTime = Now;
		Slot.Count--;
		if (Slot.Count <= 0) Slot = FConsumableSlotData();

		// Clean dead references & enforce max 2 active sensors per player
		ActiveReconSensors.RemoveAll([](const TWeakObjectPtr<ATacticalConsumableActor>& W) { return !W.IsValid(); });
		while (ActiveReconSensors.Num() >= 2)
		{
			if (ATacticalConsumableActor* Oldest = ActiveReconSensors[0].Get())
			{
				Oldest->Destroy();
			}
			ActiveReconSensors.RemoveAt(0);
		}

		FVector DeployLoc = Pawn->GetActorLocation() + Pawn->GetActorForwardVector() * 110.f;
		FHitResult GroundHit;
		FCollisionQueryParams QP;
		QP.AddIgnoredActor(Pawn);
		if (World->LineTraceSingleByChannel(GroundHit, DeployLoc + FVector(0.f, 0.f, 120.f), DeployLoc - FVector(0.f, 0.f, 400.f), ECC_Visibility, QP))
		{
			DeployLoc = GroundHit.ImpactPoint + FVector(0.f, 0.f, 4.f);
		}

		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ATacticalConsumableActor* Sensor = World->SpawnActor<ATacticalConsumableActor>(ATacticalConsumableActor::StaticClass(), DeployLoc, Pawn->GetActorRotation(), SP))
		{
			Sensor->InitConsumable(EConsumableType::ReconSensor, Pawn->GetTeam_Implementation(), Pawn->GetController(), FVector::ZeroVector, Item->EffectValue, Item->Duration);
			ActiveReconSensors.Add(Sensor);
		}
		Client_NotifyArmoryResult(true, TEXT("RECON SENSOR DEPLOYED"));
	}
}

void ATPSAOSPlayerState::Client_NotifyArmoryResult_Implementation(bool bSuccess, const FString& Message)
{
	OnArmoryResult.Broadcast(bSuccess, Message);
	if (UWorld* World = GetWorld())
	{
		const TCHAR* SfxPath = bSuccess
			? TEXT("/Game/Audio/Armory/S_Armory_BuySuccess.S_Armory_BuySuccess")
			: TEXT("/Game/Audio/Armory/S_Armory_BuyFail.S_Armory_BuyFail");
		TPSAOSFeel::PlaySound2D(World, SfxPath, 0.72f, 0.98f, 1.03f);
	}
}

void ATPSAOSPlayerState::Multicast_PlayConsumableFeedback_Implementation(FVector_NetQuantize Location, bool bIsShield, bool bCompleted, bool bCancelled)
{
	TPSAOSFeel::PlayConsumableBuffFeedback(GetWorld(), FVector(Location), bIsShield, bCompleted, bCancelled);
	if (bCompleted && !bCancelled)
	{
		if (ATPS_Player* OwnerPawn = Cast<ATPS_Player>(GetPawn()))
		{
			OwnerPawn->TriggerConsumableBurstVFX(bIsShield);
			if (bIsShield && OwnerPawn->IsLocallyControlled())
			{
				OwnerPawn->TriggerCameraShake(0.16f, 0.14f);
			}
		}
	}
}
