#include "TPSBotAIController.h"

#include "CentralBoss.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"
#include "PlayerCombatComp.h"
#include "PlayerStatComp.h"
#include "ProductionCore.h"
#include "RobotMinion.h"
#include "TPSAOSGameState.h"
#include "TPSAOSPlayerState.h"
#include "TPS_Player.h"
#include "TeamInterface.h"
#include "TurretActor.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"

ATPSBotAIController::ATPSBotAIController()
{
	PrimaryActorTick.bCanEverTick = true;
	bWantsPlayerState = true;
}

void ATPSBotAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	if (ATPS_Player* BotPawn = Cast<ATPS_Player>(InPawn))
	{
		BotPawn->SetTeam(BotTeam);
		if (ATPSAOSPlayerState* PS = GetPlayerState<ATPSAOSPlayerState>())
		{
			PS->SetTeam(BotTeam);
		}
		if (UCharacterMovementComponent* MoveComp = BotPawn->GetCharacterMovement())
		{
			MoveComp->bUseRVOAvoidance = true;
			MoveComp->AvoidanceConsiderationRadius = 190.f;
			MoveComp->AvoidanceWeight = 0.55f;
			MoveComp->bRequestedMoveUseAcceleration = true;
		}
	}
	ClearNavMoveState();
	bStuckCheckInitialized = false;
}

void ATPSBotAIController::InitBotProfile(ETeamType InTeam, int32 InLaneIndex, const FString& InBotName)
{
	BotTeam = InTeam;
	AssignedLaneIndex = InLaneIndex % 2;
	CurrentWaypointIndex = 0;
	BehaviorState = EBotBehaviorState::PushLane;

	if (ATPSAOSPlayerState* PS = GetPlayerState<ATPSAOSPlayerState>())
	{
		PS->SetTeam(BotTeam);
		PS->SetPlayerName(InBotName);
	}
	if (ATPS_Player* BotPawn = Cast<ATPS_Player>(GetPawn()))
	{
		BotPawn->SetTeam(BotTeam);
	}

	BuildDefaultLaneWaypoints();
}

void ATPSBotAIController::BuildDefaultLaneWaypoints()
{
	LaneWaypoints.Reset();

	// Matches BattleGround's two curved road lanes:
	// Lane 0 (Top/Left): BlueCore(-7600,-7600) -> (-7600,0) -> (0,7600) -> RedCore(7600,7600)
	// Lane 1 (Bottom/Right): BlueCore(-7600,-7600) -> (0,-7600) -> (7600,0) -> RedCore(7600,7600)
	if (BotTeam == ETeamType::Blue)
	{
		if (AssignedLaneIndex == 0)
		{
			LaneWaypoints.Add(FVector(-7600.f, 0.f, 50.f));
			LaneWaypoints.Add(FVector(0.f, 7600.f, 50.f));
			LaneWaypoints.Add(FVector(7600.f, 7600.f, 50.f));
		}
		else
		{
			LaneWaypoints.Add(FVector(0.f, -7600.f, 50.f));
			LaneWaypoints.Add(FVector(7600.f, 0.f, 50.f));
			LaneWaypoints.Add(FVector(7600.f, 7600.f, 50.f));
		}
	}
	else
	{
		if (AssignedLaneIndex == 0)
		{
			LaneWaypoints.Add(FVector(0.f, 7600.f, 50.f));
			LaneWaypoints.Add(FVector(-7600.f, 0.f, 50.f));
			LaneWaypoints.Add(FVector(-7600.f, -7600.f, 50.f));
		}
		else
		{
			LaneWaypoints.Add(FVector(7600.f, 0.f, 50.f));
			LaneWaypoints.Add(FVector(0.f, -7600.f, 50.f));
			LaneWaypoints.Add(FVector(-7600.f, -7600.f, 50.f));
		}
	}
}

