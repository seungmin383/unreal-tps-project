#include "TPSAOSGameState.h"

#include "AmbientFighterJet.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "CentralBoss.h"
#include "Components/AudioComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "NeutralRobot.h"
#include "PreBattleIntroWidget.h"
#include "ProductionCore.h"
#include "RobotMinion.h"
#include "Sound/AmbientSound.h"
#include "Sound/SoundBase.h"
#include "TPSAOSFeel.h"
#include "TPSAOSPlayerState.h"
#include "TPS_Player.h"
#include "TacticalConsumableActor.h"

ATPSAOSGameState::ATPSAOSGameState()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
}

void ATPSAOSGameState::BeginPlay()
{
	Super::BeginPlay();
	CacheDayNightActors();
	UpdateDayNightLighting();

	// Immediately cover screen with static noise on frame 0 during Loading/Intro so uninitialized map never flashes
	if (IsPreBattleIntroActive())
	{
		EnsurePreBattleIntroWidget();
	}

	SetupAllyOutlinePostProcess();
}

void ATPSAOSGameState::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UpdateAllyOutlineStencils(DeltaTime);
	UpdateNVGThermalVision(DeltaTime);
	UpdateAmbientFighterJets(DeltaTime);

	if (!bLocalIntroFinished && (IsPreBattleIntroActive() || PreBattleIntroWidget != nullptr || IntroCinematicCamera != nullptr))
	{
		TickPreBattleIntro(DeltaTime);
	}

	if (bEndCinematicActive)
	{
		if (!bLocalCinematicStarted)
		{
			StartLocalEndCinematic();
		}
		TickEndCinematic(DeltaTime);
	}

	if (!bEnableDayNightCycle || IsPreBattleIntroActive())
	{
		return;
	}

	if (HasAuthority())
	{
		const float HalfDuration = (TimeOfDayNormalized < 0.5f)
			? FMath::Max(1.f, DayToNightDuration)
			: FMath::Max(1.f, NightToDayDuration);
		const float NextNormalizedTime = TimeOfDayNormalized + (DeltaTime * 0.5f / HalfDuration);
		if (NextNormalizedTime >= 1.f)
		{
			const int32 CompletedCycles = FMath::FloorToInt(NextNormalizedTime);
			TimeOfDayNormalized = FMath::Fmod(NextNormalizedTime, 1.f);
			if (TimeOfDayNormalized < 0.f)
			{
				TimeOfDayNormalized += 1.f;
			}
			DayNightCycleCount += FMath::Max(1, CompletedCycles);
			HandleDayNightCycleCompleted();
		}
		else
		{
			TimeOfDayNormalized = NextNormalizedTime;
			if (TimeOfDayNormalized < 0.f)
			{
				TimeOfDayNormalized += 1.f;
			}
		}
	}

	UpdateDayNightLighting();
}

void ATPSAOSGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATPSAOSGameState, MatchPhase);
	DOREPLIFETIME(ATPSAOSGameState, MatchElapsedTime);
	DOREPLIFETIME(ATPSAOSGameState, MatchTimeLimit);
	DOREPLIFETIME(ATPSAOSGameState, WinningTeam);
	DOREPLIFETIME(ATPSAOSGameState, BlueKills);
	DOREPLIFETIME(ATPSAOSGameState, RedKills);
	DOREPLIFETIME(ATPSAOSGameState, BlueCoreHPRatio);
	DOREPLIFETIME(ATPSAOSGameState, RedCoreHPRatio);
	DOREPLIFETIME(ATPSAOSGameState, BlueWaveBuffRemaining);
	DOREPLIFETIME(ATPSAOSGameState, RedWaveBuffRemaining);
	DOREPLIFETIME(ATPSAOSGameState, bIsBossActive);
	DOREPLIFETIME(ATPSAOSGameState, bIsMatchmaking);
	DOREPLIFETIME(ATPSAOSGameState, MatchmakingElapsedTime);
	DOREPLIFETIME(ATPSAOSGameState, MatchmakingTimeout);
	DOREPLIFETIME(ATPSAOSGameState, bIsPracticeMode);
	DOREPLIFETIME(ATPSAOSGameState, TimeOfDayNormalized);
	DOREPLIFETIME(ATPSAOSGameState, DayNightCycleCount);
	DOREPLIFETIME(ATPSAOSGameState, bEndCinematicActive);
	DOREPLIFETIME(ATPSAOSGameState, DestroyedCoreTeam);
	DOREPLIFETIME(ATPSAOSGameState, DestroyedCoreLocation);
	DOREPLIFETIME(ATPSAOSGameState, LastCoreImpactLocation);
	DOREPLIFETIME(ATPSAOSGameState, EndCinematicStartServerTime);
	DOREPLIFETIME(ATPSAOSGameState, IntroTiming);
	DOREPLIFETIME(ATPSAOSGameState, IntroStartServerTime);
	DOREPLIFETIME(ATPSAOSGameState, IntroRoster);
	DOREPLIFETIME(ATPSAOSGameState, BattlegroundDisplayName);
}

void ATPSAOSGameState::Multicast_BroadcastAnnouncement_Implementation(const FText& Message)
{
	OnMatchAnnouncement.Broadcast(Message);
}

void ATPSAOSGameState::Multicast_BroadcastKillFeed_Implementation(const FKillFeedEvent& Event)
{
	OnKillFeedReceived.Broadcast(Event);
}

void ATPSAOSGameState::Multicast_BroadcastSpecialKill_Implementation(const FString& KillerName, ETeamType KillerTeam, ESpecialKillEvent SpecialEvent)
{
	OnSpecialKillBroadcast.Broadcast(KillerName, KillerTeam, SpecialEvent);
}

bool ATPSAOSGameState::HasActiveWaveBuff(ETeamType Team) const
{
	if (Team == ETeamType::Blue)
	{
		return BlueWaveBuffRemaining > 0.f;
	}
	if (Team == ETeamType::Red)
	{
		return RedWaveBuffRemaining > 0.f;
	}
	return false;
}

void ATPSAOSGameState::OnRep_MatchPhase()
{
	OnMatchPhaseChanged.Broadcast(MatchPhase);
}

void ATPSAOSGameState::OnRep_DayNightCycleCount()
{
	OnDayNightCycleCompleted.Broadcast(DayNightCycleCount);
}

void ATPSAOSGameState::AdvanceDayNightCycle(int32 CyclesToAdd)
{
	if (!HasAuthority() || CyclesToAdd <= 0)
	{
		return;
	}

	DayNightCycleCount += CyclesToAdd;
	HandleDayNightCycleCompleted();
}

