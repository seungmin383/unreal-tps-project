#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "TPSAOSTypes.h"
#include "TPSAOSGameState.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMatchAnnouncement, const FText&, Message);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMatchPhaseChanged, EMatchPhase, NewPhase);

UCLASS()
class MIDDLE_TEST_API ATPSAOSGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	ATPSAOSGameState();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

public:
	UPROPERTY(ReplicatedUsing = OnRep_MatchPhase, BlueprintReadOnly, Category = "Match")
	EMatchPhase MatchPhase = EMatchPhase::Waiting;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match")
	float MatchElapsedTime = 0.f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match")
	float MatchTimeLimit = 720.f; // 12 minutes

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match")
	ETeamType WinningTeam = ETeamType::None;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|Score")
	int32 BlueKills = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|Score")
	int32 RedKills = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|Structures")
	float BlueCoreHPRatio = 1.f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|Structures")
	float RedCoreHPRatio = 1.f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|Buff")
	float BlueWaveBuffRemaining = 0.f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|Buff")
	float RedWaveBuffRemaining = 0.f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|Boss")
	bool bIsBossActive = false;

	/** Lobby matchmaking / practice state */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|Lobby")
	bool bIsMatchmaking = false;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|Lobby")
	float MatchmakingElapsedTime = 0.f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|Lobby")
	float MatchmakingTimeout = 10.f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|Lobby")
	bool bIsPracticeMode = false;

	UPROPERTY(BlueprintAssignable, Category = "Match|Events")
	FOnMatchAnnouncement OnMatchAnnouncement;

	UPROPERTY(BlueprintAssignable, Category = "Match|Events")
	FOnMatchPhaseChanged OnMatchPhaseChanged;

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_BroadcastAnnouncement(const FText& Message);

	UFUNCTION(BlueprintPure, Category = "Match")
	bool HasActiveWaveBuff(ETeamType Team) const;

	UFUNCTION(BlueprintPure, Category = "Match")
	float GetRemainingMatchTime() const { return FMath::Max(0.f, MatchTimeLimit - MatchElapsedTime); }

protected:
	UFUNCTION()
	void OnRep_MatchPhase();
};
