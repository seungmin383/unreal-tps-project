#include "PlayerCombatComp.h"

#include "BulletTracer.h"
#include "CentralBoss.h"
#include "NeutralRobot.h"
#include "PlayerAnim.h"
#include "PlayerMovementComp.h"
#include "PlayerStatComp.h"
#include "TPS_Player.h"
#include "TPSAOSFeel.h"
#include "TPSAOSGameState.h"
#include "TPSAOSPlayerState.h"
#include "TeamInterface.h"
#include "Camera/CameraComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"

UPlayerCombatComp::UPlayerCombatComp()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);

	// Default 3-slot loadout: Slot 1 = Empty (buy in Armory), Slot 2 = Secondary (M9 Pistol), Slot 3 = Melee (Combat Knife)
	FWeaponData DefaultPrimary = FWeaponData::MakeDefault(EWeaponType::AssaultRifle);
	DefaultPrimary.WeaponName = FText::FromString(TEXT("주무기 없음"));
	DefaultPrimary.BaseDamage = 0.f;
	DefaultPrimary.MaxAmmo = 0;
	WeaponSlots.Add(DefaultPrimary);

	FWeaponData DefaultSidearm = FWeaponData::MakeDefault(EWeaponType::AssaultRifle);
	DefaultSidearm.FeelProfile = EWeaponFeelProfile::LightPistol;
	DefaultSidearm.WeaponName = FText::FromString(TEXT("M9 전술 권총"));
	DefaultSidearm.BaseDamage = 22.f;
	DefaultSidearm.RPM = 340.f;
	DefaultSidearm.MaxAmmo = 15;
	DefaultSidearm.ReloadTime = 1.25f;
	DefaultSidearm.EffectiveRange = 2200.f;
	DefaultSidearm.MaxRange = 6500.f;
	DefaultSidearm.SpreadHalfAngleDeg = 0.65f;
	DefaultSidearm.bIsAutomatic = false;
	DefaultSidearm.bUsesSniperScope = false;
	DefaultSidearm.AimFOV = 78.f;
	WeaponSlots.Add(DefaultSidearm);

	FWeaponData DefaultMelee = FWeaponData::MakeDefault(EWeaponType::Melee);
	DefaultMelee.WeaponName = FText::FromString(TEXT("컴뱃 나이프"));
	WeaponSlots.Add(DefaultMelee);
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

	// Ensure default Slot 2 sidearm renders the custom Tripo M9 Pistol immediately
	if (WeaponSlots.IsValidIndex(1) && WeaponSlots[1].WeaponMesh == nullptr)
	{
		WeaponSlots[1].WeaponMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Meshes/Weapons/SM_Weapon_Pistol_M9.SM_Weapon_Pistol_M9"));
	}

	ApplyActiveWeaponMesh();
}

void UPlayerCombatComp::InitCombatReferences(UCameraComponent* InCamera, UStaticMeshComponent* InWeaponMesh)
{
	OwnerCamera = InCamera;
	OwnerWeaponMesh = InWeaponMesh;
	ApplyActiveWeaponMesh();
}

void UPlayerCombatComp::InitExtraWeaponMeshes(USkeletalMeshComponent* InAssaultRifleMesh, UStaticMeshComponent* InKnifeMesh)
{
	OwnerAssaultRifleMesh = InAssaultRifleMesh;
	OwnerKnifeMesh = InKnifeMesh;
	ApplyActiveWeaponMesh();
}

