#include "LobbyEnvironmentController.h"

#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/PointLight.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystem.h"
#include "Sound/SoundBase.h"

ALobbyEnvironmentController::ALobbyEnvironmentController()
{
	PrimaryActorTick.bCanEverTick = true;
}

void ALobbyEnvironmentController::BeginPlay()
{
	Super::BeginPlay();

	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return;
	}

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Act = *It;
		if (Act == nullptr) continue;

		if (Act->ActorHasTag(TEXT("Lobby_VentBlade")))
		{
			VentBlades.Add(Act);
		}
		else if (Act->ActorHasTag(TEXT("Lobby_RobotArm")))
		{
			RobotArms.Add(Act);
		}
		else if (Act->ActorHasTag(TEXT("Lobby_Banner")))
		{
			Banners.Add(Act);
		}
		else if (Act->ActorHasTag(TEXT("Lobby_FlickerLight")))
		{
			if (APointLight* PL = Cast<APointLight>(Act))
			{
				FlickerLights.Add(PL);
			}
		}
		else if (Act->ActorHasTag(TEXT("Lobby_AlarmLight")))
		{
			if (APointLight* PL = Cast<APointLight>(Act))
			{
				AlarmLights.Add(PL);
			}
		}
		else if (Act->ActorHasTag(TEXT("Lobby_DoorLeft")))
		{
			DoorLeft = Act;
			DoorLeftStart = Act->GetActorLocation();
		}
		else if (Act->ActorHasTag(TEXT("Lobby_DoorRight")))
		{
			DoorRight = Act;
			DoorRightStart = Act->GetActorLocation();
		}
	}

	// Start looping dark military SF ambient BGM and industrial vent hum
	if (USoundBase* BGM = LoadObject<USoundBase>(nullptr, TEXT("/Game/Lobby/Audio/S_Lobby_BGM_Ambient.S_Lobby_BGM_Ambient")))
	{
		BGMAudioComp = UGameplayStatics::SpawnSound2D(this, BGM, 0.42f, 1.0f, 0.0f, nullptr, false, false);
	}
	if (USoundBase* Vent = LoadObject<USoundBase>(nullptr, TEXT("/Game/Lobby/Audio/S_Lobby_Amb_VentFan.S_Lobby_Amb_VentFan")))
	{
		VentAudioComp = UGameplayStatics::SpawnSound2D(this, Vent, 0.16f, 1.0f, 0.0f, nullptr, false, false);
	}
}

void ALobbyEnvironmentController::TriggerDeploySequence()
{
	if (bDeploying)
	{
		return;
	}
	bDeploying = true;
	DeployElapsed = 0.f;

	if (USoundBase* Alarm = LoadObject<USoundBase>(nullptr, TEXT("/Game/Lobby/Audio/S_Lobby_SFX_DeployAlarm.S_Lobby_SFX_DeployAlarm")))
	{
		UGameplayStatics::PlaySound2D(this, Alarm, 0.65f);
	}
	if (USoundBase* DoorSfx = LoadObject<USoundBase>(nullptr, TEXT("/Game/Lobby/Audio/S_Lobby_SFX_HangarDoorOpen.S_Lobby_SFX_HangarDoorOpen")))
	{
		UGameplayStatics::PlaySound2D(this, DoorSfx, 0.78f);
	}
}

void ALobbyEnvironmentController::ResetDeploySequence()
{
	bDeploying = false;
	DeployElapsed = 0.f;

	if (DoorLeft.IsValid())
	{
		DoorLeft->SetActorLocation(DoorLeftStart);
	}
	if (DoorRight.IsValid())
	{
		DoorRight->SetActorLocation(DoorRightStart);
	}
	for (const TWeakObjectPtr<APointLight>& AL : AlarmLights)
	{
		if (AL.IsValid() && AL->PointLightComponent != nullptr)
		{
			AL->PointLightComponent->SetIntensity(0.f);
		}
	}
}

void ALobbyEnvironmentController::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return;
	}

	const float T = World->GetTimeSeconds();

	// 1. Rotate industrial ceiling exhaust fans smoothly
	for (int32 i = 0; i < VentBlades.Num(); ++i)
	{
		if (AActor* Blade = VentBlades[i].Get())
		{
			Blade->AddActorLocalRotation(FRotator(0.f, (110.f + i * 22.f) * DeltaTime, 0.f));
		}
	}

	// 2. Articulated robotic maintenance arm servicing TITAN mech
	for (int32 i = 0; i < RobotArms.Num(); ++i)
	{
		if (AActor* Arm = RobotArms[i].Get())
		{
			const float TargetPitch = -18.f + FMath::Sin(T * 0.75f + i) * 14.f;
			const float TargetYaw = -45.f + FMath::Cos(T * 0.48f + i) * 18.f;
			Arm->SetActorRotation(FRotator(TargetPitch, TargetYaw, 0.f));
		}
	}

	// 3. Subtle airflow sway on hanging S-09 faction banners
	for (int32 i = 0; i < Banners.Num(); ++i)
	{
		if (AActor* Banner = Banners[i].Get())
		{
			const float Sway = FMath::Sin(T * 1.15f + i * 1.7f) * 1.8f;
			Banner->SetActorRotation(FRotator(0.f, 90.f, Sway));
		}
	}

	// 4. Subtle industrial maintenance light flicker
	for (const TWeakObjectPtr<APointLight>& FL : FlickerLights)
	{
		if (FL.IsValid() && FL->PointLightComponent != nullptr)
		{
			const float Flicker = 105.f + FMath::Sin(T * 19.f) * 12.f + ((FMath::Sin(T * 3.7f) > 0.92f) ? -45.f : 0.f);
			FL->PointLightComponent->SetIntensity(FMath::Max(30.f, Flicker));
		}
	}

	// 5. Intermittent maintenance welding sparks near TITAN mech bay
	if (T >= NextSparkTime)
	{
		NextSparkTime = T + FMath::FRandRange(3.2f, 6.5f);
		if (UParticleSystem* Sparks = LoadObject<UParticleSystem>(nullptr, TEXT("/Game/Asset/StarterContent/Particles/P_Sparks.P_Sparks")))
		{
			UGameplayStatics::SpawnEmitterAtLocation(World, Sparks, FVector(455.f, -345.f, 240.f), FRotator::ZeroRotator, FVector(0.65f), true);
		}
	}

	// 6. Match Found / Deploy Sequence: warning klaxon strobe + heavy blast door opening
	if (bDeploying)
	{
		DeployElapsed += DeltaTime;
		const float Strobe = (FMath::Sin(DeployElapsed * 14.f) > 0.f) ? 1400.f : 120.f;
		for (const TWeakObjectPtr<APointLight>& AL : AlarmLights)
		{
			if (AL.IsValid() && AL->PointLightComponent != nullptr)
			{
				AL->PointLightComponent->SetIntensity(Strobe);
			}
		}

		const float DoorAlpha = FMath::InterpEaseInOut(0.f, 1.f, FMath::Clamp(DeployElapsed / 2.2f, 0.f, 1.f), 2.2f);
		const float SlideDist = 310.f * DoorAlpha;
		if (DoorLeft.IsValid())
		{
			DoorLeft->SetActorLocation(DoorLeftStart + FVector(0.f, -SlideDist, 0.f));
		}
		if (DoorRight.IsValid())
		{
			DoorRight->SetActorLocation(DoorRightStart + FVector(0.f, SlideDist, 0.f));
		}
	}
}
