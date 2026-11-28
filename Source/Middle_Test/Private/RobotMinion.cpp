#include "RobotMinion.h"

#include "AIController.h"
#include "ProductionCore.h"
#include "TPSAOSGameMode.h"
#include "TPS_Player.h"
#include "TurretActor.h"
#include "Components/CapsuleComponent.h"
#include "Engine/DamageEvents.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"

ARobotMinion::ARobotMinion()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->MaxWalkSpeed = 400.f;
		MoveComp->bOrientRotationToMovement = true;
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
	}
}

void ARobotMinion::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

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
				SetActorRotation(ToTarget.Rotation());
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

	// Advance along lane waypoints
	if (LaneWaypoints.IsValidIndex(CurrentWaypointIndex))
	{
		const FVector Waypoint = LaneWaypoints[CurrentWaypointIndex];
		if (FVector::Dist2D(GetActorLocation(), Waypoint) <= 200.f)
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
	if (AAIController* AICon = Cast<AAIController>(GetController()))
	{
		AICon->MoveToLocation(Dest, 100.f);
	}
	else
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
	// Hook for Blueprint attack animation / muzzle flash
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

	if (CurrentHP <= 0.f)
	{
		HandleDeath();
	}

	return ActualDamage;
}

void ARobotMinion::HandleDeath()
{
	bIsDead = true;

	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->DisableMovement();
	}

	if (ATPSAOSGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATPSAOSGameMode>() : nullptr)
	{
		GM->DistributeMinionXP(GetActorLocation(), Team, XPReward);
	}

	SetLifeSpan(1.5f);
}

void ARobotMinion::OnRep_Health()
{
	OnHealthChanged.Broadcast(CurrentHP, MaxHP);
}
