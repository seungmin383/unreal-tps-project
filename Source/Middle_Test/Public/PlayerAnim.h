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
};
