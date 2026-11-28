#include "TPSAOSGameMode.h"

#include "PlayerStatComp.h"
#include "ProductionCore.h"
#include "TPSAOSGameState.h"
#include "TPSAOSPlayerState.h"
#include "TPS_Player.h"
#include "TurretActor.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"

ATPSAOSGameMode::ATPSAOSGameMode()
{
	PrimaryActorTick.bCanEverTick = true;

	DefaultPawnClass = ATPS_Player::StaticClass();
	GameStateClass = ATPSAOSGameState::StaticClass();
	PlayerStateClass = ATPSAOSPlayerState::StaticClass();
}

void ATPSAOSGameMode::BeginPlay()
{
	Super::BeginPlay();

	if (ATPSAOSGameState* GS = GetGameState<ATPSAOSGameState>())
	{
		GS->MatchTimeLimit = MatchTimeLimit;
	}
	StartMatchFlow();
}

void ATPSAOSGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);

	if (NewPlayer == nullptr)
	{
		return;
	}

	const ETeamType AssignedTeam = AssignBalancedTeam();
	if (AssignedTeam == ETeamType::Blue)
	{
		BlueTeamCount++;
	}
	else
	{
		RedTeamCount++;
	}

	if (ATPSAOSPlayerState* PS = NewPlayer->GetPlayerState<ATPSAOSPlayerState>())
	{
		PS->SetTeam(AssignedTeam);
	}

	if (ATPS_Player* PlayerPawn = Cast<ATPS_Player>(NewPlayer->GetPawn()))
	{
		PlayerPawn->SetTeam(AssignedTeam);
		const FTransform SpawnTM = FindTeamSpawnTransform(AssignedTeam);
		if (!SpawnTM.GetLocation().IsNearlyZero())
		{
			PlayerPawn->SetActorTransform(SpawnTM, false, nullptr, ETeleportType::TeleportPhysics);
		}
	}
}

ETeamType ATPSAOSGameMode::AssignBalancedTeam() const
{
	return (BlueTeamCount <= RedTeamCount) ? ETeamType::Blue : ETeamType::Red;
}

void ATPSAOSGameMode::StartMatchFlow()
{
	ATPSAOSGameState* GS = GetGameState<ATPSAOSGameState>();
	if (GS == nullptr)
	{
		return;
	}

	PrepareTimer = PrepareDuration;
	GS->MatchPhase = EMatchPhase::Preparing;
	GS->MatchElapsedTime = 0.f;
	GS->Multicast_BroadcastAnnouncement(FText::FromString(TEXT("Match Preparing...")));
}

void ATPSAOSGameMode::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	ATPSAOSGameState* GS = GetGameState<ATPSAOSGameState>();
	if (GS == nullptr)
	{
		return;
	}

	if (GS->MatchPhase == EMatchPhase::Preparing)
	{
		PrepareTimer -= DeltaTime;
		if (PrepareTimer <= 0.f)
		{
			GS->MatchPhase = EMatchPhase::InProgress;
			GS->Multicast_BroadcastAnnouncement(FText::FromString(TEXT("Match Started!")));
		}
		return;
	}

	if (GS->MatchPhase != EMatchPhase::InProgress)
	{
		return;
	}

	GS->MatchElapsedTime += DeltaTime;

	if (GS->BlueWaveBuffRemaining > 0.f)
	{
		GS->BlueWaveBuffRemaining = FMath::Max(0.f, GS->BlueWaveBuffRemaining - DeltaTime);
		if (GS->BlueWaveBuffRemaining == 0.f)
		{
			GS->Multicast_BroadcastAnnouncement(FText::FromString(TEXT("Blue Team Wave Buff Ended")));
		}
	}
	if (GS->RedWaveBuffRemaining > 0.f)
	{
		GS->RedWaveBuffRemaining = FMath::Max(0.f, GS->RedWaveBuffRemaining - DeltaTime);
		if (GS->RedWaveBuffRemaining == 0.f)
		{
			GS->Multicast_BroadcastAnnouncement(FText::FromString(TEXT("Red Team Wave Buff Ended")));
		}
	}

	// Update respawn countdowns on PlayerStates
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get())
		{
			if (ATPSAOSPlayerState* PS = PC->GetPlayerState<ATPSAOSPlayerState>())
			{
				if (PS->RespawnTimeRemaining > 0.f)
				{
					PS->RespawnTimeRemaining = FMath::Max(0.f, PS->RespawnTimeRemaining - DeltaTime);
				}
			}
		}
	}

	UpdateCoreRatiosInGameState();

	if (GS->MatchElapsedTime >= GS->MatchTimeLimit)
	{
		EvaluateTimeoutWinner();
	}
}

