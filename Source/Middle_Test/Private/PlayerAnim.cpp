#include "PlayerAnim.h"

#include "PlayerCombatComp.h"
#include "PlayerMovementComp.h"
#include "PlayerStatComp.h"
#include "TPS_Player.h"
#include "Animation/AnimSequence.h"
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
		bIsCrouching = me->playerMovementComponent->IsCrouching();
		bIsSliding = me->playerMovementComponent->IsSliding();
		bIsDashing = me->playerMovementComponent->IsDashing();
	}
	else
	{
		bIsCrouching = me->bIsCrouched;
	}

	const float TargetCrouchAlpha = bIsCrouching ? 1.f : 0.f;
	CrouchAlpha = FMath::FInterpTo(CrouchAlpha, TargetCrouchAlpha, DeltaSeconds, 12.f);

	if (me->playerCombatComponent != nullptr)
	{
		bIsReloading = me->playerCombatComponent->IsReloading();
		ActiveWeaponType = me->playerCombatComponent->GetActiveWeaponData().WeaponType;
	}

	if (me->playerStatComponent != nullptr)
	{
		bIsDead = me->playerStatComponent->IsDead();
	}

	LeanAlpha = me->GetCurrentLeanAlpha();
	// Component Space Y is character forward on SKM_Manny_Simple; Pitch rotates around Y to tilt left/right
	LeanSpineRotation = FRotator(LeanAlpha * 16.f, 0.f, 0.f);
	LeanHeadRotation = FRotator(LeanAlpha * 10.f, 0.f, 0.f);

	// Unarmed (Combat Knife) and Pistol (Secondary Sidearm Slot 1) locomotion stance overrides
	// so character never holds an invisible rifle when wielding a pistol or knife!
	const UWorld* World = GetWorld();
	const float NowTime = World ? World->GetTimeSeconds() : 0.f;
	const bool bHoldingKnife = (ActiveWeaponType == EWeaponType::Melee) && !bIsDead;
	const bool bHoldingPistol = !bHoldingKnife && !bIsDead && (me->playerCombatComponent != nullptr) && (me->playerCombatComponent->GetActiveSlotIndex() == 1);

	if (bHoldingKnife || bHoldingPistol)
	{
		// CRITICAL: AnimSequences contain Root Motion which would lock WASD/Sprint input if not ignored!
		SetRootMotionMode(ERootMotionMode::IgnoreRootMotion);

		if (!bHoldingKnife || NowTime >= MeleeSlashLockUntil)
		{
			const float Speed2D = me->GetVelocity().Size2D();
			// SubState: 0=Idle, 1=WalkFwd, 2=WalkBwd, 3=WalkLeft, 4=WalkRight, 5=JogFwd, 6=JogBwd, 7=JogLeft, 8=JogRight, 9=AirFall
			int32 SubState = 0;
			if (isAir)
			{
				SubState = 9;
			}
			else if (Speed2D > 35.f)
			{
				const bool bJog = bIsSprinting || (Speed2D > 740.f);
				const int32 Base = bJog ? 5 : 1;
				if (FMath::Abs(Direction) > FMath::Abs(Speed) * 1.15f)
				{
					SubState = Base + ((Direction >= 0.f) ? 3 : 2); // Right : Left
				}
				else
				{
					SubState = Base + ((Speed >= -10.f) ? 0 : 1); // Fwd : Bwd
				}
			}

			// Encode 0..9 = Knife/Unarmed, 10..19 = Pistol/Sidearm
			const int32 DesiredState = bHoldingPistol ? (10 + SubState) : SubState;

			if (DesiredState != ActiveMeleeLocomotionState || !IsAnyMontagePlaying())
			{
				static const TCHAR* KnifeAnimPaths[10] = {
					TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle"),
					TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Walk/MF_Unarmed_Walk_Fwd.MF_Unarmed_Walk_Fwd"),
					TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Walk/MF_Unarmed_Walk_Bwd.MF_Unarmed_Walk_Bwd"),
					TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Walk/MF_Unarmed_Walk_Left.MF_Unarmed_Walk_Left"),
					TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Walk/MF_Unarmed_Walk_Right.MF_Unarmed_Walk_Right"),
					TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Fwd.MF_Unarmed_Jog_Fwd"),
					TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Bwd.MF_Unarmed_Jog_Bwd"),
					TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Left.MF_Unarmed_Jog_Left"),
					TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_Right.MF_Unarmed_Jog_Right"),
					TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Fall_Loop.MM_Fall_Loop")
				};
				static const TCHAR* PistolAnimPaths[10] = {
					TEXT("/Game/Characters/Mannequins/Anims/Pistol/MF_Pistol_Idle_ADS.MF_Pistol_Idle_ADS"),
					TEXT("/Game/Characters/Mannequins/Anims/Pistol/Walk/MF_Pistol_Walk_Fwd.MF_Pistol_Walk_Fwd"),
					TEXT("/Game/Characters/Mannequins/Anims/Pistol/Walk/MF_Pistol_Walk_Bwd.MF_Pistol_Walk_Bwd"),
					TEXT("/Game/Characters/Mannequins/Anims/Pistol/Walk/MF_Pistol_Walk_Left.MF_Pistol_Walk_Left"),
					TEXT("/Game/Characters/Mannequins/Anims/Pistol/Walk/MF_Pistol_Walk_Right.MF_Pistol_Walk_Right"),
					TEXT("/Game/Characters/Mannequins/Anims/Pistol/Jog/MF_Pistol_Jog_Fwd.MF_Pistol_Jog_Fwd"),
					TEXT("/Game/Characters/Mannequins/Anims/Pistol/Jog/MF_Pistol_Jog_Bwd.MF_Pistol_Jog_Bwd"),
					TEXT("/Game/Characters/Mannequins/Anims/Pistol/Jog/MF_Pistol_Jog_Left.MF_Pistol_Jog_Left"),
					TEXT("/Game/Characters/Mannequins/Anims/Pistol/Jog/MF_Pistol_Jog_Right.MF_Pistol_Jog_Right"),
					TEXT("/Game/Characters/Mannequins/Anims/Pistol/Jump/MM_Pistol_Jump_Fall_Loop.MM_Pistol_Jump_Fall_Loop")
				};
				static TWeakObjectPtr<UAnimSequence> CachedAnims[20];
				if (!CachedAnims[DesiredState].IsValid())
				{
					const TCHAR* Path = bHoldingPistol ? PistolAnimPaths[SubState] : KnifeAnimPaths[SubState];
					CachedAnims[DesiredState] = LoadObject<UAnimSequence>(nullptr, Path);
				}

				if (UAnimSequence* TargetAnim = CachedAnims[DesiredState].Get())
				{
					float PlayRate = 1.0f;
					if (SubState >= 5 && SubState <= 8)
					{
						PlayRate = 1.22f;
					}
					else if (SubState >= 1 && SubState <= 4)
					{
						PlayRate = bIsCrouching ? 0.62f : 0.78f;
					}
					PlaySlotAnimationAsDynamicMontage(
						TargetAnim,
						FName(TEXT("DefaultSlot")),
						0.12f,
						0.12f,
						PlayRate,
						9999,
						-1.f,
						0.0f);
					ActiveMeleeLocomotionState = DesiredState;
				}
			}
		}
	}
	else if (ActiveMeleeLocomotionState != -1)
	{
		StopSlotAnimation(0.14f, FName(TEXT("DefaultSlot")));
		ActiveMeleeLocomotionState = -1;
	}
}

