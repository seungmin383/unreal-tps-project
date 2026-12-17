#include "LobbyGameMode.h"

#include "LobbyGameState.h"
#include "LobbyPlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

ALobbyGameMode::ALobbyGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = nullptr;
	GameStateClass = ALobbyGameState::StaticClass();
	PlayerControllerClass = ALobbyPlayerController::StaticClass();
	bUseSeamlessTravel = false;
}

void ALobbyGameMode::BeginPlay()
{
	Super::BeginPlay();
	RebuildSquadList();
}

void ALobbyGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	if (NewPlayer != nullptr)
	{
		PlayerWeaponSlots.FindOrAdd(NewPlayer) = 0;
	}
	RebuildSquadList();

	if (GetNumPlayers() >= 2)
	{
		if (USoundBase* JoinSfx = LoadObject<USoundBase>(nullptr, TEXT("/Game/Lobby/Audio/S_Lobby_SFX_PartyJoin.S_Lobby_SFX_PartyJoin")))
		{
			UGameplayStatics::PlaySound2D(this, JoinSfx, 0.72f);
		}
	}
}

void ALobbyGameMode::Logout(AController* Exiting)
{
	if (APlayerController* PC = Cast<APlayerController>(Exiting))
	{
		PlayerWeaponSlots.Remove(PC);
	}
	Super::Logout(Exiting);
	RebuildSquadList();
}

void ALobbyGameMode::RebuildSquadList()
{
	ALobbyGameState* LGS = GetGameState<ALobbyGameState>();
	if (LGS == nullptr)
	{
		return;
	}

	LGS->SquadMembers.Reset();
	int32 Idx = 0;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (PC == nullptr) continue;

		FLobbySquadMemberInfo Info;
		Info.PlayerName = FString::Printf(TEXT("PLAYER %02d"), Idx + 1);
		Info.bIsLeader = (Idx == 0);
		Info.bIsReady = true;
		Info.EquippedWeaponSlot = PlayerWeaponSlots.FindRef(PC);
		Info.PingMs = (PC->PlayerState != nullptr) ? FMath::Max(4, FMath::RoundToInt(PC->PlayerState->GetPingInMilliseconds())) : 8;
		LGS->SquadMembers.Add(Info);
		Idx++;
		if (Idx >= 2) break;
	}

	LGS->NotifyLobbyChanged();
}

void ALobbyGameMode::SetPlayerWeaponSlot(APlayerController* PC, int32 SlotIndex)
{
	if (PC == nullptr) return;
	PlayerWeaponSlots.FindOrAdd(PC) = FMath::Clamp(SlotIndex, 0, 2);
	RebuildSquadList();
}

void ALobbyGameMode::RequestFindMatch()
{
	ALobbyGameState* LGS = GetGameState<ALobbyGameState>();
	if (LGS == nullptr || bDeployTriggered) return;

	LGS->DeployState = ELobbyDeployState::Searching;
	LGS->SearchElapsedSeconds = 0.f;
	LGS->NotifyLobbyChanged();
}

void ALobbyGameMode::RequestCancelMatch()
{
	ALobbyGameState* LGS = GetGameState<ALobbyGameState>();
	if (LGS == nullptr || bDeployTriggered) return;

	LGS->DeployState = ELobbyDeployState::Idle;
	LGS->SearchElapsedSeconds = 0.f;
	LGS->NotifyLobbyChanged();
}

void ALobbyGameMode::RequestStartTraining()
{
	if (bDeployTriggered) return;
	TriggerDeployToBattleGround();
}

void ALobbyGameMode::TriggerDeployToBattleGround()
{
	if (bDeployTriggered) return;
	bDeployTriggered = true;
	DeployCountdown = 5.4f;

	if (ALobbyGameState* LGS = GetGameState<ALobbyGameState>())
	{
		LGS->DeployState = ELobbyDeployState::Deploying;
		LGS->NotifyLobbyChanged();
	}
}

void ALobbyGameMode::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	ALobbyGameState* LGS = GetGameState<ALobbyGameState>();
	if (LGS == nullptr) return;

	if (LGS->DeployState == ELobbyDeployState::Searching && !bDeployTriggered)
	{
		LGS->SearchElapsedSeconds += DeltaTime;
		// When 2 players are already in squad or after brief local match-ready window, trigger deploy launch
		const float TargetDelay = (GetNumPlayers() >= 2) ? 1.5f : AutoMatchFoundDelay;
		if (LGS->SearchElapsedSeconds >= TargetDelay)
		{
			TriggerDeployToBattleGround();
		}
	}
	else if (bDeployTriggered && !bTravelIssued)
	{
		DeployCountdown -= DeltaTime;
		if (DeployCountdown <= 0.f)
		{
			ExecuteTravelToBattleGround();
		}
	}
}

void ALobbyGameMode::ExecuteTravelToBattleGround()
{
	if (bTravelIssued) return;
	bTravelIssued = true;

	UWorld* World = GetWorld();
	if (World == nullptr) return;

	if (World->GetNetMode() == NM_ListenServer || World->GetNetMode() == NM_DedicatedServer)
	{
		World->ServerTravel(TEXT("/Game/Maps/BattleGround?listen"), false);
	}
	else
	{
		UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/Maps/BattleGround")), true);
	}
}
