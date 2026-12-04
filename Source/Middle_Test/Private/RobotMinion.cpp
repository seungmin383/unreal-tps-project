#include "RobotMinion.h"

#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "ProductionCore.h"
#include "TPSAOSGameMode.h"
#include "TPS_Player.h"
#include "TurretActor.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/TextRenderComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/DamageEvents.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "Particles/ParticleSystem.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

ARobotMinion::ARobotMinion()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> MeleeSkMesh(
		TEXT("/Game/Asset/Minions/Melee/SKM_Minion_Melee.SKM_Minion_Melee"));
	if (MeleeSkMesh.Succeeded())
	{
		MeleeMesh = MeleeSkMesh.Object;
	}

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> RangedSkMesh(
		TEXT("/Game/Asset/Minions/Ranged/SKM_Minion_Ranged.SKM_Minion_Ranged"));
	if (RangedSkMesh.Succeeded())
	{
		RangedMesh = RangedSkMesh.Object;
	}

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> SiegeSkMesh(
		TEXT("/Game/Asset/Minions/Siege/SKM_Minion_Siege.SKM_Minion_Siege"));
	if (SiegeSkMesh.Succeeded())
	{
		SiegeMesh = SiegeSkMesh.Object;
	}

	static ConstructorHelpers::FObjectFinder<UAnimSequence> IdleAnimAsset(
		TEXT("/Game/Asset/Minions/Animations/Anim_Minion_Idle.Anim_Minion_Idle"));
	if (IdleAnimAsset.Succeeded())
	{
		IdleAnim = IdleAnimAsset.Object;
	}

	static ConstructorHelpers::FObjectFinder<UAnimSequence> WalkAnimAsset(
		TEXT("/Game/Asset/Minions/Animations/Anim_Minion_Run.Anim_Minion_Run"));
	if (WalkAnimAsset.Succeeded())
	{
		WalkAnim = WalkAnimAsset.Object;
	}

	static ConstructorHelpers::FObjectFinder<UAnimSequence> MeleeAtkAnimAsset(
		TEXT("/Game/Asset/Minions/Animations/Anim_Minion_MeleeAttack.Anim_Minion_MeleeAttack"));
	if (MeleeAtkAnimAsset.Succeeded())
	{
		MeleeAttackAnim = MeleeAtkAnimAsset.Object;
	}

	static ConstructorHelpers::FObjectFinder<UAnimSequence> RangedAtkAnimAsset(
		TEXT("/Game/Asset/Minions/Animations/Anim_Minion_RangedAttack.Anim_Minion_RangedAttack"));
	if (RangedAtkAnimAsset.Succeeded())
	{
		RangedAttackAnim = RangedAtkAnimAsset.Object;
	}

	static ConstructorHelpers::FObjectFinder<UAnimSequence> DeathAnimAsset(
		TEXT("/Game/Asset/Minions/Animations/Anim_Minion_Death.Anim_Minion_Death"));
	if (DeathAnimAsset.Succeeded())
	{
		DeathAnim = DeathAnimAsset.Object;
	}

	static ConstructorHelpers::FObjectFinder<UParticleSystem> ExplosionFxAsset(
		TEXT("/Game/Asset/StarterContent/Particles/P_Explosion.P_Explosion"));
	if (ExplosionFxAsset.Succeeded())
	{
		DeathExplosionEffect = ExplosionFxAsset.Object;
	}

	static ConstructorHelpers::FObjectFinder<USoundBase> ExplosionSfxAsset(
		TEXT("/Game/Asset/StarterContent/Audio/Explosion_Cue.Explosion_Cue"));
	if (ExplosionSfxAsset.Succeeded())
	{
		DeathExplosionSound = ExplosionSfxAsset.Object;
	}

	if (GetMesh() != nullptr)
	{
		if (MeleeMesh != nullptr)
		{
			GetMesh()->SetSkeletalMesh(MeleeMesh);
		}
		GetMesh()->SetRelativeLocation(FVector(0.0, 0.0, -88.0));
		GetMesh()->SetRelativeRotation(FRotator(0.0, -90.0, 0.0));
		GetMesh()->SetRelativeScale3D(FVector(2.85f));
		GetMesh()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		GetMesh()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		GetMesh()->SetReceivesDecals(false);
	}

	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	}

	StatusText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("StatusText"));
	StatusText->SetupAttachment(RootComponent);
	StatusText->SetRelativeLocation(FVector(0.f, 0.f, 120.f));
	StatusText->SetHorizontalAlignment(EHTA_Center);
	StatusText->SetWorldSize(26.f);
	StatusText->SetVisibility(false);
	StatusText->SetHiddenInGame(true);

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->MaxWalkSpeed = 400.f;
		MoveComp->bOrientRotationToMovement = true;
		MoveComp->bUseControllerDesiredRotation = false;
		MoveComp->RotationRate = FRotator(0.f, 260.f, 0.f);
		MoveComp->MaxAcceleration = 900.f;
		MoveComp->BrakingDecelerationWalking = 900.f;
	}
}

