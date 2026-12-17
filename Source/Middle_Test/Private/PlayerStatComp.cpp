#include "PlayerStatComp.h"

#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"
#include "TPSAOSPlayerState.h"

UPlayerStatComp::UPlayerStatComp()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
}

void UPlayerStatComp::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UPlayerStatComp, CurrentHP);
	DOREPLIFETIME(UPlayerStatComp, MaxHP);
	DOREPLIFETIME(UPlayerStatComp, bIsDead);
	DOREPLIFETIME(UPlayerStatComp, Level);
	DOREPLIFETIME(UPlayerStatComp, CurrentXP);
	DOREPLIFETIME(UPlayerStatComp, PendingTraitPoints);
	DOREPLIFETIME(UPlayerStatComp, FirepowerStacks);
	DOREPLIFETIME(UPlayerStatComp, MobilityStacks);
	DOREPLIFETIME(UPlayerStatComp, SurvivalStacks);
	DOREPLIFETIME(UPlayerStatComp, OverloadBuffRemaining);
	DOREPLIFETIME(UPlayerStatComp, BarrierBuffRemaining);
	DOREPLIFETIME(UPlayerStatComp, CurrentShield);
	DOREPLIFETIME(UPlayerStatComp, MaxShield);
	DOREPLIFETIME(UPlayerStatComp, BarrierRechargeRemaining);
}

void UPlayerStatComp::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (GetOwner() == nullptr || !GetOwner()->HasAuthority())
	{
		return;
	}

	if (OverloadBuffRemaining > 0.f)
	{
		OverloadBuffRemaining = FMath::Max(0.f, OverloadBuffRemaining - DeltaTime);
	}

	if (BarrierBuffRemaining > 0.f)
	{
		BarrierBuffRemaining = FMath::Max(0.f, BarrierBuffRemaining - DeltaTime);
		if (BarrierBuffRemaining <= 0.f)
		{
			CurrentShield = 0.f;
			MaxShield = 0.f;
			BarrierRechargeRemaining = 0.f;
		}
		else if (!bIsDead && CurrentShield <= 0.f && BarrierRechargeRemaining > 0.f)
		{
			BarrierRechargeRemaining = FMath::Max(0.f, BarrierRechargeRemaining - DeltaTime);
			if (BarrierRechargeRemaining <= 0.f)
			{
				MaxShield = MaxHP * BarrierShieldRatio;
				CurrentShield = MaxShield;
			}
		}
	}
}

void UPlayerStatComp::BeginPlay()
{
	Super::BeginPlay();

	if (GetOwner() != nullptr && GetOwner()->HasAuthority())
	{
		Level = 1;
		CurrentXP = 0;
		PendingTraitPoints = 0;
		FirepowerStacks = 0;
		MobilityStacks = 0;
		SurvivalStacks = 0;
		MaxHP = BaseMaxHP;
		CurrentHP = MaxHP;
		bIsDead = false;
	}
}

float UPlayerStatComp::ApplyDamage(float DamageAmount, AController* EventInstigator, AActor* DamageCauser)
{
	if (GetOwner() == nullptr || !GetOwner()->HasAuthority())
	{
		return 0.f;
	}
	if (bIsDead || DamageAmount <= 0.f)
	{
		return 0.f;
	}

	if (EventInstigator != nullptr && GetWorld() != nullptr)
	{
		RecentDamagers.Add(EventInstigator, GetWorld()->GetTimeSeconds());
	}

	float RemainingDamage = DamageAmount;
	float ShieldAbsorbed = 0.f;

	// Cancel active Medkit channel on taking any damage & absorb TempBatteryShield (Shield Battery) first!
	if (APawn* OwnerPawn = Cast<APawn>(GetOwner()))
	{
		if (ATPSAOSPlayerState* PS = OwnerPawn->GetPlayerState<ATPSAOSPlayerState>())
		{
			PS->CancelMedkitChannel();
			const float AfterBattery = PS->AbsorbTempBatteryShieldDamage(RemainingDamage);
			ShieldAbsorbed += (RemainingDamage - AfterBattery);
			RemainingDamage = AfterBattery;
		}
	}

	if (CurrentShield > 0.f && BarrierBuffRemaining > 0.f && RemainingDamage > 0.f)
	{
		const float BarrierAbsorbed = FMath::Min(CurrentShield, RemainingDamage);
		ShieldAbsorbed += BarrierAbsorbed;
		CurrentShield = FMath::Max(0.f, CurrentShield - BarrierAbsorbed);
		RemainingDamage -= BarrierAbsorbed;

		if (CurrentShield <= 0.f)
		{
			BarrierRechargeRemaining = BarrierRechargeCooldown;
		}
	}

	const float ActualHPDamage = FMath::Min(CurrentHP, RemainingDamage);
	if (ActualHPDamage > 0.f)
	{
		CurrentHP = FMath::Clamp(CurrentHP - ActualHPDamage, 0.f, MaxHP);
		OnHealthChanged.Broadcast(CurrentHP, MaxHP);
	}

	if (CurrentHP <= 0.f)
	{
		bIsDead = true;
		CurrentShield = 0.f;
		OnDied.Broadcast(GetOwner(), EventInstigator);
	}

	return ShieldAbsorbed + ActualHPDamage;
}

