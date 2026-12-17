#include "TPSAOSGameMode.h"

#include "CentralBoss.h"
#include "MinionSpawner.h"
#include "NeutralRobot.h"
#include "PlayerCombatComp.h"
#include "PlayerStatComp.h"
#include "ProductionCore.h"
#include "TPSAOSGameState.h"
#include "TPSAOSHUD.h"
#include "TPSAOSPlayerState.h"
#include "TPSBotAIController.h"
#include "TPS_Player.h"
#include "TurretActor.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "UObject/ConstructorHelpers.h"

ATPSAOSGameMode::ATPSAOSGameMode()
{
	PrimaryActorTick.bCanEverTick = true;

	static ConstructorHelpers::FClassFinder<APawn> BPTPSPlayerClass(TEXT("/Game/BP/BPTPS_Player"));
	if (BPTPSPlayerClass.Succeeded())
	{
		DefaultPawnClass = BPTPSPlayerClass.Class;
	}
	else
	{
		DefaultPawnClass = ATPS_Player::StaticClass();
	}

	GameStateClass = ATPSAOSGameState::StaticClass();
	PlayerStateClass = ATPSAOSPlayerState::StaticClass();
	HUDClass = ATPSAOSHUD::StaticClass();
}

void ATPSAOSGameMode::BeginPlay()
{
	Super::BeginPlay();

	if (bAutoSpawnDefaultTestArena)
	{
		SpawnDefaultTestArenaIfNeeded();
	}

	if (ATPSAOSGameState* GS = GetGameState<ATPSAOSGameState>())
	{
		GS->MatchTimeLimit = MatchTimeLimit;
		GS->MatchmakingTimeout = BotBackfillWaitSeconds;
		if (bStartInLobby)
		{
			GS->MatchPhase = EMatchPhase::Waiting;
			GS->bIsMatchmaking = false;
			GS->MatchmakingElapsedTime = 0.f;
			GS->bIsPracticeMode = false;
		}
	}

	if (!bStartInLobby)
	{
		StartMatchFlow();
	}

#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("TestEndCinematic")))
	{
		FTimerHandle TestCinematicHandle;
		GetWorldTimerManager().SetTimer(TestCinematicHandle, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			for (TActorIterator<AProductionCore> It(GetWorld()); It; ++It)
			{
				if (AProductionCore* Core = *It)
				{
					if (Core->Team == ETeamType::Red)
					{
						NotifyCoreDestroyed(Core);
						break;
					}
				}
			}
		}), 10.0f, false);
	}
#endif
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
		PS->ResetEconomyForMatch(CreditRewards.StartingCredits);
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
	IntroLoadingElapsed = 0.f;
	bPreBattleIntroStarted = false;
	BotBackfillTimer = 0.f;
	bBotBackfillDone = false;
	GS->MatchElapsedTime = 0.f;

	if (bEnablePreBattleIntro)
	{
		GS->IntroStartServerTime = -1.f;
		GS->MatchPhase = EMatchPhase::Loading;
	}
	else
	{
		GS->MatchPhase = EMatchPhase::Preparing;
		GS->Multicast_BroadcastAnnouncement(FText::FromString(TEXT("Match Preparing...")));
	}
}

void ATPSAOSGameMode::ArrangeSquadIntroFormation()
{
	if (GetWorld() == nullptr)
	{
		return;
	}

	// Arrange each team's players neatly side-by-side at their base facing battlefield center (0,0)
	TArray<ATPS_Player*> BluePlayers;
	TArray<ATPS_Player*> RedPlayers;
	for (TActorIterator<ATPS_Player> It(GetWorld()); It; ++It)
	{
		ATPS_Player* P = *It;
		if (P == nullptr) continue;
		if (P->GetTeam_Implementation() == ETeamType::Blue) BluePlayers.Add(P);
		else if (P->GetTeam_Implementation() == ETeamType::Red) RedPlayers.Add(P);
	}

	auto PlaceTeam = [&](const TArray<ATPS_Player*>& TeamList, ETeamType Team)
	{
		const FTransform BaseTM = FindTeamSpawnTransform(Team);
		const FVector BaseLoc = BaseTM.GetLocation();
		if (BaseLoc.IsNearlyZero()) return;

		FVector ToCenter = (FVector::ZeroVector - BaseLoc);
		ToCenter.Z = 0.f;
		const FRotator FaceCenterRot = ToCenter.IsNearlyZero() ? BaseTM.GetRotation().Rotator() : ToCenter.Rotation();
		const FVector RightVec = FRotationMatrix(FaceCenterRot).GetScaledAxis(EAxis::Y);

		const int32 Count = TeamList.Num();
		for (int32 i = 0; i < Count; ++i)
		{
			ATPS_Player* P = TeamList[i];
			if (P == nullptr) continue;
			const float LateralOffset = (Count <= 1) ? 0.f : ((i - (Count - 1) * 0.5f) * 190.f);
			const FVector TargetLoc = SnapToGround(BaseLoc + RightVec * LateralOffset, BaseLoc.Z, 94.f);
			P->SetActorLocationAndRotation(TargetLoc, FaceCenterRot, false, nullptr, ETeleportType::TeleportPhysics);
			if (AController* Ctrl = P->GetController())
			{
				Ctrl->SetControlRotation(FaceCenterRot);
			}
		}
	};

	PlaceTeam(BluePlayers, ETeamType::Blue);
	PlaceTeam(RedPlayers, ETeamType::Red);
}