void ARobotMinion::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ARobotMinion, Team);
	DOREPLIFETIME(ARobotMinion, MinionType);
	DOREPLIFETIME(ARobotMinion, CurrentHP);
	DOREPLIFETIME(ARobotMinion, bIsDead);
	DOREPLIFETIME(ARobotMinion, bIsBossEmpowered);
}

void ARobotMinion::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		CurrentHP = MaxHP;
	}

	if (!bVisualsInitialized)
	{
		ApplyMinionVisuals();
	}
}

void ARobotMinion::InitMinion(ETeamType InTeam, EMinionType InType, const TArray<FVector>& InWaypoints, bool bEmpoweredByBoss)
{
	Team = InTeam;
	MinionType = InType;
	LaneWaypoints = InWaypoints;
	CurrentWaypointIndex = 0;
	bIsBossEmpowered = bEmpoweredByBoss;

	float MoveSpeed = 400.f;
	switch (InType)
	{
	case EMinionType::MeleeInfantry:
		MaxHP = 120.f;
		AttackDamage = 12.f;
		AttackInterval = 1.0f;
		AttackRange = 220.f;
		MoveSpeed = 400.f;
		StructureDamageMultiplier = 1.0f;
		XPReward = 12;
		break;

	case EMinionType::RangedSupport:
		MaxHP = 80.f;
		AttackDamage = 16.f;
		AttackInterval = 1.5f;
		AttackRange = 1200.f;
		MoveSpeed = 400.f;
		StructureDamageMultiplier = 1.0f;
		XPReward = 12;
		break;

	case EMinionType::Siege:
		MaxHP = 350.f;
		AttackDamage = 35.f;
		AttackInterval = 2.0f;
		AttackRange = 800.f;
		MoveSpeed = 350.f;
		StructureDamageMultiplier = 1.5f;
		XPReward = 50;
		break;
	}

	// Design doc 11.4: Boss buff empowers newly spawned robots by +30% HP and +30% ATK
	if (bEmpoweredByBoss)
	{
		MaxHP *= 1.3f;
		AttackDamage *= 1.3f;
	}

	CurrentHP = MaxHP;
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->MaxWalkSpeed = MoveSpeed;
		const float TurnYawRate = (InType == EMinionType::Siege) ? 170.f : ((InType == EMinionType::RangedSupport) ? 300.f : 260.f);
		MoveComp->RotationRate = FRotator(0.f, TurnYawRate, 0.f);
	}

	SetActorScale3D(FVector::OneVector);
	ApplyMinionVisuals();
	UpdateStatusText();
}

void ARobotMinion::OnRep_VisualProfile()
{
	ApplyMinionVisuals();
	UpdateStatusText();
}

