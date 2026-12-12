#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TPSAOSTypes.h"
#include "PlayerMovementComp.generated.h"

class ACharacter;
class UCharacterMovementComponent;
class UPlayerStatComp;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMoveStateChanged, EPlayerMoveState, NewState);

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class MIDDLE_TEST_API UPlayerMovementComp : public UActorComponent
{
	GENERATED_BODY()

public:
	UPlayerMovementComp();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

public:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                           FActorComponentTickFunction* ThisTickFunction) override;

	/** Speed presets (cm/s) matching TPS AOS design doc */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Speed")
	float NormalSpeed = 650.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Speed")
	float SprintSpeed = 1000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Speed")
	float FiringSpeed = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Speed")
	float AimingSpeed = 450.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Speed")
	float CrouchSpeed = 320.f;

	/** Crouch settings */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Crouch")
	float CrouchCapsuleHalfHeight = 56.f;

	/** Slide settings */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Slide")
	float SlideInitialSpeed = 1300.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Slide")
	float SlideDuration = 0.65f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Slide")
	float SlideCooldown = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Slide")
	float SlideCapsuleHalfHeight = 52.f;

	/** Dash settings (2200 cm/s * 0.25s = 5.5m) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Dash")
	float DashSpeed = 2200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Dash")
	float DashDuration = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Dash")
	float BaseDashCooldown = 3.0f;

	/** Duration after firing during which FiringSpeed applies */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Speed")
	float FiringStateHoldTime = 0.35f;

	UPROPERTY(BlueprintAssignable, Category = "Movement|Events")
	FOnMoveStateChanged OnMoveStateChanged;

public:
	UFUNCTION(BlueprintCallable, Category = "Movement")
	void SetSprinting(bool bNewSprinting);

	UFUNCTION(BlueprintCallable, Category = "Movement")
	void SetCrouching(bool bNewCrouching);

	UFUNCTION(BlueprintCallable, Category = "Movement")
	void SetAiming(bool bNewAiming);

	UFUNCTION(BlueprintCallable, Category = "Movement")
	void NotifyFired();

	UFUNCTION(BlueprintCallable, Category = "Movement")
	void TryStartSlide();

	UFUNCTION(BlueprintCallable, Category = "Movement")
	void StopSlide();

	UFUNCTION(BlueprintCallable, Category = "Movement")
	void TryStartDash(FVector InputDirection);

	UFUNCTION(BlueprintCallable, Category = "Movement")
	void NotifyJumpPressed();

	UFUNCTION(BlueprintPure, Category = "Movement")
	EPlayerMoveState GetMoveState() const { return CurrentMoveState; }

	UFUNCTION(BlueprintPure, Category = "Movement")
	bool IsSliding() const { return CurrentMoveState == EPlayerMoveState::Sliding; }

	UFUNCTION(BlueprintPure, Category = "Movement")
	bool IsDashing() const { return CurrentMoveState == EPlayerMoveState::Dashing; }

	UFUNCTION(BlueprintPure, Category = "Movement")
	bool IsSprinting() const { return CurrentMoveState == EPlayerMoveState::Sprinting; }

	UFUNCTION(BlueprintPure, Category = "Movement")
	bool IsCrouching() const;

	UFUNCTION(BlueprintPure, Category = "Movement")
	float GetEffectiveDashCooldown() const;

	UFUNCTION(BlueprintPure, Category = "Movement")
	float GetDashCooldownRemaining() const;

	UFUNCTION(BlueprintPure, Category = "Movement")
	float GetDashCooldownRatio() const;

protected:
	UFUNCTION(Server, Reliable)
	void Server_SetSprinting(bool bNewSprinting);

	UFUNCTION(Server, Reliable)
	void Server_SetCrouching(bool bNewCrouching);

	UFUNCTION(Server, Reliable)
	void Server_StartSlide(FVector SlideDirection);

	UFUNCTION(Server, Reliable)
	void Server_StopSlide();

	UFUNCTION(Server, Reliable)
	void Server_StartDash(FVector DashDirection);

	void ApplySlideStart(const FVector& Direction);
	void ApplySlideEnd();
	void ApplyDashStart(const FVector& Direction);
	void ApplyDashEnd();
	void UpdateMovementStateAndSpeed();
	void SetMoveState(EPlayerMoveState NewState);

protected:
	UPROPERTY(ReplicatedUsing = OnRep_CurrentMoveState)
	EPlayerMoveState CurrentMoveState = EPlayerMoveState::Normal;

	UFUNCTION()
	void OnRep_CurrentMoveState();

	UPROPERTY(Replicated)
	bool bWantsSprint = false;

	UPROPERTY(Replicated)
	bool bWantsCrouch = false;

	bool bIsAiming = false;
	float LastFireTime = -10.f;
	float DefaultCapsuleHalfHeight = 96.f;
	float DefaultBrakingFrictionFactor = 2.f;

	float SlideTimeRemaining = 0.f;
	float NextSlideAllowedTime = 0.f;
	FVector ActiveSlideDirection = FVector::ForwardVector;

	float DashTimeRemaining = 0.f;
	UPROPERTY(Replicated)
	float NextDashAllowedTime = 0.f;
	FVector ActiveDashDirection = FVector::ForwardVector;

	UPROPERTY()
	ACharacter* OwnerCharacter = nullptr;

	UPROPERTY()
	UCharacterMovementComponent* CharMoveComp = nullptr;

	UPROPERTY()
	UPlayerStatComp* OwnerStatComp = nullptr;
};
