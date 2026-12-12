#include "TurretActor.h"

#include "BulletTracer.h"
#include "CentralBoss.h"
#include "RobotMinion.h"
#include "TPSAOSFeel.h"
#include "TPSAOSGameMode.h"
#include "TPSAOSGameState.h"
#include "TPSAOSPlayerState.h"
#include "TPS_Player.h"
#include "Components/DecalComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/DamageEvents.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

ATurretActor::ATurretActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	TurretMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TurretMesh"));
	RootComponent = TurretMesh;

	TurretYawMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TurretYawMesh"));
	TurretYawMesh->SetupAttachment(TurretMesh);
	TurretYawMesh->SetRelativeLocation(FVector(-0.0184f, 0.f, 0.2789f));

	TurretHeadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TurretHeadMesh"));
	TurretHeadMesh->SetupAttachment(TurretYawMesh);
	TurretHeadMesh->SetRelativeLocation(FVector(0.f, 0.f, 0.2711f));

	TurretBarrelMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TurretBarrelMesh"));
	TurretBarrelMesh->SetupAttachment(TurretHeadMesh);
	TurretBarrelMesh->SetRelativeLocation(FVector::ZeroVector);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> BaseAsset(TEXT("/Game/Asset/Turret/Parts/SM_Turret_Base.SM_Turret_Base"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> YawAsset(TEXT("/Game/Asset/Turret/Parts/SM_Turret_YawRing.SM_Turret_YawRing"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> HeadAsset(TEXT("/Game/Asset/Turret/Parts/SM_Turret_Head.SM_Turret_Head"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BarrelAsset(TEXT("/Game/Asset/Turret/Parts/SM_Turret_Barrel.SM_Turret_Barrel"));

	if (BaseAsset.Succeeded() && YawAsset.Succeeded() && HeadAsset.Succeeded() && BarrelAsset.Succeeded())
	{
		TurretMesh->SetStaticMesh(BaseAsset.Object);
		TurretMesh->SetWorldScale3D(FVector(840.f, 840.f, 840.f));
		TurretYawMesh->SetStaticMesh(YawAsset.Object);
		TurretHeadMesh->SetStaticMesh(HeadAsset.Object);
		TurretBarrelMesh->SetStaticMesh(BarrelAsset.Object);
	}
	else
	{
		static ConstructorHelpers::FObjectFinder<UStaticMesh> TurretAsset(TEXT("/Game/Asset/Turret/SM_SciFi_Turret.SM_SciFi_Turret"));
		if (TurretAsset.Succeeded())
		{
			TurretMesh->SetStaticMesh(TurretAsset.Object);
			TurretMesh->SetWorldScale3D(FVector(840.f, 840.f, 840.f));
		}
		else
		{
			static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderAsset(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
			if (CylinderAsset.Succeeded())
			{
				TurretMesh->SetStaticMesh(CylinderAsset.Object);
				TurretMesh->SetWorldScale3D(FVector(1.3f, 1.3f, 3.0f));
			}
		}
	}

	if (TurretMesh != nullptr) TurretMesh->SetReceivesDecals(false);
	if (TurretYawMesh != nullptr) TurretYawMesh->SetReceivesDecals(false);
	if (TurretHeadMesh != nullptr) TurretHeadMesh->SetReceivesDecals(false);
	if (TurretBarrelMesh != nullptr) TurretBarrelMesh->SetReceivesDecals(false);

	StatusText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("StatusText"));
	StatusText->SetupAttachment(RootComponent);
	StatusText->SetUsingAbsoluteScale(true);
	StatusText->SetRelativeLocation(FVector(0.f, 0.f, 1.15f));
	StatusText->SetHorizontalAlignment(EHTA_Center);
	StatusText->SetWorldSize(42.f);

	RangeIndicatorDecal = CreateDefaultSubobject<UDecalComponent>(TEXT("RangeIndicatorDecal"));
	RangeIndicatorDecal->SetupAttachment(RootComponent);
	RangeIndicatorDecal->SetUsingAbsoluteScale(true);
	RangeIndicatorDecal->SetRelativeLocation(FVector::ZeroVector);
	RangeIndicatorDecal->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
	RangeIndicatorDecal->DecalSize = FVector(400.f, AttackRange, AttackRange);

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> RangeMatAsset(
		TEXT("/Game/Asset/Turret/M_TurretRangeIndicator.M_TurretRangeIndicator"));
	if (RangeMatAsset.Succeeded())
	{
		RangeIndicatorMaterial = RangeMatAsset.Object;
		RangeIndicatorDecal->SetDecalMaterial(RangeIndicatorMaterial);
	}

	// Out-of-range hexagonal energy shield wrapped tightly around the turret body (Sphere radius = 50cm at scale 1)
	OutOfRangeShieldMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("OutOfRangeShieldMesh"));
	OutOfRangeShieldMesh->SetupAttachment(RootComponent);
	OutOfRangeShieldMesh->SetUsingAbsoluteScale(true);
	OutOfRangeShieldMesh->SetRelativeLocation(FVector::ZeroVector);
	OutOfRangeShieldMesh->SetWorldScale3D(FVector(10.4f, 10.4f, 11.6f));
	OutOfRangeShieldMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OutOfRangeShieldMesh->SetCastShadow(false);
	OutOfRangeShieldMesh->SetReceivesDecals(false);
	OutOfRangeShieldMesh->SetVisibility(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> ShieldSphereAsset(
		TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (ShieldSphereAsset.Succeeded())
	{
		OutOfRangeShieldMesh->SetStaticMesh(ShieldSphereAsset.Object);
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShieldMatAsset(
		TEXT("/Game/Asset/Turret/M_TurretHexShield.M_TurretHexShield"));
	if (ShieldMatAsset.Succeeded())
	{
		ShieldMaterial = ShieldMatAsset.Object;
		OutOfRangeShieldMesh->SetMaterial(0, ShieldMaterial);
	}
}

void ATurretActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	UpdateRangeIndicator();
}

void ATurretActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATurretActor, Team);
	DOREPLIFETIME(ATurretActor, CurrentHP);
	DOREPLIFETIME(ATurretActor, bIsDestroyed);
}

void ATurretActor::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		CurrentHP = MaxHP;
		bIsDestroyed = false;
	}
	if (StatusText != nullptr)
	{
		StatusText->SetVisibility(false);
		StatusText->SetHiddenInGame(true);
	}
	if (OutOfRangeShieldMesh != nullptr)
	{
		OutOfRangeShieldMesh->SetUsingAbsoluteScale(true);
		OutOfRangeShieldMesh->SetWorldLocation(GetActorLocation() + FVector(0.f, 0.f, 320.f));
		OutOfRangeShieldMesh->SetWorldScale3D(FVector(10.4f, 10.4f, 11.6f));
		OutOfRangeShieldMesh->SetVisibility(false);
	}
	ShieldVisualAlpha = 0.f;
	UpdateStatusText();
	UpdateRangeIndicator();
}

void ATurretActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (bIsDestroyed)
	{
		return;
	}

	// Smoothly fade out the hexagonal out-of-range shield dome after blocking a hit
	if (ShieldVisualAlpha > 0.f)
	{
		ShieldVisualAlpha = FMath::Max(0.f, ShieldVisualAlpha - DeltaTime * 0.75f);
		if (ShieldMID != nullptr)
		{
			ShieldMID->SetScalarParameterValue(TEXT("ShieldOpacity"), ShieldVisualAlpha);
		}
		if (ShieldVisualAlpha <= 0.01f && OutOfRangeShieldMesh != nullptr)
		{
			OutOfRangeShieldMesh->SetVisibility(false);
		}
	}

	// Update range indicator: soft opacity + enemy turrets only appear when local player approaches range
	if (bShowRangeIndicator && RangeIndicatorDecal != nullptr && GetWorld() != nullptr)
	{
		bool bEnemyPlayerInRange = false;
		const float RangeSq = FMath::Square(AttackRange);
		const FVector MyLoc = GetActorLocation();
		for (TActorIterator<ATPS_Player> It(GetWorld()); It; ++It)
		{
			ATPS_Player* Player = *It;
			if (Player != nullptr && TPSAOSTeamUtils::IsActorAlive(Player) && TPSAOSTeamUtils::AreEnemies(this, Player))
			{
				if (FVector::DistSquared(MyLoc, Player->GetActorLocation()) <= RangeSq)
				{
					bEnemyPlayerInRange = true;
					break;
				}
			}
		}

		if (bAlertRangeVisual != bEnemyPlayerInRange)
		{
			bAlertRangeVisual = bEnemyPlayerInRange;
			UpdateRangeIndicator();
		}

		// Determine proximity fade for enemy turret relative to local player
		APawn* LocalPawn = nullptr;
		if (APlayerController* LocalPC = GetWorld()->GetFirstPlayerController())
		{
			LocalPawn = LocalPC->GetPawn();
		}

		const bool bIsEnemyToLocal = (LocalPawn != nullptr) && TPSAOSTeamUtils::AreEnemies(this, LocalPawn);
		if (bIsEnemyToLocal)
		{
			constexpr float RevealBuffer = 900.f; // Start fading in ~9m outside turret range
			const float Dist2D = FVector::Dist2D(MyLoc, LocalPawn->GetActorLocation());
			const float MaxRevealDist = AttackRange + RevealBuffer;

			if (Dist2D >= MaxRevealDist)
			{
				if (RangeIndicatorDecal->IsVisible())
				{
					RangeIndicatorDecal->SetVisibility(false);
				}
			}
			else
			{
				if (!RangeIndicatorDecal->IsVisible())
				{
					RangeIndicatorDecal->SetVisibility(true);
				}
				if (RangeIndicatorMID != nullptr)
				{
					float TargetOpacity = 0.24f;
					if (Dist2D > AttackRange)
					{
						const float FadeAlpha = FMath::Clamp(1.0f - (Dist2D - AttackRange) / RevealBuffer, 0.0f, 1.0f);
						TargetOpacity = 0.24f * FadeAlpha;
					}
					else if (bAlertRangeVisual)
					{
						TargetOpacity = 0.28f + 0.12f * (0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * 6.0f));
					}
					RangeIndicatorMID->SetScalarParameterValue(TEXT("OpacityScale"), TargetOpacity);
				}
			}
		}
		else
		{
			// Friendly turret: always visible with balanced, clear opacity
			if (!RangeIndicatorDecal->IsVisible())
			{
				RangeIndicatorDecal->SetVisibility(true);
			}
			if (RangeIndicatorMID != nullptr)
			{
				const float FriendlyOpacity = bAlertRangeVisual
					? (0.26f + 0.10f * (0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * 6.0f)))
					: 0.18f;
				RangeIndicatorMID->SetScalarParameterValue(TEXT("OpacityScale"), FriendlyOpacity);
			}
		}
	}

	// Aim turret head (Yaw + Pitch) toward best target and update barrel recoil smoothly
	AActor* BestTarget = FindBestTarget();
	UpdateAimAndRecoil(DeltaTime, BestTarget);

	if (!HasAuthority())
	{
		return;
	}
	if (const ATPSAOSGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATPSAOSGameState>() : nullptr)
	{
		if (GS->IsMatchEndedOrCinematic())
		{
			return;
		}
	}

	AttackCooldown -= DeltaTime;
	if (AttackCooldown <= 0.f && BestTarget != nullptr)
	{
		PerformAttack(BestTarget);
		AttackCooldown = AttackInterval;
	}
}

