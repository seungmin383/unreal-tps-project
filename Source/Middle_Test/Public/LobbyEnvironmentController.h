#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LobbyEnvironmentController.generated.h"

class UAudioComponent;
class APointLight;

UCLASS()
class MIDDLE_TEST_API ALobbyEnvironmentController : public AActor
{
	GENERATED_BODY()

public:
	ALobbyEnvironmentController();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	void TriggerDeploySequence();
	void ResetDeploySequence();

protected:
	TArray<TWeakObjectPtr<AActor>> VentBlades;
	TArray<TWeakObjectPtr<AActor>> RobotArms;
	TArray<TWeakObjectPtr<AActor>> Banners;
	TArray<TWeakObjectPtr<APointLight>> FlickerLights;
	TArray<TWeakObjectPtr<APointLight>> AlarmLights;

	TWeakObjectPtr<AActor> DoorLeft;
	TWeakObjectPtr<AActor> DoorRight;
	FVector DoorLeftStart = FVector::ZeroVector;
	FVector DoorRightStart = FVector::ZeroVector;

	UPROPERTY(Transient)
	UAudioComponent* BGMAudioComp = nullptr;

	UPROPERTY(Transient)
	UAudioComponent* VentAudioComp = nullptr;

	bool bDeploying = false;
	float DeployElapsed = 0.f;
	float NextSparkTime = 2.5f;
};
