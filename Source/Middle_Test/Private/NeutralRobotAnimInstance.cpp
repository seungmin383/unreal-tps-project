#include "NeutralRobotAnimInstance.h"

#include "NeutralRobot.h"

void UNeutralRobotAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	APawn* OwnerPawn = TryGetPawnOwner();
	if (OwnerPawn == nullptr)
	{
		return;
	}

	Speed = OwnerPawn->GetVelocity().Size2D();

	if (const ANeutralRobot* Robot = Cast<ANeutralRobot>(OwnerPawn))
	{
		bIsDead = Robot->IsRobotDead();
		bIsAttacking = !bIsDead && Robot->IsPlayingAttackAnim();
		bIsMoving = !bIsDead && (Robot->IsWalking() || Speed > 15.f);
	}
	else
	{
		bIsDead = false;
		bIsAttacking = false;
		bIsMoving = (Speed > 15.f);
	}
}