void UPlayerAnim::PlayMeleeSlashAnimation()
{
	static TWeakObjectPtr<UAnimSequence> SlashAnim1;
	static TWeakObjectPtr<UAnimSequence> SlashAnim2;

	if (!SlashAnim1.IsValid())
	{
		SlashAnim1 = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01"));
	}
	if (!SlashAnim2.IsValid())
	{
		SlashAnim2 = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_02.MM_Attack_02"));
	}

	UAnimSequence* ChosenSlash = ((MeleeSwingComboIndex % 2) == 0) ? SlashAnim1.Get() : SlashAnim2.Get();
	if (ChosenSlash == nullptr)
	{
		ChosenSlash = SlashAnim1.IsValid() ? SlashAnim1.Get() : SlashAnim2.Get();
	}
	MeleeSwingComboIndex = (MeleeSwingComboIndex + 1) % 2;

	if (ChosenSlash != nullptr)
	{
		if (const UWorld* World = GetWorld())
		{
			MeleeSlashLockUntil = World->GetTimeSeconds() + 0.50f;
		}
		ActiveMeleeLocomotionState = -1;
		// Play crisp rapid knife slash on ABP_Player's DefaultSlot
		PlaySlotAnimationAsDynamicMontage(
			ChosenSlash,
			FName(TEXT("DefaultSlot")),
			0.06f,
			0.14f,
			1.85f,
			1,
			-1.f,
			0.0f);
	}
}