bool ATurretActor::HasEnemyMinionInRange() const
{
	if (GetWorld() == nullptr)
	{
		return false;
	}

	const float RangeSq = FMath::Square(AttackRange);
	const FVector MyLoc = GetActorLocation();

	for (TActorIterator<ARobotMinion> It(GetWorld()); It; ++It)
	{
		ARobotMinion* Minion = *It;
		if (Minion != nullptr && TPSAOSTeamUtils::IsActorAlive(Minion) && TPSAOSTeamUtils::AreEnemies(this, Minion))
		{
			if (FVector::DistSquared(MyLoc, Minion->GetActorLocation()) <= RangeSq)
			{
				return true;
			}
		}
	}
	for (TActorIterator<ACentralBoss> It(GetWorld()); It; ++It)
	{
		ACentralBoss* Boss = *It;
		if (Boss != nullptr && Boss->IsAlliedLanePush() &&
			TPSAOSTeamUtils::IsActorAlive(Boss) && TPSAOSTeamUtils::AreEnemies(this, Boss))
		{
			if (FVector::DistSquared2D(MyLoc, Boss->GetActorLocation()) <= RangeSq)
			{
				return true;
			}
		}
	}
	return false;
}

AActor* ATurretActor::FindBestTarget() const
{
	if (GetWorld() == nullptr)
	{
		return nullptr;
	}

	const float RangeSq = FMath::Square(AttackRange);
	const FVector MyLoc = GetActorLocation();

	// Priority 1: Closest enemy minion or enemy allied lane-pushing boss in range
	AActor* BestMinion = nullptr;
	float BestMinionDistSq = RangeSq;
	for (TActorIterator<ARobotMinion> It(GetWorld()); It; ++It)
	{
		ARobotMinion* Minion = *It;
		if (Minion != nullptr && TPSAOSTeamUtils::IsActorAlive(Minion) && TPSAOSTeamUtils::AreEnemies(this, Minion))
		{
			const float DistSq = FVector::DistSquared(MyLoc, Minion->GetActorLocation());
			if (DistSq <= BestMinionDistSq)
			{
				BestMinionDistSq = DistSq;
				BestMinion = Minion;
			}
		}
	}
	for (TActorIterator<ACentralBoss> It(GetWorld()); It; ++It)
	{
		ACentralBoss* Boss = *It;
		if (Boss != nullptr && Boss->IsAlliedLanePush() &&
			TPSAOSTeamUtils::IsActorAlive(Boss) && TPSAOSTeamUtils::AreEnemies(this, Boss))
		{
			const float DistSq = FVector::DistSquared2D(MyLoc, Boss->GetActorLocation());
			if (DistSq <= BestMinionDistSq)
			{
				BestMinionDistSq = DistSq;
				BestMinion = Boss;
			}
		}
	}
	if (BestMinion != nullptr)
	{
		return BestMinion;
	}

	// Priority 2: Closest enemy player in range
	AActor* BestPlayer = nullptr;
	float BestPlayerDistSq = RangeSq;
	for (TActorIterator<ATPS_Player> It(GetWorld()); It; ++It)
	{
		ATPS_Player* Player = *It;
		if (Player != nullptr && TPSAOSTeamUtils::IsActorAlive(Player) && TPSAOSTeamUtils::AreEnemies(this, Player))
		{
			const float DistSq = FVector::DistSquared(MyLoc, Player->GetActorLocation());
			if (DistSq <= BestPlayerDistSq)
			{
				BestPlayerDistSq = DistSq;
				BestPlayer = Player;
			}
		}
	}
	return BestPlayer;
}