void ATPSAOSGameState::HandleDayNightCycleCompleted()
{
	if (!HasAuthority())
	{
		return;
	}

	const float HPMult = GetMonsterHPMultiplier();
	const float AtkMult = GetMonsterAttackMultiplier();

	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ARobotMinion> It(World); It; ++It)
		{
			if (ARobotMinion* Minion = *It)
			{
				Minion->ApplyDayNightScaling(HPMult, AtkMult);
			}
		}

		for (TActorIterator<ANeutralRobot> It(World); It; ++It)
		{
			if (ANeutralRobot* Neutral = *It)
			{
				Neutral->ApplyDayNightScaling(HPMult, AtkMult);
			}
		}

		for (TActorIterator<ACentralBoss> It(World); It; ++It)
		{
			if (ACentralBoss* Boss = *It)
			{
				Boss->ApplyDayNightScaling(HPMult, AtkMult);
			}
		}
	}

	OnDayNightCycleCompleted.Broadcast(DayNightCycleCount);

	const int32 HPPct = FMath::RoundToInt((HPMult - 1.f) * 100.f);
	const int32 AtkPct = FMath::RoundToInt((AtkMult - 1.f) * 100.f);
	Multicast_BroadcastAnnouncement(FText::FromString(
		FString::Printf(TEXT("DAY %d - ALL MONSTERS STRENGTHENED! (HP +%d%% / ATK +%d%%)"),
			DayNightCycleCount + 1, HPPct, AtkPct)));
}

bool ATPSAOSGameState::IsNightTime() const
{
	return (TimeOfDayNormalized >= 0.47f && TimeOfDayNormalized <= 0.90f);
}

bool ATPSAOSGameState::IsNightVisionRecommended() const
{
	// Prompt appears right as sunset deepens into night (~1m45s) and stays until dawn (~2m52s)
	return (TimeOfDayNormalized >= 0.43f && TimeOfDayNormalized <= 0.88f);
}

void ATPSAOSGameState::SetTimeOfDayNormalized(float NewNormalizedTime)
{
	TimeOfDayNormalized = FMath::Fmod(NewNormalizedTime, 1.f);
	if (TimeOfDayNormalized < 0.f)
	{
		TimeOfDayNormalized += 1.f;
	}
	CacheDayNightActors();
	UpdateDayNightLighting();
}

void ATPSAOSGameState::CacheDayNightActors()
{
	UWorld* World = GetWorld();
	if (World == nullptr)
	{
		return;
	}

	if (!CachedSunLight.IsValid())
	{
		for (TActorIterator<ADirectionalLight> It(World); It; ++It)
		{
			CachedSunLight = *It;
			if (UDirectionalLightComponent* SunComp = Cast<UDirectionalLightComponent>(CachedSunLight->GetLightComponent()))
			{
				if (SunComp->Mobility != EComponentMobility::Movable)
				{
					SunComp->SetMobility(EComponentMobility::Movable);
				}
			}
			break;
		}
	}

	if (!CachedSkyLight.IsValid())
	{
		for (TActorIterator<ASkyLight> It(World); It; ++It)
		{
			CachedSkyLight = *It;
			break;
		}
	}

	if (!CachedHeightFog.IsValid())
	{
		for (TActorIterator<AExponentialHeightFog> It(World); It; ++It)
		{
			CachedHeightFog = *It;
			break;
		}
	}
}

void ATPSAOSGameState::UpdateDayNightLighting()
{
	if (!CachedSunLight.IsValid() && !CachedSkyLight.IsValid())
	{
		CacheDayNightActors();
	}

	// Asymmetric Day-Night curve:
	// [0.00..0.50] = 2 min: Bright Day (0.00..0.34) -> Golden Sunset (0.34..0.47) -> Nightfall (0.50)
	// [0.50..1.00] = 1 min: Deep Night (0.50..0.84) -> Dawn (0.84..0.96) -> Bright Day (1.00)
	float Elevation = 0.85f;
	float SunYaw = -40.f;
	if (TimeOfDayNormalized < 0.50f)
	{
		// Day -> Sunset -> Nightfall
		const float u = TimeOfDayNormalized / 0.50f; // 0..1
		if (u < 0.65f)
		{
			// Bright day arc: +0.85 -> +1.0 -> +0.42
			const float d = u / 0.65f;
			Elevation = 0.85f + 0.15f * FMath::Sin(d * PI) - 0.43f * FMath::Pow(d, 2.2f);
		}
		else
		{
			// Sunset -> Horizon (u~0.92) -> Nightfall (u=1.0 -> -0.35)
			const float s = (u - 0.65f) / 0.35f; // 0..1
			Elevation = FMath::Lerp(0.42f, -0.35f, FMath::SmoothStep(0.0f, 1.0f, s));
		}
		SunYaw = FMath::Lerp(-55.f, 35.f, u);
	}
	else
	{
		// Night -> Dawn -> Day
		const float u = (TimeOfDayNormalized - 0.50f) / 0.50f; // 0..1
		if (u < 0.68f)
		{
			// Deep night valley: -0.35 -> -1.0 -> -0.35
			const float n = u / 0.68f;
			Elevation = -0.35f - 0.65f * FMath::Sin(n * PI);
		}
		else
		{
			// Dawn -> Horizon -> Bright Day (+0.85)
			const float w = (u - 0.68f) / 0.32f; // 0..1
			Elevation = FMath::Lerp(-0.35f, 0.85f, FMath::SmoothStep(0.0f, 1.0f, w));
		}
		SunYaw = FMath::Lerp(35.f, -55.f, u);
	}

	// Smooth weights for Day, Sunset/Dawn (Golden Hour -> Crimson Dusk), and Deep Night
	const float DayFactor = FMath::SmoothStep(0.08f, 0.45f, Elevation);
	const float NightFactor = FMath::SmoothStep(0.02f, 0.36f, -Elevation);
	const float SunsetDist = (Elevation - 0.08f) / 0.25f;
	const float SunsetFactor = FMath::Exp(-(SunsetDist * SunsetDist));

	if (ADirectionalLight* SunActor = CachedSunLight.Get())
	{
		float SunPitch = 0.f;
		float SunIntensity = 0.f;
		FLinearColor SunColor = FLinearColor(1.0f, 0.945f, 0.87f);

		if (Elevation >= -0.06f)
		{
			// Sweeps from -46 deg (Noon) smoothly down to -2 deg (Horizon) and slightly below for red afterglow
			const float ClampedElev = FMath::Clamp(Elevation, 0.f, 1.f);
			SunPitch = (Elevation >= 0.f) ? -FMath::Lerp(2.f, 46.f, ClampedElev) : FMath::Lerp(0.f, 4.f, -Elevation / 0.06f);

			// Keep strong warm raking sunlight during sunset (3.2) before fading out below horizon
			const float HorizonFade = FMath::SmoothStep(-0.06f, 0.06f, Elevation);
			SunIntensity = FMath::Lerp(3.2f, 4.6f, DayFactor) * HorizonFade;

			const FLinearColor NoonCol(1.0f, 0.945f, 0.87f);
			const FLinearColor GoldenCol(1.0f, 0.44f, 0.12f);
			const FLinearColor CrimsonCol(1.0f, 0.20f, 0.05f);
			const float LowHorizon = FMath::SmoothStep(0.18f, -0.02f, Elevation);
			const FLinearColor WarmSunsetCol = FMath::Lerp(GoldenCol, CrimsonCol, LowHorizon);
			SunColor = FMath::Lerp(NoonCol, WarmSunsetCol, SunsetFactor);
		}
		else
		{
			// Below horizon so SkyAtmosphere naturally transitions to dark night sky
			SunPitch = FMath::Lerp(4.f, 34.f, FMath::Clamp((-Elevation - 0.06f) / 0.94f, 0.f, 1.f));
			SunIntensity = 0.0f;
			SunColor = FLinearColor(1.0f, 0.20f, 0.05f);
		}

		SunActor->SetActorRotation(FRotator(SunPitch, SunYaw, 0.f));
		if (UDirectionalLightComponent* SunComp = Cast<UDirectionalLightComponent>(SunActor->GetLightComponent()))
		{
			SunComp->SetIntensity(SunIntensity);
			SunComp->SetLightColor(SunColor, true);
		}
	}

	if (ASkyLight* SkyActor = CachedSkyLight.Get())
	{
		if (USkyLightComponent* SkyComp = SkyActor->GetLightComponent())
		{
			// Day: 1.85 -> Sunset: ~1.05 warm amber-rose -> Deep Night: 0.05 cool dark indigo
			const float BaseSkyIntensity = FMath::Lerp(0.05f, 1.85f, FMath::SmoothStep(-0.32f, 0.38f, Elevation));
			const float SkyIntensity = FMath::Max(BaseSkyIntensity, SunsetFactor * 0.95f);
			SkyComp->SetIntensity(SkyIntensity);

			const FLinearColor DaySkyCol(1.0f, 1.0f, 1.0f);
			const FLinearColor SunsetSkyCol(1.0f, 0.56f, 0.34f);
			const FLinearColor NightSkyCol(0.32f, 0.45f, 0.78f);
			FLinearColor SkyCol = FMath::Lerp(DaySkyCol, NightSkyCol, NightFactor);
			SkyCol = FMath::Lerp(SkyCol, SunsetSkyCol, SunsetFactor * 0.85f);
			SkyComp->SetLightColor(SkyCol);
		}
	}

	if (AExponentialHeightFog* FogActor = CachedHeightFog.Get())
	{
		if (UExponentialHeightFogComponent* FogComp = FogActor->GetComponent())
		{
			const float FogDensity = FMath::Lerp(0.007f, 0.015f, NightFactor) + SunsetFactor * 0.004f;
			FogComp->SetFogDensity(FogDensity);

			const FLinearColor DayFogCol(0.0f, 0.0f, 0.0f);
			const FLinearColor SunsetFogCol(0.24f, 0.065f, 0.018f);
			const FLinearColor NightFogCol(0.003f, 0.006f, 0.014f);
			FLinearColor FogCol = FMath::Lerp(DayFogCol, NightFogCol, NightFactor);
			FogCol = FMath::Lerp(FogCol, SunsetFogCol, SunsetFactor * 0.9f);
			FogComp->SetFogInscatteringColor(FogCol);
		}
	}
}

