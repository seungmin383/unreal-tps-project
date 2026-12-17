#include "LobbyGameState.h"

#include "Net/UnrealNetwork.h"

ALobbyGameState::ALobbyGameState()
{
	bReplicates = true;
}

void ALobbyGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ALobbyGameState, SquadMembers);
	DOREPLIFETIME(ALobbyGameState, DeployState);
	DOREPLIFETIME(ALobbyGameState, SearchElapsedSeconds);
}

void ALobbyGameState::OnRep_LobbyData()
{
	OnLobbyStateUpdated.Broadcast();
}

void ALobbyGameState::NotifyLobbyChanged()
{
	OnLobbyStateUpdated.Broadcast();
}
