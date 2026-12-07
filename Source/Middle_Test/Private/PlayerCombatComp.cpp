#include "PlayerCombatComp.h"

#include "PlayerAnim.h"
#include "PlayerMovementComp.h"
#include "PlayerStatComp.h"
#include "TeamInterface.h"
#include "Camera/CameraComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"

UPlayerCombatComp::UPlayerCombatComp()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);

	// Default 3-slot loadout: Slot 1 = AR, Slot 2 = Sniper, Slot 3 = Melee
	WeaponSlots.Add(FWeaponData::MakeDefault(EWeaponType::AssaultRifle));
	WeaponSlots.Add(FWeaponData::MakeDefault(EWeaponType::SniperRifle));
	WeaponSlots.Add(FWeaponData::MakeDefault(EWeaponType::Melee));
}

void UPlayerCombatComp::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UPlayerCombatComp, ActiveSlotIndex);
	DOREPLIFETIME(UPlayerCombatComp, SlotAmmo);
	DOREPLIFETIME(UPlayerCombatComp, bIsReloading);
}

void UPlayerCombatComp::BeginPlay()
{
	Super::BeginPlay();

	OwnerCharacter = Cast<ACharacter>(GetOwner());
	if (OwnerCharacter != nullptr)
	{
		OwnerStatComp = OwnerCharacter->FindComponentByClass<UPlayerStatComp>();
		OwnerMoveComp = OwnerCharacter->FindComponentByClass<UPlayerMovementComp>();
	}

	if (GetOwner() != nullptr && GetOwner()->HasAuthority())
	{
		SlotAmmo.SetNum(WeaponSlots.Num());
		for (int32 i = 0; i < WeaponSlots.Num(); ++i)
		{
			SlotAmmo[i] = WeaponSlots[i].MaxAmmo;
		}
	}

	ApplyActiveWeaponMesh();
}

void UPlayerCombatComp::InitCombatReferences(UCameraComponent* InCamera, UStaticMeshComponent* InWeaponMesh)
{
	OwnerCamera = InCamera;
	OwnerWeaponMesh = InWeaponMesh;
	ApplyActiveWeaponMesh();
}

float UPlayerCombatComp::GetEffectiveFireInterval(const FWeaponData& Weapon) const
{
	const float SpeedMult = (OwnerStatComp != nullptr) ? OwnerStatComp->GetAttackSpeedMultiplier() : 1.0f;
	return Weapon.GetFireInterval() / FMath::Max(0.1f, SpeedMult);
}

void UPlayerCombatComp::StartFire()
{
	if (OwnerStatComp != nullptr && OwnerStatComp->IsDead())
	{
		return;
	}
	bIsFiringHeld = true;
	FireOnce();
}

void UPlayerCombatComp::StopFire()
{
	bIsFiringHeld = false;
	if (GetWorld() != nullptr)
	{
		GetWorld()->GetTimerManager().ClearTimer(AutoFireTimerHandle);
	}
}

void UPlayerCombatComp::FireOnce()
{
	if (OwnerCharacter == nullptr || OwnerCamera == nullptr || GetWorld() == nullptr)
	{
		return;
	}
	if (OwnerStatComp != nullptr && OwnerStatComp->IsDead())
	{
		StopFire();
		return;
	}
	if (bIsReloading)
	{
		return;
	}

	const FWeaponData Weapon = GetActiveWeaponData();
	if (!Weapon.bIsMelee && GetCurrentAmmo() <= 0)
	{
		StartReload();
		return;
	}

	if (OwnerMoveComp != nullptr)
	{
		OwnerMoveComp->NotifyFired();
	}

	const FVector Start = OwnerCamera->GetComponentLocation();
	const FVector Dir = OwnerCamera->GetForwardVector();

	if (GetOwner()->HasAuthority())
	{
		Server_PerformFire_Implementation(Start, Dir);
	}
	else
	{
		Server_PerformFire(Start, Dir);
	}

	// Schedule next automatic shot dynamically so attack-speed buffs take effect immediately
	if (bIsFiringHeld && Weapon.bIsAutomatic && GetWorld() != nullptr)
	{
		GetWorld()->GetTimerManager().SetTimer(
			AutoFireTimerHandle,
			this,
			&UPlayerCombatComp::FireOnce,
			GetEffectiveFireInterval(Weapon),
			false
		);
	}
}

