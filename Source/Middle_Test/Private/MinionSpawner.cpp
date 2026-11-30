#include "MinionSpawner.h"

#include "RobotMinion.h"
#include "TPSAOSGameMode.h"
#include "TPSAOSGameState.h"

AMinionSpawner::AMinionSpawner()
{
	PrimaryActorTick.bCanEverTick = true;
}

void AMinionSpawner::BeginPlay()
{
	Super::BeginPlay();
}

void AMinionSpawner::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!HasAuthority() || GetWorld() == nullptr)
	{
		return;
	}

	const ATPSAOSGameState* GS = GetWorld()->GetGameState<ATPSAOSGameState>();
	if (GS == nullptr || GS->MatchPhase != EMatchPhase::InProgress)
	{
		return;
	}

	if (!bFirstWaveSpawned)
	{
		bFirstWaveSpawned = true;
		WaveTimer = WaveInterval;
		SpawnWave();
		return;
	}

	WaveTimer -= DeltaTime;
	if (WaveTimer <= 0.f)
	{
		WaveTimer = WaveInterval;
		SpawnWave();
	}
}

void AMinionSpawner::SpawnWave()
{
	if (!HasAuthority() || GetWorld() == nullptr)
	{
		return;
	}

	const int32 AliveCount = CountAliveOwnedMinions();
	if (AliveCount >= MaxAliveMinionsPerLane)
	{
		return;
	}

	WaveCount++;

	TArray<FVector> Waypoints;
	for (AActor* WP : WaypointActors)
	{
		if (WP != nullptr)
		{
			Waypoints.Add(WP->GetActorLocation());
		}
	}
	if (Waypoints.Num() == 0)
	{
		Waypoints = DirectWaypoints;
	}

	bool bBossEmpowered = false;
	if (ATPSAOSGameMode* GM = GetWorld()->GetAuthGameMode<ATPSAOSGameMode>())
	{
		bBossEmpowered = GM->HasActiveWaveBuff(Team);
	}

	int32 SpawnIdx = 0;
	for (int32 i = 0; i < MeleeCountPerWave; ++i)
	{
		SpawnSingleMinion(EMinionType::MeleeInfantry, Waypoints, bBossEmpowered, SpawnIdx++);
	}
	for (int32 i = 0; i < RangedCountPerWave; ++i)
	{
		SpawnSingleMinion(EMinionType::RangedSupport, Waypoints, bBossEmpowered, SpawnIdx++);
	}

	// Regular siege robot every 3rd wave
	if (SiegeWaveFrequency > 0 && (WaveCount % SiegeWaveFrequency) == 0)
	{
		SpawnSingleMinion(EMinionType::Siege, Waypoints, bBossEmpowered, SpawnIdx++);
	}

	// Design doc 11.4: Boss buff adds +1 Siege robot per wave
	if (bBossEmpowered)
	{
		SpawnSingleMinion(EMinionType::Siege, Waypoints, true, SpawnIdx++);
	}
}

void AMinionSpawner::SpawnSingleMinion(EMinionType Type, const TArray<FVector>& Waypoints, bool bEmpowered, int32 IndexInWave)
{
	if (GetWorld() == nullptr)
	{
		return;
	}

	TSubclassOf<ARobotMinion> SpawnClass = ARobotMinion::StaticClass();
	if (Type == EMinionType::MeleeInfantry && MeleeMinionClass != nullptr)
	{
		SpawnClass = MeleeMinionClass;
	}
	else if (Type == EMinionType::RangedSupport && RangedMinionClass != nullptr)
	{
		SpawnClass = RangedMinionClass;
	}
	else if (Type == EMinionType::Siege && SiegeMinionClass != nullptr)
	{
		SpawnClass = SiegeMinionClass;
	}

	// Slight formation offset so minions don't overlap on spawn
	const int32 Row = IndexInWave / 3;
	const int32 Col = (IndexInWave % 3) - 1;
	const FVector Offset = GetActorForwardVector() * (-Row * 140.f) + GetActorRightVector() * (Col * 130.f);
	const FVector SpawnLoc = GetActorLocation() + Offset + FVector(0.f, 0.f, 50.f);

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	if (ARobotMinion* Minion = GetWorld()->SpawnActor<ARobotMinion>(SpawnClass, SpawnLoc, GetActorRotation(), Params))
	{
		Minion->InitMinion(Team, Type, Waypoints, bEmpowered);
		SpawnedMinions.Add(Minion);
	}
}

int32 AMinionSpawner::CountAliveOwnedMinions()
{
	int32 Count = 0;
	for (int32 i = SpawnedMinions.Num() - 1; i >= 0; --i)
	{
		ARobotMinion* Minion = SpawnedMinions[i].Get();
		if (Minion == nullptr || !IsValid(Minion) || !TPSAOSTeamUtils::IsActorAlive(Minion))
		{
			SpawnedMinions.RemoveAtSwap(i);
		}
		else
		{
			Count++;
		}
	}
	return Count;
}
