#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputActionValue.h"
#include "TPSAOSTypes.h"
#include "TeamInterface.h"
#include "TPS_Player.generated.h"

class ADirectionalLight;
class UInputMappingContext;
class UInputAction;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UPlayerMovementComp;
class UPlayerCombatComp;
class UPlayerStatComp;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnKillConfirmed, const FKillConfirmData&, ConfirmData);

UCLASS()
class MIDDLE_TEST_API ATPS_Player : public ACharacter, public ITeamInterface
{
	GENERATED_BODY()

public:
	ATPS_Player();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

public:
	virtual void Tick(float DeltaTime) override;
	virtual void PawnClientRestart() override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent,
	                         class AController* EventInstigator, AActor* DamageCauser) override;

	/** ITeamInterface */
	virtual ETeamType GetTeam_Implementation() const override { return Team; }
	virtual bool IsAlive_Implementation() const override;

	UFUNCTION(BlueprintCallable, Category = "Team")
	void SetTeam(ETeamType NewTeam);

	UFUNCTION(BlueprintCallable, Category = "Lifecycle")
	void RespawnAt(const FTransform& SpawnTransform);

	/** Lobby RPCs invoked from ULobbyWidget */
	UFUNCTION(Server, Reliable, BlueprintCallable, Category = "Match|Lobby")
	void Server_RequestStartMatchmaking();

	UFUNCTION(Server, Reliable, BlueprintCallable, Category = "Match|Lobby")
	void Server_RequestCancelMatchmaking();

	UFUNCTION(Server, Reliable, BlueprintCallable, Category = "Match|Lobby")
	void Server_RequestStartPractice();

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	class USpringArmComponent* springArm = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	class UCameraComponent* camera = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	class UStaticMeshComponent* sniperMesh = nullptr;

	/** Neutral buff visual aura effects (Red = Overload, Blue = Barrier) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|BuffEffects")
	UPointLightComponent* OverloadAuraLight = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|BuffEffects")
	UStaticMeshComponent* OverloadAuraRingMesh = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|BuffEffects")
	UPointLightComponent* BarrierAuraLight = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|BuffEffects")
	UStaticMeshComponent* BarrierAuraRingMesh = nullptr;

	/** Soft self-ambient fill light that smoothly fades in when entering dark/shadowed areas */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components|Lighting")
	UPointLightComponent* DarkZoneAmbientLight = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lighting|DarkZone")
	bool bEnableDarkZoneAmbientLight = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lighting|DarkZone")
	float DarkZoneLightMaxIntensity = 12.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lighting|DarkZone")
	float DarkZoneLightRadius = 560.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lighting|DarkZone")
	float DarkZoneFadeSpeed = 4.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lighting|DarkZone")
	FLinearColor DarkZoneLightColor = FLinearColor(0.84f, 0.91f, 1.0f);

	UPROPERTY(Transient)
	TWeakObjectPtr<ADirectionalLight> CachedSunLight;

	float DarkZoneProbeTimer = 0.f;
	float TargetDarknessFactor = 0.f;
	float CurrentDarknessFactor = 0.f;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* OverloadAuraMID = nullptr;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* BarrierAuraMID = nullptr;

	UPROPERTY(Transient)
	UStaticMeshComponent* ConsumableShieldMesh = nullptr;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* ConsumableShieldMID = nullptr;

	UPROPERTY(Transient)
	UStaticMeshComponent* ConsumableHealRingMesh = nullptr;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* ConsumableHealRingMID = nullptr;

	UPROPERTY(Transient)
	UStaticMeshComponent* ConsumableHealBaseRingMesh = nullptr;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* ConsumableHealBaseRingMID = nullptr;

	UPROPERTY(Transient)
	UStaticMeshComponent* ConsumableHealColumnMesh = nullptr;

	UPROPERTY(Transient)
	UStaticMeshComponent* ConsumableHealColumnInnerMesh = nullptr;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* ConsumableHealColumnMID = nullptr;

	float ConsumableRingBaseRadius = 100.f;
	float ConsumableBurstRemaining = 0.f;
	float MedkitVisualFade = 0.f;
	bool bConsumableBurstIsShield = false;

	UPROPERTY(EditAnywhere, Category = "Effect")
	class UParticleSystem* explosionEffect = nullptr;

	UPROPERTY(EditAnywhere, Category = "UI")
	TSubclassOf<class UUserWidget> crosshairUIWidget;

	UPROPERTY()
	UUserWidget* crosshairUI = nullptr;

	UPROPERTY(EditAnywhere, Category = "UI")
	TSubclassOf<class UUserWidget> sniperUIWidget;

	UPROPERTY()
	UUserWidget* sniperUI = nullptr;

	/** Enhanced Input assets (auto-loaded from /Game/Input/ by default) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputMappingContext* defaultMappingContext = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputMappingContext* mouseLookMappingContext = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* moveAction = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* lookAction = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* jumpAction = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* aimAction = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* shootAction = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* sprintAction = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* crouchAction = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* slideAction = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* dashAction = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* reloadAction = nullptr;

	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "Team")
	ETeamType Team = ETeamType::Blue;

	bool isAimming = false;
	float startFov = 90.f;
	float targetFov = 90.f;
	float timer = 0.15f;
	float timeAcc = 0.15f;

	/** Sprint & Dash acceleration camera feel (FOV boost + subtle pull-back + HUD speed lines driver) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|SprintEffect")
	float BaseFOV = 90.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|SprintEffect")
	float SprintFOVBoost = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|SprintEffect")
	float DashFOVBoost = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|SprintEffect")
	float FOVInterpSpeed = 7.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|SprintEffect")
	float BaseArmLength = 320.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|SprintEffect")
	float SprintArmLengthBoost = 12.f;

	/** Subtle tactical sprint camera bob & strafe roll tilt */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|SprintEffect")
	float SprintBobFrequency = 11.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|SprintEffect")
	float SprintBobAmplitudeZ = 2.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|SprintEffect")
	float SprintBobAmplitudeY = 1.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|SprintEffect")
	float MaxStrafeTiltDeg = 1.6f;

	/** Subtle lens post-process while sprinting / dashing (blend weight = 0 when idle/aiming) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|SprintEffect")
	float SprintVignetteIntensity = 0.62f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|SprintEffect")
	float DashVignetteIntensity = 0.72f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|SprintEffect")
	float SprintChromaticAberration = 0.30f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|SprintEffect")
	float DashChromaticAberration = 1.60f;

	UPROPERTY(BlueprintReadOnly, Category = "Camera|SprintEffect")
	float SprintEffectIntensity = 0.f;

	float SprintBobPhase = 0.f;
	float CurrentCameraRoll = 0.f;
	float DashLensPulse = 0.f;

	/** Tactical green Night Vision Goggles state (toggled with N key) */
	UPROPERTY(BlueprintReadOnly, Category = "Player|NightVision")
	bool bNightVisionActive = false;

	float NightVisionAlpha = 0.f;

	/** Damped seismic / explosion camera shake state */
	float CameraShakeTimeRemaining = 0.f;
	float CameraShakeDuration = 0.f;
	float CameraShakeIntensity = 0.f;
	float CameraShakeSeed = 0.f;

	FVector2D CachedMoveInput = FVector2D::ZeroVector;

