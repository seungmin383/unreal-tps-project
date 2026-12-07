#include "NeutralRobot.h"

#include "AIController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Navigation/PathFollowingComponent.h"
#include "PlayerStatComp.h"
#include "TPSAOSGameState.h"
#include "TPS_Player.h"
#include "Components/CapsuleComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/DamageEvents.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

ANeutralRobot::ANeutralRobot()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	// Load Overload Robot assets
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> OverloadSkmFinder(
		TEXT("/Script/Engine.SkeletalMesh'/Game/Asset/NeutralRobots/Overload/SKM_OverloadRobot.SKM_OverloadRobot'"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> OverloadIdleFinder(
		TEXT("/Script/Engine.AnimSequence'/Game/Asset/NeutralRobots/Overload/Animations/Anim_Overload_Idle.Anim_Overload_Idle'"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> OverloadWalkFinder(
		TEXT("/Script/Engine.AnimSequence'/Game/Asset/NeutralRobots/Overload/Animations/Anim_Overload_Walk.Anim_Overload_Walk'"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> OverloadAttackFinder(
		TEXT("/Script/Engine.AnimSequence'/Game/Asset/NeutralRobots/Overload/Animations/Anim_Overload_Attack.Anim_Overload_Attack'"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> OverloadDeathFinder(
		TEXT("/Script/Engine.AnimSequence'/Game/Asset/NeutralRobots/Overload/Animations/Anim_Overload_Death.Anim_Overload_Death'"));

	if (OverloadSkmFinder.Succeeded()) { OverloadMesh = OverloadSkmFinder.Object; }
	if (OverloadIdleFinder.Succeeded()) { OverloadIdleAnim = OverloadIdleFinder.Object; }
	if (OverloadWalkFinder.Succeeded()) { OverloadWalkAnim = OverloadWalkFinder.Object; }
	if (OverloadAttackFinder.Succeeded()) { OverloadAttackAnim = OverloadAttackFinder.Object; }
	if (OverloadDeathFinder.Succeeded()) { OverloadDeathAnim = OverloadDeathFinder.Object; }

	// Load Barrier Robot assets
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> BarrierSkmFinder(
		TEXT("/Script/Engine.SkeletalMesh'/Game/Asset/NeutralRobots/Barrier/SKM_BarrierRobot.SKM_BarrierRobot'"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> BarrierIdleFinder(
		TEXT("/Script/Engine.AnimSequence'/Game/Asset/NeutralRobots/Barrier/Animations/Anim_Barrier_Idle.Anim_Barrier_Idle'"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> BarrierWalkFinder(
		TEXT("/Script/Engine.AnimSequence'/Game/Asset/NeutralRobots/Barrier/Animations/Anim_Barrier_Walk.Anim_Barrier_Walk'"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> BarrierAttackFinder(
		TEXT("/Script/Engine.AnimSequence'/Game/Asset/NeutralRobots/Barrier/Animations/Anim_Barrier_Attack.Anim_Barrier_Attack'"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> BarrierDeathFinder(
		TEXT("/Script/Engine.AnimSequence'/Game/Asset/NeutralRobots/Barrier/Animations/Anim_Barrier_Death.Anim_Barrier_Death'"));

	if (BarrierSkmFinder.Succeeded()) { BarrierMesh = BarrierSkmFinder.Object; }
	if (BarrierIdleFinder.Succeeded()) { BarrierIdleAnim = BarrierIdleFinder.Object; }
	if (BarrierWalkFinder.Succeeded()) { BarrierWalkAnim = BarrierWalkFinder.Object; }
	if (BarrierAttackFinder.Succeeded()) { BarrierAttackAnim = BarrierAttackFinder.Object; }
	if (BarrierDeathFinder.Succeeded()) { BarrierDeathAnim = BarrierDeathFinder.Object; }

	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->InitCapsuleSize(56.f, 108.f);
		Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	}

	if (GetMesh() != nullptr)
	{
		GetMesh()->SetRelativeLocation(FVector(0.0, 0.0, -108.0));
		GetMesh()->SetRelativeRotation(FRotator(0.0, -90.0, 0.0));
		GetMesh()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		GetMesh()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		if (OverloadMesh != nullptr)
		{
			GetMesh()->SetSkeletalMesh(OverloadMesh);
		}
		if (OverloadIdleAnim != nullptr)
		{
			GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			GetMesh()->AnimationData.AnimToPlay = OverloadIdleAnim;
			GetMesh()->AnimationData.bSavedLooping = true;
			GetMesh()->AnimationData.bSavedPlaying = true;
		}
	}

	StatusText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("StatusText"));
	StatusText->SetupAttachment(RootComponent);
	StatusText->SetRelativeLocation(FVector(0.f, 0.f, 140.f));
	StatusText->SetHorizontalAlignment(EHTA_Center);
	StatusText->SetWorldSize(28.f);
	StatusText->SetVisibility(false);
	StatusText->SetHiddenInGame(true);

	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->MaxWalkSpeed = 360.f;
		MoveComp->bOrientRotationToMovement = true;
	}
}

void ANeutralRobot::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANeutralRobot, RobotType);
	DOREPLIFETIME(ANeutralRobot, CurrentHP);
	DOREPLIFETIME(ANeutralRobot, bIsDead);
	DOREPLIFETIME(ANeutralRobot, bIsWalking);
	DOREPLIFETIME(ANeutralRobot, bIsPlayingAttackAnim);
}

void ANeutralRobot::BeginPlay()
{
	Super::BeginPlay();
	HomeLocation = GetActorLocation();

	if (HasAuthority())
	{
		CurrentHP = MaxHP;
		bIsDead = false;
	}

	ApplyRobotVisuals();
	UpdateStatusText();
}

void ANeutralRobot::SetRobotType(ENeutralRobotType NewType)
{
	RobotType = NewType;
	ApplyRobotVisuals();
	UpdateStatusText();
}

void ANeutralRobot::ApplyRobotVisuals()
{
	if (GetMesh() == nullptr)
	{
		return;
	}

	USkeletalMesh* TargetMesh = (RobotType == ENeutralRobotType::Barrier) ? BarrierMesh : OverloadMesh;
	if (TargetMesh != nullptr)
	{
		GetMesh()->SetSkeletalMesh(TargetMesh);
	}

	// Prefer AnimBlueprint with crossfade-blended state machine; fall back to SingleNode if not yet created
	TSubclassOf<UAnimInstance> TargetAnimClass = (RobotType == ENeutralRobotType::Barrier) ? BarrierAnimBPClass : OverloadAnimBPClass;
	if (TargetAnimClass == nullptr)
	{
		const TCHAR* ABPPath = (RobotType == ENeutralRobotType::Barrier)
			? TEXT("/Game/Asset/NeutralRobots/Barrier/ABP_BarrierRobot.ABP_BarrierRobot_C")
			: TEXT("/Game/Asset/NeutralRobots/Overload/ABP_OverloadRobot.ABP_OverloadRobot_C");
		TargetAnimClass = LoadClass<UAnimInstance>(nullptr, ABPPath);
		if (RobotType == ENeutralRobotType::Barrier)
		{
			BarrierAnimBPClass = TargetAnimClass;
		}
		else
		{
			OverloadAnimBPClass = TargetAnimClass;
		}
	}

	if (TargetAnimClass != nullptr)
	{
		GetMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		GetMesh()->SetAnimInstanceClass(TargetAnimClass);
	}
	else
	{
		ApplyLocomotionAnim(bIsWalking);
	}
}

UAnimSequence* ANeutralRobot::GetIdleAnim() const
{
	return (RobotType == ENeutralRobotType::Barrier) ? BarrierIdleAnim : OverloadIdleAnim;
}

UAnimSequence* ANeutralRobot::GetWalkAnim() const
{
	return (RobotType == ENeutralRobotType::Barrier) ? BarrierWalkAnim : OverloadWalkAnim;
}

UAnimSequence* ANeutralRobot::GetAttackAnim() const
{
	return (RobotType == ENeutralRobotType::Barrier) ? BarrierAttackAnim : OverloadAttackAnim;
}

UAnimSequence* ANeutralRobot::GetDeathAnim() const
{
	return (RobotType == ENeutralRobotType::Barrier) ? BarrierDeathAnim : OverloadDeathAnim;
}

void ANeutralRobot::SetWalkingState(bool bNewWalking)
{
	if (bIsWalking == bNewWalking)
	{
		return;
	}
	bIsWalking = bNewWalking;
	ApplyLocomotionAnim(bIsWalking);
}

void ANeutralRobot::ApplyLocomotionAnim(bool bWalking)
{
	if (GetMesh() == nullptr || bIsDead || bIsPlayingAttackAnim)
	{
		return;
	}
	if (GetMesh()->GetAnimationMode() == EAnimationMode::AnimationBlueprint && GetMesh()->GetAnimInstance() != nullptr)
	{
		// AnimBlueprint state machine handles blended Idle <-> Walk transitions automatically
		return;
	}

	UAnimSequence* AnimToPlay = bWalking ? GetWalkAnim() : GetIdleAnim();
	if (AnimToPlay == nullptr)
	{
		AnimToPlay = GetIdleAnim();
	}
	if (AnimToPlay != nullptr)
	{
		GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		GetMesh()->PlayAnimation(AnimToPlay, true);
	}
}

void ANeutralRobot::OnAttackAnimFinished()
{
	bIsPlayingAttackAnim = false;
	if (!bIsDead)
	{
		ApplyLocomotionAnim(bIsWalking);
	}
}

void ANeutralRobot::HideDeadCampMesh()
{
	if (!bIsDead)
	{
		return;
	}
	if (GetMesh() != nullptr)
	{
		GetMesh()->SetVisibility(false, true);
	}
}

void ANeutralRobot::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!HasAuthority() || bIsDead || GetWorld() == nullptr)
	{
		return;
	}

	AttackCooldown = FMath::Max(0.f, AttackCooldown - DeltaTime);

	// Check leash distance from camp home
	if (FVector::Dist(GetActorLocation(), HomeLocation) > LeashRadius)
	{
		CurrentTarget = nullptr;
		ReturnHomeAndReset(DeltaTime);
		return;
	}

	AActor* Target = CurrentTarget.Get();
	if (Target != nullptr)
	{
		if (!IsValid(Target) || !TPSAOSTeamUtils::IsActorAlive(Target) ||
			FVector::Dist(HomeLocation, Target->GetActorLocation()) > LeashRadius)
		{
			Target = nullptr;
			CurrentTarget = nullptr;
		}
	}

	// Aggro nearby human players
	if (Target == nullptr)
	{
		const float AggroSq = FMath::Square(AggroRadius);
		float BestDistSq = AggroSq;
		for (TActorIterator<ATPS_Player> It(GetWorld()); It; ++It)
		{
			ATPS_Player* Player = *It;
			if (Player != nullptr && TPSAOSTeamUtils::IsActorAlive(Player))
			{
				const float DistSq = FVector::DistSquared(GetActorLocation(), Player->GetActorLocation());
				if (DistSq <= BestDistSq)
				{
					BestDistSq = DistSq;
					Target = Player;
				}
			}
		}
		CurrentTarget = Target;
	}

	if (Target != nullptr)
	{
		const float Dist = FVector::Dist2D(GetActorLocation(), Target->GetActorLocation());
		if (Dist <= AttackRange)
		{
			if (AAIController* AICon = Cast<AAIController>(GetController()))
			{
				AICon->StopMovement();
			}
			SetWalkingState(false);

			const FVector LookDir = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
			if (!LookDir.IsNearlyZero())
			{
				SetActorRotation(LookDir.Rotation());
			}
			if (AttackCooldown <= 0.f)
			{
				FDamageEvent DmgEvent;
				Target->TakeDamage(AttackDamage, DmgEvent, GetController(), this);
				AttackCooldown = AttackInterval;
				Multicast_PlayAttackAnim();
			}
		}
		else
		{
			if (bIsPlayingAttackAnim)
			{
				bIsPlayingAttackAnim = false;
				GetWorld()->GetTimerManager().ClearTimer(AttackAnimTimerHandle);
			}
			SetWalkingState(true);
			bool bMovedByNav = false;
			if (AAIController* AICon = Cast<AAIController>(GetController()))
			{
				bMovedByNav = (AICon->MoveToLocation(Target->GetActorLocation(), 80.f) != EPathFollowingRequestResult::Failed);
			}
			if (!bMovedByNav)
			{
				AddMovementInput((Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D(), 1.f);
			}
		}
	}
	else
	{
		ReturnHomeAndReset(DeltaTime);
	}
}

void ANeutralRobot::ReturnHomeAndReset(float DeltaTime)
{
	if (FVector::Dist2D(GetActorLocation(), HomeLocation) > 120.f)
	{
		SetWalkingState(true);
		if (AAIController* AICon = Cast<AAIController>(GetController()))
		{
			AICon->MoveToLocation(HomeLocation, 80.f);
		}
	}
	else
	{
		SetWalkingState(false);
	}

	if (CurrentHP < MaxHP)
	{
		CurrentHP = FMath::Clamp(CurrentHP + (MaxHP * 0.2f * DeltaTime), 0.f, MaxHP);
		OnHealthChanged.Broadcast(CurrentHP, MaxHP);
	}
}

float ANeutralRobot::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
                                AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || bIsDead || DamageAmount <= 0.f)
	{
		return 0.f;
	}

	// Only players aggro/kill neutral camps (design doc 10.2: lane minions do not attack neutral camps)
	if (DamageCauser != nullptr && DamageCauser->IsA<ATPS_Player>())
	{
		CurrentTarget = DamageCauser;
	}

	const float ActualDamage = FMath::Min(CurrentHP, DamageAmount);
	CurrentHP = FMath::Clamp(CurrentHP - ActualDamage, 0.f, MaxHP);
	OnHealthChanged.Broadcast(CurrentHP, MaxHP);
	UpdateStatusText();

	if (CurrentHP <= 0.f)
	{
		bIsDead = true;
		bIsWalking = false;
		CurrentTarget = nullptr;

		if (AAIController* AICon = Cast<AAIController>(GetController()))
		{
			AICon->StopMovement();
		}

		// Grant 60 XP, 40 HP heal, and Overload or Barrier buff to killer player
		ATPS_Player* KillerPlayer = Cast<ATPS_Player>(DamageCauser);
		if (KillerPlayer == nullptr && EventInstigator != nullptr)
		{
			KillerPlayer = Cast<ATPS_Player>(EventInstigator->GetPawn());
		}
		if (KillerPlayer != nullptr && KillerPlayer->playerStatComponent != nullptr)
		{
			KillerPlayer->playerStatComponent->AddXP(XPReward);
			KillerPlayer->playerStatComponent->Heal(KillerHealAmount);

			if (RobotType == ENeutralRobotType::Overload)
			{
				KillerPlayer->playerStatComponent->GrantOverloadBuff(BuffDuration);
			}
			else
			{
				KillerPlayer->playerStatComponent->GrantBarrierBuff(BuffDuration);
			}

			if (GetWorld() != nullptr)
			{
				if (ATPSAOSGameState* GS = GetWorld()->GetGameState<ATPSAOSGameState>())
				{
					const FString BuffMsg = (RobotType == ENeutralRobotType::Overload)
						? TEXT("OVERLOAD ROBOT SLAIN! (+30% ATTACK SPEED)")
						: TEXT("BARRIER ROBOT SLAIN! (+30% SHIELD)");
					GS->Multicast_BroadcastAnnouncement(FText::FromString(BuffMsg));
				}
			}
		}

		Multicast_PlayDeathAnim();

		if (GetWorld() != nullptr)
		{
			GetWorld()->GetTimerManager().SetTimer(RespawnTimerHandle, this, &ANeutralRobot::RespawnCamp, RespawnTime, false);
		}
	}

	return ActualDamage;
}

void ANeutralRobot::RespawnCamp()
{
	if (!HasAuthority())
	{
		return;
	}

	SetActorLocation(HomeLocation, false, nullptr, ETeleportType::TeleportPhysics);
	CurrentHP = MaxHP;
	bIsDead = false;
	bIsWalking = false;
	bIsPlayingAttackAnim = false;
	CurrentTarget = nullptr;
	OnHealthChanged.Broadcast(CurrentHP, MaxHP);
	Multicast_SetCampActive(true);
}

void ANeutralRobot::Multicast_SetCampActive_Implementation(bool bActive)
{
	if (GetWorld() != nullptr)
	{
		GetWorld()->GetTimerManager().ClearTimer(DeathHideTimerHandle);
		GetWorld()->GetTimerManager().ClearTimer(AttackAnimTimerHandle);
	}
	bIsPlayingAttackAnim = false;

	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionEnabled(bActive ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}
	if (GetMesh() != nullptr)
	{
		GetMesh()->SetCollisionEnabled(bActive ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
		GetMesh()->SetVisibility(bActive, true);
		if (bActive)
		{
			ApplyLocomotionAnim(false);
		}
	}
}

void ANeutralRobot::Multicast_PlayAttackAnim_Implementation()
{
	if (bIsDead || GetMesh() == nullptr)
	{
		return;
	}

	bIsPlayingAttackAnim = true;

	UAnimSequence* AtkAnim = GetAttackAnim();
	// AnimBP plays Attack at 2.0x rate (~1.4s full punch+recovery); release flag at 1.15s so it blends back cleanly before next AttackInterval (1.8s)
	const float Duration = 1.15f;

	// Only call PlayAnimation in SingleNode fallback; AnimBP blends into Attack via bIsPlayingAttackAnim
	if (GetMesh()->GetAnimationMode() != EAnimationMode::AnimationBlueprint || GetMesh()->GetAnimInstance() == nullptr)
	{
		if (AtkAnim != nullptr)
		{
			GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			GetMesh()->PlayAnimation(AtkAnim, false);
		}
	}

	if (GetWorld() != nullptr)
	{
		GetWorld()->GetTimerManager().SetTimer(AttackAnimTimerHandle, this, &ANeutralRobot::OnAttackAnimFinished, Duration, false);
	}
}

void ANeutralRobot::Multicast_PlayDeathAnim_Implementation()
{
	if (GetWorld() != nullptr)
	{
		GetWorld()->GetTimerManager().ClearTimer(AttackAnimTimerHandle);
	}
	bIsPlayingAttackAnim = false;

	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (GetMesh() != nullptr)
	{
		GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		UAnimSequence* DeathAnim = GetDeathAnim();
		const float HideDelay = (DeathAnim != nullptr) ? FMath::Clamp(DeathAnim->GetPlayLength(), 1.5f, 4.0f) : 2.0f;

		if (GetMesh()->GetAnimationMode() != EAnimationMode::AnimationBlueprint || GetMesh()->GetAnimInstance() == nullptr)
		{
			if (DeathAnim != nullptr)
			{
				GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);
				GetMesh()->PlayAnimation(DeathAnim, false);
			}
			else
			{
				GetMesh()->SetVisibility(false, true);
				return;
			}
		}

		if (GetWorld() != nullptr)
		{
			GetWorld()->GetTimerManager().SetTimer(DeathHideTimerHandle, this, &ANeutralRobot::HideDeadCampMesh, HideDelay, false);
		}
	}
}

void ANeutralRobot::OnRep_Health()
{
	OnHealthChanged.Broadcast(CurrentHP, MaxHP);
	UpdateStatusText();
}

void ANeutralRobot::OnRep_RobotType()
{
	ApplyRobotVisuals();
	UpdateStatusText();
}

void ANeutralRobot::OnRep_IsWalking()
{
	ApplyLocomotionAnim(bIsWalking);
}

void ANeutralRobot::UpdateStatusText()
{
	if (StatusText == nullptr)
	{
		return;
	}
	const bool bIsBarrier = (RobotType == ENeutralRobotType::Barrier);
	StatusText->SetTextRenderColor(bIsBarrier ? FColor(60, 180, 255) : FColor(255, 90, 50));
	StatusText->SetText(FText::FromString(FString::Printf(
		TEXT("[%s]\n%.0f / %.0f"),
		bIsBarrier ? TEXT("BARRIER") : TEXT("OVERLOAD"),
		CurrentHP,
		MaxHP
	)));
}
