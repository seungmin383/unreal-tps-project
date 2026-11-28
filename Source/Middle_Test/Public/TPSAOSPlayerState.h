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
	void AddDeath() { Deaths++; }
	void AddAssist() { Assists++; }
};