void ATurretActor::PerformAttack(AActor* Target)
{
	if (Target == nullptr)
	{
		return;
	}
	FDamageEvent DmgEvent;
	Target->TakeDamage(AttackDamage, DmgEvent, nullptr, this);
	Multicast_OnAttackVisual(Target->GetActorLocation());
}

void ATurretActor::Multicast_OnAttackVisual_Implementation(FVector_NetQuantize TargetLocation)
{
	TriggerBarrelRecoil();

	UWorld* World = GetWorld();
	if (World == nullptr || bIsDestroyed)
	{
		return;
	}

	const FVector MuzzleLoc = (TurretBarrelMesh != nullptr)
		? (TurretBarrelMesh->GetComponentLocation() + TurretBarrelMesh->GetForwardVector() * 110.f)
		: (GetActorLocation() + FVector(0.f, 0.f, 340.f));
	const FVector EndLoc(TargetLocation);
	const FRotator ShotRot = (EndLoc - MuzzleLoc).Rotation();

	const FLinearColor TeamCol = (Team == ETeamType::Blue)
		? FLinearColor(0.12f, 0.72f, 1.0f, 1.0f)
		: FLinearColor(1.0f, 0.24f, 0.12f, 1.0f);
	const FLinearColor CoreCol = (Team == ETeamType::Blue)
		? FLinearColor(0.85f, 0.97f, 1.0f, 1.0f)
		: FLinearColor(1.0f, 0.90f, 0.78f, 1.0f);

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ABulletTracer* Beam = World->SpawnActor<ABulletTracer>(ABulletTracer::StaticClass(), MuzzleLoc, FRotator::ZeroRotator, SpawnParams))
	{
		Beam->InitTracer(MuzzleLoc, EndLoc, TeamCol, CoreCol, 55000.f, 1100.f, 5.2f, 70.f, 0.22f, false, true);
	}

	TPSAOSFeel::SpawnNiagara(World, TEXT("/Game/MuzzleFlash/MuzzleFlash/Niagara/NS_MuzzleFlash.NS_MuzzleFlash"), MuzzleLoc, ShotRot, FVector(1.55f));
	TPSAOSFeel::SpawnNiagara(World, TEXT("/Game/Fire_EXP_Vol01_Free/Niagara/EXP/NS_Sub_EXP_Small_002.NS_Sub_EXP_Small_002"), EndLoc, FRotator::ZeroRotator, FVector(0.55f));
	TPSAOSFeel::PlaySound3D(World, TEXT("/Game/Asset/SniperGun/Rifle.Rifle"), MuzzleLoc, ETPSAudioRange::Weapon, 0.92f, 0.64f, 0.74f);
	TPSAOSFeel::PlaySound3D(World, TEXT("/Game/Asset/StarterContent/Audio/Fire_Sparks01.Fire_Sparks01"), MuzzleLoc, ETPSAudioRange::Weapon, 0.42f, 0.85f, 0.95f);
}

