#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ArmoryTypes.h"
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

	/** Match config (dedicated 3D LobbyLevel now handles the lobby before traveling to BattleGround) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|Config")
	bool bStartInLobby = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|Config")
	float PrepareDuration = 5.f;

	/** Pre-Battle Introduction Cinematic settings */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|PreBattleIntro")
	bool bEnablePreBattleIntro = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|PreBattleIntro")
	float IntroLoadingGraceSeconds = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|PreBattleIntro")
	float IntroMaxLoadingTimeout = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|Config")
	float MatchTimeLimit = 0.f; // 0 = no time limit (match ends on Core destruction)

	/** Bot backfill when human matchmaking takes too long */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|Bots")
	bool bEnableBotBackfill = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|Bots")
	int32 TargetPlayersPerTeam = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|Bots")
	float BotBackfillWaitSeconds = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|XP")
	float MinionXPShareRadius = 2500.f; // 25m

	/** Editable Credit Economy reward settings */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|Economy")
	FCreditRewardConfig CreditRewards;

	/** Kill XP ~= 1 standard minion wave (3 Melee * 12 + 3 Ranged * 12 = 72 XP) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|XP")
	int32 PlayerKillXP = 72;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|XP")
	int32 PlayerAssistXP = 36;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|XP")
	int32 BossKillTeamXP = 100;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|Boss")
	float BossWaveBuffDuration = 60.f;

	/** Number of friendly turrets that must be destroyed before that team's Core shield drops */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|Config")
	int32 RequiredDestroyedTurretsForCore = 2;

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

	/** Lobby actions: Find Match (with bot backfill on timeout) vs Practice (instant start) */
	UFUNCTION(BlueprintCallable, Category = "Match|Lobby")
	void StartMatchmaking();

	UFUNCTION(BlueprintCallable, Category = "Match|Lobby")
	void CancelMatchmaking();

	UFUNCTION(BlueprintCallable, Category = "Match|Lobby")
	void StartPracticeMatch();

	/** Spawns AI player bots to fill any empty Blue/Red team slots up to TargetPlayersPerTeam */
	UFUNCTION(BlueprintCallable, Category = "Match|Bots")
	void FillEmptySlotsWithBots();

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
	ATPS_Player* SpawnBotForTeam(ETeamType Team, int32 LaneIndex, int32 BotSerial);
	void SpawnDefaultTestArenaIfNeeded();
	bool TryFindGround(const FVector& TargetXY, float FallbackZ, FVector& OutImpactPoint) const;
	FVector SnapToGround(const FVector& TargetXY, float FallbackZ, float VerticalOffset) const;

	void BeginPreBattleIntroduction();
	void RebuildIntroRoster(class ATPSAOSGameState* GS);
	void ArrangeSquadIntroFormation();

protected:
	float PrepareTimer = 0.f;
	float IntroLoadingElapsed = 0.f;
	bool bPreBattleIntroStarted = false;
	float PassiveCreditAccum = 0.f;
	float BotBackfillTimer = 0.f;
	bool bBotBackfillDone = false;
	int32 BlueTeamCount = 0;
	int32 RedTeamCount = 0;

	TMap<TWeakObjectPtr<ATPS_Player>, FTimerHandle> PendingRespawns;
};
