#include "NeutralRobot.h"

#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "PlayerStatComp.h"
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

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> DefaultSkMesh(
		TEXT("/Script/Engine.SkeletalMesh'/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple'"));
	if (DefaultSkMesh.Succeeded() && GetMesh() != nullptr)
	{
		GetMesh()->SetSkeletalMesh(DefaultSkMesh.Object);
		GetMesh()->SetRelativeLocation(FVector(0.0, 0.0, -90.0));
		GetMesh()->SetRelativeRotation(FRotator(0.0, -90.0, 0.0));
		GetMesh()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		GetMesh()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	}

	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	}

	StatusText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("StatusText"));
	StatusText->SetupAttachment(RootComponent);
	StatusText->SetRelativeLocation(FVector(0.f, 0.f, 130.f));
	StatusText->SetHorizontalAlignment(EHTA_Center);
	StatusText->SetWorldSize(28.f);

	SetActorScale3D(FVector(1.15f));

	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->MaxWalkSpeed = 380.f;
		MoveComp->bOrientRotationToMovement = true;
	}
}

void ANeutralRobot::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANeutralRobot, CurrentHP);
	DOREPLIFETIME(ANeutralRobot, bIsDead);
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
	UpdateStatusText();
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
		const float Dist = FVector::Dist(GetActorLocation(), Target->GetActorLocation());
		if (Dist <= AttackRange)
		{
			if (AAIController* AICon = Cast<AAIController>(GetController()))
			{
				AICon->StopMovement();
			}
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
			}
		}
		else
		{
			bool bMovedByNav = false;
			if (AAIController* AICon = Cast<AAIController>(GetController()))
			{
				bMovedByNav = (AICon->MoveToLocation(Target->GetActorLocation(), AttackRange * 0.7f) != EPathFollowingRequestResult::Failed);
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
		if (AAIController* AICon = Cast<AAIController>(GetController()))
		{
			AICon->MoveToLocation(HomeLocation, 80.f);
		}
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
		CurrentTarget = nullptr;

		// Grant 60 XP and 40 HP heal to killer player
		ATPS_Player* KillerPlayer = Cast<ATPS_Player>(DamageCauser);
		if (KillerPlayer == nullptr && EventInstigator != nullptr)
		{
			KillerPlayer = Cast<ATPS_Player>(EventInstigator->GetPawn());
		}
		if (KillerPlayer != nullptr && KillerPlayer->playerStatComponent != nullptr)
		{
			KillerPlayer->playerStatComponent->AddXP(XPReward);
			KillerPlayer->playerStatComponent->Heal(KillerHealAmount);
		}

		Multicast_SetCampActive(false);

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
	CurrentTarget = nullptr;
	OnHealthChanged.Broadcast(CurrentHP, MaxHP);
	Multicast_SetCampActive(true);
}

void ANeutralRobot::Multicast_SetCampActive_Implementation(bool bActive)
{
	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionEnabled(bActive ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}
	if (GetMesh() != nullptr)
	{
		GetMesh()->SetVisibility(bActive, true);
	}
	if (StatusText != nullptr)
	{
		StatusText->SetVisibility(bActive);
	}
}

void ANeutralRobot::OnRep_Health()
{
	OnHealthChanged.Broadcast(CurrentHP, MaxHP);
	UpdateStatusText();
}

void ANeutralRobot::UpdateStatusText()
{
	if (StatusText == nullptr)
	{
		return;
	}
	StatusText->SetTextRenderColor(FColor::Yellow);
	StatusText->SetText(FText::FromString(FString::Printf(TEXT("[NEUTRAL]\n%.0f / %.0f"), CurrentHP, MaxHP)));
}
