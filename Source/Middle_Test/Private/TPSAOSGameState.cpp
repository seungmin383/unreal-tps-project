#include "TPSAOSGameState.h"

#include "Net/UnrealNetwork.h"

ATPSAOSGameState::ATPSAOSGameState()
{
	bReplicates = true;
}

void ATPSAOSGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATPSAOSGameState, MatchPhase);
	DOREPLIFETIME(ATPSAOSGameState, MatchElapsedTime);
	DOREPLIFETIME(ATPSAOSGameState, MatchTimeLimit);
	DOREPLIFETIME(ATPSAOSGameState, WinningTeam);
	DOREPLIFETIME(ATPSAOSGameState, BlueKills);
	DOREPLIFETIME(ATPSAOSGameState, RedKills);
	DOREPLIFETIME(ATPSAOSGameState, BlueCoreHPRatio);
	DOREPLIFETIME(ATPSAOSGameState, RedCoreHPRatio);
	DOREPLIFETIME(ATPSAOSGameState, BlueWaveBuffRemaining);
	DOREPLIFETIME(ATPSAOSGameState, RedWaveBuffRemaining);
	DOREPLIFETIME(ATPSAOSGameState, bIsBossActive);
	DOREPLIFETIME(ATPSAOSGameState, bIsMatchmaking);
	DOREPLIFETIME(ATPSAOSGameState, MatchmakingElapsedTime);
	DOREPLIFETIME(ATPSAOSGameState, MatchmakingTimeout);
	DOREPLIFETIME(ATPSAOSGameState, bIsPracticeMode);
}

void ATPSAOSGameState::Multicast_BroadcastAnnouncement_Implementation(const FText& Message)
{
	OnMatchAnnouncement.Broadcast(Message);
}

bool ATPSAOSGameState::HasActiveWaveBuff(ETeamType Team) const
{
	if (Team == ETeamType::Blue)
	{
		return BlueWaveBuffRemaining > 0.f;
	}
	if (Team == ETeamType::Red)
	{
		return RedWaveBuffRemaining > 0.f;
	}
	return false;
}

void ATPSAOSGameState::OnRep_MatchPhase()
{
	OnMatchPhaseChanged.Broadcast(MatchPhase);
}