void UPlayerStatComp::Heal(float HealAmount)
{
	if (GetOwner() == nullptr || !GetOwner()->HasAuthority())
	{
		return;
	}
	if (bIsDead || HealAmount <= 0.f)
	{
		return;
	}

	CurrentHP = FMath::Clamp(CurrentHP + HealAmount, 0.f, MaxHP);
	OnHealthChanged.Broadcast(CurrentHP, MaxHP);
}

void UPlayerStatComp::AddXP(int32 Amount)
{
	if (GetOwner() == nullptr || !GetOwner()->HasAuthority() || Amount <= 0)
	{
		return;
	}

	CurrentXP += Amount;

	while (Level < MaxLevel && LevelXPThresholds.IsValidIndex(Level))
	{
		if (CurrentXP >= LevelXPThresholds[Level])
		{
			Level++;
			RecalculateMaxHP(true);

			// Optional trait selection (disabled by default for simple stat-only leveling)
			if (bEnableTraitSelection && (Level == 3 || Level == 5))
			{
				PendingTraitPoints++;
				OnTraitPointsChanged.Broadcast(PendingTraitPoints);
			}

			OnLevelUp.Broadcast(Level);
		}
		else
		{
			break;
		}
	}

	OnXPChanged.Broadcast(CurrentXP, GetNextLevelXP(), Level);
}

void UPlayerStatComp::SelectTrait(ETraitType Trait)
{
	if (GetOwner() == nullptr)
	{
		return;
	}
	if (!GetOwner()->HasAuthority())
	{
		Server_SelectTrait(Trait);
		return;
	}

	if (PendingTraitPoints <= 0)
	{
		return;
	}

	PendingTraitPoints--;
	switch (Trait)
	{
	case ETraitType::Firepower:
		FirepowerStacks++;
		break;
	case ETraitType::Mobility:
		MobilityStacks++;
		break;
	case ETraitType::Survival:
		SurvivalStacks++;
		RecalculateMaxHP(true);
		break;
	}

	OnTraitPointsChanged.Broadcast(PendingTraitPoints);
}

void UPlayerStatComp::Server_SelectTrait_Implementation(ETraitType Trait)
{
	SelectTrait(Trait);
}

void UPlayerStatComp::ResetForRespawn()
{
	if (GetOwner() == nullptr || !GetOwner()->HasAuthority())
	{
		return;
	}

	bIsDead = false;
	RecentDamagers.Empty();
	RecalculateMaxHP(false);
	CurrentHP = MaxHP;

	// Neutral robot buffs persist through death; Barrier shield immediately regenerates on respawn
	if (BarrierBuffRemaining > 0.f)
	{
		MaxShield = MaxHP * BarrierShieldRatio;
		CurrentShield = MaxShield;
		BarrierRechargeRemaining = 0.f;
	}
	else
	{
		MaxShield = 0.f;
		CurrentShield = 0.f;
		BarrierRechargeRemaining = 0.f;
	}

	OnHealthChanged.Broadcast(CurrentHP, MaxHP);
}

void UPlayerStatComp::GrantOverloadBuff(float Duration)
{
	if (GetOwner() == nullptr || !GetOwner()->HasAuthority())
	{
		return;
	}
	const float AppliedDuration = (Duration > 0.f) ? Duration : OverloadBuffDuration;
	OverloadBuffRemaining = FMath::Max(OverloadBuffRemaining, AppliedDuration);
}

