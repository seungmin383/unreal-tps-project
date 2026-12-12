#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "TPSAOSTypes.h"
#include "TPSBotAIController.generated.h"

class ATPS_Player;

UENUM(BlueprintType)
enum class EBotBehaviorState : uint8
{
	PushLane  UMETA(DisplayName = "Push Lane"),
	Engage    UMETA(DisplayName = "Engage Target"),
	Retreat   UMETA(DisplayName = "Retreat To Core")
};

UCLASS()
class MIDDLE_TEST_API ATPSBotAIController : public AAIController
{
	GENERATED_BODY()

public:
	ATPSBotAIController();

	virtual void OnPossess(APawn* InPawn) override;
	virtual void Tick(float DeltaTime) override;

	/** Initialize team, display name, and assigned lane waypoints (0 = Top/West-North, 1 = Bottom/South-East) */
	void InitBotProfile(ETeamType InTeam, int32 InLaneIndex, const FString& InBotName);

	UFUNCTION(BlueprintPure, Category = "Bot|AI")
	EBotBehaviorState GetBehaviorState() const { return BehaviorState; }

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bot|AI")
	float SightRange = 2200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bot|AI")
	float PreferredCombatRange = 1100.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bot|AI")
	float RetreatHealthRatio = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bot|AI")
	float RecoverHealthRatio = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bot|AI")
	float AimSpreadDegrees = 2.8f;

protected:
	void BuildDefaultLaneWaypoints();
	AActor* FindBestEnemyTarget(const ATPS_Player* BotPawn) const;
	bool HasLineOfSightToTarget(const ATPS_Player* BotPawn, const AActor* Target) const;
	FVector GetFriendlyCoreLocation(ETeamType InTeam) const;
	void UpdateTraitAutoSelection(ATPS_Player* BotPawn);
	bool RequestNavMove(const FVector& RawDest, float AcceptanceRadius, float RepathInterval, float GoalShiftThreshold = 140.f);
	void ClearNavMoveState();
	void UpdateStuckRecovery(ATPS_Player* BotPawn, float DeltaTime);

protected:
	UPROPERTY(BlueprintReadOnly, Category = "Bot|AI")
	ETeamType BotTeam = ETeamType::Blue;

	UPROPERTY(BlueprintReadOnly, Category = "Bot|AI")
	int32 AssignedLaneIndex = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Bot|AI")
	EBotBehaviorState BehaviorState = EBotBehaviorState::PushLane;

	TArray<FVector> LaneWaypoints;
	int32 CurrentWaypointIndex = 0;
	TWeakObjectPtr<AActor> CurrentTarget;

	float StrafeDir = 1.f;
	float StrafeSwitchTimer = 1.5f;
	float TargetScanTimer = 0.f;

	// Throttled NavMesh pathing & stuck-recovery state
	FVector LastMoveGoal = FVector::ZeroVector;
	float NextRepathTime = 0.f;
	bool bHasActiveMoveGoal = false;

	FVector StuckCheckLoc = FVector::ZeroVector;
	float StuckCheckTimer = 0.f;
	bool bStuckCheckInitialized = false;
};