void ATPSBotAIController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!HasAuthority() || GetWorld() == nullptr)
	{
		return;
	}

	ATPS_Player* BotPawn = Cast<ATPS_Player>(GetPawn());
	if (BotPawn == nullptr || !TPSAOSTeamUtils::IsActorAlive(BotPawn))
	{
		CurrentTarget = nullptr;
		CurrentWaypointIndex = 0;
		ClearNavMoveState();
		bStuckCheckInitialized = false;
		StopMovement();
		return;
	}

	const ATPSAOSGameState* GS = GetWorld()->GetGameState<ATPSAOSGameState>();
	if (GS == nullptr || GS->MatchPhase != EMatchPhase::InProgress)
	{
		return;
	}

	UpdateTraitAutoSelection(BotPawn);

	// 1. Check HP for retreat / recovery state
	const float HPRatio = (BotPawn->playerStatComponent != nullptr)
		? BotPawn->playerStatComponent->GetHealthRatio()
		: 1.0f;

	if (BehaviorState == EBotBehaviorState::Retreat)
	{
		if (HPRatio >= RecoverHealthRatio)
		{
			BehaviorState = EBotBehaviorState::PushLane;
			CurrentWaypointIndex = 0;
			ClearNavMoveState();
		}
		else
		{
			const FVector HomeCoreLoc = GetFriendlyCoreLocation(BotTeam);
			const FVector ToHome = HomeCoreLoc - BotPawn->GetActorLocation();
			if (ToHome.Size2D() > 350.f)
			{
				const bool bMovedByNav = RequestNavMove(HomeCoreLoc, 250.f, 0.85f, 200.f);
				const FVector VelDir = BotPawn->GetVelocity().GetSafeNormal2D();
				const FVector FaceDir = !VelDir.IsNearlyZero() ? VelDir : ToHome.GetSafeNormal2D();
				SetControlRotation(FMath::RInterpTo(GetControlRotation(), FaceDir.Rotation(), DeltaTime, 6.f));
				if (!bMovedByNav)
				{
					BotPawn->AddMovementInput(ToHome.GetSafeNormal2D(), 1.f);
				}
				UpdateStuckRecovery(BotPawn, DeltaTime);
			}
			else
			{
				ClearNavMoveState();
				StopMovement();
			}
			return;
		}
	}
	else if (HPRatio <= RetreatHealthRatio)
	{
		BehaviorState = EBotBehaviorState::Retreat;
		CurrentTarget = nullptr;
		ClearNavMoveState();
		return;
	}

	// 2. Periodically scan for best enemy target
	TargetScanTimer -= DeltaTime;
	AActor* Target = CurrentTarget.Get();
	if (Target != nullptr)
	{
		const bool bStillValid = IsValid(Target) && TPSAOSTeamUtils::IsActorAlive(Target) &&
			FVector::Dist(BotPawn->GetActorLocation(), Target->GetActorLocation()) <= SightRange * 1.15f;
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

	if (Target == nullptr || TargetScanTimer <= 0.f)
	{
		Target = FindBestEnemyTarget(BotPawn);
		CurrentTarget = Target;
		TargetScanTimer = 0.35f;
	}

	// 3. Engage target or push lane
	if (Target != nullptr)
	{
		BehaviorState = EBotBehaviorState::Engage;
		const FVector BotLoc = BotPawn->GetActorLocation();
		const FVector TargetLoc = Target->GetActorLocation() + FVector(0.f, 0.f, 30.f);
		const FVector ToTarget = TargetLoc - BotLoc;
		const float Dist2D = ToTarget.Size2D();
		const FVector FlatDir = ToTarget.GetSafeNormal2D();

		const bool bHasLOS = HasLineOfSightToTarget(BotPawn, Target);
		if (!bHasLOS)
		{
			// Navigate cleanly around cover obstacles using baked NavMesh until LOS is regained
			const bool bMovedByNav = RequestNavMove(Target->GetActorLocation(), 200.f, 0.38f, 150.f);
			const FVector VelDir = BotPawn->GetVelocity().GetSafeNormal2D();
			const FVector FaceDir = !VelDir.IsNearlyZero() ? VelDir : FlatDir;
			SetControlRotation(FMath::RInterpTo(GetControlRotation(), FaceDir.Rotation(), DeltaTime, 8.f));
			if (!bMovedByNav)
			{
				BotPawn->AddMovementInput(FlatDir, 1.f);
			}
			UpdateStuckRecovery(BotPawn, DeltaTime);
			return;
		}

		// Clear LOS: stop pathfollowing and engage with cover-aware strafing
		ClearNavMoveState();
		StopMovement();
		bStuckCheckInitialized = false;

		// Smoothly aim toward target
		const FRotator DesiredRot = ToTarget.Rotation();
		SetControlRotation(FMath::RInterpTo(GetControlRotation(), DesiredRot, DeltaTime, 10.f));

		// Strafe + maintain preferred combat distance
		StrafeSwitchTimer -= DeltaTime;
		if (StrafeSwitchTimer <= 0.f)
		{
			StrafeDir = -StrafeDir;
			StrafeSwitchTimer = FMath::FRandRange(1.2f, 2.4f);
		}

		const FVector RightDir = FVector::CrossProduct(FVector::UpVector, FlatDir).GetSafeNormal();
		FVector MoveDir = RightDir * StrafeDir * 0.65f;
		if (Dist2D > PreferredCombatRange + 250.f)
		{
			MoveDir += FlatDir * 0.85f;
		}
		else if (Dist2D < PreferredCombatRange * 0.55f)
		{
			MoveDir -= FlatDir * 0.7f;
		}
		FVector NormMove = MoveDir.GetSafeNormal2D();
		if (!NormMove.IsNearlyZero())
		{
			// Avoid grinding into nearby barriers/walls while strafing
			FCollisionQueryParams WallParams;
			WallParams.AddIgnoredActor(BotPawn);
			FHitResult WallHit;
			const FVector ProbeStart = BotLoc + FVector(0.f, 0.f, 35.f);
			if (GetWorld()->LineTraceSingleByChannel(WallHit, ProbeStart, ProbeStart + NormMove * 115.f, ECC_WorldStatic, WallParams))
			{
				StrafeDir = -StrafeDir;
				StrafeSwitchTimer = FMath::FRandRange(0.9f, 1.8f);
				NormMove = (RightDir * StrafeDir).GetSafeNormal2D();
			}
			BotPawn->AddMovementInput(NormMove, 1.f);
		}

		// Fire weapon while LOS is clear
		if (BotPawn->playerCombatComponent != nullptr)
		{
			const FVector EyeLoc = BotLoc + FVector(0.f, 0.f, 65.f);
			const FVector RawAimDir = (TargetLoc - EyeLoc).GetSafeNormal();
			const FVector SpreadDir = FMath::VRandCone(RawAimDir, FMath::DegreesToRadians(AimSpreadDegrees));
			BotPawn->playerCombatComponent->FireAtDirection(EyeLoc, SpreadDir);
		}
		return;
	}

	// 4. Push assigned road lane waypoints
	BehaviorState = EBotBehaviorState::PushLane;
	if (LaneWaypoints.IsValidIndex(CurrentWaypointIndex))
	{
		const FVector WP = LaneWaypoints[CurrentWaypointIndex];
		const FVector ToWP = WP - BotPawn->GetActorLocation();
		if (ToWP.Size2D() <= 350.f)
		{
			if (CurrentWaypointIndex + 1 < LaneWaypoints.Num())
			{
				CurrentWaypointIndex++;
				ClearNavMoveState();
			}
		}
		else
		{
			const bool bMovedByNav = RequestNavMove(WP, 200.f, 0.90f, 180.f);
			const FVector VelDir = BotPawn->GetVelocity().GetSafeNormal2D();
			const FVector FaceDir = !VelDir.IsNearlyZero() ? VelDir : ToWP.GetSafeNormal2D();
			SetControlRotation(FMath::RInterpTo(GetControlRotation(), FaceDir.Rotation(), DeltaTime, 6.f));
			if (!bMovedByNav)
			{
				BotPawn->AddMovementInput(ToWP.GetSafeNormal2D(), 1.f);
			}
			UpdateStuckRecovery(BotPawn, DeltaTime);
		}
	}
}

