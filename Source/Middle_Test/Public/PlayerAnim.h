#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "TPSAOSTypes.h"
#include "PlayerAnim.generated.h"

UCLASS()
class MIDDLE_TEST_API UPlayerAnim : public UAnimInstance
{
	GENERATED_BODY()
	
public:
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "PlayerAnimation")
	float Speed = 0.f;
	
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "PlayerAnimation")
	float Direction = 0.f;
	
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "PlayerAnimation")
	bool isAir = false;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "PlayerAnimation")
	bool bIsSprinting = false;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "PlayerAnimation")
	bool bIsCrouching = false;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "PlayerAnimation")
	float CrouchAlpha = 0.f;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "PlayerAnimation")
	bool bIsSliding = false;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "PlayerAnimation")
	bool bIsDashing = false;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "PlayerAnimation")
	bool bIsAiming = false;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "PlayerAnimation")
	bool bIsReloading = false;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "PlayerAnimation")
	bool bIsDead = false;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "PlayerAnimation")
	EWeaponType ActiveWeaponType = EWeaponType::AssaultRifle;
	
public:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	
	UFUNCTION(BlueprintImplementableEvent, BlueprintCallable, Category = "PlayerAnimation")
	void PlayFireAnimation();

	/** Dedicated knife melee slash animation (alternating 2-hit combo on DefaultSlot) */
	UFUNCTION(BlueprintCallable, Category = "PlayerAnimation")
	void PlayMeleeSlashAnimation();

	/** PUBG-style Q/E Lean (-1 = Left, +1 = Right), appended at end to preserve field offsets */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "PlayerAnimation")
	float LeanAlpha = 0.f;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "PlayerAnimation")
	FRotator LeanSpineRotation = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "PlayerAnimation")
	FRotator LeanHeadRotation = FRotator::ZeroRotator;

private:
	int32 MeleeSwingComboIndex = 0;
	int32 ActiveMeleeLocomotionState = -1; // -1=none, 0=idle, 1=walk, 2=jog
	float MeleeSlashLockUntil = 0.f;
};