void UPlayerCombatComp::FireAtDirection(const FVector& TraceStart, const FVector& TraceDir)
{
	if (OwnerCharacter == nullptr || GetWorld() == nullptr || !GetOwner()->HasAuthority())
	{
		return;
	}
	if (OwnerStatComp != nullptr && OwnerStatComp->IsDead())
	{
		return;
	}
	if (bIsReloading)
	{
		return;
	}

	const FWeaponData Weapon = GetActiveWeaponData();
	if (!Weapon.bIsMelee && GetCurrentAmmo() <= 0)
	{
		StartReload();
		return;
	}

	if (OwnerMoveComp != nullptr)
	{
		OwnerMoveComp->NotifyFired();
	}

	Server_PerformFire_Implementation(TraceStart, TraceDir.GetSafeNormal());
}

void UPlayerCombatComp::Server_PerformFire_Implementation(FVector_NetQuantize TraceStart, FVector_NetQuantizeNormal TraceDir)
{
	if (OwnerCharacter == nullptr || GetWorld() == nullptr)
	{
		return;
	}
	if (OwnerStatComp != nullptr && OwnerStatComp->IsDead())
	{
		return;
	}
	if (bIsReloading || !WeaponSlots.IsValidIndex(ActiveSlotIndex))
	{
		return;
	}

	const FWeaponData& Weapon = WeaponSlots[ActiveSlotIndex];
	const float Now = GetWorld()->GetTimeSeconds();
	if ((Now - LastFireServerTime) < (GetEffectiveFireInterval(Weapon) * 0.85f))
	{
		return;
	}

	if (!Weapon.bIsMelee)
	{
		if (!SlotAmmo.IsValidIndex(ActiveSlotIndex) || SlotAmmo[ActiveSlotIndex] <= 0)
		{
			return;
		}
		SlotAmmo[ActiveSlotIndex]--;
		OnAmmoChanged.Broadcast(ActiveSlotIndex, SlotAmmo[ActiveSlotIndex], Weapon.MaxAmmo);
	}

	LastFireServerTime = Now;

	if (Weapon.bIsMelee)
	{
		ExecuteMeleeAttack(Weapon, TraceStart, TraceDir);
	}
	else
	{
		ExecuteHitscanFire(Weapon, TraceStart, TraceDir);
	}
}