protected:
	UFUNCTION()
	void HandlePlayerDied(AActor* Victim, AController* KillerController);

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_SetDeadVisuals(bool bDead);

	UFUNCTION()
	void HandleWeaponSwitched(int32 SlotIndex, const FWeaponData& WeaponData);

	void UpdateAimWidgets();
	void UpdateBuffAuraEffects(float DeltaTime);
	void UpdateDarkZoneAmbientLight(float DeltaTime);
	float ProbeLocalDarknessFactor();

public:
	void Move(const FInputActionValue& Value);
	void StopMove(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);

	void MoveForward(float AxisValue);
	void MoveRight(float AxisValue);
	void TurnAtRate(float AxisValue);
	void LookUpAtRate(float AxisValue);

	void Jump();
	void StartAimming();
	void StopAimming();
	void SetAimming(bool bNewAimming);
	void Shooting();
	void StopShooting();

	void StartSprinting();
	void StopSprinting();
	void StartCrouching();
	void StopCrouching();
	void StartSlide();
	void StopSlide();

	UFUNCTION(BlueprintCallable, Category = "Player|NightVision")
	void ToggleNightVision();

	UFUNCTION(BlueprintPure, Category = "Player|NightVision")
	bool IsNightVisionActive() const { return bNightVisionActive; }

	UFUNCTION(BlueprintPure, Category = "Player|NightVision")
	float GetNightVisionAlpha() const { return NightVisionAlpha; }

	UFUNCTION(BlueprintCallable, Category = "Player|Camera")
	void TriggerCameraShake(float Intensity, float Duration);
	void TriggerConsumableBurstVFX(bool bIsShield);
	void TriggerDash();
	void TriggerReload();
	void SelectWeaponSlot1();
	void SelectWeaponSlot2();
	void SelectWeaponSlot3();
	void SelectTraitFirepower();
	void SelectTraitMobility();
	void SelectTraitSurvival();

	UFUNCTION(BlueprintPure, Category = "Combat")
	bool IsAiming() const { return isAimming; }

	UFUNCTION(BlueprintPure, Category = "Camera|SprintEffect")
	float GetSprintEffectIntensity() const { return SprintEffectIntensity; }

	UFUNCTION(BlueprintPure, Category = "Lighting|DarkZone")
	float GetCurrentDarknessFactor() const { return CurrentDarknessFactor; }

	/*사용자 컴포넌트*/