void ATPSAOSGameMode::RebuildIntroRoster(ATPSAOSGameState* GS)
{
	if (GS == nullptr || GetWorld() == nullptr)
	{
		return;
	}

	GS->IntroRoster.Reset();
	int32 BlueSlot = 0;
	int32 RedSlot = 0;
	int32 HumanCounter = 1;

	// Collect all real participants (human players + real spawned AI bots)
	for (TActorIterator<ATPS_Player> It(GetWorld()); It; ++It)
	{
		ATPS_Player* Pawn = *It;
		if (Pawn == nullptr) continue;

		const ETeamType Team = Pawn->GetTeam_Implementation();
		if (Team != ETeamType::Blue && Team != ETeamType::Red) continue;

		FIntroPlayerProfile Prof;
		Prof.Team = Team;
		Prof.TeamSlotIndex = (Team == ETeamType::Blue) ? BlueSlot++ : RedSlot++;

		if (ATPSAOSPlayerState* PS = Pawn->GetPlayerState<ATPSAOSPlayerState>())
		{
			Prof.PlayerName = PS->GetPlayerName();
			Prof.PlayerId = PS->GetPlayerId();
			Prof.bIsBot = PS->IsABot() || (Pawn->GetController() != nullptr && Pawn->GetController()->IsA<ATPSBotAIController>());
		}
		else
		{
			Prof.bIsBot = (Pawn->GetController() != nullptr && Pawn->GetController()->IsA<ATPSBotAIController>());
		}

		if (Prof.PlayerName.IsEmpty())
		{
			Prof.PlayerName = Prof.bIsBot
				? FString::Printf(TEXT("BOT_%s_%02d"), (Team == ETeamType::Blue) ? TEXT("BLUE") : TEXT("RED"), Prof.TeamSlotIndex + 1)
				: FString::Printf(TEXT("OPERATOR_%02d"), HumanCounter++);
		}

		if (Pawn->playerCombatComponent != nullptr)
		{
			const FWeaponData ActiveWep = Pawn->playerCombatComponent->GetActiveWeaponData();
			Prof.PrimaryWeapon = ActiveWep.WeaponType;
			Prof.SecondaryWeapon = (ActiveWep.WeaponType == EWeaponType::SniperRifle)
				? EWeaponType::AssaultRifle
				: EWeaponType::SniperRifle;
		}

		GS->IntroRoster.Add(Prof);
	}
}

void ATPSAOSGameMode::BeginPreBattleIntroduction()
{
	ATPSAOSGameState* GS = GetGameState<ATPSAOSGameState>();
	if (GS == nullptr || bPreBattleIntroStarted)
	{
		return;
	}

	bPreBattleIntroStarted = true;
	if (bEnableBotBackfill && !bBotBackfillDone)
	{
		FillEmptySlotsWithBots();
	}
	ArrangeSquadIntroFormation();
	RebuildIntroRoster(GS);

	GS->IntroStartServerTime = GS->GetServerWorldTimeSeconds();
	GS->MatchPhase = EMatchPhase::Introduction;
	GS->OnMatchPhaseChanged.Broadcast(GS->MatchPhase);
}

void ATPSAOSGameMode::StartMatchmaking()
{
	if (!HasAuthority())
	{
		return;
	}

	ATPSAOSGameState* GS = GetGameState<ATPSAOSGameState>();
	if (GS == nullptr || GS->MatchPhase != EMatchPhase::Waiting)
	{
		return;
	}

	GS->bIsPracticeMode = false;
	GS->bIsMatchmaking = true;
	GS->MatchmakingElapsedTime = 0.f;
	GS->MatchmakingTimeout = BotBackfillWaitSeconds;
	bBotBackfillDone = false;
	BotBackfillTimer = 0.f;
}

void ATPSAOSGameMode::CancelMatchmaking()
{
	if (!HasAuthority())
	{
		return;
	}

	ATPSAOSGameState* GS = GetGameState<ATPSAOSGameState>();
	if (GS == nullptr || GS->MatchPhase != EMatchPhase::Waiting)
	{
		return;
	}

	GS->bIsMatchmaking = false;
	GS->MatchmakingElapsedTime = 0.f;
}

void ATPSAOSGameMode::StartPracticeMatch()
{
	if (!HasAuthority())
	{
		return;
	}

	ATPSAOSGameState* GS = GetGameState<ATPSAOSGameState>();
	if (GS == nullptr || GS->MatchPhase != EMatchPhase::Waiting)
	{
		return;
	}

	GS->bIsPracticeMode = true;
	GS->bIsMatchmaking = false;
	GS->MatchmakingElapsedTime = 0.f;
	bBotBackfillDone = true;
	GS->MatchPhase = EMatchPhase::InProgress;
	GS->MatchElapsedTime = 0.f;
	GS->Multicast_BroadcastAnnouncement(FText::FromString(TEXT("Practice Match Started!")));
}