void UPlayerCombatComp::ExecuteHitscanFire(const FWeaponData& Weapon, const FVector& Start, const FVector& Dir)
{
	if (GetWorld() == nullptr || OwnerCharacter == nullptr)
	{
		return;
	}

	const float DamageMult = (OwnerStatComp != nullptr) ? OwnerStatComp->GetDamageMultiplier() : 1.0f;
	const int32 Pellets = FMath::Max(1, Weapon.PelletCount);
	const float HalfAngleRad = FMath::DegreesToRadians(Weapon.SpreadHalfAngleDeg);

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(OwnerCharacter);
	QueryParams.bReturnPhysicalMaterial = false;

	FVector LastHitLoc = Start + Dir * Weapon.MaxRange;
	bool bAnyHit = false;
	float TotalDamageDealt = 0.f;
	bool bAnyHeadshot = false;

	for (int32 i = 0; i < Pellets; ++i)
	{
		const FVector ShotDir = (HalfAngleRad > 0.f) ? FMath::VRandCone(Dir, HalfAngleRad) : Dir;
		const FVector End = Start + ShotDir * Weapon.MaxRange;

		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, QueryParams))
		{
			bAnyHit = true;
			LastHitLoc = Hit.ImpactPoint;

			if (UPrimitiveComponent* HitComp = Hit.GetComponent())
			{
				if (HitComp->IsSimulatingPhysics())
				{
					HitComp->AddImpulseAtLocation(ShotDir * 250000.f, Hit.ImpactPoint);
				}
			}

			AActor* HitActor = Hit.GetActor();
			if (HitActor != nullptr && TPSAOSTeamUtils::AreEnemies(OwnerCharacter, HitActor))
			{
				const bool bIsHeadshot = (Hit.BoneName == FName(TEXT("head"))) && HitActor->IsA<ACharacter>();
				float PelletDmg = Weapon.BaseDamage * DamageMult;
				PelletDmg = ComputeFalloffDamage(Weapon, Hit.Distance, PelletDmg);
				if (bIsHeadshot)
				{
					PelletDmg *= HeadshotMultiplier;
					bAnyHeadshot = true;
				}

				FPointDamageEvent DmgEvent(PelletDmg, Hit, ShotDir, nullptr);
				const float Applied = HitActor->TakeDamage(PelletDmg, DmgEvent, OwnerCharacter->GetController(), OwnerCharacter);
				TotalDamageDealt += Applied;
			}
		}
	}

	Multicast_PlayFireVisuals(LastHitLoc, bAnyHit);
	if (TotalDamageDealt > 0.f)
	{
		Client_NotifyHitMarker(TotalDamageDealt, bAnyHeadshot);
	}
}

void UPlayerCombatComp::ExecuteMeleeAttack(const FWeaponData& Weapon, const FVector& Start, const FVector& Dir)
{
	if (GetWorld() == nullptr || OwnerCharacter == nullptr)
	{
		return;
	}

	const float DamageMult = (OwnerStatComp != nullptr) ? OwnerStatComp->GetDamageMultiplier() : 1.0f;
	const FVector MeleeStart = OwnerCharacter->GetActorLocation() + FVector(0.f, 0.f, 30.f);
	const FVector MeleeEnd = MeleeStart + Dir * Weapon.EffectiveRange;

	TArray<FHitResult> Hits;
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(OwnerCharacter);

	const bool bHit = GetWorld()->SweepMultiByChannel(
		Hits,
		MeleeStart,
		MeleeEnd,
		FQuat::Identity,
		ECC_Pawn,
		FCollisionShape::MakeSphere(Weapon.MeleeSweepRadius),
		QueryParams
	);

	TSet<AActor*> DamagedActors;
	FVector ImpactPos = MeleeEnd;
	float TotalDamageDealt = 0.f;

	if (bHit)
	{
		for (const FHitResult& Hit : Hits)
		{
			AActor* HitActor = Hit.GetActor();
			if (HitActor == nullptr || DamagedActors.Contains(HitActor))
			{
				continue;
			}
			if (!TPSAOSTeamUtils::AreEnemies(OwnerCharacter, HitActor))
			{
				continue;
			}

			DamagedActors.Add(HitActor);
			ImpactPos = Hit.ImpactPoint;

			const float MeleeDmg = Weapon.BaseDamage * DamageMult;
			FPointDamageEvent DmgEvent(MeleeDmg, Hit, Dir, nullptr);
			TotalDamageDealt += HitActor->TakeDamage(MeleeDmg, DmgEvent, OwnerCharacter->GetController(), OwnerCharacter);
		}
	}

	Multicast_PlayFireVisuals(ImpactPos, DamagedActors.Num() > 0);
	if (TotalDamageDealt > 0.f)
	{
		Client_NotifyHitMarker(TotalDamageDealt, false);
	}
}