void ATPSAOSGameState::TriggerCoreDestructionCinematic(ETeamType InDestroyedTeam, ETeamType InWinningTeam, const FVector& InCoreLoc, const FVector& InImpactLoc)
{
	if (!HasAuthority() || bEndCinematicActive)
	{
		return;
	}

	DestroyedCoreTeam = InDestroyedTeam;
	WinningTeam = InWinningTeam;
	DestroyedCoreLocation = InCoreLoc;
	LastCoreImpactLocation = InImpactLoc.IsNearlyZero() ? (InCoreLoc + FVector(0.f, 0.f, 160.f)) : InImpactLoc;
	EndCinematicStartServerTime = GetServerWorldTimeSeconds();
	MatchPhase = EMatchPhase::Ended;
	bEndCinematicActive = true;

	StartLocalEndCinematic();
}

float ATPSAOSGameState::GetEndCinematicElapsed() const
{
	if (!bEndCinematicActive)
	{
		return 0.f;
	}
	return FMath::Max(0.f, GetServerWorldTimeSeconds() - EndCinematicStartServerTime);
}

bool ATPSAOSGameState::IsEndCinematicResultReady() const
{
	if (MatchPhase != EMatchPhase::Ended)
	{
		return false;
	}
	if (!bEndCinematicActive)
	{
		return true;
	}
	return GetEndCinematicElapsed() >= ResultUIDelay;
}

void ATPSAOSGameState::OnRep_EndCinematic()
{
	if (bEndCinematicActive && !bLocalCinematicStarted)
	{
		StartLocalEndCinematic();
	}
}