void ARobotMinion::ApplyMinionVisuals()
{
	bVisualsInitialized = true;

	USkeletalMeshComponent* SkMeshComp = GetMesh();
	if (SkMeshComp != nullptr)
	{
		USkeletalMesh* TargetMesh = MeleeMesh;
		float MeshScale = 2.85f;
		float TextHeight = 240.f;

		switch (MinionType)
		{
		case EMinionType::MeleeInfantry:
			// Raw ~83.3cm (crouched ~73cm) -> ~208cm visual height (clearly larger than 180cm player)
			TargetMesh = MeleeMesh;
			MeshScale = 2.85f;
			TextHeight = 240.f;
			break;
		case EMinionType::RangedSupport:
			// Raw ~97.9cm (crouched ~86cm) -> ~181cm visual height (matches 180cm player)
			TargetMesh = RangedMesh;
			MeshScale = 2.10f;
			TextHeight = 215.f;
			break;
		case EMinionType::Siege:
			// Raw ~93.6cm (crouched ~83cm) -> ~270cm visual height (1.5x player height)
			TargetMesh = SiegeMesh;
			MeshScale = 3.25f;
			TextHeight = 320.f;
			break;
		}

		if (TargetMesh != nullptr && SkMeshComp->GetSkeletalMeshAsset() != TargetMesh)
		{
			SkMeshComp->EmptyOverrideMaterials();
			SkMeshComp->SetSkeletalMesh(TargetMesh);
		}

		SkMeshComp->SetRelativeLocation(FVector(0.0, 0.0, -88.0));
		SkMeshComp->SetRelativeRotation(FRotator(0.0, -90.0, 0.0));
		SkMeshComp->SetRelativeScale3D(FVector(MeshScale));
		SkMeshComp->SetReceivesDecals(false);

		// Create dynamic material instance for team color rim/tint
		TeamMID = SkMeshComp->CreateDynamicMaterialInstance(0);
		if (TeamMID != nullptr)
		{
			const FLinearColor TeamLinear = (Team == ETeamType::Blue)
				? FLinearColor(0.08f, 0.55f, 1.0f, 1.0f)
				: FLinearColor(1.0f, 0.14f, 0.10f, 1.0f);
			TeamMID->SetVectorParameterValue(TEXT("TeamColor"), TeamLinear);
			TeamMID->SetScalarParameterValue(TEXT("TeamTintStrength"), bIsBossEmpowered ? 0.24f : 0.15f);
			TeamMID->SetScalarParameterValue(TEXT("TeamRimIntensity"), bIsBossEmpowered ? 3.2f : 1.6f);
		}

		if (StatusText != nullptr)
		{
			StatusText->SetRelativeLocation(FVector(0.f, 0.f, TextHeight));
		}

		if (IdleAnim != nullptr)
		{
			SkMeshComp->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			SkMeshComp->PlayAnimation(IdleAnim, true);
			SkMeshComp->SetPlayRate(1.0f);
			bPlayingWalkAnim = false;
		}
	}
}