float ATPSAOSGameMode::GetRespawnDurationForCurrentTime() const
{
	const ATPSAOSGameState* GS = GetGameState<ATPSAOSGameState>();
	const float Elapsed = (GS != nullptr) ? GS->MatchElapsedTime : 0.f;

	// Design doc 13.2: 0~3m = 6s, 3~6m = 8s, 6m+ = 10s
	if (Elapsed < 180.f)
	{
		return 6.f;
	}
	if (Elapsed < 360.f)
	{
		return 8.f;
	}
	return 10.f;
}

void ATPSAOSGameMode::NotifyPlayerDied(ATPS_Player* DeadPlayer, AController* KillerController)
{
	if (DeadPlayer == nullptr || GetWorld() == nullptr)
	{
		return;
	}

	ATPSAOSGameState* GS = GetGameState<ATPSAOSGameState>();
	const float RespawnDelay = GetRespawnDurationForCurrentTime();

	if (ATPSAOSPlayerState* VictimPS = DeadPlayer->GetPlayerState<ATPSAOSPlayerState>())
	{
		VictimPS->AddDeath();
		VictimPS->RespawnTimeRemaining = RespawnDelay;
	}

	if (KillerController != nullptr)
	{
		if (ATPS_Player* KillerPawn = Cast<ATPS_Player>(KillerController->GetPawn()))
		{
			if (KillerPawn->playerStatComponent != nullptr)
			{
				KillerPawn->playerStatComponent->AddXP(PlayerKillXP);
			}
		}
		if (ATPSAOSPlayerState* KillerPS = KillerController->GetPlayerState<ATPSAOSPlayerState>())
		{
			KillerPS->AddKill();
			if (GS != nullptr)
			{
				if (KillerPS->Team == ETeamType::Blue)
				{
					GS->BlueKills++;
				}
				else if (KillerPS->Team == ETeamType::Red)
				{
					GS->RedKills++;
				}
			}
		}
	}

	// Grant assist XP & assist count
	if (DeadPlayer->playerStatComponent != nullptr)
	{
		const TArray<AController*> Assisters = DeadPlayer->playerStatComponent->GetAssistControllers(KillerController);
		for (AController* AssistCtrl : Assisters)
		{
			if (AssistCtrl == nullptr)
			{
				continue;
			}
			if (ATPS_Player* AssistPawn = Cast<ATPS_Player>(AssistCtrl->GetPawn()))
			{
				if (AssistPawn->playerStatComponent != nullptr)
				{
					AssistPawn->playerStatComponent->AddXP(PlayerAssistXP);
				}
			}
			if (ATPSAOSPlayerState* AssistPS = AssistCtrl->GetPlayerState<ATPSAOSPlayerState>())
			{
				AssistPS->AddAssist();
			}
		}
	}

	FTimerHandle& Handle = PendingRespawns.FindOrAdd(DeadPlayer);
	FTimerDelegate RespawnDel = FTimerDelegate::CreateUObject(this, &ATPSAOSGameMode::RespawnPlayer, DeadPlayer);
	GetWorld()->GetTimerManager().SetTimer(Handle, RespawnDel, RespawnDelay, false);
}

void ATPSAOSGameMode::RespawnPlayer(ATPS_Player* Player)
{
	if (Player == nullptr || !IsValid(Player))
	{
		return;
	}

	const ETeamType PlayerTeam = TPSAOSTeamUtils::GetActorTeam(Player);
	const FTransform SpawnTM = FindTeamSpawnTransform(PlayerTeam);
	Player->RespawnAt(SpawnTM);

	if (ATPSAOSPlayerState* PS = Player->GetPlayerState<ATPSAOSPlayerState>())
	{
		PS->RespawnTimeRemaining = 0.f;
	}
}