void ATPSAOSGameState::DuckAmbientAudio(float VolumeScale)
{
	UWorld* World = GetWorld();
	if (World == nullptr || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	for (TActorIterator<AAmbientSound> It(World); It; ++It)
	{
		if (AAmbientSound* Amb = *It)
		{
			if (UAudioComponent* AC = Amb->GetAudioComponent())
			{
				AC->SetVolumeMultiplier(FMath::Clamp(VolumeScale, 0.01f, 1.0f));
			}
		}
	}
}

void ATPSAOSGameState::StartLocalEndCinematic()
{
	UWorld* World = GetWorld();
	if (World == nullptr || bLocalCinematicStarted)
	{
		return;
	}
	bLocalCinematicStarted = true;
	bSilenceTriggered = false;
	bExplosionTriggered = false;
	bFullInversionCompleted = false;
	NextOverloadPulseTime = 0.5f;
	CurrentWaveRadius = 0.f;
	CurrentFullScreenBlend = 0.f;

	// 1) Force-reset ALL players (NVG OFF, ADS OFF, PP cleared, firing/movement stopped)
	for (TActorIterator<ATPS_Player> It(World); It; ++It)
	{
		if (ATPS_Player* Pl = *It)
		{
			Pl->ForceResetForEndCinematic();
		}
	}

	if (World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	// 2) Duck existing ambient combat audio & disable AllyOutline PPV so inversion wave renders cleanly
	DuckAmbientAudio(0.15f);
	if (AllyOutlinePPV.IsValid())
	{
		AllyOutlinePPV->BlendWeight = 0.f;
	}
	if (NVGThermalPPV.IsValid())
	{
		NVGThermalPPV->BlendWeight = 0.f;
	}

	// 3) Compute unobstructed heroic cinematic camera framing for Blue or Red Core
	const FVector CoreLoc(DestroyedCoreLocation);
	const FVector ImpactLoc(LastCoreImpactLocation);
	CinematicCamTargetLoc = CoreLoc + FVector(0.f, 0.f, 180.f);

	// Approach from the open inner battlefield toward the core plaza
	const FVector InwardDir = (DestroyedCoreTeam == ETeamType::Red)
		? FVector(-1.f, -1.f, 0.f).GetSafeNormal()
		: FVector(1.f, 1.f, 0.f).GetSafeNormal();
	FVector DesiredCamLoc = CoreLoc + InwardDir * 1450.f + FVector(0.f, 0.f, 640.f);

	// Occlusion guard: ensure direct line of sight from camera to core
	FCollisionQueryParams LOSParams;
	for (TActorIterator<AProductionCore> It(World); It; ++It)
	{
		LOSParams.AddIgnoredActor(*It);
	}
	FHitResult LOSHit;
	if (World->LineTraceSingleByChannel(LOSHit, CinematicCamTargetLoc, DesiredCamLoc, ECC_Visibility, LOSParams))
	{
		DesiredCamLoc = FMath::Lerp(CinematicCamTargetLoc, LOSHit.ImpactPoint, 0.85f) + FVector(0.f, 0.f, 80.f);
	}
	CinematicCamStartLoc = DesiredCamLoc;
	const FRotator LookRot = (CinematicCamTargetLoc - CinematicCamStartLoc).Rotation();

	// 4) Spawn local non-replicated ACameraActor & attach M_PP_CoreInversionWave MID
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	EndCinematicCamera = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), CinematicCamStartLoc, LookRot, SP);
	if (EndCinematicCamera != nullptr)
	{
		EndCinematicCamera->SetReplicates(false);
		if (UCameraComponent* CamComp = EndCinematicCamera->GetCameraComponent())
		{
			CamComp->SetFieldOfView(72.f);
			CamComp->PostProcessBlendWeight = 1.0f;

			if (UMaterialInterface* BasePP = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/PostProcess/M_PP_CoreInversionWave.M_PP_CoreInversionWave")))
			{
				InversionWaveMID = UMaterialInstanceDynamic::Create(BasePP, this);
				if (InversionWaveMID != nullptr)
				{
					InversionWaveMID->SetVectorParameterValue(TEXT("ImpactWorldPosition"), FLinearColor(ImpactLoc.X, ImpactLoc.Y, ImpactLoc.Z, 1.f));
					InversionWaveMID->SetScalarParameterValue(TEXT("WaveRadius"), 0.f);
					InversionWaveMID->SetScalarParameterValue(TEXT("EdgeWidth"), 240.f);
					InversionWaveMID->SetScalarParameterValue(TEXT("InversionIntensity"), 1.0f);
					InversionWaveMID->SetScalarParameterValue(TEXT("EdgeIntensity"), 2.2f);
					InversionWaveMID->SetScalarParameterValue(TEXT("DistortionIntensity"), 0.015f);
					InversionWaveMID->SetScalarParameterValue(TEXT("FullScreenBlend"), 0.f);
					InversionWaveMID->SetScalarParameterValue(TEXT("WaveDuration"), WaveExpandDuration);

					CamComp->PostProcessSettings.WeightedBlendables.Array.Reset();
					CamComp->PostProcessSettings.AddBlendable(InversionWaveMID, 1.0f);

					// Also attach to a top-priority unbound PostProcessVolume so color inversion ALWAYS renders even mid-blend
					if (APostProcessVolume* InvPPV = World->SpawnActor<APostProcessVolume>(APostProcessVolume::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SP))
					{
						InvPPV->SetReplicates(false);
						InvPPV->bUnbound = true;
						InvPPV->Priority = 999.f;
						InvPPV->BlendWeight = 1.0f;
						InvPPV->Settings.WeightedBlendables.Array.Add(FWeightedBlendable(1.0f, InversionWaveMID));
					}
				}
			}
		}
	}

	// 5) Lock input & smoothly blend EVERY local PlayerController (alive, dead, or spectating) to the cinematic camera
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get())
		{
			if (!PC->IsLocalController())
			{
				continue;
			}
			PC->SetIgnoreMoveInput(true);
			PC->SetIgnoreLookInput(true);
			if (EndCinematicCamera != nullptr)
			{
				PC->SetViewTargetWithBlend(EndCinematicCamera, CameraBlendDuration, VTBlend_Cubic, 2.0f, true);
			}
		}
	}

	// 6) Energy overload hum during camera transition
	TPSAOSFeel::PlaySound3D(World, TEXT("/Game/Fab/SoulCity/Sound/Cue/AmbientNonLooping/MetalPanel_Vibrate_Cue.MetalPanel_Vibrate_Cue"), CoreLoc, ETPSAudioRange::BossGlobal, 0.90f, 0.72f, 0.78f);
	TPSAOSFeel::PlaySound3D(World, TEXT("/Game/Asset/StarterContent/Audio/Steam01.Steam01"), CoreLoc, ETPSAudioRange::BossGlobal, 0.75f, 0.65f, 0.72f);
}

