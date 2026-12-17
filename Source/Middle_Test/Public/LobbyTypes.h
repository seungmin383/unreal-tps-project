#pragma once

#include "CoreMinimal.h"
#include "LobbyTypes.generated.h"

UENUM(BlueprintType)
enum class ELobbyMenuTab : uint8
{
	Play,
	Loadout,
	Training,
	HowToPlay,
	Settings
};

UENUM(BlueprintType)
enum class ELobbyDeployState : uint8
{
	Idle,
	Searching,
	MatchFound,
	Deploying
};

USTRUCT(BlueprintType)
struct FLobbySquadMemberInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	FString PlayerName = TEXT("PLAYER 01");

	UPROPERTY(BlueprintReadOnly)
	bool bIsLeader = false;

	UPROPERTY(BlueprintReadOnly)
	bool bIsReady = true;

	UPROPERTY(BlueprintReadOnly)
	int32 EquippedWeaponSlot = 0;

	UPROPERTY(BlueprintReadOnly)
	int32 PingMs = 12;
};
