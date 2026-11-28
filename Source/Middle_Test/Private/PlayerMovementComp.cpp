#include "PlayerMovementComp.h"

#include "PlayerStatComp.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"

UPlayerMovementComp::UPlayerMovementComp()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
}

void UPlayerMovementComp::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UPlayerMovementComp, CurrentMoveState);
	DOREPLIFETIME(UPlayerMovementComp, bWantsSprint);
	DOREPLIFETIME(UPlayerMovementComp, NextDashAllowedTime);
}

void UPlayerMovementComp::BeginPlay()
{
	Super::BeginPlay();

	OwnerCharacter = Cast<ACharacter>(GetOwner());
	if (OwnerCharacter != nullptr)
	{
		CharMoveComp = OwnerCharacter->GetCharacterMovement();
		OwnerStatComp = OwnerCharacter->FindComponentByClass<UPlayerStatComp>();

		if (UCapsuleComponent* Capsule = OwnerCharacter->GetCapsuleComponent())
		{
			DefaultCapsuleHalfHeight = Capsule->GetUnscaledCapsuleHalfHeight();
		}
		if (CharMoveComp != nullptr)
		{
			DefaultBrakingFrictionFactor = CharMoveComp->BrakingFrictionFactor;
			CharMoveComp->MaxWalkSpeed = NormalSpeed;
		}
	}
}

void UPlayerMovementComp::TickComponent(float DeltaTime, ELevelTick TickType,
                                        FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (OwnerCharacter == nullptr || CharMoveComp == nullptr)
	{
		return;
	}

	if (CurrentMoveState == EPlayerMoveState::Dashing)
	{
		DashTimeRemaining -= DeltaTime;
		CharMoveComp->Velocity = ActiveDashDirection * DashSpeed;
		if (DashTimeRemaining <= 0.f)
		{
			ApplyDashEnd();
		}
		return;
	}

	if (CurrentMoveState == EPlayerMoveState::Sliding)
	{
		SlideTimeRemaining -= DeltaTime;
		const float Alpha = FMath::Clamp(SlideTimeRemaining / FMath::Max(SlideDuration, 0.01f), 0.f, 1.f);
		const float CurrentSlideSpeed = FMath::Lerp(NormalSpeed, SlideInitialSpeed, Alpha);
		const float CurrentZ = CharMoveComp->Velocity.Z;
		CharMoveComp->Velocity = ActiveSlideDirection * CurrentSlideSpeed + FVector(0.f, 0.f, CurrentZ);

		if (SlideTimeRemaining <= 0.f)
		{
			ApplySlideEnd();
		}
		return;
	}

	UpdateMovementStateAndSpeed();
}

void UPlayerMovementComp::SetSprinting(bool bNewSprinting)
{
	if (bWantsSprint == bNewSprinting)
	{
		return;
	}
	bWantsSprint = bNewSprinting;
	if (!GetOwner()->HasAuthority())
	{
		Server_SetSprinting(bNewSprinting);
	}
	UpdateMovementStateAndSpeed();
}

void UPlayerMovementComp::Server_SetSprinting_Implementation(bool bNewSprinting)
{
	bWantsSprint = bNewSprinting;
	UpdateMovementStateAndSpeed();
}

void UPlayerMovementComp::SetAiming(bool bNewAiming)
{
	bIsAiming = bNewAiming;
	UpdateMovementStateAndSpeed();
}

void UPlayerMovementComp::NotifyFired()
{
	if (UWorld* World = GetWorld())
	{
		LastFireTime = World->GetTimeSeconds();
	}
	UpdateMovementStateAndSpeed();
}