void ARobotMinion::UpdateAnimationState(float DeltaTime)
{
	if (bIsDead || GetWorld() == nullptr || GetMesh() == nullptr)
	{
		return;
	}

	const float Speed2D = GetVelocity().Size2D();
	const bool bIsMoving = Speed2D > 25.f;

	// Subtle cornering bank lean into turns so the robot doesn't spin rigidly on its vertical axis
	const float CurrentYaw = GetActorRotation().Yaw;
	if (!bPrevYawInitialized)
	{
		PrevActorYaw = CurrentYaw;
		bPrevYawInitialized = true;
	}
	const float SafeDt = FMath::Max(DeltaTime, 0.001f);
	const float YawRateDeg = FMath::FindDeltaAngleDegrees(PrevActorYaw, CurrentYaw) / SafeDt;
	PrevActorYaw = CurrentYaw;

	const float TargetBank = bIsMoving ? FMath::Clamp(YawRateDeg * 0.045f, -9.f, 9.f) : 0.f;
	CurrentTurnBank = FMath::FInterpTo(CurrentTurnBank, TargetBank, SafeDt, 8.f);
	GetMesh()->SetRelativeRotation(FRotator(-CurrentTurnBank, -90.0, 0.0));

	const float Now = GetWorld()->GetTimeSeconds();
	if (Now < AttackAnimLockUntil)
	{
		return;
	}

	if (bIsMoving && WalkAnim != nullptr)
	{
		if (!bPlayingWalkAnim)
		{
			GetMesh()->PlayAnimation(WalkAnim, true);
			// Desynchronize stride phase across minions so waves look organic
			const float AnimLen = WalkAnim->GetPlayLength();
			if (AnimLen > 0.05f)
			{
				GetMesh()->SetPosition(FMath::FRandRange(0.f, AnimLen), false);
			}
			bPlayingWalkAnim = true;
		}
		// Dynamically match animation cadence to actual ground velocity to prevent foot sliding
		float RefStrideSpeed = 420.f;
		if (MinionType == EMinionType::RangedSupport)
		{
			RefStrideSpeed = 370.f;
		}
		else if (MinionType == EMinionType::Siege)
		{
			RefStrideSpeed = 480.f;
		}
		const float DynamicPlayRate = FMath::Clamp(Speed2D / RefStrideSpeed, 0.55f, 1.85f);
		GetMesh()->SetPlayRate(DynamicPlayRate);
	}
	else if (!bIsMoving && bPlayingWalkAnim && IdleAnim != nullptr)
	{
		GetMesh()->PlayAnimation(IdleAnim, true);
		GetMesh()->SetPlayRate(1.0f);
		bPlayingWalkAnim = false;
	}
}

void ARobotMinion::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UpdateAnimationState(DeltaTime);

	if (!HasAuthority() || bIsDead)
	{
		return;
	}

	AttackCooldown = FMath::Max(0.f, AttackCooldown - DeltaTime);

	// Validate current target
	AActor* Target = CurrentTarget.Get();
	if (Target != nullptr)
	{
		const bool bStillValid = IsValid(Target) && TPSAOSTeamUtils::IsActorAlive(Target) &&
			FVector::Dist(GetActorLocation(), Target->GetActorLocation()) <= ChaseRange;

		if (const AProductionCore* Core = Cast<AProductionCore>(Target))
		{
			if (Core->IsImmune())
			{
				Target = nullptr;
			}
		}

		if (!bStillValid)
		{
			Target = nullptr;
			CurrentTarget = nullptr;
		}
	}

	if (Target == nullptr)
	{
		Target = AcquireBestTarget();
		CurrentTarget = Target;
	}

	if (Target != nullptr)
	{
		const float DistToTarget = FVector::Dist(GetActorLocation(), Target->GetActorLocation());
		if (DistToTarget <= AttackRange)
		{
			if (AAIController* AICon = Cast<AAIController>(GetController()))
			{
				AICon->StopMovement();
			}
			const FVector ToTarget = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
			if (!ToTarget.IsNearlyZero())
			{
				const FRotator DesiredRot(0.f, ToTarget.Rotation().Yaw, 0.f);
				const FRotator SmoothRot = FMath::RInterpTo(GetActorRotation(), DesiredRot, DeltaTime, 6.5f);
				SetActorRotation(SmoothRot);
			}
			if (AttackCooldown <= 0.f)
			{
				PerformAttack(Target);
				AttackCooldown = AttackInterval;
			}
		}
		else
		{
			MoveTowardsLocation(Target->GetActorLocation());
		}
		return;
	}

	// Advance along lane waypoints (wider 320cm turn-in radius for smooth curving)
	if (LaneWaypoints.IsValidIndex(CurrentWaypointIndex))
	{
		const FVector Waypoint = LaneWaypoints[CurrentWaypointIndex];
		if (FVector::Dist2D(GetActorLocation(), Waypoint) <= 320.f)
		{
			CurrentWaypointIndex++;
		}
		else
		{
			MoveTowardsLocation(Waypoint);
		}
	}
}

