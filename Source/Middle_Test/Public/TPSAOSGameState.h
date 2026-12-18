#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "TPSAOSTypes.h"
#include "TPSAOSGameState.generated.h"

class ACameraActor;
class ADirectionalLight;
class ASkyLight;
class AExponentialHeightFog;
class UMaterialInstanceDynamic;
class UPreBattleIntroWidget;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMatchAnnouncement, const FText&, Message);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMatchPhaseChanged, EMatchPhase, NewPhase);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDayNightCycleCompleted, int32, NewCycleCount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnKillFeedReceived, const FKillFeedEvent&, KillEvent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnSpecialKillBroadcast, const FString&, KillerName, ETeamType, KillerTeam, ESpecialKillEvent, SpecialEvent);

UCLASS()
class MIDDLE_TEST_API ATPSAOSGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	ATPSAOSGameState();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

public:
	UPROPERTY(ReplicatedUsing = OnRep_MatchPhase, BlueprintReadOnly, Category = "Match")
	EMatchPhase MatchPhase = EMatchPhase::Waiting;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match")
	float MatchElapsedTime = 0.f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match")
	float MatchTimeLimit = 0.f; // 0 = no time limit

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match")
	ETeamType WinningTeam = ETeamType::None;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|Score")
	int32 BlueKills = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|Score")
	int32 RedKills = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|Structures")
	float BlueCoreHPRatio = 1.f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|Structures")
	float RedCoreHPRatio = 1.f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|Buff")
	float BlueWaveBuffRemaining = 0.f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|Buff")
	float RedWaveBuffRemaining = 0.f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|Boss")
	bool bIsBossActive = false;

	/** Lobby matchmaking / practice state */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|Lobby")
	bool bIsMatchmaking = false;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|Lobby")
	float MatchmakingElapsedTime = 0.f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|Lobby")
	float MatchmakingTimeout = 10.f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|Lobby")
	bool bIsPracticeMode = false;

	/** Real-time Day -> Night (2 min) -> Day (1 min) cycle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|DayNight")
	bool bEnableDayNightCycle = true;

	/** Duration of Day -> Sunset -> Nightfall (seconds, default 120s = 2 minutes) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|DayNight")
	float DayToNightDuration = 120.f;

	/** Duration of Night -> Dawn -> Day (seconds, default 60s = 1 minute) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|DayNight")
	float NightToDayDuration = 60.f;

	/** 0.0..0.5 = Day -> Sunset -> Nightfall (2m), 0.5..1.0 = Night -> Dawn -> Day (1m) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|DayNight")
	float TimeOfDayNormalized = 0.f;

	/** Number of full Day -> Night -> Day cycles completed this match */
	UPROPERTY(ReplicatedUsing = OnRep_DayNightCycleCount, BlueprintReadOnly, Category = "Match|DayNight")
	int32 DayNightCycleCount = 0;

	/** Fractional MaxHP increase applied to all monsters per completed day-night cycle (e.g. 0.12 = +12% per cycle) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|DayNight")
	float MonsterHPScalePerCycle = 0.12f;

	/** Fractional Attack Damage increase applied to all monsters per completed day-night cycle (e.g. 0.10 = +10% per cycle) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|DayNight")
	float MonsterAttackScalePerCycle = 0.10f;

	UFUNCTION(BlueprintPure, Category = "Match|DayNight")
	int32 GetDayNightCycleCount() const { return DayNightCycleCount; }

	UFUNCTION(BlueprintPure, Category = "Match|DayNight")
	float GetMonsterHPMultiplier() const { return 1.f + FMath::Max(0, DayNightCycleCount) * FMath::Max(0.f, MonsterHPScalePerCycle); }

	UFUNCTION(BlueprintPure, Category = "Match|DayNight")
	float GetMonsterAttackMultiplier() const { return 1.f + FMath::Max(0, DayNightCycleCount) * FMath::Max(0.f, MonsterAttackScalePerCycle); }

	UFUNCTION(BlueprintCallable, Category = "Match|DayNight")
	void AdvanceDayNightCycle(int32 CyclesToAdd = 1);

	UFUNCTION(BlueprintPure, Category = "Match|DayNight")
	bool IsNightTime() const;

	/** True when sunset deepens toward night and throughout night until dawn */
	UFUNCTION(BlueprintPure, Category = "Match|DayNight")
	bool IsNightVisionRecommended() const;

	UFUNCTION(BlueprintCallable, Category = "Match|DayNight")
	void SetTimeOfDayNormalized(float NewNormalizedTime);

	UPROPERTY(BlueprintAssignable, Category = "Match|Events")
	FOnMatchAnnouncement OnMatchAnnouncement;

	UPROPERTY(BlueprintAssignable, Category = "Match|Events")
	FOnMatchPhaseChanged OnMatchPhaseChanged;

	UPROPERTY(BlueprintAssignable, Category = "Match|Events")
	FOnDayNightCycleCompleted OnDayNightCycleCompleted;

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_BroadcastAnnouncement(const FText& Message);

	UFUNCTION(BlueprintPure, Category = "Match")
	bool HasActiveWaveBuff(ETeamType Team) const;

	UFUNCTION(BlueprintPure, Category = "Match")
	float GetRemainingMatchTime() const { return FMath::Max(0.f, MatchTimeLimit - MatchElapsedTime); }