void ATPSAOSGameState::TickEndCinematic(float DeltaTime)
{
	UWorld* World = GetWorld();
	if (World == nullptr || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	const float T = GetEndCinematicElapsed();
	const FVector CoreLoc(DestroyedCoreLocation);
	const FVector ImpactLoc(LastCoreImpactLocation);

	// Keep all local players locked & NVG off in case of late replication
	for (TActorIterator<ATPS_Player> It(World); It; ++It)
	{
		if (ATPS_Player* Pl = *It)
		{
			if (Pl->IsNightVisionActive() || Pl->IsAiming())
			{
				Pl->ForceResetForEndCinematic();
			}
		}
	}

	// Find destroyed core reference (actor kept alive!)
	AProductionCore* TargetCore = nullptr;
	for (TActorIterator<AProductionCore> It(World); It; ++It)
	{
		if (AProductionCore* Core = *It)
		{
			if (Core->Team == DestroyedCoreTeam)
			{
				TargetCore = Core;
				break;
			}
		}
	}

	// 1) Slow cinematic dolly-in toward the core + explosion camera shake
	if (EndCinematicCamera != nullptr)
	{
		const float DollyAlpha = FMath::Clamp(T / FMath::Max(0.1f, ResultUIDelay + 1.2f), 0.f, 1.f);
		const FVector ApproachDir = (CinematicCamTargetLoc - CinematicCamStartLoc).GetSafeNormal();
		FVector CamPos = CinematicCamStartLoc + ApproachDir * (240.f * DollyAlpha);
		FRotator CamRot = (CinematicCamTargetLoc - CamPos).Rotation();

		if (CinematicShakeRemaining > 0.f)
		{
			CinematicShakeRemaining = FMath::Max(0.f, CinematicShakeRemaining - DeltaTime);
			const float Decay = FMath::Square(CinematicShakeRemaining / FMath::Max(0.05f, CinematicShakeDuration));
			const float Osc = T * 42.f;
			CamPos.Y += FMath::Sin(Osc * 1.17f) * 28.f * Decay;
			CamPos.Z += FMath::Cos(Osc * 1.53f) * 34.f * Decay;
			CamRot.Pitch += FMath::Sin(Osc * 1.31f) * 3.8f * Decay;
			CamRot.Yaw += FMath::Cos(Osc * 0.93f) * 3.0f * Decay;
			CamRot.Roll += FMath::Sin(Osc * 1.67f) * 4.2f * Decay;
		}
		EndCinematicCamera->SetActorLocationAndRotation(CamPos, CamRot);
	}

	// 2) 0.5s .. 1.4s: Core destabilization overload pulses
	if (T >= NextOverloadPulseTime && T < (CoreExplosionDelay - 0.2f))
	{
		NextOverloadPulseTime += 0.24f;
		const float OverloadFrac = FMath::Clamp((T - 0.5f) / FMath::Max(0.2f, CoreExplosionDelay - 0.7f), 0.2f, 1.2f);
		if (TargetCore != nullptr)
		{
			TargetCore->TriggerCinematicOverloadVisual(OverloadFrac, ImpactLoc);
		}
		// Escalating pre-detonation micro-tremor & rising pitch overload crackle
		CinematicShakeDuration = 0.22f;
		CinematicShakeRemaining = 0.12f * FMath::Clamp(OverloadFrac, 0.35f, 1.0f);
		const float SparkPitch = FMath::Lerp(0.85f, 1.32f, FMath::Clamp(OverloadFrac, 0.f, 1.f));
		TPSAOSFeel::PlaySound3D(World, TEXT("/Game/Asset/StarterContent/Audio/Fire_Sparks01.Fire_Sparks01"), ImpactLoc, ETPSAudioRange::BossGlobal, 0.82f, SparkPitch, SparkPitch + 0.08f);
		TPSAOSFeel::PlaySound3D(World, TEXT("/Game/Fab/SoulCity/Sound/Cue/AmbientNonLooping/MetalPanel_Vibrate_Cue.MetalPanel_Vibrate_Cue"), CoreLoc, ETPSAudioRange::BossGlobal, 0.45f * OverloadFrac, SparkPitch * 0.85f, SparkPitch * 0.92f);
	}

	// 3) 1.4s .. 1.6s: Brief pre-explosion dramatic silence
	if (!bSilenceTriggered && T >= (CoreExplosionDelay - 0.2f) && T < CoreExplosionDelay)
	{
		bSilenceTriggered = true;
		DuckAmbientAudio(0.02f);
	}

	// 4) 1.6s: Core Explosion + Camera Shake + Begin Color-Inversion Shockwave
	if (!bExplosionTriggered && T >= CoreExplosionDelay)
	{
		bExplosionTriggered = true;
		CinematicShakeDuration = 0.78f;
		CinematicShakeRemaining = CinematicShakeDuration;

		if (TargetCore != nullptr)
		{
			TargetCore->TriggerCinematicExplosionVisual();
		}
		else
		{
			TPSAOSFeel::PlayStructureExplosion(World, CoreLoc, true);
		}
		// Secondary impact blast right at the killing blow location + layered shockwave audio
		TPSAOSFeel::SpawnNiagara(World, TEXT("/Game/Fire_EXP_Vol01_Free/Niagara/EXP/NS_Sub_EXP_Mid_002_02.NS_Sub_EXP_Mid_002_02"), ImpactLoc, FRotator::ZeroRotator, FVector(1.85f));
		TPSAOSFeel::PlaySound2D(World, TEXT("/Game/Asset/StarterContent/Audio/Steam01.Steam01"), 0.88f, 0.40f, 0.44f);
		TPSAOSFeel::PlaySound2D(World, TEXT("/Game/Asset/StarterContent/Audio/Explosion01.Explosion01"), 0.96f, 0.50f, 0.56f);
		TPSAOSFeel::PlaySound2D(World, TEXT("/Game/Audio/Intro/S_Intro_VSImpact.S_Intro_VSImpact"), 0.78f, 0.54f, 0.60f);
	}

	// 5) 1.6s .. 3.8s: World-space expanding color-inversion wave (persistent interior inversion)
	if (bExplosionTriggered && InversionWaveMID != nullptr)
	{
		const float WaveElapsed = FMath::Max(0.f, T - CoreExplosionDelay);
		const float Alpha = FMath::Clamp(WaveElapsed / FMath::Max(0.2f, WaveExpandDuration), 0.f, 1.f);
		// Slow dramatic start around ImpactWorldPosition, then surges outward to swallow the arena
		const float RadiusCurve = FMath::Lerp(Alpha * 0.22f, FMath::Pow(Alpha, 2.2f), Alpha);
		CurrentWaveRadius = RadiusCurve * WaveMaxRadius;
		// Smoothly engulf skybox & distant pixels during the final 25% of expansion
		CurrentFullScreenBlend = FMath::SmoothStep(0.75f, 1.0f, Alpha);

		InversionWaveMID->SetVectorParameterValue(TEXT("ImpactWorldPosition"), FLinearColor(ImpactLoc.X, ImpactLoc.Y, ImpactLoc.Z, 1.f));
		InversionWaveMID->SetScalarParameterValue(TEXT("WaveRadius"), CurrentWaveRadius);
		InversionWaveMID->SetScalarParameterValue(TEXT("FullScreenBlend"), CurrentFullScreenBlend);
	}

	// 6) 3.8s: Full-screen inversion complete -> crisp finish chime (HUD then reveals VICTORY/DEFEAT)
	if (!bFullInversionCompleted && T >= ResultUIDelay)
	{
		bFullInversionCompleted = true;
		CurrentFullScreenBlend = 1.0f;
		if (InversionWaveMID != nullptr)
		{
			InversionWaveMID->SetScalarParameterValue(TEXT("WaveRadius"), WaveMaxRadius);
			InversionWaveMID->SetScalarParameterValue(TEXT("FullScreenBlend"), 1.0f);
		}
		TPSAOSFeel::PlaySound2D(World, TEXT("/Game/Asset/StarterContent/Audio/Light02.Light02"), 0.65f, 0.72f, 0.76f);
	}
}

// ============================================================================
// Pre-Battle Introduction Cinematic & Seamless TPS Camera Handoff
// ============================================================================

float ATPSAOSGameState::GetPreBattleIntroElapsed() const
{
	if (IntroStartServerTime < 0.f)
	{
		return -1.f;
	}
	return FMath::Max(0.f, GetServerWorldTimeSeconds() - IntroStartServerTime);
}

float ATPSAOSGameState::GetHudIntroAlpha() const
{
	if (IsPreBattleIntroActive())
	{
		return 0.f;
	}
	if (IntroStartServerTime < 0.f)
	{
		return 1.f;
	}
	const float Elapsed = GetPreBattleIntroElapsed();
	return FMath::Clamp((Elapsed - IntroTiming.BattleStartTime) / FMath::Max(0.15f, IntroTiming.HudFadeEnd - IntroTiming.BattleStartTime), 0.f, 1.f);
}

void ATPSAOSGameState::EnsurePreBattleIntroWidget()
{
	UWorld* World = GetWorld();
	if (World == nullptr || World->GetNetMode() == NM_DedicatedServer || PreBattleIntroWidget != nullptr)
	{
		return;
	}

	APlayerController* LocalPC = World->GetFirstPlayerController();
	if (LocalPC == nullptr || !LocalPC->IsLocalController())
	{
		return;
	}

	PreBattleIntroWidget = CreateWidget<UPreBattleIntroWidget>(LocalPC, UPreBattleIntroWidget::StaticClass());
	if (PreBattleIntroWidget != nullptr)
	{
		PreBattleIntroWidget->AddToViewport(120);
	}
}

void ATPSAOSGameState::UpdatePreBattleIntroCamera(float DeltaTime, float IntroElapsed)
{
	UWorld* World = GetWorld();
	if (World == nullptr || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	APlayerController* LocalPC = World->GetFirstPlayerController();
	if (LocalPC == nullptr || !LocalPC->IsLocalController())
	{
		return;
	}

	ATPS_Player* LocalPlayer = Cast<ATPS_Player>(LocalPC->GetPawn());
	if (LocalPlayer == nullptr)
	{
		return;
	}

	// Ensure intro camera actor exists
	if (IntroCinematicCamera == nullptr)
	{
		const FVector PlayerLoc = LocalPlayer->GetActorLocation();
		const FVector Fwd = LocalPlayer->GetActorForwardVector();
		const FVector Right = LocalPlayer->GetActorRightVector();

		// Front-quarter cinematic squad framing showing self + squadmate + team base & battlefield
		const FVector TraceStart = PlayerLoc + FVector(0.f, 0.f, 85.f);
		FVector DesiredCamLoc = PlayerLoc + Fwd * 340.f + Right * 165.f + FVector(0.f, 0.f, 108.f);

		// Collision safety probe so intro camera never clips inside a wall, pillar, or prop
		FHitResult Hit;
		FCollisionQueryParams QueryParams;
		QueryParams.AddIgnoredActor(LocalPlayer);
		if (World->LineTraceSingleByChannel(Hit, TraceStart, DesiredCamLoc, ECC_Camera, QueryParams))
		{
			DesiredCamLoc = Hit.ImpactPoint - (DesiredCamLoc - TraceStart).GetSafeNormal() * 32.f;
		}

		const FVector LookTarget = PlayerLoc + Right * 36.f + FVector(0.f, 0.f, 78.f);
		IntroCamStartLoc = DesiredCamLoc;
		IntroCamStartRot = UKismetMathLibrary::FindLookAtRotation(DesiredCamLoc, LookTarget);
		IntroCamStartFOV = 66.f;

		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		IntroCinematicCamera = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), IntroCamStartLoc, IntroCamStartRot, SpawnParams);
		if (IntroCinematicCamera != nullptr && IntroCinematicCamera->GetCameraComponent() != nullptr)
		{
			IntroCinematicCamera->GetCameraComponent()->bConstrainAspectRatio = false;
			IntroCinematicCamera->GetCameraComponent()->SetFieldOfView(IntroCamStartFOV);
		}

		// Lock control rotation to match player's facing direction toward battlefield center
		LocalPC->SetControlRotation(LocalPlayer->GetActorRotation());
	}

	if (IntroCinematicCamera == nullptr)
	{
		return;
	}

	// Phase 01~04: Hold dramatic squad shot with subtle organic drift
	if (IntroElapsed < IntroTiming.WeaponRaiseStart)
	{
		if (!bLocalIntroCameraActive)
		{
			bLocalIntroCameraActive = true;
			LocalPC->SetViewTarget(IntroCinematicCamera);
		}
		const float DriftT = FMath::Max(0.f, IntroElapsed);
		const FVector Right = LocalPlayer->GetActorRightVector();
		const FVector CurLoc = IntroCamStartLoc + Right * (FMath::Sin(DriftT * 0.45f) * 16.f);
		const FVector LookTarget = LocalPlayer->GetActorLocation() + Right * 36.f + FVector(0.f, 0.f, 78.f);
		IntroCinematicCamera->SetActorLocationAndRotation(CurLoc, UKismetMathLibrary::FindLookAtRotation(CurLoc, LookTarget));
		return;
	}

	// Phase 05~06: Smoothly interpolate from Intro Cinematic Camera into EXACT TPS Camera transform (1.45s blend)
	constexpr float BlendDuration = 1.45f;
	const float BlendAlpha = FMath::Clamp((IntroElapsed - IntroTiming.WeaponRaiseStart) / BlendDuration, 0.f, 1.f);

	if (BlendAlpha < 1.f && bLocalIntroCameraActive)
	{
		// Keep player control rotation aligned facing forward during blend so handoff has zero snap
		LocalPC->SetControlRotation(LocalPlayer->GetActorRotation());

		FVector TPSLoc = LocalPlayer->GetActorLocation() - LocalPlayer->GetActorForwardVector() * 320.f + FVector(0.f, 0.f, 110.f);
		FRotator TPSRot = LocalPlayer->GetActorRotation();
		float TPSFOV = LocalPlayer->GetBaseFOV();
		if (const UCameraComponent* TPSCam = LocalPlayer->GetCameraComp())
		{
			TPSLoc = TPSCam->GetComponentLocation();
			TPSRot = TPSCam->GetComponentRotation();
		}

		const float Eased = FMath::InterpEaseInOut(0.f, 1.f, BlendAlpha, 2.5f);
		const FVector CurLoc = FMath::Lerp(IntroCamStartLoc, TPSLoc, Eased);
		const FQuat CurQuat = FQuat::Slerp(IntroCamStartRot.Quaternion(), TPSRot.Quaternion(), Eased);
		const float CurFOV = FMath::Lerp(IntroCamStartFOV, TPSFOV, Eased);

		IntroCinematicCamera->SetActorLocationAndRotation(CurLoc, CurQuat.Rotator());
		if (IntroCinematicCamera->GetCameraComponent() != nullptr)
		{
			IntroCinematicCamera->GetCameraComponent()->SetFieldOfView(CurFOV);
		}
	}
	else if (bLocalIntroCameraActive)
	{
		// Seamless zero-pop handoff back to player's TPS SpringArm camera
		bLocalIntroCameraActive = false;
		LocalPC->SetViewTarget(LocalPlayer);
		IntroCinematicCamera->Destroy();
		IntroCinematicCamera = nullptr;
	}
}

