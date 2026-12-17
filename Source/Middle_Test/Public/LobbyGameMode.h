#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "LobbyTypes.h"
#include "LobbyGameMode.generated.h"

UCLASS()
class MIDDLE_TEST_API ALobbyGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ALobbyGameMode();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;

	void RequestFindMatch();
	void RequestCancelMatch();
	void RequestStartTraining();
	void SetPlayerWeaponSlot(APlayerController* PC, int32 SlotIndex);

protected:
	void RebuildSquadList();
	void TriggerDeployToBattleGround();
	void ExecuteTravelToBattleGround();

	TMap<TWeakObjectPtr<APlayerController>, int32> PlayerWeaponSlots;
	bool bDeployTriggered = false;
	bool bTravelIssued = false;
	float DeployCountdown = 0.f;
	float AutoMatchFoundDelay = 3.0f;
};