AActor* ATPSBotAIController::FindBestEnemyTarget(const ATPS_Player* BotPawn) const
{
	if (BotPawn == nullptr || GetWorld() == nullptr)
	{
		return nullptr;
	}

	const FVector MyLoc = BotPawn->GetActorLocation();
	const float SightSq = FMath::Square(SightRange);

	// Priority 1: Closest enemy player / enemy bot
	AActor* BestPlayer = nullptr;
	float BestPlayerDistSq = SightSq;
	for (TActorIterator<ATPS_Player> It(GetWorld()); It; ++It)
	{
		ATPS_Player* Other = *It;
		if (Other != nullptr && Other != BotPawn &&
			TPSAOSTeamUtils::IsActorAlive(Other) && TPSAOSTeamUtils::AreEnemies(BotPawn, Other))
		{
			const float D2 = FVector::DistSquared(MyLoc, Other->GetActorLocation());
			if (D2 < BestPlayerDistSq && HasLineOfSightToTarget(BotPawn, Other))
			{
				BestPlayerDistSq = D2;
				BestPlayer = Other;
			}
		}
	}
	if (BestPlayer != nullptr)
	{
		return BestPlayer;
	}

	// Priority 2: Closest enemy minion or allied lane-pushing boss
	AActor* BestMinion = nullptr;
	float BestMinionDistSq = SightSq;
	for (TActorIterator<ARobotMinion> It(GetWorld()); It; ++It)
	{
		ARobotMinion* Minion = *It;
		if (Minion != nullptr && TPSAOSTeamUtils::IsActorAlive(Minion) && TPSAOSTeamUtils::AreEnemies(BotPawn, Minion))
		{
			const float D2 = FVector::DistSquared(MyLoc, Minion->GetActorLocation());
			if (D2 < BestMinionDistSq)
			{
				BestMinionDistSq = D2;
				BestMinion = Minion;
			}
		}
	}
	for (TActorIterator<ACentralBoss> It(GetWorld()); It; ++It)
	{
		ACentralBoss* Boss = *It;
		if (Boss != nullptr && Boss->IsAlliedLanePush() &&
			TPSAOSTeamUtils::IsActorAlive(Boss) && TPSAOSTeamUtils::AreEnemies(BotPawn, Boss))
		{
			const float D2 = FVector::DistSquared2D(MyLoc, Boss->GetActorLocation());
			if (D2 < BestMinionDistSq)
			{
				BestMinionDistSq = D2;
				BestMinion = Boss;
			}
		}
	}
	if (BestMinion != nullptr)
	{
		return BestMinion;
	}

	// Priority 3: Enemy turret or vulnerable core
	AActor* BestStruct = nullptr;
	float BestStructDistSq = SightSq;
	for (TActorIterator<ATurretActor> It(GetWorld()); It; ++It)
	{
		ATurretActor* Turret = *It;
		if (Turret != nullptr && !Turret->IsDestroyed() && TPSAOSTeamUtils::AreEnemies(BotPawn, Turret))
		{
			const float D2 = FVector::DistSquared(MyLoc, Turret->GetActorLocation());
			if (D2 < BestStructDistSq)
			{
				BestStructDistSq = D2;
				BestStruct = Turret;
			}
		}
	}
	for (TActorIterator<AProductionCore> It(GetWorld()); It; ++It)
	{
		AProductionCore* Core = *It;
		if (Core != nullptr && !Core->IsDestroyed() && !Core->IsImmune() && TPSAOSTeamUtils::AreEnemies(BotPawn, Core))
		{
			const float D2 = FVector::DistSquared(MyLoc, Core->GetActorLocation());
			if (D2 < BestStructDistSq)
			{
				BestStructDistSq = D2;
				BestStruct = Core;
			}
		}
	}

	return BestStruct;
}