void UPlayerStatComp::GrantBarrierBuff(float Duration)
{
	if (GetOwner() == nullptr || !GetOwner()->HasAuthority())
	{
		return;
	}
	const float AppliedDuration = (Duration > 0.f) ? Duration : BarrierBuffDuration;
	BarrierBuffRemaining = FMath::Max(BarrierBuffRemaining, AppliedDuration);
	MaxShield = MaxHP * BarrierShieldRatio;
	CurrentShield = MaxShield;
	BarrierRechargeRemaining = 0.f;
}

TArray<AController*> UPlayerStatComp::GetAssistControllers(AController* KillerController) const
{
	TArray<AController*> Result;
	if (GetWorld() == nullptr)
	{
		return Result;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	for (const auto& Pair : RecentDamagers)
	{
		AController* Ctrl = Pair.Key.Get();
		if (Ctrl != nullptr && Ctrl != KillerController && (Now - Pair.Value) <= AssistWindowSeconds)
		{
			Result.Add(Ctrl);
		}
	}
	return Result;
}

int32 UPlayerStatComp::GetCurrentLevelStartXP() const
{
	const int32 PrevIndex = FMath::Clamp(Level - 1, 0, FMath::Max(0, LevelXPThresholds.Num() - 1));
	return LevelXPThresholds.IsValidIndex(PrevIndex) ? LevelXPThresholds[PrevIndex] : 0;
}

int32 UPlayerStatComp::GetNextLevelXP() const
{
	if (Level < MaxLevel && LevelXPThresholds.IsValidIndex(Level))
	{
		return LevelXPThresholds[Level];
	}
	return (LevelXPThresholds.Num() > 0) ? LevelXPThresholds.Last() : 1680;
}

float UPlayerStatComp::GetAttackSpeedMultiplier() const
{
	const float LevelBonus = FMath::Max(0, Level - 1) * AttackSpeedBonusPerLevel;
	const float BuffBonus = HasOverloadBuff() ? OverloadAttackSpeedBonus : 0.f;
	return 1.0f + LevelBonus + BuffBonus;
}

float UPlayerStatComp::GetDamageMultiplier() const
{
	const float LevelBonus = FMath::Max(0, Level - 1) * DamageBonusPerLevel;
	const float TraitBonus = FirepowerStacks * 0.10f;
	return 1.0f + LevelBonus + TraitBonus;
}

float UPlayerStatComp::GetDashCooldownMultiplier() const
{
	// Additive: 1 stack = 0.8x, 2 stacks = 0.6x
	return FMath::Max(0.4f, 1.0f - (MobilityStacks * 0.20f));
}

void UPlayerStatComp::RecalculateMaxHP(bool bHealAddedAmount)
{
	const float OldMaxHP = MaxHP;
	const float LevelHP = FMath::Max(0, Level - 1) * HPPerLevel;
	const float SurvivalHP = BaseMaxHP * (SurvivalStacks * 0.15f);
	MaxHP = BaseMaxHP + LevelHP + SurvivalHP;

	if (bHealAddedAmount && !bIsDead && MaxHP > OldMaxHP)
	{
		CurrentHP = FMath::Clamp(CurrentHP + (MaxHP - OldMaxHP), 0.f, MaxHP);
	}
	else
	{
		CurrentHP = FMath::Clamp(CurrentHP, 0.f, MaxHP);
	}

	if (BarrierBuffRemaining > 0.f)
	{
		MaxShield = MaxHP * BarrierShieldRatio;
		CurrentShield = FMath::Clamp(CurrentShield, 0.f, MaxShield);
	}

	OnHealthChanged.Broadcast(CurrentHP, MaxHP);
}

void UPlayerStatComp::OnRep_Health()
{
	OnHealthChanged.Broadcast(CurrentHP, MaxHP);
}

void UPlayerStatComp::OnRep_Progression()
{
	OnXPChanged.Broadcast(CurrentXP, GetNextLevelXP(), Level);
}

void UPlayerStatComp::OnRep_PendingTraitPoints()
{
	OnTraitPointsChanged.Broadcast(PendingTraitPoints);
}
