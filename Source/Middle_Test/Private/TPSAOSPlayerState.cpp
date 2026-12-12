#include "TPSAOSPlayerState.h"

#include "Net/UnrealNetwork.h"

ATPSAOSPlayerState::ATPSAOSPlayerState()
{
	bReplicates = true;
}

void ATPSAOSPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATPSAOSPlayerState, Team);
	DOREPLIFETIME(ATPSAOSPlayerState, Kills);
	DOREPLIFETIME(ATPSAOSPlayerState, Deaths);
	DOREPLIFETIME(ATPSAOSPlayerState, Assists);
	DOREPLIFETIME(ATPSAOSPlayerState, RespawnTimeRemaining);
	DOREPLIFETIME(ATPSAOSPlayerState, CurrentKillStreak);
}
