#include "LobbyPlayerController.h"

#include "CineCameraActor.h"
#include "LobbyCameraController.h"
#include "LobbyCharacterPreview.h"
#include "LobbyEnvironmentController.h"
#include "LobbyGameMode.h"
#include "LobbyGameState.h"
#include "LobbyMainWidget.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

ALobbyPlayerController::ALobbyPlayerController()
{
	PrimaryActorTick.bCanEverTick = true;
	bShowMouseCursor = true;
	bEnableClickEvents = true;
	bEnableMouseOverEvents = true;
}

void ALobbyPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (IsLocalController())
	{
		SetupLocalLobbyScene();

		MainLobbyWidget = CreateWidget<ULobbyMainWidget>(this, ULobbyMainWidget::StaticClass());
		if (MainLobbyWidget != nullptr)
		{
			MainLobbyWidget->AddToViewport(10);
		}

		FInputModeUIOnly InputMode;
		if (MainLobbyWidget != nullptr)
		{
			InputMode.SetWidgetToFocus(MainLobbyWidget->TakeWidget());
		}
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(InputMode);
		bShowMouseCursor = true;
	}
}

void ALobbyPlayerController::SetupLocalLobbyScene()
{
	UWorld* World = GetWorld();
	if (World == nullptr) return;

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	CameraController = World->SpawnActor<ALobbyCameraController>(ALobbyCameraController::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (CameraController != nullptr && CameraController->GetLobbyCamera() != nullptr)
	{
		SetViewTarget(CameraController->GetLobbyCamera());
	}

	EnvironmentController = World->SpawnActor<ALobbyEnvironmentController>(ALobbyEnvironmentController::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);

	// Spawn Player 01 (Center Foreground) and Player 02 (Center-Right Foreground) on the glowing Deploy Platforms
	Player01Preview = World->SpawnActor<ALobbyCharacterPreview>(ALobbyCharacterPreview::StaticClass(), FVector(0.f, -28.f, 11.f), FRotator(0.f, 174.f, 0.f), Params);
	if (Player01Preview != nullptr)
	{
		Player01Preview->SlotId = 0;
		Player01Preview->SetPreviewActive(true);
	}

	Player02Preview = World->SpawnActor<ALobbyCharacterPreview>(ALobbyCharacterPreview::StaticClass(), FVector(135.f, 165.f, 11.f), FRotator(0.f, -166.f, 0.f), Params);
	if (Player02Preview != nullptr)
	{
		Player02Preview->SlotId = 1;
		Player02Preview->SetPreviewActive(false);
	}
}

void ALobbyPlayerController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!IsLocalController())
	{
		return;
	}

	SyncSquadPreviews();

	if (const ALobbyGameState* LGS = GetWorld() ? GetWorld()->GetGameState<ALobbyGameState>() : nullptr)
	{
		if (LGS->DeployState == ELobbyDeployState::Deploying && !bDeployEffectsTriggered)
		{
			bDeployEffectsTriggered = true;
			if (EnvironmentController != nullptr)
			{
				EnvironmentController->TriggerDeploySequence();
			}
			if (CameraController != nullptr)
			{
				CameraController->TriggerDeployCamera(Player01Preview);
			}
			if (Player01Preview != nullptr) Player01Preview->SetDeployReady(true);
			if (Player02Preview != nullptr) Player02Preview->SetDeployReady(true);
			if (MainLobbyWidget != nullptr) MainLobbyWidget->TriggerDeployTransition();
			if (USoundBase* FoundSfx = LoadObject<USoundBase>(nullptr, TEXT("/Game/Lobby/Audio/S_Lobby_SFX_MatchFound.S_Lobby_SFX_MatchFound")))
			{
				UGameplayStatics::PlaySound2D(this, FoundSfx, 0.85f);
			}
		}
	}
}

void ALobbyPlayerController::SyncSquadPreviews()
{
	const ALobbyGameState* LGS = GetWorld() ? GetWorld()->GetGameState<ALobbyGameState>() : nullptr;
	if (LGS == nullptr) return;

	if (Player01Preview != nullptr && LGS->SquadMembers.Num() >= 1)
	{
		Player01Preview->SetPreviewActive(true);
		Player01Preview->SetWeaponSlot(LGS->SquadMembers[0].EquippedWeaponSlot);
	}
	if (Player02Preview != nullptr)
	{
		const bool bHasTeammate = (LGS->SquadMembers.Num() >= 2);
		Player02Preview->SetPreviewActive(bHasTeammate);
		if (bHasTeammate)
		{
			Player02Preview->SetWeaponSlot(LGS->SquadMembers[1].EquippedWeaponSlot);
		}
	}
}

void ALobbyPlayerController::SelectMenuTab(ELobbyMenuTab NewTab)
{
	if (CameraController != nullptr)
	{
		CameraController->SetMenuCamera(NewTab, false);
	}
}

void ALobbyPlayerController::SelectLoadoutWeapon(int32 SlotIndex)
{
	if (Player01Preview != nullptr)
	{
		Player01Preview->SetWeaponSlot(SlotIndex);
	}
	Server_SetWeaponSlot(SlotIndex);
}

void ALobbyPlayerController::ClickFindMatch()
{
	if (USoundBase* Sfx = LoadObject<USoundBase>(nullptr, TEXT("/Game/Lobby/Audio/S_Lobby_SFX_MatchStart.S_Lobby_SFX_MatchStart")))
	{
		UGameplayStatics::PlaySound2D(this, Sfx, 0.72f);
	}
	Server_RequestFindMatch();
}

void ALobbyPlayerController::ClickCancelMatch()
{
	Server_RequestCancelMatch();
}

void ALobbyPlayerController::ClickStartTraining()
{
	Server_RequestStartTraining();
}

void ALobbyPlayerController::HostLanLobby()
{
	UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/Lobby/Maps/LobbyLevel")), true, TEXT("listen"));
}

void ALobbyPlayerController::JoinLanLobby(const FString& IpAddress)
{
	FString Target = IpAddress.TrimStartAndEnd();
	if (Target.IsEmpty()) Target = TEXT("127.0.0.1");
	if (!Target.Contains(TEXT(":"))) Target += TEXT(":7777");
	ClientTravel(Target, ETravelType::TRAVEL_Absolute);
}

void ALobbyPlayerController::Server_RequestFindMatch_Implementation()
{
	if (ALobbyGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ALobbyGameMode>() : nullptr)
	{
		GM->RequestFindMatch();
	}
}

void ALobbyPlayerController::Server_RequestCancelMatch_Implementation()
{
	if (ALobbyGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ALobbyGameMode>() : nullptr)
	{
		GM->RequestCancelMatch();
	}
}

void ALobbyPlayerController::Server_RequestStartTraining_Implementation()
{
	if (ALobbyGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ALobbyGameMode>() : nullptr)
	{
		GM->RequestStartTraining();
	}
}

void ALobbyPlayerController::Server_SetWeaponSlot_Implementation(int32 SlotIndex)
{
	if (ALobbyGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ALobbyGameMode>() : nullptr)
	{
		GM->SetPlayerWeaponSlot(this, SlotIndex);
	}
}