void ATurretActor::Multicast_TriggerOutOfRangeShield_Implementation()
{
	if (bIsDestroyed || OutOfRangeShieldMesh == nullptr)
	{
		return;
	}

	if (ShieldMID == nullptr && ShieldMaterial != nullptr)
	{
		ShieldMID = UMaterialInstanceDynamic::Create(ShieldMaterial, this);
		if (ShieldMID != nullptr)
		{
			OutOfRangeShieldMesh->SetMaterial(0, ShieldMID);
		}
	}

	if (ShieldMID != nullptr)
	{
		const FLinearColor TeamShieldCol = (Team == ETeamType::Blue)
			? FLinearColor(0.14f, 0.72f, 1.0f, 1.0f)
			: FLinearColor(1.0f, 0.22f, 0.14f, 1.0f);
		ShieldMID->SetVectorParameterValue(TEXT("ShieldColor"), TeamShieldCol);
		ShieldMID->SetScalarParameterValue(TEXT("EmissiveBoost"), 4.8f);
		ShieldMID->SetScalarParameterValue(TEXT("ShieldOpacity"), 1.0f);
	}

	ShieldVisualAlpha = 1.0f;
	OutOfRangeShieldMesh->SetVisibility(true);
	TPSAOSFeel::PlayBulletImpact(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 260.f), FVector::UpVector, ETPSImpactSurface::Shield);
}