AActor* ARobotMinion::AcquireBestTarget() const
{
	if (GetWorld() == nullptr)
	{
		return nullptr;
	}

	const FVector MyLoc = GetActorLocation();
	const float DetectSq = FMath::Square(DetectionRange);

	// Temporarily retaliate against attacking enemy player if within range
	if (AggroAttacker.IsValid() && GetWorld()->GetTimeSeconds() < AggroExpireTime)
	{
		AActor* Attacker = AggroAttacker.Get();
		if (TPSAOSTeamUtils::IsActorAlive(Attacker) && TPSAOSTeamUtils::AreEnemies(this, Attacker) &&
			FVector::DistSquared(MyLoc, Attacker->GetActorLocation()) <= DetectSq)
		{
			return Attacker;
		}
	}

	// Priority 1: Enemy Minions (ignore Neutral)
	AActor* BestMinion = nullptr;
	float BestMinionDistSq = DetectSq;
	for (TActorIterator<ARobotMinion> It(GetWorld()); It; ++It)
	{
		ARobotMinion* Other = *It;
		if (Other != nullptr && Other != this && Other->Team != ETeamType::Neutral &&
			TPSAOSTeamUtils::IsActorAlive(Other) && TPSAOSTeamUtils::AreEnemies(this, Other))
		{
			const float DistSq = FVector::DistSquared(MyLoc, Other->GetActorLocation());
			if (DistSq < BestMinionDistSq)
			{
				BestMinionDistSq = DistSq;
				BestMinion = Other;
			}
		}
	}
	if (BestMinion != nullptr)
	{
		return BestMinion;
	}

	// Priority 2: Enemy Players
	AActor* BestPlayer = nullptr;
	float BestPlayerDistSq = DetectSq;
	for (TActorIterator<ATPS_Player> It(GetWorld()); It; ++It)
	{
		ATPS_Player* Player = *It;
		if (Player != nullptr && TPSAOSTeamUtils::IsActorAlive(Player) && TPSAOSTeamUtils::AreEnemies(this, Player))
		{
			const float DistSq = FVector::DistSquared(MyLoc, Player->GetActorLocation());
			if (DistSq < BestPlayerDistSq)
			{
				BestPlayerDistSq = DistSq;
				BestPlayer = Player;
			}
		}
	}
	if (BestPlayer != nullptr)
	{
		return BestPlayer;
	}

	// Priority 3: Enemy Turrets & Vulnerable Enemy Cores
	AActor* BestStruct = nullptr;
	float BestStructDistSq = DetectSq;
	for (TActorIterator<ATurretActor> It(GetWorld()); It; ++It)
	{
		ATurretActor* Turret = *It;
		if (Turret != nullptr && !Turret->IsDestroyed() && TPSAOSTeamUtils::AreEnemies(this, Turret))
		{
			const float DistSq = FVector::DistSquared(MyLoc, Turret->GetActorLocation());
			if (DistSq < BestStructDistSq)
			{
				BestStructDistSq = DistSq;
				BestStruct = Turret;
			}
		}
	}
	for (TActorIterator<AProductionCore> It(GetWorld()); It; ++It)
	{
		AProductionCore* Core = *It;
		if (Core != nullptr && !Core->IsDestroyed() && !Core->IsImmune() && TPSAOSTeamUtils::AreEnemies(this, Core))
		{
			const float DistSq = FVector::DistSquared(MyLoc, Core->GetActorLocation());
			if (DistSq < BestStructDistSq)
			{
				BestStructDistSq = DistSq;
				BestStruct = Core;
			}
		}
	}

	return BestStruct;
}

void ARobotMinion::MoveTowardsLocation(const FVector& Dest)
{
	bool bMovedByNav = false;
	if (AAIController* AICon = Cast<AAIController>(GetController()))
	{
		const EPathFollowingRequestResult::Type Result = AICon->MoveToLocation(Dest, 100.f);
		bMovedByNav = (Result != EPathFollowingRequestResult::Failed);
	}
	if (!bMovedByNav)
	{
		const FVector Dir = (Dest - GetActorLocation()).GetSafeNormal2D();
		AddMovementInput(Dir, 1.f);
	}
}

