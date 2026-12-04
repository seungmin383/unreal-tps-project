#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TPSAOSTypes.h"
#include "MinionSpawner.generated.h"

class ARobotMinion;

UCLASS()
class MIDDLE_TEST_API AMinionSpawner : public AActor
{
	GENERATED_BODY()

public:
	AMinionSpawner();

protected:
	virtual void BeginPlay() override;

public:
	virtual void Tick(float DeltaTime) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner")
	ETeamType Team = ETeamType::Blue;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner")
	ELaneType Lane = ELaneType::Top;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner|Classes")
	TSubclassOf<ARobotMinion> MeleeMinionClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner|Classes")
	TSubclassOf<ARobotMinion> RangedMinionClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner|Classes")
	TSubclassOf<ARobotMinion> SiegeMinionClass;

	/** Ordered lane waypoints placed in the level */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner|Path")
	TArray<AActor*> WaypointActors;

	/** Optional direct world-space waypoints (used if WaypointActors is empty) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner|Path")
	TArray<FVector> DirectWaypoints;

	/** Wave composition: 3 Melee + 3 Ranged (+1 Siege every 3rd wave) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner|Wave")
	int32 MeleeCountPerWave = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner|Wave")
	int32 RangedCountPerWave = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner|Wave")
	int32 SiegeWaveFrequency = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner|Wave")
	float WaveInterval = 20.f;

	/** Delay in seconds between each individual minion spawning within a wave */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner|Wave")
	float SpawnStaggerInterval = 0.75f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner|Wave")
	int32 MaxAliveMinionsPerLane = 24;

	UFUNCTION(BlueprintCallable, Category = "Spawner")
	void SpawnWave();

protected:
	void SpawnSingleMinion(EMinionType Type, const TArray<FVector>& Waypoints, bool bEmpowered, int32 IndexInWave);
	int32 CountAliveOwnedMinions();

protected:
	bool bFirstWaveSpawned = false;
	float WaveTimer = 0.f;
	float StaggerTimer = 0.f;
	int32 WaveCount = 0;
	int32 PendingSpawnIndex = 0;
	bool bPendingWaveEmpowered = false;

	TArray<EMinionType> PendingSpawnQueue;
	TArray<FVector> PendingWaypoints;
	TArray<TWeakObjectPtr<ARobotMinion>> SpawnedMinions;
};