void ATurretActor::TriggerBarrelRecoil()
{
	CurrentRecoilOffset = BarrelRecoilDistance;
	if (TurretBarrelMesh != nullptr)
	{
		TurretBarrelMesh->SetRelativeLocation(FVector(-CurrentRecoilOffset, 0.f, 0.f));
	}
}

void ATurretActor::UpdateAimAndRecoil(float DeltaTime, AActor* AimTarget)
{
	// 1) Yaw + Pitch tracking toward AimTarget (including jumping players' Z height)
	if (AimTarget != nullptr && TurretYawMesh != nullptr && TurretHeadMesh != nullptr)
	{
		const FVector AimOrigin = TurretHeadMesh->GetComponentLocation();
		const FVector TargetLoc = AimTarget->GetActorLocation();
		const FVector ToTarget = TargetLoc - AimOrigin;

		if (!ToTarget.IsNearlyZero())
		{
			const FRotator WorldAimRot = ToTarget.Rotation();
			const FRotator LocalAimRot = GetActorTransform().InverseTransformRotation(WorldAimRot.Quaternion()).Rotator();

			const FRotator CurrentYawRot(0.f, CurrentTurretYaw, 0.f);
			const FRotator TargetYawRot(0.f, LocalAimRot.Yaw, 0.f);
			CurrentTurretYaw = FMath::RInterpTo(CurrentYawRot, TargetYawRot, DeltaTime, TurretYawSpeed).Yaw;

			const float ClampedTargetPitch = FMath::Clamp(LocalAimRot.Pitch, MinPitchAngle, MaxPitchAngle);
			CurrentTurretPitch = FMath::FInterpTo(CurrentTurretPitch, ClampedTargetPitch, DeltaTime, TurretPitchSpeed);

			TurretYawMesh->SetRelativeRotation(FRotator(0.f, CurrentTurretYaw, 0.f));
			TurretHeadMesh->SetRelativeRotation(FRotator(CurrentTurretPitch, 0.f, 0.f));
		}
	}
	else if (TurretHeadMesh != nullptr && !FMath::IsNearlyZero(CurrentTurretPitch, 0.1f))
	{
		// Smoothly return Pitch to level when no target is in range
		CurrentTurretPitch = FMath::FInterpTo(CurrentTurretPitch, 0.f, DeltaTime, TurretPitchSpeed * 0.5f);
		TurretHeadMesh->SetRelativeRotation(FRotator(CurrentTurretPitch, 0.f, 0.f));
	}

	// 2) Smooth barrel recoil recovery back to 0 along local X
	if (TurretBarrelMesh != nullptr && CurrentRecoilOffset > 0.f)
	{
		CurrentRecoilOffset = FMath::FInterpTo(CurrentRecoilOffset, 0.f, DeltaTime, BarrelRecoilRecoverySpeed);
		if (CurrentRecoilOffset < 0.0005f)
		{
			CurrentRecoilOffset = 0.f;
		}
		TurretBarrelMesh->SetRelativeLocation(FVector(-CurrentRecoilOffset, 0.f, 0.f));
	}
}