void ATPSAOSGameMode::FillEmptySlotsWithBots()
{
	if (!HasAuthority() || GetWorld() == nullptr)
	{
		return;
	}

	bBotBackfillDone = true;
	int32 SpawnedCount = 0;
	int32 BotSerial = 1;

	while (BlueTeamCount < TargetPlayersPerTeam)
	{
		const int32 LaneIdx = BlueTeamCount % 2;
		if (SpawnBotForTeam(ETeamType::Blue, LaneIdx, BotSerial++) != nullptr)
		{
			BlueTeamCount++;
			SpawnedCount++;
		}
		else
		{
			break;
		}
	}

	while (RedTeamCount < TargetPlayersPerTeam)
	{
		const int32 LaneIdx = RedTeamCount % 2;
		if (SpawnBotForTeam(ETeamType::Red, LaneIdx, BotSerial++) != nullptr)
		{
			RedTeamCount++;
			SpawnedCount++;
		}
		else
		{
			break;
		}
	}

	if (SpawnedCount > 0)
	{
		if (ATPSAOSGameState* GS = GetGameState<ATPSAOSGameState>())
		{
			GS->Multicast_BroadcastAnnouncement(FText::FromString(
				FString::Printf(TEXT("Matchmaking Timeout: %d AI Bot(s) Joined!"), SpawnedCount)));
		}
	}
}

ATPS_Player* ATPSAOSGameMode::SpawnBotForTeam(ETeamType Team, int32 LaneIndex, int32 BotSerial)
{
	if (GetWorld() == nullptr)
	{
		return nullptr;
	}

	FTransform SpawnTM = FindTeamSpawnTransform(Team);
	const float OffsetX = (BotSerial % 2 == 0) ? 180.f : -180.f;
	const float OffsetY = ((BotSerial / 2) % 2 == 0) ? 180.f : -180.f;
	SpawnTM.AddToTranslation(FVector(OffsetX, OffsetY, 0.f));

	UClass* PawnClassToSpawn = (DefaultPawnClass != nullptr) ? DefaultPawnClass.Get() : ATPS_Player::StaticClass();
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	ATPS_Player* BotPawn = GetWorld()->SpawnActor<ATPS_Player>(PawnClassToSpawn, SpawnTM, SpawnParams);
	if (BotPawn == nullptr)
	{
		return nullptr;
	}

	// Ensure bot is controlled by ATPSBotAIController
	if (AController* ExistingCtrl = BotPawn->GetController())
	{
		ExistingCtrl->UnPossess();
		if (ExistingCtrl->IsA<AAIController>())
		{
			ExistingCtrl->Destroy();
		}
	}

	ATPSBotAIController* BotCtrl = GetWorld()->SpawnActor<ATPSBotAIController>(
		ATPSBotAIController::StaticClass(), SpawnTM.GetLocation(), SpawnTM.GetRotation().Rotator(), SpawnParams);
	if (BotCtrl != nullptr)
	{
		const FString BotName = FString::Printf(TEXT("BOT_%s_%d"),
			(Team == ETeamType::Blue) ? TEXT("Blue") : TEXT("Red"), BotSerial);
		BotCtrl->Possess(BotPawn);
		BotCtrl->InitBotProfile(Team, LaneIndex, BotName);
	}
	else
	{
		BotPawn->SetTeam(Team);
	}

	return BotPawn;
}

