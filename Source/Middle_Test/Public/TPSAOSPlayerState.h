#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "TPSAOSTypes.h"
#include "TPSAOSPlayerState.generated.h"

UCLASS()
class MIDDLE_TEST_API ATPSAOSPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	ATPSAOSPlayerState();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

public:
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match")
	ETeamType Team = ETeamType::None;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match")
	int32 Kills = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match")
	int32 Deaths = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match")
	int32 Assists = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match")
	float RespawnTimeRemaining = 0.f;

	UFUNCTION(BlueprintCallable, Category = "Match")
	void SetTeam(ETeamType NewTeam) { Team = NewTeam; }

	void AddKill() { Kills++; }
	void AddDeath() { Deaths++; CurrentKillStreak = 0; MultiKillCount = 0; }
	void AddAssist() { Assists++; }

	/** Kill streak (resets on death) & time-windowed multi-kill (appended at end) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|Streak")
	int32 CurrentKillStreak = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Match|Streak")
	int32 MultiKillCount = 0;

	float LastPlayerKillTime = -100.f;
};