float ATurretActor::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
                               AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || bIsDestroyed || DamageAmount <= 0.f)
	{
		return 0.f;
	}
	if (DamageCauser != nullptr && !TPSAOSTeamUtils::AreEnemies(this, DamageCauser))
	{
		return 0.f;
	}

	// Block all damage from outside turret AttackRange and flash the hexagonal energy shield!
	const AActor* Attacker = (EventInstigator != nullptr && EventInstigator->GetPawn() != nullptr)
		? Cast<AActor>(EventInstigator->GetPawn())
		: DamageCauser;
	if (Attacker != nullptr)
	{
		const float Dist2D = FVector::Dist2D(GetActorLocation(), Attacker->GetActorLocation());
		if (Dist2D > AttackRange)
		{
			Multicast_TriggerOutOfRangeShield();
			return 0.f;
		}
	}

	float FinalDamage = DamageAmount;

	// Design doc 12.3: players deal 35% to structures, and 8.75% without friendly minions in range
	if (DamageCauser != nullptr && DamageCauser->IsA<ATPS_Player>())
	{
		FinalDamage *= PlayerDamageMultiplier;
		if (!HasEnemyMinionInRange())
		{
			FinalDamage *= NoMinionProtectionMultiplier;
		}
	}

	const float ActualDamage = FMath::Min(CurrentHP, FinalDamage);
	CurrentHP = FMath::Clamp(CurrentHP - ActualDamage, 0.f, MaxHP);
	OnHealthChanged.Broadcast(CurrentHP, MaxHP);
	UpdateStatusText();

	if (CurrentHP <= 0.f)
	{
		bIsDestroyed = true;
		OnRep_Destroyed();
		OnTurretDestroyed.Broadcast(this);

		ATPS_Player* KillerPlayer = Cast<ATPS_Player>(EventInstigator ? EventInstigator->GetPawn() : DamageCauser);
		if (KillerPlayer != nullptr)
		{
			FKillConfirmData Confirm;
			Confirm.TargetType = EKillTargetType::Turret;
			Confirm.VictimName = (Team == ETeamType::Blue) ? TEXT("BLUE TURRET") : TEXT("RED TURRET");
			Confirm.XPReward = 0;
			KillerPlayer->Client_NotifyKillConfirmed(Confirm);
		}
		if (ATPSAOSGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATPSAOSGameState>() : nullptr)
		{
			FKillFeedEvent FeedEvt;
			const APlayerState* KPS = KillerPlayer ? KillerPlayer->GetPlayerState() : nullptr;
			FeedEvt.KillerName = (KPS != nullptr && !KPS->GetPlayerName().IsEmpty())
				? KPS->GetPlayerName()
				: ((Team == ETeamType::Blue) ? TEXT("RED TEAM") : TEXT("BLUE TEAM"));
			FeedEvt.KillerTeam = (Team == ETeamType::Blue) ? ETeamType::Red : ETeamType::Blue;
			FeedEvt.KillerPlayerId = KPS ? KPS->GetPlayerId() : -1;
			FeedEvt.VictimName = (Team == ETeamType::Blue) ? TEXT("BLUE TURRET") : TEXT("RED TURRET");
			FeedEvt.VictimTeam = Team;
			FeedEvt.TargetType = EKillTargetType::Turret;
			FeedEvt.WeaponSource = EKillSourceType::AssaultRifle;
			GS->Multicast_BroadcastKillFeed(FeedEvt);
		}

		if (ATPSAOSGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATPSAOSGameMode>() : nullptr)
		{
			GM->NotifyTurretDestroyed(this);
		}
	}

	return ActualDamage;
}