void ATPSAOSGameMode::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	ATPSAOSGameState* GS = GetGameState<ATPSAOSGameState>();
	if (GS == nullptr)
	{
		return;
	}

	if (GS->MatchPhase == EMatchPhase::Waiting)
	{
		if (GS->bIsMatchmaking)
		{
			GS->MatchmakingElapsedTime += DeltaTime;
			const int32 TotalTargetPlayers = TargetPlayersPerTeam * 2;
			const int32 CurrentTotalPlayers = BlueTeamCount + RedTeamCount;

			if (CurrentTotalPlayers >= TotalTargetPlayers)
			{
				GS->bIsMatchmaking = false;
				bBotBackfillDone = true;
				GS->MatchPhase = EMatchPhase::InProgress;
				GS->MatchElapsedTime = 0.f;
				GS->Multicast_BroadcastAnnouncement(FText::FromString(TEXT("Match Found! Battle Started!")));
			}
			else if (GS->MatchmakingElapsedTime >= BotBackfillWaitSeconds)
			{
				GS->bIsMatchmaking = false;
				if (bEnableBotBackfill && !bBotBackfillDone)
				{
					FillEmptySlotsWithBots();
				}
				GS->MatchPhase = EMatchPhase::InProgress;
				GS->MatchElapsedTime = 0.f;
				GS->Multicast_BroadcastAnnouncement(FText::FromString(TEXT("Match Started! (AI Bots Joined)")));
			}
		}
		return;
	}

	if (GS->MatchPhase == EMatchPhase::Loading)
	{
		IntroLoadingElapsed += DeltaTime;
		// Verify all connected PlayerControllers have a spawned ATPS_Player & initialized PlayerState (with hard timeout fallback)
		bool bAllReady = (GetNumPlayers() > 0);
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			const APlayerController* PC = It->Get();
			if (PC == nullptr || Cast<ATPS_Player>(PC->GetPawn()) == nullptr || PC->GetPlayerState<ATPSAOSPlayerState>() == nullptr)
			{
				bAllReady = false;
				break;
			}
		}

		if ((bAllReady && IntroLoadingElapsed >= IntroLoadingGraceSeconds) || IntroLoadingElapsed >= IntroMaxLoadingTimeout)
		{
			BeginPreBattleIntroduction();
		}
		return;
	}

	if (GS->MatchPhase == EMatchPhase::Introduction || GS->MatchPhase == EMatchPhase::Preparing || GS->MatchPhase == EMatchPhase::Countdown)
	{
		if (bEnablePreBattleIntro && GS->IntroStartServerTime >= 0.f)
		{
			const float Elapsed = GS->GetPreBattleIntroElapsed();
			const FPreBattleIntroTiming& T = GS->IntroTiming;

			if (Elapsed >= T.BattleStartTime)
			{
				GS->MatchPhase = EMatchPhase::InProgress;
				GS->MatchElapsedTime = 0.f;
				GS->OnMatchPhaseChanged.Broadcast(GS->MatchPhase);
				GS->Multicast_BroadcastAnnouncement(FText::FromString(TEXT("전투 시작!")));
			}
			else if (Elapsed >= T.CountdownStart && GS->MatchPhase != EMatchPhase::Countdown)
			{
				GS->MatchPhase = EMatchPhase::Countdown;
				GS->OnMatchPhaseChanged.Broadcast(GS->MatchPhase);
			}
			else if (Elapsed >= T.WeaponRaiseStart && GS->MatchPhase == EMatchPhase::Introduction)
			{
				GS->MatchPhase = EMatchPhase::Preparing;
				GS->OnMatchPhaseChanged.Broadcast(GS->MatchPhase);
			}
			return;
		}

		// Legacy Preparing fallback when Pre-Battle Intro is disabled
		if (bEnableBotBackfill && !bBotBackfillDone)
		{
			BotBackfillTimer += DeltaTime;
			if (BotBackfillTimer >= BotBackfillWaitSeconds)
			{
				FillEmptySlotsWithBots();
			}
		}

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

	if (bEnableBotBackfill && !bBotBackfillDone)
	{
		BotBackfillTimer += DeltaTime;
		if (BotBackfillTimer >= BotBackfillWaitSeconds)
		{
			FillEmptySlotsWithBots();
		}
	}

	GS->MatchElapsedTime += DeltaTime;

	// Passive Credit income (2 CR/sec) ONLY while MatchPhase == InProgress
	PassiveCreditAccum += CreditRewards.PassiveCreditsPerSecond * DeltaTime;
	if (PassiveCreditAccum >= 1.f)
	{
		const int32 WholeCR = FMath::FloorToInt(PassiveCreditAccum);
		PassiveCreditAccum -= static_cast<float>(WholeCR);
		for (APlayerState* BasePS : GS->PlayerArray)
		{
			if (ATPSAOSPlayerState* PS = Cast<ATPSAOSPlayerState>(BasePS))
			{
				PS->AddCredits(WholeCR);
			}
		}
	}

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

	// Update respawn countdowns on all PlayerStates (humans and AI bots)
	for (APlayerState* BasePS : GS->PlayerArray)
	{
		if (ATPSAOSPlayerState* PS = Cast<ATPSAOSPlayerState>(BasePS))
		{
			if (PS->RespawnTimeRemaining > 0.f)
			{
				PS->RespawnTimeRemaining = FMath::Max(0.f, PS->RespawnTimeRemaining - DeltaTime);
			}
		}
	}

	// Throttle core ratio scan (~4 Hz instead of every frame)
	if (GetWorld() != nullptr && FMath::Fmod(GetWorld()->GetTimeSeconds(), 0.25f) < DeltaTime)
	{
		UpdateCoreRatiosInGameState();
	}

	if (GS->MatchTimeLimit > 0.f && GS->MatchElapsedTime >= GS->MatchTimeLimit)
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
	// Duplicate kill / reward guard
	if (PendingRespawns.Contains(DeadPlayer))
	{
		return;
	}

	ATPSAOSGameState* GS = GetGameState<ATPSAOSGameState>();
	const float RespawnDelay = GetRespawnDurationForCurrentTime();
	const float Now = GetWorld()->GetTimeSeconds();

	ATPSAOSPlayerState* VictimPS = DeadPlayer->GetPlayerState<ATPSAOSPlayerState>();
	const bool bWasShutdown = (VictimPS != nullptr && GS != nullptr && VictimPS->CurrentKillStreak >= GS->ShutdownStreakThreshold);
	if (VictimPS != nullptr)
	{
		VictimPS->AddDeath(); // Automatically resets CurrentKillStreak & MultiKillCount to 0
		VictimPS->RespawnTimeRemaining = RespawnDelay;
	}

	const ETeamType VictimTeam = TPSAOSTeamUtils::GetActorTeam(DeadPlayer);
	const FString VictimName = (VictimPS != nullptr && !VictimPS->GetPlayerName().IsEmpty())
		? VictimPS->GetPlayerName()
		: TEXT("PLAYER");

	FString KillerName = TEXT("ENVIRONMENT");
	ETeamType KillerTeam = ETeamType::None;
	int32 KillerPlayerId = -1;
	const EKillSourceType WeaponSource = DeadPlayer->GetLastHitWeaponSource();
	const bool bHeadshotKill = DeadPlayer->WasLastHitHeadshot();

	if (WeaponSource == EKillSourceType::Turret)
	{
		KillerName = TEXT("TURRET");
		KillerTeam = (VictimTeam == ETeamType::Blue) ? ETeamType::Red : ETeamType::Blue;
	}
	else if (WeaponSource == EKillSourceType::Boss)
	{
		KillerName = TEXT("CENTRAL TITAN");
	}
	else if (WeaponSource == EKillSourceType::Minion)
	{
		KillerName = TEXT("MINION");
		KillerTeam = (VictimTeam == ETeamType::Blue) ? ETeamType::Red : ETeamType::Blue;
	}

	if (KillerController != nullptr && KillerController != DeadPlayer->GetController())
	{
		ATPS_Player* KillerPawn = Cast<ATPS_Player>(KillerController->GetPawn());
		ATPSAOSPlayerState* KillerPS = KillerController->GetPlayerState<ATPSAOSPlayerState>();

		if (KillerPawn != nullptr && KillerPawn->playerStatComponent != nullptr)
		{
			KillerPawn->playerStatComponent->AddXP(PlayerKillXP);
		}

		ESpecialKillEvent MultiKillEvt = ESpecialKillEvent::None;
		ESpecialKillEvent StreakEvt = ESpecialKillEvent::None;
		bool bIsFirstBlood = false;

		if (KillerPS != nullptr)
		{
			KillerPS->AddKill();
			KillerPS->AddCredits(CreditRewards.PlayerKill);
			KillerPS->CurrentKillStreak++;
			KillerName = !KillerPS->GetPlayerName().IsEmpty() ? KillerPS->GetPlayerName() : TEXT("PLAYER");
			KillerTeam = KillerPS->Team;
			KillerPlayerId = KillerPS->GetPlayerId();

			// Time-windowed Multi-Kill (independent of Kill Streak)
			const float WindowSec = (GS != nullptr) ? GS->MultiKillWindowSeconds : 8.0f;
			if ((Now - KillerPS->LastPlayerKillTime) <= WindowSec)
			{
				KillerPS->MultiKillCount++;
			}
			else
			{
				KillerPS->MultiKillCount = 1;
			}
			KillerPS->LastPlayerKillTime = Now;

			if (KillerPS->MultiKillCount >= 4) MultiKillEvt = ESpecialKillEvent::QuadraKill;
			else if (KillerPS->MultiKillCount == 3) MultiKillEvt = ESpecialKillEvent::TripleKill;
			else if (KillerPS->MultiKillCount == 2) MultiKillEvt = ESpecialKillEvent::DoubleKill;

			// Life-long Kill Streak (resets on death)
			if (KillerPS->CurrentKillStreak == 7) StreakEvt = ESpecialKillEvent::Unstoppable;
			else if (KillerPS->CurrentKillStreak == 5) StreakEvt = ESpecialKillEvent::Rampage;
			else if (KillerPS->CurrentKillStreak == 3) StreakEvt = ESpecialKillEvent::KillingSpree;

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
				if (!GS->bFirstBloodClaimed)
				{
					GS->bFirstBloodClaimed = true;
					bIsFirstBlood = true;
				}
			}
		}

		// Killer-only Client RPC: Kill Hitmarker + ELIMINATED + XP + MultiKill/Streak banners + local SFX
		if (KillerPawn != nullptr)
		{
			FKillConfirmData Confirm;
			Confirm.TargetType = EKillTargetType::Player;
			Confirm.WeaponSource = WeaponSource;
			Confirm.VictimName = VictimName;
			Confirm.XPReward = PlayerKillXP;
			Confirm.bIsHeadshot = bHeadshotKill;
			Confirm.MultiKillEvent = MultiKillEvt;
			Confirm.StreakEvent = StreakEvt;
			Confirm.bIsFirstBlood = bIsFirstBlood;
			Confirm.bIsShutdown = bWasShutdown;
			KillerPawn->Client_NotifyKillConfirmed(Confirm);
		}

		// Global Special Kill callout for match-wide hype (First Blood / Shutdown / Multi / Streak)
		if (GS != nullptr)
		{
			if (bIsFirstBlood)
			{
				GS->Multicast_BroadcastSpecialKill(KillerName, KillerTeam, ESpecialKillEvent::FirstBlood);
			}
			else if (bWasShutdown)
			{
				GS->Multicast_BroadcastSpecialKill(KillerName, KillerTeam, ESpecialKillEvent::Shutdown);
			}
			else if (MultiKillEvt != ESpecialKillEvent::None)
			{
				GS->Multicast_BroadcastSpecialKill(KillerName, KillerTeam, MultiKillEvt);
			}
			else if (StreakEvt != ESpecialKillEvent::None)
			{
				GS->Multicast_BroadcastSpecialKill(KillerName, KillerTeam, StreakEvt);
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
				AssistPS->AddCredits(CreditRewards.PlayerAssist);
			}
		}
	}

	// Broadcast structured Kill Feed entry to ALL clients
	if (GS != nullptr)
	{
		FKillFeedEvent FeedEvt;
		FeedEvt.KillerName = KillerName;
		FeedEvt.KillerTeam = KillerTeam;
		FeedEvt.VictimName = VictimName;
		FeedEvt.VictimTeam = VictimTeam;
		FeedEvt.WeaponSource = WeaponSource;
		FeedEvt.TargetType = EKillTargetType::Player;
		FeedEvt.bIsHeadshot = bHeadshotKill;
		FeedEvt.bIsShutdown = bWasShutdown;
		FeedEvt.KillerPlayerId = KillerPlayerId;
		GS->Multicast_BroadcastKillFeed(FeedEvt);
	}

	FTimerHandle& Handle = PendingRespawns.FindOrAdd(DeadPlayer);
	FTimerDelegate RespawnDel = FTimerDelegate::CreateUObject(this, &ATPSAOSGameMode::RespawnPlayer, DeadPlayer);
	GetWorld()->GetTimerManager().SetTimer(Handle, RespawnDel, RespawnDelay, false);
}

