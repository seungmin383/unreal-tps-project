#include "MinionSpawner.h"

#include "Components/SceneComponent.h"
#include "RobotMinion.h"
#include "TPSAOSGameMode.h"
#include "TPSAOSGameState.h"

AMinionSpawner::AMinionSpawner()
{
	PrimaryActorTick.bCanEverTick = true;
	USceneComponent* SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;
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
	}
	else
	{
		WaveTimer -= DeltaTime;
		if (WaveTimer <= 0.f)
		{
			WaveTimer = WaveInterval;
			SpawnWave();
		}
	}

	// Process staggered 1-by-1 minion spawns
	if (PendingSpawnQueue.Num() > 0)
	{
		StaggerTimer -= DeltaTime;
		if (StaggerTimer <= 0.f)
		{
			const EMinionType NextType = PendingSpawnQueue[0];
			PendingSpawnQueue.RemoveAt(0);

			if (CountAliveOwnedMinions() < MaxAliveMinionsPerLane)
			{
				SpawnSingleMinion(NextType, PendingWaypoints, bPendingWaveEmpowered, PendingSpawnIndex++);
			}
			StaggerTimer = FMath::Max(0.15f, SpawnStaggerInterval);
		}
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

	PendingWaypoints = Waypoints;
	bPendingWaveEmpowered = bBossEmpowered;
	PendingSpawnIndex = 0;
	StaggerTimer = 0.f;

	// Queue wave in single-file MOBA march order: Melee -> Siege -> Ranged
	for (int32 i = 0; i < MeleeCountPerWave; ++i)
	{
		PendingSpawnQueue.Add(EMinionType::MeleeInfantry);
	}

	// Regular siege robot every 3rd wave
	if (SiegeWaveFrequency > 0 && (WaveCount % SiegeWaveFrequency) == 0)
	{
		PendingSpawnQueue.Add(EMinionType::Siege);
	}

	// Design doc 11.4: Boss buff adds +1 Siege robot per wave
	if (bBossEmpowered)
	{
		PendingSpawnQueue.Add(EMinionType::Siege);
	}

	for (int32 i = 0; i < RangedCountPerWave; ++i)
	{
		PendingSpawnQueue.Add(EMinionType::RangedSupport);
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

	// Small natural lateral jitter as minions march out one by one
	const float LateralJitter = FMath::FRandRange(-45.f, 45.f);
	const FVector Offset = GetActorRightVector() * LateralJitter;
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
