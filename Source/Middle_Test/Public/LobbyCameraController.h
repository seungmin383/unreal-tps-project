#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LobbyTypes.h"
#include "LobbyCameraController.generated.h"

class ACineCameraActor;

UCLASS()
class MIDDLE_TEST_API ALobbyCameraController : public AActor
{
	GENERATED_BODY()

public:
	ALobbyCameraController();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	void SetMenuCamera(ELobbyMenuTab Tab, bool bInstant = false);
	void TriggerDeployCamera(AActor* InFollowTarget = nullptr);
	ACineCameraActor* GetLobbyCamera() const { return LobbyCamera; }

protected:
	void GetCameraPreset(ELobbyMenuTab Tab, FVector& OutLoc, FVector& OutLookAt, float& OutFocalLength) const;

	UPROPERTY(Transient)
	ACineCameraActor* LobbyCamera = nullptr;

	TWeakObjectPtr<AActor> DeployFollowTarget;
	float DeployCameraElapsed = 0.f;

	FVector StartLoc = FVector(-470.f, 0.f, 148.f);
	FRotator StartRot = FRotator(-4.f, 0.f, 0.f);
	float StartFocal = 32.f;

	FVector TargetLoc = FVector(-470.f, 0.f, 148.f);
	FRotator TargetRot = FRotator(-4.f, 0.f, 0.f);
	float TargetFocal = 32.f;

	float TransitionAlpha = 1.f;
	float TransitionDuration = 0.85f;
	bool bDeployingCamera = false;
};