void ATPSAOSGameMode::RespawnPlayer(ATPS_Player* Player)
{
	PendingRespawns.Remove(Player);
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
		PS->ApplyOwnedWeaponsToPawn(Player);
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

	// Fallback: spawn near friendly ProductionCore only if there is solid ground there
	for (TActorIterator<AProductionCore> It(GetWorld()); It; ++It)
	{
		if (AProductionCore* Core = *It)
		{
			if (Core->Team == Team)
			{
				const FVector CandidateXY = Core->GetActorLocation() + Core->GetActorForwardVector() * 250.f;
				FVector GroundPt;
				if (TryFindGround(CandidateXY, Core->GetActorLocation().Z, GroundPt))
				{
					return FTransform(Core->GetActorRotation(), GroundPt + FVector(0.f, 0.f, 100.f));
				}
			}
		}
	}

	// Final fallback: any PlayerStart in the level (guaranteed on floor)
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
	const ETeamType DestroyingTeam = (DamagedTeam == ETeamType::Blue) ? ETeamType::Red : ETeamType::Blue;
	if (ATPSAOSGameState* GS = GetGameState<ATPSAOSGameState>())
	{
		for (APlayerState* BasePS : GS->PlayerArray)
		{
			if (ATPSAOSPlayerState* PS = Cast<ATPSAOSPlayerState>(BasePS))
			{
				if (PS->Team == DestroyingTeam)
				{
					PS->AddCredits(CreditRewards.TurretDestroyTeam);
				}
			}
		}
	}
	const FString TeamStr = (DamagedTeam == ETeamType::Blue) ? TEXT("Blue") : TEXT("Red");

	// Count total & destroyed turrets for this team
	int32 TotalTeamTurrets = 0;
	int32 DestroyedTeamTurrets = 0;
	for (TActorIterator<ATurretActor> It(GetWorld()); It; ++It)
	{
		if (ATurretActor* Turret = *It)
		{
			if (Turret->Team == DamagedTeam)
			{
				TotalTeamTurrets++;
				if (Turret->IsDestroyed() || Turret == DestroyedTurret)
				{
					DestroyedTeamTurrets++;
				}
			}
		}
	}

	const int32 RequiredCount = (TotalTeamTurrets > 0)
		? FMath::Min(RequiredDestroyedTurretsForCore, TotalTeamTurrets)
		: RequiredDestroyedTurretsForCore;

	if (DestroyedTeamTurrets < RequiredCount)
	{
		if (ATPSAOSGameState* GS = GetGameState<ATPSAOSGameState>())
		{
			GS->Multicast_BroadcastAnnouncement(FText::FromString(
				FString::Printf(TEXT("%s Turret Destroyed (%d/%d)! %s Core Shield Active!"),
					*TeamStr, DestroyedTeamTurrets, RequiredCount, *TeamStr)));
		}
		return;
	}

	// Required number of turrets (2) destroyed -> drop Core immunity shield!
	for (TActorIterator<AProductionCore> It(GetWorld()); It; ++It)
	{
		if (AProductionCore* Core = *It)
		{
			if (Core->Team == DamagedTeam && Core->IsImmune())
			{
				Core->SetImmune(false);
				if (ATPSAOSGameState* GS = GetGameState<ATPSAOSGameState>())
				{
					GS->Multicast_BroadcastAnnouncement(FText::FromString(
						FString::Printf(TEXT("All %s Turrets Destroyed (%d/%d)! %s Core Shield DOWN!"),
							*TeamStr, DestroyedTeamTurrets, RequiredCount, *TeamStr)));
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

	ATPSAOSGameState* GS = GetGameState<ATPSAOSGameState>();
	if (GS == nullptr || GS->MatchPhase == EMatchPhase::Ended || GS->bEndCinematicActive)
	{
		return;
	}

	// Cancel all pending respawns so no player respawns over the cinematic camera
	if (GetWorld() != nullptr)
	{
		for (auto& Pair : PendingRespawns)
		{
			GetWorld()->GetTimerManager().ClearTimer(Pair.Value);
		}
		PendingRespawns.Empty();
	}

	const ETeamType Winner = (DestroyedCore->Team == ETeamType::Blue) ? ETeamType::Red : ETeamType::Blue;
	const FVector CoreLoc = DestroyedCore->GetActorLocation();
	const FVector ImpactLoc = DestroyedCore->GetLastHitImpactPoint();
	GS->TriggerCoreDestructionCinematic(DestroyedCore->Team, Winner, CoreLoc, ImpactLoc);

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
		for (APlayerState* BasePS : GS->PlayerArray)
		{
			if (ATPSAOSPlayerState* PS = Cast<ATPSAOSPlayerState>(BasePS))
			{
				if (PS->Team == WinningBossTeam)
				{
					PS->AddCredits(CreditRewards.BossKillTeam);
				}
			}
		}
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

	auto TriggerTimeoutCinematicAndEnd = [&](ETeamType Winner, const FText& ReasonText)
	{
		if (GetWorld() != nullptr)
		{
			for (auto& Pair : PendingRespawns)
			{
				GetWorld()->GetTimerManager().ClearTimer(Pair.Value);
			}
			PendingRespawns.Empty();
		}

		// Trigger full core-destruction cinematic on the losing team's core (or Red core on draw)
		const ETeamType LosingTeam = (Winner == ETeamType::Red) ? ETeamType::Blue : ETeamType::Red;
		FVector CoreLoc = FVector::ZeroVector;
		for (TActorIterator<AProductionCore> It(GetWorld()); It; ++It)
		{
			if (AProductionCore* Core = *It)
			{
				if (Core->Team == LosingTeam)
				{
					CoreLoc = Core->GetActorLocation();
					break;
				}
			}
		}
		GS->TriggerCoreDestructionCinematic(LosingTeam, Winner, CoreLoc, CoreLoc + FVector(0.f, 0.f, 160.f));
		EndMatchWithWinner(Winner, ReasonText);
	};

	// Design doc 14.3: 1) Core HP ratio, 2) Total remaining turret HP, 3) Draw
	if (!FMath::IsNearlyEqual(GS->BlueCoreHPRatio, GS->RedCoreHPRatio, 0.001f))
	{
		const ETeamType Winner = (GS->BlueCoreHPRatio > GS->RedCoreHPRatio) ? ETeamType::Blue : ETeamType::Red;
		TriggerTimeoutCinematicAndEnd(Winner, FText::FromString(TEXT("경기 시간 종료! 본진 체력 판정 승리")));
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
		TriggerTimeoutCinematicAndEnd(Winner, FText::FromString(TEXT("경기 시간 종료! 포탑 체력 판정 승리")));
	}
	else
	{
		TriggerTimeoutCinematicAndEnd(ETeamType::None, FText::FromString(TEXT("경기 시간 종료! 무승부")));
	}
}

void ATPSAOSGameMode::EndMatchWithWinner(ETeamType Winner, const FText& Reason)
{
	ATPSAOSGameState* GS = GetGameState<ATPSAOSGameState>();
	if (GS == nullptr)
	{
		return;
	}
	if (GS->MatchPhase == EMatchPhase::Ended && !GS->bEndCinematicActive)
	{
		return;
	}
	if (GS->MatchPhase != EMatchPhase::Ended)
	{
		GS->MatchPhase = EMatchPhase::Ended;
		GS->WinningTeam = Winner;
		GS->Multicast_BroadcastAnnouncement(Reason);
	}
}

bool ATPSAOSGameMode::TryFindGround(const FVector& TargetXY, float FallbackZ, FVector& OutImpactPoint) const
{
	if (GetWorld() == nullptr)
	{
		return false;
	}
	FHitResult Hit;
	const FVector TraceStart(TargetXY.X, TargetXY.Y, FallbackZ + 1500.f);
	const FVector TraceEnd(TargetXY.X, TargetXY.Y, FallbackZ - 1500.f);
	FCollisionQueryParams Params;
	if (GetWorld()->LineTraceSingleByChannel(Hit, TraceStart, TraceEnd, ECC_WorldStatic, Params))
	{
		OutImpactPoint = Hit.ImpactPoint;
		return true;
	}
	return false;
}

FVector ATPSAOSGameMode::SnapToGround(const FVector& TargetXY, float FallbackZ, float VerticalOffset) const
{
	FVector GroundPt;
	if (TryFindGround(TargetXY, FallbackZ, GroundPt))
	{
		return GroundPt + FVector(0.f, 0.f, VerticalOffset);
	}
	return FVector(TargetXY.X, TargetXY.Y, FallbackZ + VerticalOffset);
}

void ATPSAOSGameMode::SpawnDefaultTestArenaIfNeeded()
{
	if (GetWorld() == nullptr)
	{
		return;
	}

	// Do not auto-spawn if the level already has a ProductionCore placed
	for (TActorIterator<AProductionCore> It(GetWorld()); It; ++It)
	{
		return;
	}

	// Center arena around first PlayerStart (or origin)
	FVector Center = FVector::ZeroVector;
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		Center = (*It)->GetActorLocation();
		break;
	}

	const float BaseZ = Center.Z;

	// Automatically shrink arena half-size until all 4 corners sit on solid ground
	float S = AutoArenaHalfSize;
	while (S > 300.f)
	{
		FVector Dummy;
		const bool bAllCornersHaveGround =
			TryFindGround(Center + FVector(-S, -S, 0.f), BaseZ, Dummy) &&
			TryFindGround(Center + FVector(S, S, 0.f), BaseZ, Dummy) &&
			TryFindGround(Center + FVector(-S, S, 0.f), BaseZ, Dummy) &&
			TryFindGround(Center + FVector(S, -S, 0.f), BaseZ, Dummy);

		if (bAllCornersHaveGround)
		{
			break;
		}
		S -= 150.f;
	}

	const FVector BlueBaseXY = Center + FVector(-S, -S, 0.f);
	const FVector RedBaseXY = Center + FVector(S, S, 0.f);
	const FVector TopCornerXY = Center + FVector(-S, S, 0.f);
	const FVector BotCornerXY = Center + FVector(S, -S, 0.f);

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	// 1) Cores (Blue & Red) - face inward toward center so spawning in front is inside the arena
	const FRotator BlueCoreRot = (Center - BlueBaseXY).GetSafeNormal2D().Rotation();
	const FRotator RedCoreRot = (Center - RedBaseXY).GetSafeNormal2D().Rotation();
	if (AProductionCore* BlueCore = GetWorld()->SpawnActor<AProductionCore>(AProductionCore::StaticClass(), SnapToGround(BlueBaseXY, BaseZ, 125.f), BlueCoreRot, SpawnParams))
	{
		BlueCore->SetTeam(ETeamType::Blue);
	}
	if (AProductionCore* RedCore = GetWorld()->SpawnActor<AProductionCore>(AProductionCore::StaticClass(), SnapToGround(RedBaseXY, BaseZ, 125.f), RedCoreRot, SpawnParams))
	{
		RedCore->SetTeam(ETeamType::Red);
	}

	// 2) Turrets (2 Blue + 2 Red)
	const FVector BlueTopTurretXY = FMath::Lerp(BlueBaseXY, TopCornerXY, 0.55f);
	const FVector BlueBotTurretXY = FMath::Lerp(BlueBaseXY, BotCornerXY, 0.55f);
	const FVector RedTopTurretXY = FMath::Lerp(RedBaseXY, TopCornerXY, 0.55f);
	const FVector RedBotTurretXY = FMath::Lerp(RedBaseXY, BotCornerXY, 0.55f);

	if (ATurretActor* T = GetWorld()->SpawnActor<ATurretActor>(ATurretActor::StaticClass(), SnapToGround(BlueTopTurretXY, BaseZ, 150.f), FRotator::ZeroRotator, SpawnParams))
	{
		T->SetTeam(ETeamType::Blue);
		T->Lane = ELaneType::Top;
	}
	if (ATurretActor* T = GetWorld()->SpawnActor<ATurretActor>(ATurretActor::StaticClass(), SnapToGround(BlueBotTurretXY, BaseZ, 150.f), FRotator::ZeroRotator, SpawnParams))
	{
		T->SetTeam(ETeamType::Blue);
		T->Lane = ELaneType::Bottom;
	}
	if (ATurretActor* T = GetWorld()->SpawnActor<ATurretActor>(ATurretActor::StaticClass(), SnapToGround(RedTopTurretXY, BaseZ, 150.f), FRotator::ZeroRotator, SpawnParams))
	{
		T->SetTeam(ETeamType::Red);
		T->Lane = ELaneType::Top;
	}
	if (ATurretActor* T = GetWorld()->SpawnActor<ATurretActor>(ATurretActor::StaticClass(), SnapToGround(RedBotTurretXY, BaseZ, 150.f), FRotator::ZeroRotator, SpawnParams))
	{
		T->SetTeam(ETeamType::Red);
		T->Lane = ELaneType::Bottom;
	}

	// 3) Minion Spawners (Blue Top/Bot, Red Top/Bot)
	auto SpawnLaneSpawner = [&](ETeamType SpawnerTeam, ELaneType SpawnerLane, const FVector& StartXY, const FVector& CornerXY, const FVector& EndXY)
	{
		const FVector SpawnPos = SnapToGround(FMath::Lerp(StartXY, CornerXY, 0.15f), BaseZ, 60.f);
		const FRotator Facing = (CornerXY - StartXY).GetSafeNormal2D().Rotation();
		if (AMinionSpawner* Spawner = GetWorld()->SpawnActor<AMinionSpawner>(AMinionSpawner::StaticClass(), SpawnPos, Facing, SpawnParams))
		{
			Spawner->Team = SpawnerTeam;
			Spawner->Lane = SpawnerLane;
			Spawner->DirectWaypoints = {
				SnapToGround(CornerXY, BaseZ, 50.f),
				SnapToGround(EndXY, BaseZ, 50.f)
			};
		}
	};

	SpawnLaneSpawner(ETeamType::Blue, ELaneType::Top, BlueBaseXY, TopCornerXY, RedBaseXY);
	SpawnLaneSpawner(ETeamType::Blue, ELaneType::Bottom, BlueBaseXY, BotCornerXY, RedBaseXY);
	SpawnLaneSpawner(ETeamType::Red, ELaneType::Top, RedBaseXY, TopCornerXY, BlueBaseXY);
	SpawnLaneSpawner(ETeamType::Red, ELaneType::Bottom, RedBaseXY, BotCornerXY, BlueBaseXY);

	// 4) 4 Neutral Robot Camps (2 Overload + 2 Barrier placed symmetrically)
	const TArray<TPair<FVector, ENeutralRobotType>> NeutralConfigs = {
		{ FVector(-S * 0.45f,  S * 0.45f, 0.f), ENeutralRobotType::Overload },
		{ FVector( S * 0.45f,  S * 0.45f, 0.f), ENeutralRobotType::Barrier  },
		{ FVector(-S * 0.45f, -S * 0.45f, 0.f), ENeutralRobotType::Barrier  },
		{ FVector( S * 0.45f, -S * 0.45f, 0.f), ENeutralRobotType::Overload }
	};
	for (const auto& Entry : NeutralConfigs)
	{
		if (ANeutralRobot* Robot = GetWorld()->SpawnActor<ANeutralRobot>(
			ANeutralRobot::StaticClass(),
			SnapToGround(Center + Entry.Key, BaseZ, 112.f),
			FRotator::ZeroRotator,
			SpawnParams))
		{
			Robot->SetRobotType(Entry.Value);
		}
	}

	// 5) Central Boss
	if (ACentralBoss* Boss = GetWorld()->SpawnActor<ACentralBoss>(ACentralBoss::StaticClass(), SnapToGround(Center, BaseZ, 190.f), FRotator::ZeroRotator, SpawnParams))
	{
		Boss->InitialActivationTime = AutoArenaBossActivationTime;
	}
}
