#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "LobbyTypes.h"
#include "LobbyGameState.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnLobbyStateUpdated);

UCLASS()
class MIDDLE_TEST_API ALobbyGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	ALobbyGameState();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(ReplicatedUsing = OnRep_LobbyData, BlueprintReadOnly, Category = "Lobby")
	TArray<FLobbySquadMemberInfo> SquadMembers;

	UPROPERTY(ReplicatedUsing = OnRep_LobbyData, BlueprintReadOnly, Category = "Lobby")
	ELobbyDeployState DeployState = ELobbyDeployState::Idle;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Lobby")
	float SearchElapsedSeconds = 0.f;

	UPROPERTY(BlueprintAssignable, Category = "Lobby")
	FOnLobbyStateUpdated OnLobbyStateUpdated;

	UFUNCTION()
	void OnRep_LobbyData();

	void NotifyLobbyChanged();
};