void ARobotMinion::PerformAttack(AActor* Target)
{
	if (Target == nullptr)
	{
		return;
	}

	float FinalDamage = AttackDamage;
	if (Target->IsA<ATurretActor>() || Target->IsA<AProductionCore>())
	{
		FinalDamage *= StructureDamageMultiplier;
	}

	FDamageEvent DmgEvent;
	Target->TakeDamage(FinalDamage, DmgEvent, GetController(), this);
	Multicast_OnAttackVisual(Target->GetActorLocation());
}

void ARobotMinion::Multicast_OnAttackVisual_Implementation(FVector_NetQuantize TargetLoc)
{
	if (GetWorld() == nullptr || bIsDead)
	{
		return;
	}

	if (USkeletalMeshComponent* SkMeshComp = GetMesh())
	{
		UAnimSequence* AttackAnim = (MinionType == EMinionType::MeleeInfantry) ? MeleeAttackAnim : RangedAttackAnim;
		if (AttackAnim != nullptr)
		{
			SkMeshComp->PlayAnimation(AttackAnim, false);
			SkMeshComp->SetPlayRate((MinionType == EMinionType::Siege) ? 1.1f : 1.4f);
			bPlayingWalkAnim = false;
			AttackAnimLockUntil = GetWorld()->GetTimeSeconds() + 0.65f;
		}
	}

	// Visual energy beam for Ranged & Siege attacks
	if (MinionType != EMinionType::MeleeInfantry)
	{
		const FVector MuzzleLoc = GetActorLocation() + FVector(0.f, 0.f, (MinionType == EMinionType::Siege) ? 150.f : 85.f) + GetActorForwardVector() * 55.f;
		const FColor BeamColor = (Team == ETeamType::Blue) ? FColor(40, 180, 255) : FColor(255, 65, 45);
		const float Thickness = (MinionType == EMinionType::Siege) ? 6.0f : 2.5f;
		DrawDebugLine(GetWorld(), MuzzleLoc, FVector(TargetLoc), BeamColor, false, 0.14f, 0, Thickness);
	}
}

float ARobotMinion::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
                               AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || bIsDead || DamageAmount <= 0.f)
	{
		return 0.f;
	}
	if (DamageCauser != nullptr && !TPSAOSTeamUtils::AreEnemies(this, DamageCauser))
	{
		return 0.f;
	}

	if (DamageCauser != nullptr && DamageCauser->IsA<ATPS_Player>() && GetWorld() != nullptr)
	{
		AggroAttacker = DamageCauser;
		AggroExpireTime = GetWorld()->GetTimeSeconds() + 3.0f;
	}

	const float ActualDamage = FMath::Min(CurrentHP, DamageAmount);
	CurrentHP = FMath::Clamp(CurrentHP - ActualDamage, 0.f, MaxHP);
	OnHealthChanged.Broadcast(CurrentHP, MaxHP);
	UpdateStatusText();

	if (CurrentHP <= 0.f)
	{
		HandleDeath();
	}

	return ActualDamage;
}

void ARobotMinion::HandleDeath()
{
	if (bIsDead)
	{
		return;
	}
	bIsDead = true;

	if (AAIController* AICon = Cast<AAIController>(GetController()))
	{
		AICon->StopMovement();
	}
	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (GetMesh() != nullptr)
	{
		GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->StopMovementImmediately();
		MoveComp->DisableMovement();
	}

	// Stage 1: Collapse onto ground first
	Multicast_OnDeathCollapse();

	if (ATPSAOSGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATPSAOSGameMode>() : nullptr)
	{
		GM->DistributeMinionXP(GetActorLocation(), Team, XPReward);
	}

	// Stage 2: Detonate after collapse finishes (0.85s)
	if (GetWorld() != nullptr)
	{
		GetWorld()->GetTimerManager().SetTimer(
			DeathExplosionTimerHandle,
			this,
			&ARobotMinion::TriggerDeathExplosion,
			0.85f,
			false
		);
	}
	else
	{
		TriggerDeathExplosion();
	}
}

