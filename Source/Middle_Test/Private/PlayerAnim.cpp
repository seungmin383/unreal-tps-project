#include "PlayerAnim.h"

#include "PlayerCombatComp.h"
#include "PlayerMovementComp.h"
#include "PlayerStatComp.h"
#include "TPS_Player.h"
#include "GameFramework/CharacterMovementComponent.h"

void UPlayerAnim::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	
	APawn* pawn = TryGetPawnOwner();
	ATPS_Player* me = Cast<ATPS_Player>(pawn);
	if (me == nullptr)
	{
		return;
	}
	
	Speed = me->GetVelocity().Dot(me->GetActorForwardVector());
	Direction = me->GetVelocity().Dot(me->GetActorRightVector());

	if (UCharacterMovementComponent* MovementComp = me->GetCharacterMovement())
	{
		isAir = MovementComp->IsFalling();
	}

	bIsAiming = me->IsAiming();

	if (me->playerMovementComponent != nullptr)
	{
		bIsSprinting = me->playerMovementComponent->IsSprinting();
		bIsSliding = me->playerMovementComponent->IsSliding();
		bIsDashing = me->playerMovementComponent->IsDashing();
	}

	if (me->playerCombatComponent != nullptr)
	{
		bIsReloading = me->playerCombatComponent->IsReloading();
		ActiveWeaponType = me->playerCombatComponent->GetActiveWeaponData().WeaponType;
	}

	if (me->playerStatComponent != nullptr)
	{
		bIsDead = me->playerStatComponent->IsDead();
	}
}