bool ATPSBotAIController::HasLineOfSightToTarget(const ATPS_Player* BotPawn, const AActor* Target) const
{
	if (BotPawn == nullptr || Target == nullptr || GetWorld() == nullptr)
	{
		return false;
	}

	const FVector Start = BotPawn->GetActorLocation() + FVector(0.f, 0.f, 65.f);
	const FVector End = Target->GetActorLocation() + FVector(0.f, 0.f, 35.f);

	FCollisionQueryParams Params;
	Params.AddIgnoredActor(BotPawn);

	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		return true;
	}
	return (Hit.GetActor() == Target);
}

FVector ATPSBotAIController::GetFriendlyCoreLocation(ETeamType InTeam) const
{
	if (GetWorld() != nullptr)
	{
		for (TActorIterator<AProductionCore> It(GetWorld()); It; ++It)
		{
			if (AProductionCore* Core = *It)
			{
				if (Core->Team == InTeam)
				{
					return Core->GetActorLocation();
				}
			}
		}
	}
	return (InTeam == ETeamType::Blue) ? FVector(-7600.f, -7600.f, 100.f) : FVector(7600.f, 7600.f, 100.f);
}

void ATPSBotAIController::UpdateTraitAutoSelection(ATPS_Player* BotPawn)
{
	if (BotPawn == nullptr || BotPawn->playerStatComponent == nullptr)
	{
		return;
	}
	if (BotPawn->playerStatComponent->GetPendingTraitPoints() > 0)
	{
		BotPawn->playerStatComponent->SelectTrait(ETraitType::Firepower);
	}
}

