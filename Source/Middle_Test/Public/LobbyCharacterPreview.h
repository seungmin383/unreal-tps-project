#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LobbyCharacterPreview.generated.h"

class USkeletalMeshComponent;
class UStaticMeshComponent;

UCLASS()
class MIDDLE_TEST_API ALobbyCharacterPreview : public AActor
{
	GENERATED_BODY()

public:
	ALobbyCharacterPreview();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	void SetWeaponSlot(int32 SlotIndex);
	void SetPreviewActive(bool bActive);
	void SetDeployReady(bool bReady);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lobby|Character")
	USkeletalMeshComponent* CharacterMesh = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lobby|Character")
	USkeletalMeshComponent* AssaultRifleMesh = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lobby|Character")
	UStaticMeshComponent* SniperRifleMesh = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lobby|Character")
	UStaticMeshComponent* KnifeMesh = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lobby|Character")
	int32 SlotId = 0;

protected:
	int32 CurrentWeaponSlot = 0;
	bool bIsDeployReady = false;
	bool bWalkAnimStarted = false;
	float DeployWalkElapsed = 0.f;
	float BaseYaw = 172.f;
	FVector BaseLocation = FVector::ZeroVector;
	FVector DeployTargetLocation = FVector(1140.f, -18.f, 11.f);
};