protected:
	UFUNCTION()
	void OnRep_MatchPhase();

	UFUNCTION()
	void OnRep_DayNightCycleCount();

	void HandleDayNightCycleCompleted();
	void CacheDayNightActors();
	void UpdateDayNightLighting();

	TWeakObjectPtr<ADirectionalLight> CachedSunLight;
	TWeakObjectPtr<ASkyLight> CachedSkyLight;
	TWeakObjectPtr<AExponentialHeightFog> CachedHeightFog;

public:
	/** Match-End Core Destruction & Color-Inversion Cinematic (appended at end) */
	UPROPERTY(ReplicatedUsing = OnRep_EndCinematic, BlueprintReadOnly, Category = "Match|EndCinematic")
	bool bEndCinematicActive = false;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|EndCinematic")
	ETeamType DestroyedCoreTeam = ETeamType::None;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|EndCinematic")
	FVector_NetQuantize DestroyedCoreLocation = FVector::ZeroVector;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|EndCinematic")
	FVector_NetQuantize LastCoreImpactLocation = FVector::ZeroVector;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|EndCinematic")
	float EndCinematicStartServerTime = 0.f;

	/** Editable cinematic timeline timings (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|EndCinematic")
	float CameraBlendDuration = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|EndCinematic")
	float CoreExplosionDelay = 1.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|EndCinematic")
	float WaveExpandDuration = 2.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|EndCinematic")
	float WaveMaxRadius = 11500.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|EndCinematic")
	float ResultUIDelay = 3.8f;

	UFUNCTION(BlueprintCallable, Category = "Match|EndCinematic")
	void TriggerCoreDestructionCinematic(ETeamType InDestroyedTeam, ETeamType InWinningTeam, const FVector& InCoreLoc, const FVector& InImpactLoc);

	UFUNCTION(BlueprintPure, Category = "Match|EndCinematic")
	bool IsMatchEndedOrCinematic() const { return MatchPhase == EMatchPhase::Ended || bEndCinematicActive; }

	UFUNCTION(BlueprintPure, Category = "Match|EndCinematic")
	float GetEndCinematicElapsed() const;

	UFUNCTION(BlueprintPure, Category = "Match|EndCinematic")
	bool IsEndCinematicResultReady() const;

	UFUNCTION(BlueprintPure, Category = "Match|EndCinematic")
	float GetCurrentWaveRadius() const { return CurrentWaveRadius; }

	UFUNCTION(BlueprintPure, Category = "Match|EndCinematic")
	float GetCurrentFullScreenBlend() const { return CurrentFullScreenBlend; }

protected:
	UFUNCTION()
	void OnRep_EndCinematic();

	void StartLocalEndCinematic();
	void TickEndCinematic(float DeltaTime);
	void DuckAmbientAudio(float VolumeScale);

	UPROPERTY(Transient)
	ACameraActor* EndCinematicCamera = nullptr;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* InversionWaveMID = nullptr;

	bool bLocalCinematicStarted = false;
	bool bSilenceTriggered = false;
	bool bExplosionTriggered = false;
	bool bFullInversionCompleted = false;
	float NextOverloadPulseTime = 0.5f;
	float CurrentWaveRadius = 0.f;
	float CurrentFullScreenBlend = 0.f;
	FVector CinematicCamStartLoc = FVector::ZeroVector;
	FVector CinematicCamTargetLoc = FVector::ZeroVector;
	float CinematicShakeRemaining = 0.f;
	float CinematicShakeDuration = 0.55f;

public:
	/** Kill Feed & Special Kill Broadcast (appended at end) */
	UPROPERTY(BlueprintAssignable, Category = "Match|KillFeed")
	FOnKillFeedReceived OnKillFeedReceived;

	UPROPERTY(BlueprintAssignable, Category = "Match|KillFeed")
	FOnSpecialKillBroadcast OnSpecialKillBroadcast;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|KillFeed")
	float MultiKillWindowSeconds = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Match|KillFeed")
	int32 ShutdownStreakThreshold = 3;

	bool bFirstBloodClaimed = false;

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_BroadcastKillFeed(const FKillFeedEvent& Event);

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_BroadcastSpecialKill(const FString& KillerName, ETeamType KillerTeam, ESpecialKillEvent SpecialEvent);