void ATPSBotAIController::ClearNavMoveState()
{
	bHasActiveMoveGoal = false;
	NextRepathTime = 0.f;
}

bool ATPSBotAIController::RequestNavMove(const FVector& RawDest, float AcceptanceRadius, float RepathInterval, float GoalShiftThreshold)
{
	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return false;
	}

	const float Now = World->GetTimeSeconds();
	const UPathFollowingComponent* PFC = GetPathFollowingComponent();
	const bool bIsMoving = (PFC != nullptr && PFC->GetStatus() == EPathFollowingStatus::Moving);

	if (bHasActiveMoveGoal && bIsMoving)
	{
		const bool bGoalShifted = FVector::DistSquared2D(LastMoveGoal, RawDest) > FMath::Square(GoalShiftThreshold);
		if (!bGoalShifted || Now < NextRepathTime)
		{
			return true;
		}
	}
	else if (bHasActiveMoveGoal && !bIsMoving && Now < NextRepathTime)
	{
		// Brief cooldown before retrying a failed/completed path request
		return false;
	}

	FVector NavGoal = RawDest;
	if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World))
	{
		FNavLocation Projected;
		if (NavSys->ProjectPointToNavigation(RawDest, Projected, FVector(350.f, 350.f, 250.f)))
		{
			NavGoal = Projected.Location;
		}
	}

	const EPathFollowingRequestResult::Type MoveRes = MoveToLocation(NavGoal, AcceptanceRadius, true, true, false, true);
	LastMoveGoal = RawDest;
	NextRepathTime = Now + FMath::Max(0.15f, RepathInterval);
	bHasActiveMoveGoal = (MoveRes != EPathFollowingRequestResult::Failed);
	return bHasActiveMoveGoal;
}

void ATPSBotAIController::UpdateStuckRecovery(ATPS_Player* BotPawn, float DeltaTime)
{
	if (BotPawn == nullptr)
	{
		return;
	}

	const FVector CurLoc = BotPawn->GetActorLocation();
	if (!bStuckCheckInitialized)
	{
		StuckCheckLoc = CurLoc;
		StuckCheckTimer = 0.f;
		bStuckCheckInitialized = true;
		return;
	}

	StuckCheckTimer += DeltaTime;
	if (StuckCheckTimer >= 1.1f)
	{
		if (FVector::Dist2D(CurLoc, StuckCheckLoc) < 45.f)
		{
			// Stuck on an obstacle corner: clear cached path and apply a brief lateral nudge
			ClearNavMoveState();
			StopMovement();
			StrafeDir = -StrafeDir;
			const FVector SideNudge = BotPawn->GetActorRightVector() * StrafeDir;
			BotPawn->AddMovementInput(SideNudge.GetSafeNormal2D(), 1.f);
		}
		StuckCheckLoc = CurLoc;
		StuckCheckTimer = 0.f;
	}
}