void UPlayerCombatComp::InitArmoryWeaponMesh(UStaticMeshComponent* InArmoryMesh)
{
	OwnerArmoryWeaponMesh = InArmoryMesh;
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
	if (const ATPSAOSGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATPSAOSGameState>() : nullptr)
	{
		if (GS->IsCombatDisabled())
		{
			return;
		}
	}
	if (OwnerCharacter != nullptr)
	{
		if (const ATPSAOSPlayerState* PS = OwnerCharacter->GetPlayerState<ATPSAOSPlayerState>())
		{
			if (PS->IsChannelingMedkit())
			{
				return;
			}
		}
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
		if (OwnerCharacter != nullptr)
		{
			TPSAOSFeel::PlayDryFireClick(GetWorld(), OwnerCharacter->GetActorLocation());
		}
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
		if (OwnerCharacter != nullptr)
		{
			TPSAOSFeel::PlayDryFireClick(GetWorld(), OwnerCharacter->GetActorLocation());
		}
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
	if (const ATPSAOSGameState* GS = GetWorld()->GetGameState<ATPSAOSGameState>())
	{
		if (GS->IsCombatDisabled())
		{
			return;
		}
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

	// Server-side sanity guard: prevent wildly spoofed client TraceStart origins
	FVector ValidStart(TraceStart);
	const FVector MaxOrigin = OwnerCharacter->GetPawnViewLocation();
	if (FVector::DistSquared(ValidStart, MaxOrigin) > FMath::Square(600.f))
	{
		ValidStart = MaxOrigin;
	}
	const FVector ValidDir = FVector(TraceDir).GetSafeNormal();

	if (Weapon.bIsMelee)
	{
		ExecuteMeleeAttack(Weapon, ValidStart, ValidDir);
	}
	else
	{
		ExecuteHitscanFire(Weapon, ValidStart, ValidDir);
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

	// 1) Resolve crosshair aim point from camera ray (projected forward to muzzle plane so walls behind camera are ignored)
	const FVector MuzzleLoc = GetMuzzleWorldLocation();
	const FVector AimDir = Dir.GetSafeNormal();
	const float ForwardToMuzzle = FMath::Max(0.f, FVector::DotProduct(MuzzleLoc - Start, AimDir));
	const FVector AimTraceStart = Start + AimDir * ForwardToMuzzle;
	const FVector AimTraceEnd = AimTraceStart + AimDir * Weapon.MaxRange;

	FVector AimPoint = AimTraceEnd;
	FHitResult AimHit;
	if (GetWorld()->LineTraceSingleByChannel(AimHit, AimTraceStart, AimTraceEnd, ECC_Visibility, QueryParams))
	{
		AimPoint = AimHit.ImpactPoint;
	}

	// 2) Prevent barrel-clipping exploit: verify clear path from chest/shoulder root to muzzle tip
	const FVector BarrelOrigin = OwnerCharacter->GetActorLocation() + FVector(0.f, 0.f, 52.f);
	FHitResult BarrelObstructionHit;
	const bool bBarrelClipped = GetWorld()->LineTraceSingleByChannel(
		BarrelObstructionHit, BarrelOrigin, MuzzleLoc, ECC_Visibility, QueryParams);

	const FVector BaseMuzzleDir = (AimPoint - MuzzleLoc).IsNearlyZero()
		? AimDir
		: (AimPoint - MuzzleLoc).GetSafeNormal();

	TArray<FVector_NetQuantize> ShotEndPoints;
	ShotEndPoints.Reserve(Pellets);
	bool bAnyHit = false;
	float TotalDamageDealt = 0.f;
	bool bAnyHeadshot = false;

	for (int32 i = 0; i < Pellets; ++i)
	{
		const FVector ShotDir = (HalfAngleRad > 0.f) ? FMath::VRandCone(BaseMuzzleDir, HalfAngleRad) : BaseMuzzleDir;
		const FVector End = MuzzleLoc + ShotDir * Weapon.MaxRange;

		FHitResult Hit;
		const bool bHit = bBarrelClipped
			? (Hit = BarrelObstructionHit, true)
			: GetWorld()->LineTraceSingleByChannel(Hit, MuzzleLoc, End, ECC_Visibility, QueryParams);

		if (bHit)
		{
			bAnyHit = true;
			ShotEndPoints.Add(Hit.ImpactPoint);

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
				bool bIsHeadshot = false;
				const bool bCanHeadshot = HitActor->IsA<ACharacter>()
					&& !HitActor->IsA<ACentralBoss>()
					&& !HitActor->IsA<ANeutralRobot>();

				if (bCanHeadshot)
				{
					const FString BoneLower = Hit.BoneName.ToString().ToLower();
					if ((Hit.Component.IsValid() && Hit.Component->ComponentHasTag(FName(TEXT("Headshot")))) ||
						BoneLower.Contains(TEXT("head")) || BoneLower.Contains(TEXT("neck")))
					{
						bIsHeadshot = true;
					}
					else if (const ACharacter* TargetChar = Cast<ACharacter>(HitActor))
					{
						if (const USkeletalMeshComponent* TargetMesh = TargetChar->GetMesh())
						{
							if (TargetMesh->DoesSocketExist(FName(TEXT("head"))))
							{
								const FVector HeadLoc = TargetMesh->GetSocketLocation(FName(TEXT("head")));
								const FVector Impact(Hit.ImpactPoint);
								if (FVector::Dist(Impact, HeadLoc) <= 28.f ||
									(Impact.Z >= HeadLoc.Z - 14.f && FVector::Dist2D(Impact, HeadLoc) <= 28.f))
								{
									bIsHeadshot = true;
								}
							}
						}
					}
				}

				float PelletDmg = Weapon.BaseDamage * DamageMult;
				PelletDmg = ComputeFalloffDamage(Weapon, Hit.Distance, PelletDmg);
				if (bIsHeadshot)
				{
					PelletDmg *= HeadshotMultiplier;
					bAnyHeadshot = true;
				}

				if (ATPS_Player* VictimPlayer = Cast<ATPS_Player>(HitActor))
				{
					const EKillSourceType Src = (Weapon.WeaponType == EWeaponType::SniperRifle) ? EKillSourceType::SniperRifle
						: ((Weapon.WeaponType == EWeaponType::Shotgun) ? EKillSourceType::Shotgun : EKillSourceType::AssaultRifle);
					VictimPlayer->SetLastIncomingHitContext(Src, bIsHeadshot, ShotDir);
				}

				FPointDamageEvent DmgEvent(PelletDmg, Hit, ShotDir, nullptr);
				const float Applied = HitActor->TakeDamage(PelletDmg, DmgEvent, OwnerCharacter->GetController(), OwnerCharacter);
				TotalDamageDealt += Applied;
			}
		}
		else
		{
			ShotEndPoints.Add(End);
		}
	}

	const int32 RemainingAmmo = GetCurrentAmmo();
	const bool bLowAmmo = (Weapon.MaxAmmo >= 5) && (RemainingAmmo <= FMath::Max(1, FMath::CeilToInt(Weapon.MaxAmmo * 0.22f)));
	Multicast_PlayFireVisuals(ShotEndPoints, bAnyHit, Weapon.WeaponType, Weapon.FeelProfile, bAnyHeadshot, bLowAmmo);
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

			if (ATPS_Player* VictimPlayer = Cast<ATPS_Player>(HitActor))
			{
				VictimPlayer->SetLastIncomingHitContext(EKillSourceType::Melee, false, Dir);
			}

			const float MeleeDmg = Weapon.BaseDamage * DamageMult;
			FPointDamageEvent DmgEvent(MeleeDmg, Hit, Dir, nullptr);
			TotalDamageDealt += HitActor->TakeDamage(MeleeDmg, DmgEvent, OwnerCharacter->GetController(), OwnerCharacter);
		}
	}

	TArray<FVector_NetQuantize> MeleePoints;
	MeleePoints.Add(ImpactPos);
	Multicast_PlayFireVisuals(MeleePoints, DamagedActors.Num() > 0, EWeaponType::Melee, EWeaponFeelProfile::Melee, false, false);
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

FVector UPlayerCombatComp::GetMuzzleWorldLocation() const
{
	const FWeaponData Active = GetActiveWeaponData();
	if (!Active.bIsMelee && OwnerArmoryWeaponMesh.IsValid() && OwnerArmoryWeaponMesh->IsVisible() && OwnerArmoryWeaponMesh->GetStaticMesh() != nullptr)
	{
		const FBox B = OwnerArmoryWeaponMesh->GetStaticMesh()->GetBoundingBox();
		const FVector LocalMuzzle(0.f, B.Max.Y, FMath::Lerp(B.Min.Z, B.Max.Z, 0.72f));
		return OwnerArmoryWeaponMesh->GetComponentTransform().TransformPosition(LocalMuzzle);
	}
	if (Active.WeaponType != EWeaponType::SniperRifle && !Active.bIsMelee && OwnerAssaultRifleMesh != nullptr && OwnerAssaultRifleMesh->IsVisible())
	{
		if (MuzzleSocketName != NAME_None && OwnerAssaultRifleMesh->DoesSocketExist(MuzzleSocketName))
		{
			return OwnerAssaultRifleMesh->GetSocketLocation(MuzzleSocketName);
		}
		// M4 barrel tip in local skeletal mesh units (~+4.6 along +Y * 11.0 scale = ~50cm)
		return OwnerAssaultRifleMesh->GetComponentTransform().TransformPosition(FVector(0.f, 4.6f, 0.7f));
	}

	if (OwnerWeaponMesh != nullptr)
	{
		if (MuzzleSocketName != NAME_None && OwnerWeaponMesh->DoesSocketExist(MuzzleSocketName))
		{
			return OwnerWeaponMesh->GetSocketLocation(MuzzleSocketName);
		}
		return OwnerWeaponMesh->GetComponentTransform().TransformPosition(FVector(0.f, 445.f, 50.5f));
	}

	if (OwnerCharacter != nullptr)
	{
		return OwnerCharacter->GetPawnViewLocation()
			+ OwnerCharacter->GetActorForwardVector() * 55.f
			+ OwnerCharacter->GetActorRightVector() * 16.f
			- FVector(0.f, 0.f, 10.f);
	}

	return FVector::ZeroVector;
}

void UPlayerCombatComp::SpawnBulletTracers(const TArray<FVector_NetQuantize>& HitLocations, EWeaponFeelProfile FeelProfile) const
{
	UWorld* World = GetWorld();
	if (World == nullptr || HitLocations.Num() == 0)
	{
		return;
	}

	const FVector MuzzleLoc = GetMuzzleWorldLocation();
	const FVector AimForward = (OwnerCamera != nullptr)
		? OwnerCamera->GetForwardVector()
		: (OwnerCharacter != nullptr ? OwnerCharacter->GetActorForwardVector() : FVector::ForwardVector);

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	const bool bIsSniper = (FeelProfile == EWeaponFeelProfile::SniperRifle);
	const bool bIsDMR = (FeelProfile == EWeaponFeelProfile::DMR);
	const bool bIsShotgun = (FeelProfile == EWeaponFeelProfile::Shotgun);
	const bool bIsHeavyHandgun = (FeelProfile == EWeaponFeelProfile::HeavyHandgun);
	const bool bIsLMG = (FeelProfile == EWeaponFeelProfile::LMG);
	const bool bIsCompact = (FeelProfile == EWeaponFeelProfile::SMG || FeelProfile == EWeaponFeelProfile::MachinePistol || FeelProfile == EWeaponFeelProfile::LightPistol);

	FLinearColor TracerCol = RifleTracerColor;
	FLinearColor CoreCol(1.0f, 0.96f, 0.86f, 1.0f);
	float Radius = 2.2f;
	float Emissive = 45.f;
	float FlashDuration = 0.14f;

	if (bIsSniper)
	{
		TracerCol = SniperTracerColor;
		CoreCol = FLinearColor(0.88f, 0.98f, 1.0f, 1.0f);
		Radius = 3.0f;
		Emissive = 65.f;
		FlashDuration = 0.16f;
	}
	else if (bIsDMR)
	{
		TracerCol = FLinearColor(0.55f, 0.90f, 1.0f, 1.0f);
		CoreCol = FLinearColor(0.94f, 0.99f, 1.0f, 1.0f);
		Radius = 2.4f;
		Emissive = 54.f;
		FlashDuration = 0.15f;
	}
	else if (bIsHeavyHandgun)
	{
		TracerCol = FLinearColor(1.0f, 0.72f, 0.22f, 1.0f);
		Radius = 2.5f;
		Emissive = 54.f;
		FlashDuration = 0.15f;
	}
	else if (bIsLMG)
	{
		TracerCol = FLinearColor(1.0f, 0.48f, 0.12f, 1.0f);
		Radius = 2.35f;
		Emissive = 48.f;
		FlashDuration = 0.14f;
	}
	else if (bIsShotgun)
	{
		Radius = 1.6f;
		Emissive = 38.f;
		FlashDuration = 0.13f;
	}
	else if (bIsCompact)
	{
		Radius = 1.55f;
		Emissive = 35.f;
		FlashDuration = 0.11f;
	}

	for (int32 i = 0; i < HitLocations.Num(); ++i)
	{
		const FVector EndLoc(HitLocations[i]);
		FVector StartLoc = MuzzleLoc;

		// Prevent backward-flipping tracers when firing point-blank into geometry behind the muzzle
		const FVector ToEnd = EndLoc - StartLoc;
		if (ToEnd.SizeSquared() < 625.f)
		{
			continue;
		}
		if (FVector::DotProduct(ToEnd.GetSafeNormal(), AimForward) < 0.1f)
		{
			continue;
		}

		if (ABulletTracer* Flash = World->SpawnActor<ABulletTracer>(ABulletTracer::StaticClass(), StartLoc, FRotator::ZeroRotator, SpawnParams))
		{
			Flash->InitTracer(
				StartLoc,
				EndLoc,
				TracerCol,
				CoreCol,
				60000.f,
				1000.f,
				Radius,
				Emissive,
				FlashDuration,
				false,
				(i == 0)
			);
		}

		// Sniper and DMR shots leave a subtle lingering ionized vapor line that smoothly fades out
		if (bIsSniper || bIsDMR)
		{
			if (ABulletTracer* Vapor = World->SpawnActor<ABulletTracer>(ABulletTracer::StaticClass(), StartLoc, FRotator::ZeroRotator, SpawnParams))
			{
				Vapor->InitTracer(
					StartLoc,
					EndLoc,
					TracerCol,
					FLinearColor(0.75f, 0.94f, 1.0f, 1.0f),
					60000.f,
					1000.f,
					bIsSniper ? 1.6f : 1.15f,
					bIsSniper ? 16.f : 11.f,
					bIsSniper ? 0.55f : 0.28f,
					true,
					false
				);
			}
		}
	}
}

void UPlayerCombatComp::Multicast_PlayFireVisuals_Implementation(const TArray<FVector_NetQuantize>& HitLocations, bool bDidHit, EWeaponType WeaponType, EWeaponFeelProfile FeelProfile, bool bAnyHeadshot, bool bLowAmmo)
{
	UWorld* World = GetWorld();
	if (OwnerCharacter != nullptr && OwnerCharacter->GetMesh() != nullptr)
	{
		if (UPlayerAnim* Anim = Cast<UPlayerAnim>(OwnerCharacter->GetMesh()->GetAnimInstance()))
		{
			if (WeaponType == EWeaponType::Melee)
			{
				Anim->PlayMeleeSlashAnimation();
			}
			else
			{
				Anim->PlayFireAnimation();
			}
		}
	}

	const bool bIsLocal = (OwnerCharacter != nullptr && OwnerCharacter->IsLocallyControlled());
	const FVector MuzzleLoc = GetMuzzleWorldLocation();
	const FRotator FacingRot = (OwnerCamera != nullptr)
		? OwnerCamera->GetComponentRotation()
		: (OwnerCharacter != nullptr ? OwnerCharacter->GetActorRotation() : FRotator::ZeroRotator);

	if (WeaponType == EWeaponType::Melee)
	{
		const FVector Origin = (OwnerCharacter != nullptr) ? (OwnerCharacter->GetActorLocation() + FVector(0.f, 0.f, 35.f)) : MuzzleLoc;
		const FVector HitPos = (HitLocations.Num() > 0) ? FVector(HitLocations[0]) : (Origin + FacingRot.Vector() * 140.f);
		TPSAOSFeel::PlayMeleeSwing(World, Origin, FacingRot, bDidHit, HitPos);

		if (bIsLocal)
		{
			if (ATPS_Player* TPSPlayer = Cast<ATPS_Player>(OwnerCharacter))
			{
				TPSPlayer->TriggerCameraShake(bDidHit ? 0.45f : 0.16f, bDidHit ? 0.16f : 0.10f);
			}
		}
		return;
	}

	// Per-weapon firearm muzzle flash + layered spatial gunfire audio
	TPSAOSFeel::PlayWeaponFireProfile(World, FeelProfile, MuzzleLoc, FacingRot, bIsLocal, bLowAmmo);

	// Crisp per-weapon recoil & camera shake for local shooter
	if (bIsLocal)
	{
		if (ATPS_Player* TPSPlayer = Cast<ATPS_Player>(OwnerCharacter))
		{
			const bool bAiming = TPSPlayer->IsAiming();
			const float AimScale = bAiming ? 0.65f : 1.0f;

			float ShakeIntensity = 0.14f;
			float ShakeDur = 0.08f;
			float PitchKick = -0.26f;
			float YawRange = 0.10f;

			switch (FeelProfile)
			{
			case EWeaponFeelProfile::SniperRifle:
				ShakeIntensity = 0.58f; ShakeDur = 0.22f; PitchKick = -1.20f; YawRange = 0.22f; break;
			case EWeaponFeelProfile::Shotgun:
				ShakeIntensity = 0.52f; ShakeDur = 0.19f; PitchKick = -1.00f; YawRange = 0.30f; break;
			case EWeaponFeelProfile::HeavyHandgun:
				ShakeIntensity = 0.42f; ShakeDur = 0.16f; PitchKick = -0.82f; YawRange = 0.20f; break;
			case EWeaponFeelProfile::DMR:
				ShakeIntensity = 0.30f; ShakeDur = 0.13f; PitchKick = -0.58f; YawRange = 0.14f; break;
			case EWeaponFeelProfile::HeavyRifle:
				ShakeIntensity = 0.21f; ShakeDur = 0.10f; PitchKick = -0.36f; YawRange = 0.13f; break;
			case EWeaponFeelProfile::LMG:
				ShakeIntensity = 0.20f; ShakeDur = 0.10f; PitchKick = -0.30f; YawRange = 0.18f; break;
			case EWeaponFeelProfile::LightPistol:
				ShakeIntensity = 0.15f; ShakeDur = 0.08f; PitchKick = -0.28f; YawRange = 0.09f; break;
			case EWeaponFeelProfile::SMG:
				ShakeIntensity = 0.10f; ShakeDur = 0.07f; PitchKick = -0.18f; YawRange = 0.12f; break;
			case EWeaponFeelProfile::MachinePistol:
				ShakeIntensity = 0.11f; ShakeDur = 0.07f; PitchKick = -0.20f; YawRange = 0.16f; break;
			case EWeaponFeelProfile::AssaultRifle:
			default:
				ShakeIntensity = 0.14f; ShakeDur = 0.08f; PitchKick = -0.26f; YawRange = 0.10f; break;
			}

			TPSPlayer->TriggerCameraShake(ShakeIntensity * AimScale, ShakeDur);
			TPSPlayer->AddControllerPitchInput(PitchKick * AimScale);
			TPSPlayer->AddControllerYawInput(FMath::FRandRange(-YawRange, YawRange) * AimScale);
		}
	}

	if (bEnableBulletTracers)
	{
		SpawnBulletTracers(HitLocations, FeelProfile);
	}

	// Surface/target-aware impact VFX & SFX (capped at 4 impacts per shot for Niagara/Cascade budget)
	if (bDidHit && HitLocations.Num() > 0 && World != nullptr)
	{
		const int32 MaxImpacts = FMath::Min(HitLocations.Num(), 4);
		for (int32 i = 0; i < MaxImpacts; ++i)
		{
			const FVector ImpactLoc(HitLocations[i]);
			const FVector IncomingDir = (ImpactLoc - MuzzleLoc).GetSafeNormal();
			const FVector ApproxNormal = -IncomingDir;

			// Classify impact surface locally (lightweight small overlap/trace check)
			ETPSImpactSurface Surface = ETPSImpactSurface::Concrete;
			FCollisionQueryParams SurfaceParams;
			SurfaceParams.AddIgnoredActor(OwnerCharacter);
			FHitResult SurfHit;
			if (World->LineTraceSingleByChannel(SurfHit, ImpactLoc - IncomingDir * 24.f, ImpactLoc + IncomingDir * 24.f, ECC_Visibility, SurfaceParams))
			{
				AActor* HitAct = SurfHit.GetActor();
				if (HitAct != nullptr)
				{
					const FString ClassName = HitAct->GetClass()->GetName();
					if (HitAct->IsA<ACharacter>() || ClassName.Contains(TEXT("Minion")) || ClassName.Contains(TEXT("Boss")) || ClassName.Contains(TEXT("NeutralRobot")))
					{
						Surface = (bAnyHeadshot && i == 0 && HitAct->IsA<ACharacter>())
							? ETPSImpactSurface::EnemyHeadshot
							: ETPSImpactSurface::EnemyBody;
					}
					else if (ClassName.Contains(TEXT("Turret")) || ClassName.Contains(TEXT("ProductionCore")))
					{
						Surface = ETPSImpactSurface::Metal;
					}
					else if (SurfHit.GetComponent() != nullptr)
					{
						const FString CompName = SurfHit.GetComponent()->GetName();
						if (CompName.Contains(TEXT("Shield")))
						{
							Surface = ETPSImpactSurface::Shield;
						}
						else if (CompName.Contains(TEXT("Metal")) || CompName.Contains(TEXT("Container")) || CompName.Contains(TEXT("Tower")) || CompName.Contains(TEXT("Truck")) || CompName.Contains(TEXT("Gantry")))
						{
							Surface = ETPSImpactSurface::Metal;
						}
					}
				}
				TPSAOSFeel::PlayBulletImpact(World, ImpactLoc, SurfHit.ImpactNormal, Surface);
			}
			else
			{
				TPSAOSFeel::PlayBulletImpact(World, ImpactLoc, ApproxNormal, Surface);
			}

			if (ImpactEffect != nullptr && i == 0)
			{
				UGameplayStatics::SpawnEmitterAtLocation(World, ImpactEffect, ImpactLoc);
			}
		}
	}
}

void UPlayerCombatComp::NotifyExternalHitMarker(float DamageDealt, bool bIsHeadshot)
{
	if (GetOwner() != nullptr && GetOwner()->HasAuthority() && DamageDealt > 0.f)
	{
		Client_NotifyHitMarker(DamageDealt, bIsHeadshot);
	}
}

void UPlayerCombatComp::Client_NotifyHitMarker_Implementation(float DamageDealt, bool bIsHeadshot)
{
	OnHitMarker.Broadcast(DamageDealt, bIsHeadshot);
	TPSAOSFeel::PlayHitMarkerSound(GetWorld(), bIsHeadshot, false);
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
	if (OwnerCharacter != nullptr)
	{
		TPSAOSFeel::PlayReloadSound(GetWorld(), OwnerCharacter->GetActorLocation(), false);
	}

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
	if (OwnerCharacter != nullptr)
	{
		TPSAOSFeel::PlayReloadSound(GetWorld(), OwnerCharacter->GetActorLocation(), true);
	}
}

bool UPlayerCombatComp::IsWeaponSlotEmpty(int32 SlotIndex) const
{
	if (!WeaponSlots.IsValidIndex(SlotIndex))
	{
		return true;
	}
	const FWeaponData& W = WeaponSlots[SlotIndex];
	return !W.bIsMelee && W.MaxAmmo <= 0;
}

void UPlayerCombatComp::SwitchWeaponSlot(int32 NewSlotIndex)
{
	if (!WeaponSlots.IsValidIndex(NewSlotIndex) || NewSlotIndex == ActiveSlotIndex || IsWeaponSlotEmpty(NewSlotIndex))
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
	if (!WeaponSlots.IsValidIndex(NewSlotIndex) || NewSlotIndex == ActiveSlotIndex || IsWeaponSlotEmpty(NewSlotIndex))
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
	if (OwnerCharacter != nullptr)
	{
		TPSAOSFeel::PlayWeaponSwitchSound(GetWorld(), OwnerCharacter->GetActorLocation());
	}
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

void UPlayerCombatComp::EquipArmoryWeapon(int32 SlotIndex, const FWeaponData& NewWeaponData)
{
	if (!WeaponSlots.IsValidIndex(SlotIndex))
	{
		return;
	}
	WeaponSlots[SlotIndex] = NewWeaponData;
	if (GetOwner() != nullptr && GetOwner()->HasAuthority())
	{
		if (SlotAmmo.Num() < WeaponSlots.Num())
		{
			SlotAmmo.SetNum(WeaponSlots.Num());
		}
		SlotAmmo[SlotIndex] = NewWeaponData.MaxAmmo;
		bIsReloading = false;
		if (GetWorld() != nullptr)
		{
			GetWorld()->GetTimerManager().ClearTimer(ReloadTimerHandle);
		}
	}
	if (ActiveSlotIndex == SlotIndex)
	{
		if (IsWeaponSlotEmpty(SlotIndex) && WeaponSlots.IsValidIndex(1) && !IsWeaponSlotEmpty(1))
		{
			ActiveSlotIndex = 1;
		}
		ApplyActiveWeaponMesh();
		OnWeaponSwitched.Broadcast(ActiveSlotIndex, WeaponSlots[ActiveSlotIndex]);
		OnAmmoChanged.Broadcast(ActiveSlotIndex, GetCurrentAmmo(), GetMaxAmmo());
	}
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
	if (!WeaponSlots.IsValidIndex(ActiveSlotIndex))
	{
		return;
	}

	const FWeaponData& Active = WeaponSlots[ActiveSlotIndex];
	const bool bIsMelee = Active.bIsMelee || (Active.WeaponType == EWeaponType::Melee);
	const bool bHasCustomMesh = !bIsMelee && (Active.WeaponMesh != nullptr) && OwnerArmoryWeaponMesh.IsValid();
	const bool bIsSniper = !bIsMelee && !bHasCustomMesh && (Active.WeaponType == EWeaponType::SniperRifle);
	const bool bIsRifle = !bIsMelee && !bHasCustomMesh && !bIsSniper;

	if (OwnerArmoryWeaponMesh.IsValid())
	{
		if (bHasCustomMesh)
		{
			OwnerArmoryWeaponMesh->SetStaticMesh(Active.WeaponMesh);
			// Sidearms (Slot 1) sit snugly inside the right palm; Primary rifles (Slot 0) sit at the rifle grip offset
			const FVector GripLoc = (ActiveSlotIndex == 1)
				? FVector(-5.f, 3.f, -1.5f)
				: FVector(-14.f, 4.f, -2.f);
			OwnerArmoryWeaponMesh->SetRelativeLocation(GripLoc);
			OwnerArmoryWeaponMesh->SetVisibility(true, true);
		}
		else
		{
			OwnerArmoryWeaponMesh->SetVisibility(false, true);
		}
	}
	if (OwnerAssaultRifleMesh != nullptr)
	{
		OwnerAssaultRifleMesh->SetVisibility(bIsRifle, true);
	}
	if (OwnerKnifeMesh != nullptr)
	{
		OwnerKnifeMesh->SetVisibility(bIsMelee, true);
	}
	if (OwnerWeaponMesh != nullptr)
	{
		// SniperMesh is shown only on Sniper slot (or as fallback if M4 mesh failed to load)
		// Preserve Blueprint's configured RelativeScale3D (0.14) untouched
		const bool bShowSniper = bIsSniper || (bIsRifle && OwnerAssaultRifleMesh == nullptr);
		OwnerWeaponMesh->SetVisibility(bShowSniper, true);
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
	if (OwnerCharacter != nullptr)
	{
		TPSAOSFeel::PlayWeaponSwitchSound(GetWorld(), OwnerCharacter->GetActorLocation());
	}
}

void UPlayerCombatComp::OnRep_SlotAmmo()
{
	OnAmmoChanged.Broadcast(ActiveSlotIndex, GetCurrentAmmo(), GetMaxAmmo());
}

void UPlayerCombatComp::OnRep_IsReloading()
{
	OnReloadStateChanged.Broadcast(bIsReloading);
	if (OwnerCharacter != nullptr)
	{
		TPSAOSFeel::PlayReloadSound(GetWorld(), OwnerCharacter->GetActorLocation(), !bIsReloading);
	}
}