float UPlayerCombatComp::ComputeFalloffDamage(const FWeaponData& Weapon, float Distance, float RawDamage) const
{
	if (Distance <= Weapon.EffectiveRange || Weapon.MaxRange <= Weapon.EffectiveRange)
	{
		return RawDamage;
	}
	const float Alpha = FMath::Clamp(
		(Distance - Weapon.EffectiveRange) / (Weapon.MaxRange - Weapon.EffectiveRange),
		0.f,
		1.f
	);
	return RawDamage * FMath::Lerp(1.0f, Weapon.MinDamageFalloffRatio, Alpha);
}

void UPlayerCombatComp::Multicast_PlayFireVisuals_Implementation(FVector_NetQuantize HitLocation, bool bDidHit)
{
	if (OwnerCharacter != nullptr && OwnerCharacter->GetMesh() != nullptr)
	{
		if (UPlayerAnim* Anim = Cast<UPlayerAnim>(OwnerCharacter->GetMesh()->GetAnimInstance()))
		{
			Anim->PlayFireAnimation();
		}
	}

	if (bDidHit && ImpactEffect != nullptr && GetWorld() != nullptr)
	{
		UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), ImpactEffect, HitLocation);
	}
}

void UPlayerCombatComp::Client_NotifyHitMarker_Implementation(float DamageDealt, bool bIsHeadshot)
{
	OnHitMarker.Broadcast(DamageDealt, bIsHeadshot);
}

void UPlayerCombatComp::StartReload()
{
	const FWeaponData Weapon = GetActiveWeaponData();
	if (Weapon.bIsMelee || bIsReloading)
	{
		return;
	}
	if (GetCurrentAmmo() >= Weapon.MaxAmmo)
	{
		return;
	}

	if (GetOwner()->HasAuthority())
	{
		Server_StartReload_Implementation();
	}
	else
	{
		Server_StartReload();
	}
}

void UPlayerCombatComp::Server_StartReload_Implementation()
{
	if (!WeaponSlots.IsValidIndex(ActiveSlotIndex) || bIsReloading || GetWorld() == nullptr)
	{
		return;
	}

	const FWeaponData& Weapon = WeaponSlots[ActiveSlotIndex];
	if (Weapon.bIsMelee || !SlotAmmo.IsValidIndex(ActiveSlotIndex) || SlotAmmo[ActiveSlotIndex] >= Weapon.MaxAmmo)
	{
		return;
	}

	bIsReloading = true;
	OnReloadStateChanged.Broadcast(true);

	GetWorld()->GetTimerManager().SetTimer(
		ReloadTimerHandle,
		this,
		&UPlayerCombatComp::FinishReload,
		FMath::Max(0.1f, Weapon.ReloadTime),
		false
	);
}

void UPlayerCombatComp::FinishReload()
{
	if (GetOwner() == nullptr || !GetOwner()->HasAuthority())
	{
		return;
	}

	bIsReloading = false;
	if (WeaponSlots.IsValidIndex(ActiveSlotIndex) && SlotAmmo.IsValidIndex(ActiveSlotIndex))
	{
		SlotAmmo[ActiveSlotIndex] = WeaponSlots[ActiveSlotIndex].MaxAmmo;
		OnAmmoChanged.Broadcast(ActiveSlotIndex, SlotAmmo[ActiveSlotIndex], WeaponSlots[ActiveSlotIndex].MaxAmmo);
	}
	OnReloadStateChanged.Broadcast(false);
}

void UPlayerCombatComp::SwitchWeaponSlot(int32 NewSlotIndex)
{
	if (!WeaponSlots.IsValidIndex(NewSlotIndex) || NewSlotIndex == ActiveSlotIndex)
	{
		return;
	}

	StopFire();
	if (GetOwner()->HasAuthority())
	{
		Server_SwitchWeaponSlot_Implementation(NewSlotIndex);
	}
	else
	{
		Server_SwitchWeaponSlot(NewSlotIndex);
	}
}