void ATPSAOSGameState::TickPreBattleIntro(float DeltaTime)
{
	UWorld* World = GetWorld();
	if (World == nullptr || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	const bool bLoading = (MatchPhase == EMatchPhase::Loading);
	const float IntroElapsed = GetPreBattleIntroElapsed();

	// Late-joiner safety: if match is already well into InProgress, skip intro cleanly
	if (!IsPreBattleIntroActive() && (IntroStartServerTime < 0.f || IntroElapsed > IntroTiming.HudFadeEnd + 0.45f))
	{
		CleanupPreBattleIntro();
		bLocalIntroFinished = true;
		return;
	}

	EnsurePreBattleIntroWidget();

	// Ensure GameOnly input mode & mouse hidden for BattleGround
	if (APlayerController* LocalPC = World->GetFirstPlayerController())
	{
		if (LocalPC->IsLocalController() && LocalPC->bShowMouseCursor)
		{
			LocalPC->bShowMouseCursor = false;
			FInputModeGameOnly GameModeInput;
			LocalPC->SetInputMode(GameModeInput);
		}
	}

	// Play pre-battle low ambient tension pulse once noise begins clearing
	if (!bLoading && IntroElapsed >= 0.05f && !bIntroAmbientPlayed)
	{
		bIntroAmbientPlayed = true;
		if (USoundBase* AmbSfx = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Intro/S_Intro_AmbientPulse.S_Intro_AmbientPulse")))
		{
			UGameplayStatics::PlaySound2D(this, AmbSfx, 0.58f);
		}
	}

	UpdatePreBattleIntroCamera(DeltaTime, IntroElapsed);

	if (PreBattleIntroWidget != nullptr)
	{
		int32 LocalPlayerId = -1;
		if (const APlayerController* LocalPC = World->GetFirstPlayerController())
		{
			if (const APlayerState* LocalPS = LocalPC->PlayerState)
			{
				LocalPlayerId = LocalPS->GetPlayerId();
			}
		}
		PreBattleIntroWidget->SyncWithGameState(IntroElapsed, IntroTiming, IntroRoster, BattlegroundDisplayName, LocalPlayerId, bLoading);
	}
}

void ATPSAOSGameState::CleanupPreBattleIntro()
{
	if (PreBattleIntroWidget != nullptr)
	{
		PreBattleIntroWidget->RemoveFromParent();
		PreBattleIntroWidget = nullptr;
	}
	if (IntroCinematicCamera != nullptr)
	{
		if (UWorld* World = GetWorld())
		{
			if (APlayerController* LocalPC = World->GetFirstPlayerController())
			{
				if (APawn* Pawn = LocalPC->GetPawn())
				{
					LocalPC->SetViewTarget(Pawn);
				}
			}
		}
		IntroCinematicCamera->Destroy();
		IntroCinematicCamera = nullptr;
	}
	bLocalIntroCameraActive = false;
}

// ============================================================================
// Team-Relative Allied Teammate Blue Outline (CustomDepth Stencil = 1)
// ============================================================================

void ATPSAOSGameState::SetupAllyOutlinePostProcess()
{
	UWorld* World = GetWorld();
	if (World == nullptr || World->GetNetMode() == NM_DedicatedServer || AllyOutlinePPV.IsValid())
	{
		return;
	}

	UMaterialInterface* OutlineMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/PostProcess/M_PP_AllyOutline.M_PP_AllyOutline"));
	if (OutlineMat == nullptr)
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	APostProcessVolume* PPV = World->SpawnActor<APostProcessVolume>(APostProcessVolume::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (PPV != nullptr)
	{
		PPV->bUnbound = true;
		PPV->Priority = 5.0f;
		PPV->BlendWeight = 1.0f;
		PPV->Settings.WeightedBlendables.Array.Add(FWeightedBlendable(1.0f, OutlineMat));
		AllyOutlinePPV = PPV;
	}
}

void ATPSAOSGameState::UpdateAllyOutlineStencils(float DeltaTime)
{
	UWorld* World = GetWorld();
	if (World == nullptr || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	AllyOutlineUpdateTimer -= DeltaTime;
	if (AllyOutlineUpdateTimer > 0.f)
	{
		return;
	}
	AllyOutlineUpdateTimer = 0.20f; // 5 Hz lightweight local update

	if (!AllyOutlinePPV.IsValid())
	{
		SetupAllyOutlinePostProcess();
	}

	APlayerController* LocalPC = World->GetFirstPlayerController();
	ATPS_Player* LocalPawn = (LocalPC != nullptr) ? Cast<ATPS_Player>(LocalPC->GetPawn()) : nullptr;
	ETeamType LocalTeam = ETeamType::None;
	if (LocalPawn != nullptr)
	{
		LocalTeam = LocalPawn->GetTeam_Implementation();
	}
	else if (LocalPC != nullptr)
	{
		if (const ATPSAOSPlayerState* LocalPS = LocalPC->GetPlayerState<ATPSAOSPlayerState>())
		{
			LocalTeam = LocalPS->Team;
		}
	}

	for (TActorIterator<ATPS_Player> It(World); It; ++It)
	{
		ATPS_Player* Player = *It;
		if (Player == nullptr)
		{
			continue;
		}

		// Blue outline ONLY on OTHER living teammates of the local player's own team (reciprocal for both teams!)
		const bool bIsAlliedTeammate = !bEndCinematicActive
			&& (LocalTeam != ETeamType::None)
			&& (Player != LocalPawn)
			&& Player->IsAlive_Implementation()
			&& (Player->GetTeam_Implementation() == LocalTeam);

		const bool bIsLocalSelf = (Player == LocalPawn);
		const int32 DesiredStencil = bIsAlliedTeammate ? 50 : (bIsLocalSelf ? 10 : 1);

		// Dedicated Stencils: 50 = Allied Teammate, 10 = Local Self (excluded from bright thermal), 1 = Enemy Player
		if (USkeletalMeshComponent* BodyMesh = Player->GetMesh())
		{
			if (!BodyMesh->bRenderCustomDepth)
			{
				BodyMesh->SetRenderCustomDepth(true);
			}
			if (BodyMesh->CustomDepthStencilValue != DesiredStencil)
			{
				BodyMesh->SetCustomDepthStencilValue(DesiredStencil);
			}
		}
		TInlineComponentArray<UMeshComponent*> MeshComps;
		Player->GetComponents(MeshComps);
		for (UMeshComponent* Comp : MeshComps)
		{
			if (Comp != nullptr && Comp->bRenderCustomDepth && Comp->CustomDepthStencilValue != DesiredStencil)
			{
				Comp->SetCustomDepthStencilValue(DesiredStencil);
			}
		}
	}
}

// ============================================================================
// Hybrid Night Vision + FLIR Thermal Fusion (N Key / M_PP_NVGThermal)
// ============================================================================

void ATPSAOSGameState::SetupNVGThermalPostProcess()
{
	UWorld* World = GetWorld();
	if (World == nullptr || World->GetNetMode() == NM_DedicatedServer || NVGThermalPPV.IsValid())
	{
		return;
	}

	UMaterialInterface* ThermalPPMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/PostProcess/M_PP_NVGThermal.M_PP_NVGThermal"));
	if (ThermalPPMat == nullptr)
	{
		return;
	}

	NVGThermalMID = UMaterialInstanceDynamic::Create(ThermalPPMat, this);
	if (NVGThermalMID == nullptr)
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	APostProcessVolume* PPV = World->SpawnActor<APostProcessVolume>(APostProcessVolume::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	if (PPV != nullptr)
	{
		PPV->SetReplicates(false);
		PPV->bUnbound = true;
		PPV->Priority = 20.0f;
		PPV->BlendWeight = 0.0f;
		PPV->Settings.WeightedBlendables.Array.Add(FWeightedBlendable(1.0f, NVGThermalMID));
		NVGThermalPPV = PPV;
	}
}

void ATPSAOSGameState::UpdateNVGThermalVision(float DeltaTime)
{
	UWorld* World = GetWorld();
	if (World == nullptr || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	float NVGAlpha = 0.f;
	if (!bEndCinematicActive)
	{
		if (APlayerController* LocalPC = World->GetFirstPlayerController())
		{
			if (LocalPC->IsLocalController())
			{
				if (const ATPS_Player* LocalPawn = Cast<ATPS_Player>(LocalPC->GetPawn()))
				{
					NVGAlpha = LocalPawn->GetNightVisionAlpha();
				}
			}
		}
	}

	if (NVGAlpha > 0.005f)
	{
		if (!NVGThermalPPV.IsValid() || NVGThermalMID == nullptr)
		{
			SetupNVGThermalPostProcess();
		}
		if (NVGThermalPPV.IsValid() && NVGThermalMID != nullptr)
		{
			NVGThermalPPV->BlendWeight = 1.0f;
			NVGThermalMID->SetScalarParameterValue(TEXT("NVGAlpha"), NVGAlpha);
		}
	}
	else if (NVGThermalPPV.IsValid())
	{
		NVGThermalPPV->BlendWeight = 0.f;
	}
}

// ============================================================================
// Ambient Sky Fighter Jet Flybys (Client-Only Atmospheric Polish)
// ============================================================================

void ATPSAOSGameState::UpdateAmbientFighterJets(float DeltaTime)
{
	UWorld* World = GetWorld();
	if (World == nullptr || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	if (bEndCinematicActive || IsPreBattleIntroActive())
	{
		return;
	}

	if (NextAmbientJetTimer < 0.f)
	{
		// Exact 30-second periodic cadence from battle start
		NextAmbientJetTimer = 30.f;
		return;
	}

	NextAmbientJetTimer -= DeltaTime;
	if (NextAmbientJetTimer <= 0.f)
	{
		SpawnAmbientFighterJetFlyby();
		NextAmbientJetTimer = 30.f;
	}
}

void ATPSAOSGameState::SpawnAmbientFighterJetFlyby()
{
	UWorld* World = GetWorld();
	if (World == nullptr || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	// Random azimuth across the BattleGround sky
	const float HeadingRad = FMath::FRandRange(0.f, 2.f * PI);
	const FVector FlightDir(FMath::Cos(HeadingRad), FMath::Sin(HeadingRad), 0.f);
	const FVector LateralDir(-FlightDir.Y, FlightDir.X, 0.f);

	// High open-sky corridor sweeping over the arena, well clear of all walls/towers
	const float PassLateralOffset = FMath::FRandRange(-3600.f, 3600.f);
	const float StartEndDist = FMath::FRandRange(34000.f, 40000.f);
	const float CurveArcOffset = FMath::FRandRange(-4800.f, 4800.f);

	const FVector MidXY = LateralDir * PassLateralOffset;
	FVector StartPos = MidXY - FlightDir * StartEndDist + LateralDir * (CurveArcOffset * 0.45f);
	FVector ControlPos = MidXY - LateralDir * (CurveArcOffset * 0.55f);
	FVector EndPos = MidXY + FlightDir * StartEndDist + LateralDir * (CurveArcOffset * 0.45f);

	// Probe the entire flight path from high above so the jet NEVER clips any wall or skyscraper
	float MaxObstacleZ = 0.f;
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(AmbientJetClearance), false);
	for (int32 SampleIdx = 0; SampleIdx <= 8; ++SampleIdx)
	{
		const float T = static_cast<float>(SampleIdx) / 8.f;
		const float OneMinusT = 1.f - T;
		const FVector SampleXY = (OneMinusT * OneMinusT) * StartPos
			+ (2.f * OneMinusT * T) * ControlPos
			+ (T * T) * EndPos;

		FHitResult Hit;
		if (World->LineTraceSingleByChannel(
			Hit,
			FVector(SampleXY.X, SampleXY.Y, 35000.f),
			FVector(SampleXY.X, SampleXY.Y, -2000.f),
			ECC_Visibility,
			TraceParams))
		{
			MaxObstacleZ = FMath::Max(MaxObstacleZ, Hit.ImpactPoint.Z);
		}
	}

	const float SafeBaseAltitude = FMath::Max(9800.f, MaxObstacleZ + 3200.f);
	const float MidAltitude = SafeBaseAltitude + FMath::FRandRange(0.f, 2600.f);
	const float ClimbDelta = FMath::FRandRange(-300.f, 900.f);

	StartPos.Z = FMath::Max(SafeBaseAltitude, MidAltitude - ClimbDelta * 0.45f);
	ControlPos.Z = MidAltitude + FMath::FRandRange(0.f, 450.f);
	EndPos.Z = FMath::Max(SafeBaseAltitude, MidAltitude + ClimbDelta);

	const float FlightSpeed = FMath::FRandRange(6400.f, 8200.f);
	const float ApproxPathLen = FVector::Dist(StartPos, ControlPos) + FVector::Dist(ControlPos, EndPos);
	const float Duration = FMath::Clamp(ApproxPathLen / FlightSpeed, 8.5f, 13.5f);
	const float BaseScale = FMath::FRandRange(0.54f, 0.66f);
	const float ExtraBank = FMath::FRandRange(-14.f, 14.f);

	// Estimate current night factor so afterburners glow brighter at night
	const float SunElevation = FMath::Sin(TimeOfDayNormalized * 2.f * PI);
	const float NightFactor = FMath::Clamp(1.f - FMath::SmoothStep(-0.15f, 0.25f, SunElevation), 0.f, 1.f);

	// Pick formation: 45% solo, 35% 2-ship wingman pair, 20% 3-ship V-formation
	const float Roll = FMath::FRand();
	TArray<FVector> FormationOffsets;
	FormationOffsets.Add(FVector::ZeroVector);
	if (Roll > 0.45f)
	{
		FormationOffsets.Add(-FlightDir * 900.f + LateralDir * 860.f + FVector(0.f, 0.f, 150.f));
	}
	if (Roll > 0.80f)
	{
		FormationOffsets.Add(-FlightDir * 940.f - LateralDir * 860.f + FVector(0.f, 0.f, 180.f));
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	for (int32 i = 0; i < FormationOffsets.Num(); ++i)
	{
		const FVector& Offset = FormationOffsets[i];
		AAmbientFighterJet* Jet = World->SpawnActor<AAmbientFighterJet>(
			AAmbientFighterJet::StaticClass(),
			StartPos + Offset,
			FlightDir.Rotation(),
			SpawnParams);

		if (Jet != nullptr)
		{
			Jet->InitFlightPath(
				StartPos + Offset,
				ControlPos + Offset,
				EndPos + Offset,
				Duration,
				ExtraBank,
				BaseScale,
				(i == 0), // Leader plays Doppler flyby audio
				NightFactor);
		}
	}
}

bool ATPSAOSGameState::IsPlayerInFriendlySupplyZone(const ATPS_Player* Player) const
{
	if (Player == nullptr || GetWorld() == nullptr || !Player->IsAlive_Implementation())
	{
		return false;
	}
	const ETeamType PlayerTeam = Player->GetTeam_Implementation();
	if (PlayerTeam != ETeamType::Blue && PlayerTeam != ETeamType::Red)
	{
		return false;
	}
	for (TActorIterator<AProductionCore> It(GetWorld()); It; ++It)
	{
		const AProductionCore* Core = *It;
		if (Core != nullptr && Core->GetTeam_Implementation() == PlayerTeam)
		{
			if (Core->IsActorInSupplyZone(Player))
			{
				return true;
			}
		}
	}
	return false;
}
