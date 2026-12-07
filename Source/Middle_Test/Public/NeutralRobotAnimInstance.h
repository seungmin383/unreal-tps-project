#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "NeutralRobotAnimInstance.generated.h"

UCLASS()
class MIDDLE_TEST_API UNeutralRobotAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

public:
	UPROPERTY(BlueprintReadOnly, Category = "NeutralRobot|Animation")
	float Speed = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "NeutralRobot|Animation")
	bool bIsMoving = false;

	UPROPERTY(BlueprintReadOnly, Category = "NeutralRobot|Animation")
	bool bIsAttacking = false;

	UPROPERTY(BlueprintReadOnly, Category = "NeutralRobot|Animation")
	bool bIsDead = false;
};