public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UPlayerMovementComp* playerMovementComponent = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UPlayerCombatComp* playerCombatComponent = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UPlayerStatComp* playerStatComponent = nullptr;

	/* PUBG-style Q/E Lean (appended at end to preserve existing field offsets) */
public:
	void StartLeanLeft();
	void StopLeanLeft();
	void StartLeanRight();
	void StopLeanRight();

	UFUNCTION(Server, Unreliable)
	void Server_SetLeanTarget(float NewTargetLean);

	UFUNCTION(BlueprintPure, Category = "Player|Lean")
	float GetCurrentLeanAlpha() const { return CurrentLeanAlpha; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Player|Lean")
	float LeanCameraRollDeg = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Player|Lean")
	float LeanRightSocketOffsetY = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Player|Lean")
	float LeanLeftSocketOffsetY = -80.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Player|Lean")
	float LeanSocketDropZ = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Player|Lean")
	float LeanInterpSpeed = 12.0f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Player|Lean")
	float TargetLeanAlpha = 0.f;

	/* Combat feedback & directional damage indicator (appended at end) */
	UFUNCTION(Client, Unreliable)
	void Client_NotifyDamaged(float DamageAmount, FVector_NetQuantize AttackerLocation);

	float GetLastDamageTime() const { return LastDamageClientTime; }
	FVector GetLastDamageOrigin() const { return LastDamageOrigin; }
	float GetLastDamageStrength() const { return LastDamageStrength; }

	/** Force-reset NVG, ADS, special camera post-process, widgets, and combat input for Match-End Cinematic */
	UFUNCTION(BlueprintCallable, Category = "Match|EndCinematic")
	void ForceResetForEndCinematic();

	bool IsEndCinematicLocked() const;
	void ToggleArmory();
	void UpdatePreBattleIntroAnim(float DeltaTime);
	class USpringArmComponent* GetSpringArmComp() const { return springArm; }
	class UCameraComponent* GetCameraComp() const { return camera; }
	float GetBaseFOV() const { return BaseFOV; }

	UPROPERTY(Transient)
	class USkeletalMeshComponent* AssaultRifleMesh = nullptr;

	UPROPERTY(Transient)
	class UStaticMeshComponent* KnifeMesh = nullptr;

	/** Server-authoritative kill confirmation & death context (appended at end) */
	UPROPERTY(BlueprintAssignable, Category = "Combat|KillFeed")
	FOnKillConfirmed OnKillConfirmed;

	UFUNCTION(Client, Reliable)
	void Client_NotifyKillConfirmed(const FKillConfirmData& ConfirmData);

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_OnRagdollDeath(FVector_NetQuantize DeathImpulse, bool bHeadshotKill, bool bMeleeKill);

	void SetLastIncomingHitContext(EKillSourceType InSource, bool bInHeadshot, const FVector& InHitDir);
	EKillSourceType GetLastHitWeaponSource() const { return LastHitWeaponSource; }
	bool WasLastHitHeadshot() const { return bLastHitWasHeadshot; }
	FVector GetLastHitDirection() const { return LastHitDirection; }

private:
	float CurrentLeanAlpha = 0.f;
	bool bLeanLeftHeld = false;
	bool bLeanRightHeld = false;
	float FootstepDistAccum = 0.f;
	float LastDamageClientTime = -10.f;
	FVector LastDamageOrigin = FVector::ZeroVector;
	float LastDamageStrength = 0.f;
	EKillSourceType LastHitWeaponSource = EKillSourceType::Environment;
	bool bLastHitWasHeadshot = false;
	FVector LastHitDirection = FVector::ForwardVector;
	FVector DefaultMeshRelLoc = FVector(0.f, 0.f, -89.f);
	FRotator DefaultMeshRelRot = FRotator(0.f, -90.f, 0.f);

	// Pre-Battle Intro character animation state (RelaxedIdle -> WeaponRaise -> CombatReady)
	uint8 IntroAnimStage = 0; // 0=None, 1=RelaxedIdle, 2=WeaponRaise, 3=CombatReady
	float IntroWeaponRaiseEndTime = 0.f;
	TWeakObjectPtr<UClass> CachedIntroDefaultAnimClass;

	// 1-second respawn invulnerability window & visual blink feedback (non-UPROPERTY to keep BP serialization stable)
	float RespawnInvulnEndTime = -10.f;
	float RespawnBlinkRemaining = 0.f;
	// Custom Armory StaticMesh weapon (Tripo 3D weapons at 1:1 cm scale, non-UPROPERTY for BP stability)
	TWeakObjectPtr<class UStaticMeshComponent> ArmoryWeaponMesh;
};