void ARobotMinion::Multicast_OnDeathCollapse_Implementation()
{
	if (StatusText != nullptr)
	{
		StatusText->SetVisibility(false);
	}

	if (TeamMID != nullptr)
	{
		// Dim team rim glow as the robot powers down
		TeamMID->SetScalarParameterValue(TEXT("TeamRimIntensity"), 0.25f);
	}

	if (USkeletalMeshComponent* SkMeshComp = GetMesh())
	{
		SkMeshComp->SetRelativeRotation(FRotator(0.0, -90.0, 0.0));
		if (DeathAnim != nullptr)
		{
			SkMeshComp->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			SkMeshComp->PlayAnimation(DeathAnim, false);
			SkMeshComp->SetPlayRate(1.0f);
		}
		else
		{
			SkMeshComp->Stop();
		}
	}
}

void ARobotMinion::TriggerDeathExplosion()
{
	if (!HasAuthority())
	{
		return;
	}

	Multicast_OnDeathExplosion();
	SetLifeSpan(0.35f);
}

void ARobotMinion::Multicast_OnDeathExplosion_Implementation()
{
	if (USkeletalMeshComponent* SkMeshComp = GetMesh())
	{
		SkMeshComp->Stop();
		SkMeshComp->SetVisibility(false, true);
	}
	if (StatusText != nullptr)
	{
		StatusText->SetVisibility(false);
	}

	if (GetWorld() == nullptr)
	{
		return;
	}

	// Spawn explosion slightly behind & lower where the robot collapsed onto the ground
	const FVector BoomLoc = GetActorLocation() - GetActorForwardVector() * 45.f + FVector(0.f, 0.f, 25.f);
	const float FxScale = (MinionType == EMinionType::Siege) ? 2.6f : ((MinionType == EMinionType::RangedSupport) ? 1.35f : 1.65f);

	if (DeathExplosionEffect != nullptr)
	{
		UGameplayStatics::SpawnEmitterAtLocation(
			GetWorld(),
			DeathExplosionEffect,
			FTransform(FRotator::ZeroRotator, BoomLoc, FVector(FxScale)),
			true,
			EPSCPoolMethod::AutoRelease
		);
	}

	if (DeathExplosionSound != nullptr)
	{
		const float Vol = (MinionType == EMinionType::Siege) ? 0.85f : 0.55f;
		const float Pitch = (MinionType == EMinionType::Siege) ? 0.78f : FMath::FRandRange(0.95f, 1.12f);
		UGameplayStatics::PlaySoundAtLocation(this, DeathExplosionSound, BoomLoc, Vol, Pitch);
	}
}

void ARobotMinion::OnRep_Health()
{
	OnHealthChanged.Broadcast(CurrentHP, MaxHP);
	UpdateStatusText();
}

void ARobotMinion::UpdateStatusText()
{
	if (StatusText == nullptr)
	{
		return;
	}
	const FString TeamLabel = (Team == ETeamType::Blue) ? TEXT("B") : TEXT("R");
	const FString TypeLabel = (MinionType == EMinionType::Siege) ? TEXT("SIEGE") : ((MinionType == EMinionType::RangedSupport) ? TEXT("RNG") : TEXT("MEL"));
	const FString BuffLabel = bIsBossEmpowered ? TEXT("+") : TEXT("");
	StatusText->SetTextRenderColor((Team == ETeamType::Blue) ? FColor::Cyan : FColor::Red);
	StatusText->SetText(FText::FromString(FString::Printf(TEXT("[%s-%s%s] %.0f"), *TeamLabel, *TypeLabel, *BuffLabel, CurrentHP)));
}