void ATurretActor::OnRep_Health()
{
	OnHealthChanged.Broadcast(CurrentHP, MaxHP);
	UpdateStatusText();
}

void ATurretActor::OnRep_Destroyed()
{
	if (bIsDestroyed)
	{
		auto HidePart = [](UStaticMeshComponent* Comp)
		{
			if (Comp != nullptr)
			{
				Comp->SetVisibility(false, true);
				Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
		};
		HidePart(TurretMesh);
		HidePart(TurretYawMesh);
		HidePart(TurretHeadMesh);
		HidePart(TurretBarrelMesh);
		TPSAOSFeel::PlayStructureExplosion(GetWorld(), GetActorLocation(), false);
	}
	if (StatusText != nullptr)
	{
		StatusText->SetVisibility(false);
		StatusText->SetHiddenInGame(true);
	}
	if (OutOfRangeShieldMesh != nullptr)
	{
		OutOfRangeShieldMesh->SetUsingAbsoluteScale(true);
		OutOfRangeShieldMesh->SetWorldLocation(GetActorLocation() + FVector(0.f, 0.f, 320.f));
		OutOfRangeShieldMesh->SetWorldScale3D(FVector(10.4f, 10.4f, 11.6f));
		OutOfRangeShieldMesh->SetVisibility(false);
	}
	ShieldVisualAlpha = 0.f;
	UpdateStatusText();
	UpdateRangeIndicator();
}

void ATurretActor::UpdateStatusText()
{
	if (StatusText == nullptr)
	{
		return;
	}
	const FString TeamLabel = (Team == ETeamType::Blue) ? TEXT("BLUE") : TEXT("RED");
	StatusText->SetTextRenderColor((Team == ETeamType::Blue) ? FColor::Cyan : FColor::Red);
	StatusText->SetText(FText::FromString(FString::Printf(TEXT("[%s TURRET]\n%.0f / %.0f"), *TeamLabel, CurrentHP, MaxHP)));
	StatusText->SetVisibility(!bIsDestroyed);
}

void ATurretActor::UpdateRangeIndicator()
{
	if (RangeIndicatorDecal == nullptr)
	{
		return;
	}

	const bool bVisible = bShowRangeIndicator && !bIsDestroyed;
	RangeIndicatorDecal->SetVisibility(bVisible);
	if (!bVisible)
	{
		return;
	}

	RangeIndicatorDecal->SetUsingAbsoluteScale(true);
	RangeIndicatorDecal->SetRelativeLocation(FVector::ZeroVector);
	RangeIndicatorDecal->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
	RangeIndicatorDecal->DecalSize = FVector(400.f, AttackRange, AttackRange);

	if (RangeIndicatorMaterial == nullptr)
	{
		RangeIndicatorMaterial = LoadObject<UMaterialInterface>(
			nullptr, TEXT("/Game/Asset/Turret/M_TurretRangeIndicator.M_TurretRangeIndicator"));
	}

	if (RangeIndicatorMaterial != nullptr)
	{
		if (RangeIndicatorMID == nullptr || RangeIndicatorMID->Parent != RangeIndicatorMaterial)
		{
			RangeIndicatorMID = UMaterialInstanceDynamic::Create(RangeIndicatorMaterial, this);
		}
		if (RangeIndicatorMID != nullptr)
		{
			FLinearColor Color = (Team == ETeamType::Blue)
				? FLinearColor(0.05f, 0.70f, 1.0f, 1.0f)
				: FLinearColor(1.0f, 0.15f, 0.15f, 1.0f);
			float Emissive = 1.15f;
			float BaseOpacity = 0.18f;

			if (bAlertRangeVisual)
			{
				Color = FLinearColor(1.0f, 0.30f, 0.05f, 1.0f);
				Emissive = 1.65f;
				BaseOpacity = 0.30f;
			}

			RangeIndicatorMID->SetVectorParameterValue(TEXT("RingColor"), Color);
			RangeIndicatorMID->SetScalarParameterValue(TEXT("EmissiveStrength"), Emissive);
			RangeIndicatorMID->SetScalarParameterValue(TEXT("OpacityScale"), BaseOpacity);
			RangeIndicatorDecal->SetDecalMaterial(RangeIndicatorMID);
		}
	}
}