FTransform ATPSAOSGameMode::FindTeamSpawnTransform(ETeamType Team) const
{
	if (GetWorld() == nullptr)
	{
		return FTransform::Identity;
	}

	const FName TargetTag = (Team == ETeamType::Blue) ? FName(TEXT("BlueSpawn")) : FName(TEXT("RedSpawn"));
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		if (APlayerStart* Start = *It)
		{
			if (Start->PlayerStartTag == TargetTag)
			{
				return Start->GetActorTransform();
			}
		}
	}

	// Fallback: spawn near friendly ProductionCore
	for (TActorIterator<AProductionCore> It(GetWorld()); It; ++It)
	{
		if (AProductionCore* Core = *It)
		{
			if (Core->Team == Team)
			{
				FTransform CoreTM = Core->GetActorTransform();
				CoreTM.AddToTranslation(FVector(0.f, 0.f, 120.f) - Core->GetActorForwardVector() * 350.f);
				return CoreTM;
			}
		}
	}

	// Final fallback: any PlayerStart
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		if (APlayerStart* Start = *It)
		{
			return Start->GetActorTransform();
		}
	}
	return FTransform::Identity;
}

void ATPSAOSGameMode::NotifyTurretDestroyed(ATurretActor* DestroyedTurret)
{
	if (DestroyedTurret == nullptr || GetWorld() == nullptr)
	{
		return;
	}

	const ETeamType DamagedTeam = DestroyedTurret->Team;

	// Design doc 12.2: destroying 1 or more turrets removes Core immunity
	for (TActorIterator<AProductionCore> It(GetWorld()); It; ++It)
	{
		if (AProductionCore* Core = *It)
		{
			if (Core->Team == DamagedTeam && Core->IsImmune())
			{
				Core->SetImmune(false);
				if (ATPSAOSGameState* GS = GetGameState<ATPSAOSGameState>())
				{
					const FString TeamStr = (DamagedTeam == ETeamType::Blue) ? TEXT("Blue") : TEXT("Red");
					GS->Multicast_BroadcastAnnouncement(FText::FromString(
						FString::Printf(TEXT("%s Turret Destroyed! %s Core is now vulnerable!"), *TeamStr, *TeamStr)));
				}
			}
		}
	}
}

void ATPSAOSGameMode::NotifyCoreDestroyed(AProductionCore* DestroyedCore)
{
	if (DestroyedCore == nullptr)
	{
		return;
	}

	const ETeamType Winner = (DestroyedCore->Team == ETeamType::Blue) ? ETeamType::Red : ETeamType::Blue;
	const FString WinnerStr = (Winner == ETeamType::Blue) ? TEXT("Blue Team Wins! (Core Destroyed)") : TEXT("Red Team Wins! (Core Destroyed)");
	EndMatchWithWinner(Winner, FText::FromString(WinnerStr));
}

void ATPSAOSGameMode::DistributeMinionXP(const FVector& DeathLocation, ETeamType DeadMinionTeam, int32 BaseXP)
{
	if (GetWorld() == nullptr || BaseXP <= 0)
	{
		return;
	}

	const ETeamType RecipientTeam = (DeadMinionTeam == ETeamType::Blue) ? ETeamType::Red : ETeamType::Blue;
	const float RadiusSq = FMath::Square(MinionXPShareRadius);

	TArray<ATPS_Player*> EligiblePlayers;
	for (TActorIterator<ATPS_Player> It(GetWorld()); It; ++It)
	{
		ATPS_Player* Player = *It;
		if (Player != nullptr && TPSAOSTeamUtils::GetActorTeam(Player) == RecipientTeam && TPSAOSTeamUtils::IsActorAlive(Player))
		{
			if (FVector::DistSquared(DeathLocation, Player->GetActorLocation()) <= RadiusSq)
			{
				EligiblePlayers.Add(Player);
			}
		}
	}

	if (EligiblePlayers.Num() == 0)
	{
		return;
	}

	// Design doc 8.5: 1 player = 100%, 2+ players = 60% each
	const float ShareRatio = (EligiblePlayers.Num() == 1) ? 1.0f : 0.6f;
	const int32 GrantedXP = FMath::RoundToInt(BaseXP * ShareRatio);

	for (ATPS_Player* Player : EligiblePlayers)
	{
		if (Player->playerStatComponent != nullptr)
		{
			Player->playerStatComponent->AddXP(GrantedXP);
		}
	}
}

