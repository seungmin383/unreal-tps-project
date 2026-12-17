#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "LobbyTypes.h"
#include "LobbyPlayerController.generated.h"

class ALobbyCameraController;
class ALobbyCharacterPreview;
class ALobbyEnvironmentController;
class ULobbyMainWidget;

UCLASS()
class MIDDLE_TEST_API ALobbyPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ALobbyPlayerController();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	void SelectMenuTab(ELobbyMenuTab NewTab);
	void SelectLoadoutWeapon(int32 SlotIndex);
	void ClickFindMatch();
	void ClickCancelMatch();
	void ClickStartTraining();
	void HostLanLobby();
	void JoinLanLobby(const FString& IpAddress);

	UFUNCTION(Server, Reliable)
	void Server_RequestFindMatch();

	UFUNCTION(Server, Reliable)
	void Server_RequestCancelMatch();

	UFUNCTION(Server, Reliable)
	void Server_RequestStartTraining();

	UFUNCTION(Server, Reliable)
	void Server_SetWeaponSlot(int32 SlotIndex);

protected:
	void SetupLocalLobbyScene();
	void SyncSquadPreviews();

	UPROPERTY(Transient)
	ALobbyCameraController* CameraController = nullptr;

	UPROPERTY(Transient)
	ALobbyEnvironmentController* EnvironmentController = nullptr;

	UPROPERTY(Transient)
	ALobbyCharacterPreview* Player01Preview = nullptr;

	UPROPERTY(Transient)
	ALobbyCharacterPreview* Player02Preview = nullptr;

	UPROPERTY(Transient)
	ULobbyMainWidget* MainLobbyWidget = nullptr;

	bool bDeployEffectsTriggered = false;
};
