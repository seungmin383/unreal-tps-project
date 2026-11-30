#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TPSAOSTypes.h"
#include "TPSAOSGameMode.generated.h"

class AProductionCore;
class ATPS_Player;
class ATurretActor;

UCLASS()
class MIDDLE_TEST_API ATPSAOSGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATPSAOSGameMode();

protected:
	virtual void BeginPlay() override;

public:
	virtual void Tick(float DeltaTime) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;

	/** Match config */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|Config")
	float PrepareDuration = 5.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|Config")
	float MatchTimeLimit = 720.f; // 12 minutes

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|XP")
	float MinionXPShareRadius = 2500.f; // 25m

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|XP")
	int32 PlayerKillXP = 80;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|XP")
	int32 PlayerAssistXP = 40;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|XP")
	int32 BossKillTeamXP = 100;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|Boss")
	float BossWaveBuffDuration = 60.f;

	/** If true and no ProductionCore exists in the level, spawns a ready-to-play test arena automatically */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|TestArena")
	bool bAutoSpawnDefaultTestArena = true;

	/** Half-size of auto-spawned test arena in cm (auto-shrinks if level floor is smaller) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|TestArena")
	float AutoArenaHalfSize = 900.f;

	/** Boss activation delay in auto-spawned test arena (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|TestArena")
	float AutoArenaBossActivationTime = 30.f;

public:
	UFUNCTION(BlueprintCallable, Category = "Match")
	void StartMatchFlow();

	void NotifyPlayerDied(ATPS_Player* DeadPlayer, AController* KillerController);
	void NotifyTurretDestroyed(ATurretActor* DestroyedTurret);
	void NotifyCoreDestroyed(AProductionCore* DestroyedCore);
	void DistributeMinionXP(const FVector& DeathLocation, ETeamType DeadMinionTeam, int32 BaseXP);
	void GrantBossReward(ETeamType WinningBossTeam);

	UFUNCTION(BlueprintPure, Category = "Match")
	float GetRespawnDurationForCurrentTime() const;

	UFUNCTION(BlueprintPure, Category = "Match")
	bool HasActiveWaveBuff(ETeamType Team) const;

protected:
	void EndMatchWithWinner(ETeamType Winner, const FText& Reason);
	void EvaluateTimeoutWinner();
	void RespawnPlayer(ATPS_Player* Player);
	FTransform FindTeamSpawnTransform(ETeamType Team) const;
	void UpdateCoreRatiosInGameState();
	ETeamType AssignBalancedTeam() const;
	void SpawnDefaultTestArenaIfNeeded();
	bool TryFindGround(const FVector& TargetXY, float FallbackZ, FVector& OutImpactPoint) const;
	FVector SnapToGround(const FVector& TargetXY, float FallbackZ, float VerticalOffset) const;

protected:
	float PrepareTimer = 0.f;
	int32 BlueTeamCount = 0;
	int32 RedTeamCount = 0;

	TMap<TWeakObjectPtr<ATPS_Player>, FTimerHandle> PendingRespawns;
};