public:
	/** Pre-Battle Introduction Cinematic & 2v2 Matchup Roster (appended at end) */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "Match|PreBattleIntro")
	FPreBattleIntroTiming IntroTiming;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|PreBattleIntro")
	float IntroStartServerTime = -1.f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|PreBattleIntro")
	TArray<FIntroPlayerProfile> IntroRoster;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match|PreBattleIntro")
	FString BattlegroundDisplayName = TEXT("SECTOR-09 // RUINED DISTRICT");

	UFUNCTION(BlueprintPure, Category = "Match|PreBattleIntro")
	bool IsPreBattleIntroActive() const
	{
		return MatchPhase == EMatchPhase::Loading
			|| MatchPhase == EMatchPhase::Introduction
			|| MatchPhase == EMatchPhase::Preparing
			|| MatchPhase == EMatchPhase::Countdown;
	}

	UFUNCTION(BlueprintPure, Category = "Match|PreBattleIntro")
	bool IsCombatDisabled() const
	{
		return MatchPhase != EMatchPhase::InProgress || bEndCinematicActive;
	}

	UFUNCTION(BlueprintPure, Category = "Match|PreBattleIntro")
	float GetPreBattleIntroElapsed() const;

	UFUNCTION(BlueprintPure, Category = "Match|PreBattleIntro")
	float GetHudIntroAlpha() const;

	UFUNCTION(BlueprintPure, Category = "Armory|SupplyZone")
	bool IsPlayerInFriendlySupplyZone(const class ATPS_Player* Player) const;

protected:
	void TickPreBattleIntro(float DeltaTime);
	void EnsurePreBattleIntroWidget();
	void UpdatePreBattleIntroCamera(float DeltaTime, float IntroElapsed);
	void CleanupPreBattleIntro();

	UPROPERTY(Transient)
	UPreBattleIntroWidget* PreBattleIntroWidget = nullptr;

	UPROPERTY(Transient)
	ACameraActor* IntroCinematicCamera = nullptr;

	bool bLocalIntroCameraActive = false;
	bool bLocalIntroFinished = false;
	bool bIntroAmbientPlayed = false;
	bool bIntroWeaponRaiseTriggered = false;
	bool bIntroCountdown3Played = false;
	bool bIntroCountdown2Played = false;
	bool bIntroCountdown1Played = false;
	bool bIntroBattleStartPlayed = false;
	FVector IntroCamStartLoc = FVector::ZeroVector;
	FRotator IntroCamStartRot = FRotator::ZeroRotator;
	float IntroCamStartFOV = 68.f;

	// Local-only allied teammate blue outline (CustomDepth Stencil = 1 + M_PP_AllyOutline)
	void SetupAllyOutlinePostProcess();
	void UpdateAllyOutlineStencils(float DeltaTime);
	TWeakObjectPtr<class APostProcessVolume> AllyOutlinePPV;
	float AllyOutlineUpdateTimer = 0.f;

	// Local-only NVG + Thermal Vision PostProcess (toggled with N key via M_PP_NVGThermal)
	void SetupNVGThermalPostProcess();
	void UpdateNVGThermalVision(float DeltaTime);
	TWeakObjectPtr<class APostProcessVolume> NVGThermalPPV;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* NVGThermalMID = nullptr;

	// Local-only ambient sky fighter jet flybys (pure atmosphere, zero gameplay impact)
	void UpdateAmbientFighterJets(float DeltaTime);
	void SpawnAmbientFighterJetFlyby();
	float NextAmbientJetTimer = -1.f;
};