void UPlayerMovementComp::TryStartSlide()
{
	if (OwnerCharacter == nullptr || CharMoveComp == nullptr || GetWorld() == nullptr)
	{
		return;
	}
	if (CurrentMoveState == EPlayerMoveState::Sliding || CurrentMoveState == EPlayerMoveState::Dashing)
	{
		return;
	}
	if (CharMoveComp->IsFalling())
	{
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	if (Now < NextSlideAllowedTime)
	{
		return;
	}

	FVector Dir = OwnerCharacter->GetVelocity();
	Dir.Z = 0.f;
	if (Dir.SizeSquared() < 100.f)
	{
		Dir = OwnerCharacter->GetActorForwardVector();
		Dir.Z = 0.f;
	}
	Dir.Normalize();

	ApplySlideStart(Dir);
	if (!GetOwner()->HasAuthority())
	{
		Server_StartSlide(Dir);
	}
}

void UPlayerMovementComp::Server_StartSlide_Implementation(FVector SlideDirection)
{
	if (GetWorld() == nullptr || GetWorld()->GetTimeSeconds() < NextSlideAllowedTime)
	{
		return;
	}
	ApplySlideStart(SlideDirection.GetSafeNormal2D());
}

void UPlayerMovementComp::StopSlide()
{
	if (CurrentMoveState != EPlayerMoveState::Sliding)
	{
		return;
	}
	ApplySlideEnd();
	if (!GetOwner()->HasAuthority())
	{
		Server_StopSlide();
	}
}

void UPlayerMovementComp::Server_StopSlide_Implementation()
{
	if (CurrentMoveState == EPlayerMoveState::Sliding)
	{
		ApplySlideEnd();
	}
}

void UPlayerMovementComp::ApplySlideStart(const FVector& Direction)
{
	if (OwnerCharacter == nullptr || CharMoveComp == nullptr || GetWorld() == nullptr)
	{
		return;
	}

	ActiveSlideDirection = Direction.IsNearlyZero() ? OwnerCharacter->GetActorForwardVector().GetSafeNormal2D() : Direction;
	SlideTimeRemaining = SlideDuration;
	NextSlideAllowedTime = GetWorld()->GetTimeSeconds() + SlideDuration + SlideCooldown;

	if (UCapsuleComponent* Capsule = OwnerCharacter->GetCapsuleComponent())
	{
		Capsule->SetCapsuleHalfHeight(SlideCapsuleHalfHeight);
	}
	CharMoveComp->BrakingFrictionFactor = 0.2f;
	CharMoveComp->MaxWalkSpeed = SlideInitialSpeed;

	SetMoveState(EPlayerMoveState::Sliding);
}

void UPlayerMovementComp::ApplySlideEnd()
{
	if (OwnerCharacter != nullptr)
	{
		if (UCapsuleComponent* Capsule = OwnerCharacter->GetCapsuleComponent())
		{
			Capsule->SetCapsuleHalfHeight(DefaultCapsuleHalfHeight);
		}
	}
	if (CharMoveComp != nullptr)
	{
		CharMoveComp->BrakingFrictionFactor = DefaultBrakingFrictionFactor;
	}
	SlideTimeRemaining = 0.f;
	SetMoveState(EPlayerMoveState::Normal);
	UpdateMovementStateAndSpeed();
}

void UPlayerMovementComp::TryStartDash(FVector InputDirection)
{
	if (OwnerCharacter == nullptr || CharMoveComp == nullptr || GetWorld() == nullptr)
	{
		return;
	}
	if (CurrentMoveState == EPlayerMoveState::Dashing)
	{
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	if (Now < NextDashAllowedTime)
	{
		return;
	}

	if (CurrentMoveState == EPlayerMoveState::Sliding)
	{
		ApplySlideEnd();
	}

	FVector Dir = InputDirection;
	Dir.Z = 0.f;
	if (Dir.SizeSquared() < 0.01f)
	{
		Dir = OwnerCharacter->GetVelocity();
		Dir.Z = 0.f;
	}
	if (Dir.SizeSquared() < 100.f)
	{
		Dir = OwnerCharacter->GetActorForwardVector();
		Dir.Z = 0.f;
	}
	Dir.Normalize();

	ApplyDashStart(Dir);
	if (!GetOwner()->HasAuthority())
	{
		Server_StartDash(Dir);
	}
}

void UPlayerMovementComp::Server_StartDash_Implementation(FVector DashDirection)
{
	if (GetWorld() == nullptr || GetWorld()->GetTimeSeconds() < NextDashAllowedTime)
	{
		return;
	}
	if (CurrentMoveState == EPlayerMoveState::Sliding)
	{
		ApplySlideEnd();
	}
	ApplyDashStart(DashDirection.GetSafeNormal2D());
}

void UPlayerMovementComp::ApplyDashStart(const FVector& Direction)
{
	if (OwnerCharacter == nullptr || CharMoveComp == nullptr || GetWorld() == nullptr)
	{
		return;
	}

	ActiveDashDirection = Direction.IsNearlyZero() ? OwnerCharacter->GetActorForwardVector().GetSafeNormal2D() : Direction;
	DashTimeRemaining = DashDuration;
	NextDashAllowedTime = GetWorld()->GetTimeSeconds() + GetEffectiveDashCooldown();

	CharMoveComp->BrakingFrictionFactor = 0.f;
	CharMoveComp->Velocity = ActiveDashDirection * DashSpeed;

	SetMoveState(EPlayerMoveState::Dashing);
}

void UPlayerMovementComp::ApplyDashEnd()
{
	if (CharMoveComp != nullptr)
	{
		CharMoveComp->BrakingFrictionFactor = DefaultBrakingFrictionFactor;
		// Preserve manageable momentum out of dash
		FVector Vel = CharMoveComp->Velocity;
		FVector Horz(Vel.X, Vel.Y, 0.f);
		if (Horz.Size() > SprintSpeed)
		{
			Horz = Horz.GetSafeNormal() * SprintSpeed;
			CharMoveComp->Velocity = FVector(Horz.X, Horz.Y, Vel.Z);
		}
	}
	DashTimeRemaining = 0.f;
	SetMoveState(EPlayerMoveState::Normal);
	UpdateMovementStateAndSpeed();
}

void UPlayerMovementComp::NotifyJumpPressed()
{
	// Allow jumping out of slide
	if (CurrentMoveState == EPlayerMoveState::Sliding)
	{
		StopSlide();
	}
}

float UPlayerMovementComp::GetEffectiveDashCooldown() const
{
	float Mult = 1.f;
	if (OwnerStatComp != nullptr)
	{
		Mult = OwnerStatComp->GetDashCooldownMultiplier();
	}
	return FMath::Max(0.5f, BaseDashCooldown * Mult);
}

float UPlayerMovementComp::GetDashCooldownRemaining() const
{
	if (GetWorld() == nullptr)
	{
		return 0.f;
	}
	return FMath::Max(0.f, NextDashAllowedTime - GetWorld()->GetTimeSeconds());
}

float UPlayerMovementComp::GetDashCooldownRatio() const
{
	const float Cooldown = GetEffectiveDashCooldown();
	if (Cooldown <= 0.f)
	{
		return 0.f;
	}
	return FMath::Clamp(GetDashCooldownRemaining() / Cooldown, 0.f, 1.f);
}

void UPlayerMovementComp::UpdateMovementStateAndSpeed()
{
	if (CharMoveComp == nullptr)
	{
		return;
	}
	if (CurrentMoveState == EPlayerMoveState::Sliding || CurrentMoveState == EPlayerMoveState::Dashing)
	{
		return;
	}

	const float Now = (GetWorld() != nullptr) ? GetWorld()->GetTimeSeconds() : 0.f;
	const bool bRecentlyFired = (Now - LastFireTime) <= FiringStateHoldTime;

	EPlayerMoveState DesiredState = EPlayerMoveState::Normal;
	float DesiredSpeed = NormalSpeed;

	if (bIsAiming)
	{
		DesiredState = EPlayerMoveState::Aiming;
		DesiredSpeed = AimingSpeed;
	}
	else if (bRecentlyFired)
	{
		DesiredState = EPlayerMoveState::Firing;
		DesiredSpeed = FiringSpeed;
	}
	else if (bWantsSprint)
	{
		DesiredState = EPlayerMoveState::Sprinting;
		DesiredSpeed = SprintSpeed;
	}

	CharMoveComp->MaxWalkSpeed = DesiredSpeed;
	if (CurrentMoveState != DesiredState)
	{
		SetMoveState(DesiredState);
	}
}

void UPlayerMovementComp::SetMoveState(EPlayerMoveState NewState)
{
	if (CurrentMoveState != NewState)
	{
		CurrentMoveState = NewState;
		OnMoveStateChanged.Broadcast(CurrentMoveState);
	}
}

void UPlayerMovementComp::OnRep_CurrentMoveState()
{
	OnMoveStateChanged.Broadcast(CurrentMoveState);
}
