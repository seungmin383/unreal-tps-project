#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AmbientFighterJet.generated.h"

class UAudioComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/**
 * Purely visual client-side ambient stealth fighter jet that occasionally sweeps
 * across the BattleGround sky in solo, 2-ship, or 3-ship formations.
 * Zero collision, zero replication, zero gameplay impact.
 */
UCLASS()
class MIDDLE_TEST_API AAmbientFighterJet : public AActor
{
	GENERATED_BODY()

public:
	AAmbientFighterJet();

	/** Initialize a quadratic Bezier sky flyby path (P0 -> P1 -> P2) over InDuration seconds. */
	void InitFlightPath(
		const FVector& InStart,
		const FVector& InControl,
		const FVector& InEnd,
		float InDuration,
		float InExtraBankDeg = 0.f,
		float InScale = 1.0f,
		bool bInEnableAudio = true,
		float InNightFactor = 0.f);

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

private:
	void UpdateFlightTransform(float Alpha, float DeltaTime);
	void UpdateVFXAndAudio(float Alpha, const FVector& WorldPos, const FVector& WorldVel);

	UPROPERTY(VisibleAnywhere, Category = "AmbientJet")
	USceneComponent* RootScene = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "AmbientJet")
	UStaticMeshComponent* JetMesh = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "AmbientJet")
	UStaticMeshComponent* AfterburnerLeft = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "AmbientJet")
	UStaticMeshComponent* AfterburnerRight = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "AmbientJet")
	UStaticMeshComponent* ContrailLeft = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "AmbientJet")
	UStaticMeshComponent* ContrailRight = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "AmbientJet")
	UAudioComponent* FlybyAudio = nullptr;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* AfterburnerMID = nullptr;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* ContrailMID = nullptr;

	FVector StartPos = FVector::ZeroVector;
	FVector ControlPos = FVector::ZeroVector;
	FVector EndPos = FVector::ZeroVector;

	float FlightDuration = 10.f;
	float ElapsedTime = 0.f;
	float ExtraBankDeg = 0.f;
	float NightFactor = 0.f;
	float CurrentRollDeg = 0.f;
	float PhaseSeed = 0.f;
	bool bInitialized = false;
	bool bAudioEnabled = true;
};