void ATPSAOSGameMode::GrantBossReward(ETeamType WinningBossTeam)
{
	if (WinningBossTeam != ETeamType::Blue && WinningBossTeam != ETeamType::Red)
	{
		return;
	}

	if (ATPSAOSGameState* GS = GetGameState<ATPSAOSGameState>())
	{
		if (WinningBossTeam == ETeamType::Blue)
		{
			GS->BlueWaveBuffRemaining = BossWaveBuffDuration;
		}
		else
		{
			GS->RedWaveBuffRemaining = BossWaveBuffDuration;
		}
		const FString TeamStr = (WinningBossTeam == ETeamType::Blue) ? TEXT("Blue") : TEXT("Red");
		GS->Multicast_BroadcastAnnouncement(FText::FromString(
			FString::Printf(TEXT("%s Team Secured Central Boss! Minion Waves Empowered for 60s!"), *TeamStr)));
	}

	// Design doc 11.2: grant 100 XP to each teammate
	if (GetWorld() != nullptr)
	{
		for (TActorIterator<ATPS_Player> It(GetWorld()); It; ++It)
		{
			ATPS_Player* Player = *It;
			if (Player != nullptr && TPSAOSTeamUtils::GetActorTeam(Player) == WinningBossTeam && Player->playerStatComponent != nullptr)
			{
				Player->playerStatComponent->AddXP(BossKillTeamXP);
			}
		}
	}
}

bool ATPSAOSGameMode::HasActiveWaveBuff(ETeamType Team) const
{
	const ATPSAOSGameState* GS = GetGameState<ATPSAOSGameState>();
	return (GS != nullptr) && GS->HasActiveWaveBuff(Team);
}

void ATPSAOSGameMode::UpdateCoreRatiosInGameState()
{
	ATPSAOSGameState* GS = GetGameState<ATPSAOSGameState>();
	if (GS == nullptr || GetWorld() == nullptr)
	{
		return;
	}

	for (TActorIterator<AProductionCore> It(GetWorld()); It; ++It)
	{
		if (AProductionCore* Core = *It)
		{
			if (Core->Team == ETeamType::Blue)
			{
				GS->BlueCoreHPRatio = Core->GetHealthRatio();
			}
			else if (Core->Team == ETeamType::Red)
			{
				GS->RedCoreHPRatio = Core->GetHealthRatio();
			}
		}
	}
}

void ATPSAOSGameMode::EvaluateTimeoutWinner()
{
	UpdateCoreRatiosInGameState();
	ATPSAOSGameState* GS = GetGameState<ATPSAOSGameState>();
	if (GS == nullptr || GetWorld() == nullptr)
	{
		return;
	}

	// Design doc 14.3: 1) Core HP ratio, 2) Total remaining turret HP, 3) Draw
	if (!FMath::IsNearlyEqual(GS->BlueCoreHPRatio, GS->RedCoreHPRatio, 0.001f))
	{
		const ETeamType Winner = (GS->BlueCoreHPRatio > GS->RedCoreHPRatio) ? ETeamType::Blue : ETeamType::Red;
		EndMatchWithWinner(Winner, FText::FromString(TEXT("Time Up! Winner decided by Core HP.")));
		return;
	}

	float BlueTurretHP = 0.f;
	float RedTurretHP = 0.f;
	for (TActorIterator<ATurretActor> It(GetWorld()); It; ++It)
	{
		if (ATurretActor* Turret = *It)
		{
			if (!Turret->IsDestroyed())
			{
				if (Turret->Team == ETeamType::Blue)
				{
					BlueTurretHP += Turret->GetCurrentHP();
				}
				else if (Turret->Team == ETeamType::Red)
				{
					RedTurretHP += Turret->GetCurrentHP();
				}
			}
		}
	}

	if (!FMath::IsNearlyEqual(BlueTurretHP, RedTurretHP, 0.1f))
	{
		const ETeamType Winner = (BlueTurretHP > RedTurretHP) ? ETeamType::Blue : ETeamType::Red;
		EndMatchWithWinner(Winner, FText::FromString(TEXT("Time Up! Winner decided by Turret HP.")));
	}
	else
	{
		EndMatchWithWinner(ETeamType::None, FText::FromString(TEXT("Time Up! Match Draw.")));
	}
}

void ATPSAOSGameMode::EndMatchWithWinner(ETeamType Winner, const FText& Reason)
{
	ATPSAOSGameState* GS = GetGameState<ATPSAOSGameState>();
	if (GS == nullptr || GS->MatchPhase == EMatchPhase::Ended)
	{
		return;
	}

	GS->MatchPhase = EMatchPhase::Ended;
	GS->WinningTeam = Winner;
	GS->Multicast_BroadcastAnnouncement(Reason);
}