void UPlayerCombatComp::Server_SwitchWeaponSlot_Implementation(int32 NewSlotIndex)
{
	if (!WeaponSlots.IsValidIndex(NewSlotIndex) || NewSlotIndex == ActiveSlotIndex)
	{
		return;
	}

	if (bIsReloading && GetWorld() != nullptr)
	{
		GetWorld()->GetTimerManager().ClearTimer(ReloadTimerHandle);
		bIsReloading = false;
		OnReloadStateChanged.Broadcast(false);
	}

	ActiveSlotIndex = NewSlotIndex;
	ApplyActiveWeaponMesh();
	OnWeaponSwitched.Broadcast(ActiveSlotIndex, WeaponSlots[ActiveSlotIndex]);
	OnAmmoChanged.Broadcast(ActiveSlotIndex, GetCurrentAmmo(), GetMaxAmmo());
}

void UPlayerCombatComp::RefillAllAmmo()
{
	if (GetOwner() == nullptr || !GetOwner()->HasAuthority())
	{
		return;
	}
	if (GetWorld() != nullptr)
	{
		GetWorld()->GetTimerManager().ClearTimer(ReloadTimerHandle);
	}
	bIsReloading = false;

	SlotAmmo.SetNum(WeaponSlots.Num());
	for (int32 i = 0; i < WeaponSlots.Num(); ++i)
	{
		SlotAmmo[i] = WeaponSlots[i].MaxAmmo;
	}
	OnReloadStateChanged.Broadcast(false);
	OnAmmoChanged.Broadcast(ActiveSlotIndex, GetCurrentAmmo(), GetMaxAmmo());
}

FWeaponData UPlayerCombatComp::GetActiveWeaponData() const
{
	if (WeaponSlots.IsValidIndex(ActiveSlotIndex))
	{
		return WeaponSlots[ActiveSlotIndex];
	}
	return FWeaponData::MakeDefault(EWeaponType::AssaultRifle);
}

int32 UPlayerCombatComp::GetCurrentAmmo() const
{
	if (SlotAmmo.IsValidIndex(ActiveSlotIndex))
	{
		return SlotAmmo[ActiveSlotIndex];
	}
	return 0;
}

int32 UPlayerCombatComp::GetMaxAmmo() const
{
	if (WeaponSlots.IsValidIndex(ActiveSlotIndex))
	{
		return WeaponSlots[ActiveSlotIndex].MaxAmmo;
	}
	return 0;
}

bool UPlayerCombatComp::UsesSniperScope() const
{
	return GetActiveWeaponData().bUsesSniperScope;
}

float UPlayerCombatComp::GetCurrentAimFOV() const
{
	return GetActiveWeaponData().AimFOV;
}

void UPlayerCombatComp::ApplyActiveWeaponMesh()
{
	if (OwnerWeaponMesh != nullptr && WeaponSlots.IsValidIndex(ActiveSlotIndex))
	{
		if (WeaponSlots[ActiveSlotIndex].WeaponMesh != nullptr)
		{
			OwnerWeaponMesh->SetStaticMesh(WeaponSlots[ActiveSlotIndex].WeaponMesh);
		}
	}
}

void UPlayerCombatComp::OnRep_ActiveSlotIndex()
{
	ApplyActiveWeaponMesh();
	if (WeaponSlots.IsValidIndex(ActiveSlotIndex))
	{
		OnWeaponSwitched.Broadcast(ActiveSlotIndex, WeaponSlots[ActiveSlotIndex]);
		OnAmmoChanged.Broadcast(ActiveSlotIndex, GetCurrentAmmo(), GetMaxAmmo());
	}
}

void UPlayerCombatComp::OnRep_SlotAmmo()
{
	OnAmmoChanged.Broadcast(ActiveSlotIndex, GetCurrentAmmo(), GetMaxAmmo());
}

void UPlayerCombatComp::OnRep_IsReloading()
{
	OnReloadStateChanged.Broadcast(bIsReloading);
}
