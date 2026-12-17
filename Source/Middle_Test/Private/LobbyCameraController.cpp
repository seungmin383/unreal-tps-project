#include "LobbyCameraController.h"

#include "CineCameraActor.h"
#include "CineCameraComponent.h"
#include "Kismet/KismetMathLibrary.h"

ALobbyCameraController::ALobbyCameraController()
{
	PrimaryActorTick.bCanEverTick = true;
}

void ALobbyCameraController::BeginPlay()
{
	Super::BeginPlay();

	if (UWorld* World = GetWorld())
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		LobbyCamera = World->SpawnActor<ACineCameraActor>(ACineCameraActor::StaticClass(), StartLoc, StartRot, Params);
		if (LobbyCamera != nullptr)
		{
			if (UCineCameraComponent* Cine = LobbyCamera->GetCineCameraComponent())
			{
				Cine->bConstrainAspectRatio = false;
				Cine->CurrentFocalLength = 24.f;
				Cine->CurrentAperture = 4.0f;
				Cine->FocusSettings.FocusMethod = ECameraFocusMethod::Disable;
			}
		}
	}

	SetMenuCamera(ELobbyMenuTab::Play, true);
}

void ALobbyCameraController::GetCameraPreset(ELobbyMenuTab Tab, FVector& OutLoc, FVector& OutLookAt, float& OutFocalLength) const
{
	switch (Tab)
	{
	case ELobbyMenuTab::Loadout:
		// Hero 3/4 view from the right side (+Y), slightly elevated, framing Player 01 & equipped weapon cleanly
		OutLoc = FVector(-235.f, 115.f, 165.f);
		OutLookAt = FVector(0.f, -55.f, 136.f);
		OutFocalLength = 34.f;
		break;
	case ELobbyMenuTab::Training:
		// Frame the giant TITAN Mech & robotic maintenance bay cleanly to the right of the left Training panel
		OutLoc = FVector(-170.f, -180.f, 165.f);
		OutLookAt = FVector(480.f, -470.f, 145.f);
		OutFocalLength = 28.f;
		break;
	case ELobbyMenuTab::HowToPlay:
		// Frame the Tactical Holo Command Table & Diagnostic Monitor cleanly to the right of the left Guide panel
		OutLoc = FVector(220.f, 110.f, 165.f);
		OutLookAt = FVector(520.f, 220.f, 112.f);
		OutFocalLength = 30.f;
		break;
	case ELobbyMenuTab::Settings:
		// Subtle atmospheric pull-back keeping the hangar alive behind settings
		OutLoc = FVector(-510.f, -18.f, 154.f);
		OutLookAt = FVector(90.f, 15.f, 118.f);
		OutFocalLength = 30.f;
		break;
	case ELobbyMenuTab::Play:
	default:
		// Concept-art hero composition: Player 01 full-body center, Player 02 center-right, TITAN & Armory visible
		OutLoc = FVector(-545.f, 12.f, 136.f);
		OutLookAt = FVector(120.f, 12.f, 108.f);
		OutFocalLength = 24.f;
		break;
	}
}

void ALobbyCameraController::SetMenuCamera(ELobbyMenuTab Tab, bool bInstant)
{
	bDeployingCamera = false;

	FVector DesiredLoc, LookAt;
	float DesiredFocal = 32.f;
	GetCameraPreset(Tab, DesiredLoc, LookAt, DesiredFocal);
	const FRotator DesiredRot = UKismetMathLibrary::FindLookAtRotation(DesiredLoc, LookAt);

	if (LobbyCamera != nullptr && !bInstant)
	{
		StartLoc = LobbyCamera->GetActorLocation();
		StartRot = LobbyCamera->GetActorRotation();
		StartFocal = LobbyCamera->GetCineCameraComponent() ? LobbyCamera->GetCineCameraComponent()->CurrentFocalLength : 32.f;
		TargetLoc = DesiredLoc;
		TargetRot = DesiredRot;
		TargetFocal = DesiredFocal;
		TransitionAlpha = 0.f;
		TransitionDuration = 0.85f;
	}
	else
	{
		StartLoc = TargetLoc = DesiredLoc;
		StartRot = TargetRot = DesiredRot;
		StartFocal = TargetFocal = DesiredFocal;
		TransitionAlpha = 1.f;
		if (LobbyCamera != nullptr)
		{
			LobbyCamera->SetActorLocationAndRotation(TargetLoc, TargetRot);
			if (UCineCameraComponent* Cine = LobbyCamera->GetCineCameraComponent())
			{
				Cine->CurrentFocalLength = TargetFocal;
			}
		}
	}
}

void ALobbyCameraController::TriggerDeployCamera(AActor* InFollowTarget)
{
	// Keep the main lobby hangar camera fixed in place (return smoothly to Play framing if on another tab, never follow the character)
	DeployFollowTarget.Reset();
	DeployCameraElapsed = 0.f;
	SetMenuCamera(ELobbyMenuTab::Play, false);
	bDeployingCamera = true;
}

void ALobbyCameraController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (LobbyCamera == nullptr)
	{
		return;
	}

	if (TransitionAlpha < 1.f)
	{
		TransitionAlpha = FMath::Clamp(TransitionAlpha + DeltaTime / FMath::Max(0.1f, TransitionDuration), 0.f, 1.f);
	}

	const float Eased = FMath::InterpEaseInOut(0.f, 1.f, TransitionAlpha, 2.5f);
	FVector CurLoc = FMath::Lerp(StartLoc, TargetLoc, Eased);
	FRotator CurRot = FMath::Lerp(StartRot, TargetRot, Eased);
	const float CurFocal = FMath::Lerp(StartFocal, TargetFocal, Eased);

	// Subtle organic handheld/cinematic breathing sway (prevent static screen)
	if (!bDeployingCamera)
	{
		const float T = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
		CurLoc.Y += FMath::Sin(T * 0.42f) * 2.2f;
		CurLoc.Z += FMath::Cos(T * 0.35f) * 1.4f;
		CurRot.Pitch += FMath::Sin(T * 0.28f) * 0.12f;
		CurRot.Yaw += FMath::Cos(T * 0.31f) * 0.14f;
	}

	LobbyCamera->SetActorLocationAndRotation(CurLoc, CurRot);
	if (UCineCameraComponent* Cine = LobbyCamera->GetCineCameraComponent())
	{
		Cine->CurrentFocalLength = CurFocal;
	}
}
