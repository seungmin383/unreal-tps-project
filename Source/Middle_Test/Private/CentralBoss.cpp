#include "CentralBoss.h"

#include "TPSAOSGameMode.h"
#include "TPSAOSGameState.h"
#include "TPS_Player.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Components/TextRenderComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/DamageEvents.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

ACentralBoss::ACentralBoss()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> TitanSkMesh(
		TEXT("/Script/Engine.SkeletalMesh'/Game/Asset/Boss/TITAN/tripo_convert_6bc06a1a-208c-4dff-b97d-2794059437a1.tripo_convert_6bc06a1a-208c-4dff-b97d-2794059437a1'"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> TitanIdleAnim(
		TEXT("/Script/Engine.AnimSequence'/Game/Asset/Boss/TITAN/Animations/Anim_TITAN_MechIdle.Anim_TITAN_MechIdle'"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> TitanWalkAnim(
		TEXT("/Script/Engine.AnimSequence'/Game/Asset/Boss/TITAN/Animations/Anim_TITAN_MechWalk.Anim_TITAN_MechWalk'"));

	if (TitanIdleAnim.Succeeded())
	{
		IdleAnim = TitanIdleAnim.Object;
	}
	if (TitanWalkAnim.Succeeded())
	{
		WalkAnim = TitanWalkAnim.Object;
	}

	if (GetMesh() != nullptr)
	{
		if (TitanSkMesh.Succeeded())
		{
			GetMesh()->SetSkeletalMesh(TitanSkMesh.Object);
		}
		GetMesh()->SetRelativeLocation(FVector(0.0, 0.0, -88.0));
		GetMesh()->SetRelativeRotation(FRotator(0.0, -90.0, 0.0));
		GetMesh()->SetRelativeScale3D(FVector(1.85, 1.85, 1.85));

		if (IdleAnim != nullptr)
		{
			GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			GetMesh()->AnimationData.AnimToPlay = IdleAnim;
			GetMesh()->AnimationData.bSavedLooping = true;
			GetMesh()->AnimationData.bSavedPlaying = true;
		}
	}

	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->MaxWalkSpeed = ChaseWalkSpeed;
		MoveComp->bRunPhysicsWithNoController = true;
	}

	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	}

	// Chest orange power-core weakpoint collider
	CoreWeakpointSphere = CreateDefaultSubobject<USphereComponent>(TEXT("CoreWeakpointSphere"));
	if (GetMesh() != nullptr)
	{
		CoreWeakpointSphere->SetupAttachment(GetMesh());
	}
	else
	{
		CoreWeakpointSphere->SetupAttachment(RootComponent);
	}
	CoreWeakpointSphere->SetRelativeLocation(FVector(0.0, 14.0, 62.0));
	CoreWeakpointSphere->InitSphereRadius(16.0f);
	CoreWeakpointSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	CoreWeakpointSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	CoreWeakpointSphere->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	CoreWeakpointSphere->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);
	CoreWeakpointSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	CoreWeakpointSphere->ComponentTags.Add(FName(TEXT("Weakpoint")));

	StatusText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("StatusText"));
	StatusText->SetupAttachment(RootComponent);
	StatusText->SetRelativeLocation(FVector(0.f, 0.f, 115.f));
	StatusText->SetHorizontalAlignment(EHTA_Center);
	StatusText->SetWorldSize(32.f);
	StatusText->SetVisibility(false);
	StatusText->SetHiddenInGame(true);

	SetActorScale3D(FVector(3.5f));
}

void ACentralBoss::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ACentralBoss, CurrentHP);
	DOREPLIFETIME(ACentralBoss, bIsAlive);
	DOREPLIFETIME(ACentralBoss, bIsActive);
	DOREPLIFETIME(ACentralBoss, bIsWalking);
}

void ACentralBoss::BeginPlay()
{
	Super::BeginPlay();
	HomeLocation = GetActorLocation();

	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->MaxWalkSpeed = ChaseWalkSpeed;
		MoveComp->bRunPhysicsWithNoController = true;
	}

	if (StatusText != nullptr)
	{
		StatusText->SetVisibility(false);
		StatusText->SetHiddenInGame(true);
	}

	if (HasAuthority())
	{
		// Visible in central plaza immediately in Standby mode; activates when attacked
		bIsAlive = true;
		bIsActive = false;
		bIsWalking = false;
		CurrentHP = MaxHP;
		Multicast_SetBossActive(true);
		ApplyLocomotionAnim(false);
		UpdateStatusText();
	}
}

void ACentralBoss::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!HasAuthority() || GetWorld() == nullptr || !bIsAlive)
	{
		return;
	}

	ATPSAOSGameState* GS = GetWorld()->GetGameState<ATPSAOSGameState>();
	if (GS != nullptr && GS->MatchPhase != EMatchPhase::InProgress)
	{
		return;
	}

	// Optional legacy timer-based activation if bActivateOnFirstHit is disabled
	if (!bActivateOnFirstHit && !bInitialActivationDone && GS != nullptr)
	{
		if (GS->MatchElapsedTime >= InitialActivationTime)
		{
			bInitialActivationDone = true;
			ActivateBoss();
		}
		return;
	}

	if (!bIsActive)
	{
		return;
	}

	AActor* Target = FindNearestPlayerInArena();
	if (Target == nullptr)
	{
		// Walk back to central plaza HomeLocation if displaced
		const FVector ToHome = HomeLocation - GetActorLocation();
		const float DistToHome = ToHome.Size2D();
		if (DistToHome > 120.f)
		{
			const FVector HomeDir = ToHome.GetSafeNormal2D();
			SetActorRotation(FMath::RInterpTo(GetActorRotation(), HomeDir.Rotation(), DeltaTime, 4.0f));
			AddMovementInput(HomeDir, 1.0f);
			SetWalkingState(true);
		}
		else
		{
			SetWalkingState(false);
		}

		// Regenerate slowly if nobody is fighting the boss, then return to Standby
		if (CurrentHP < MaxHP)
		{
			CurrentHP = FMath::Clamp(CurrentHP + (MaxHP * 0.05f * DeltaTime), 0.f, MaxHP);
			OnHealthChanged.Broadcast(CurrentHP, MaxHP);
			UpdateStatusText();
		}
		else if (bActivateOnFirstHit && DistToHome <= 120.f)
		{
			ReturnToStandby();
		}
		return;
	}

	const FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
	const FVector LookDir = ToTarget.GetSafeNormal2D();
	if (!LookDir.IsNearlyZero())
	{
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), LookDir.Rotation(), DeltaTime, 5.0f));
	}

	// Chase player up to ChaseStopDistance while staying within MaxLeashDistance of central plaza
	const float DistToTarget = ToTarget.Size2D();
	const float DistFromHome = FVector::Dist2D(GetActorLocation(), HomeLocation);
	const bool bWithinLeash = (DistFromHome < MaxLeashDistance) ||
		(FVector::Dist2D(Target->GetActorLocation(), HomeLocation) < DistFromHome);

	if (DistToTarget > ChaseStopDistance && bWithinLeash && !LookDir.IsNearlyZero())
	{
		AddMovementInput(LookDir, 1.0f);
		SetWalkingState(true);
	}
	else
	{
		SetWalkingState(false);
	}

	PatternCooldown -= DeltaTime;
	if (PatternCooldown <= 0.f)
	{
		StartNextAttackPattern(Target);
		PatternCooldown = PatternInterval;
	}
}

void ACentralBoss::RespawnBossStandby()
{
	if (!HasAuthority())
	{
		return;
	}

	SetActorLocation(HomeLocation, false, nullptr, ETeleportType::TeleportPhysics);
	CurrentHP = MaxHP;
	bIsAlive = true;
	bIsActive = false;
	OnHealthChanged.Broadcast(CurrentHP, MaxHP);
	Multicast_SetBossActive(true);
	UpdateStatusText();
}

void ACentralBoss::ActivateBoss()
{
	if (!HasAuthority() || !bIsAlive || bIsActive)
	{
		return;
	}

	bIsActive = true;
	bInitialActivationDone = true;
	PatternCooldown = 1.5f;
	OnHealthChanged.Broadcast(CurrentHP, MaxHP);
	UpdateStatusText();

	if (ATPSAOSGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATPSAOSGameState>() : nullptr)
	{
		GS->bIsBossActive = true;
		GS->Multicast_BroadcastAnnouncement(FText::FromString(TEXT("SIEGE-01 : TITAN Activated!")));
	}
}

void ACentralBoss::ReturnToStandby()
{
	if (!HasAuthority() || !bIsActive)
	{
		return;
	}

	bIsActive = false;
	SetWalkingState(false);
	if (GetWorld() != nullptr)
	{
		GetWorld()->GetTimerManager().ClearTimer(TelegraphTimerHandle);
	}
	UpdateStatusText();

	if (ATPSAOSGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATPSAOSGameState>() : nullptr)
	{
		GS->bIsBossActive = false;
	}
}

bool ACentralBoss::IsWeakpointHit(FDamageEvent const& DamageEvent, FVector& OutHitLocation) const
{
	const FVector CoreWorldLoc = (CoreWeakpointSphere != nullptr)
		? CoreWeakpointSphere->GetComponentLocation()
		: (GetActorLocation() + FVector(0.f, 0.f, 100.f));

	OutHitLocation = CoreWorldLoc;

	if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		const FPointDamageEvent& PointEvent = static_cast<const FPointDamageEvent&>(DamageEvent);
		const FHitResult& Hit = PointEvent.HitInfo;
		OutHitLocation = Hit.ImpactPoint.IsNearlyZero() ? CoreWorldLoc : FVector(Hit.ImpactPoint);

		// 1. Direct hit on chest CoreWeakpointSphere
		if (Hit.Component.IsValid() && (Hit.Component.Get() == CoreWeakpointSphere || Hit.Component->ComponentHasTag(FName(TEXT("Weakpoint")))))
		{
			return true;
		}

		// 2. Weakpoint bone names (chest core / head / shoulder vents)
		const FString BoneStr = Hit.BoneName.ToString().ToLower();
		if (BoneStr.Contains(TEXT("spine_02")) || BoneStr.Contains(TEXT("spine_03")) ||
			BoneStr.Contains(TEXT("spine_04")) || BoneStr.Contains(TEXT("spine_05")) ||
			BoneStr.Contains(TEXT("head")) || BoneStr.Contains(TEXT("neck")) ||
			BoneStr.Contains(TEXT("clavicle")))
		{
			return true;
		}

		// 3. Proximity to glowing orange chest power core
		if (!Hit.ImpactPoint.IsNearlyZero() && FVector::Dist(FVector(Hit.ImpactPoint), CoreWorldLoc) <= WeakpointCoreWorldRadius)
		{
			return true;
		}
	}

	return false;
}

AActor* ACentralBoss::FindNearestPlayerInArena() const
{
	if (GetWorld() == nullptr)
	{
		return nullptr;
	}

	const float RadiusSq = FMath::Square(AggroRadius);
	AActor* Best = nullptr;
	float BestDistSq = RadiusSq;

	for (TActorIterator<ATPS_Player> It(GetWorld()); It; ++It)
	{
		ATPS_Player* Player = *It;
		if (Player != nullptr && TPSAOSTeamUtils::IsActorAlive(Player))
		{
			const float DistSq = FVector::DistSquared(HomeLocation, Player->GetActorLocation());
			if (DistSq <= BestDistSq)
			{
				BestDistSq = DistSq;
				Best = Player;
			}
		}
	}
	return Best;
}

void ACentralBoss::StartNextAttackPattern(AActor* PrimaryTarget)
{
	if (PrimaryTarget == nullptr || GetWorld() == nullptr)
	{
		return;
	}

	PendingPattern = static_cast<EBossAttackPattern>(NextPatternIndex % 3);
	NextPatternIndex++;

	float TelegraphRadius = ShockwaveRadius;
	switch (PendingPattern)
	{
	case EBossAttackPattern::MachineGunCone:
		PendingTargetLoc = PrimaryTarget->GetActorLocation();
		TelegraphRadius = AggroRadius;
		break;
	case EBossAttackPattern::GroundShockwave:
		PendingTargetLoc = GetActorLocation();
		TelegraphRadius = ShockwaveRadius;
		break;
	case EBossAttackPattern::ArtilleryStrike:
		PendingTargetLoc = PrimaryTarget->GetActorLocation();
		TelegraphRadius = ArtilleryRadius;
		break;
	}

	Multicast_NotifyTelegraph(PendingPattern, PendingTargetLoc, TelegraphRadius);

	GetWorld()->GetTimerManager().SetTimer(
		TelegraphTimerHandle,
		this,
		&ACentralBoss::ExecutePendingPattern,
		PatternTelegraphDelay,
		false
	);
}

void ACentralBoss::ExecutePendingPattern()
{
	if (!HasAuthority() || !bIsAlive || !bIsActive || GetWorld() == nullptr)
	{
		return;
	}

	FDamageEvent DmgEvent;

	for (TActorIterator<ATPS_Player> It(GetWorld()); It; ++It)
	{
		ATPS_Player* Player = *It;
		if (Player == nullptr || !TPSAOSTeamUtils::IsActorAlive(Player))
		{
			continue;
		}

		const FVector PlayerLoc = Player->GetActorLocation();
		if (PendingPattern == EBossAttackPattern::MachineGunCone)
		{
			const FVector BossToPlayer = PlayerLoc - GetActorLocation();
			const float Dist = BossToPlayer.Size();
			if (Dist <= AggroRadius)
			{
				const FVector Forward = (PendingTargetLoc - GetActorLocation()).GetSafeNormal2D();
				const float CosAngle = FVector::DotProduct(Forward, BossToPlayer.GetSafeNormal2D());
				// ~60 degree cone (half-angle 30 deg -> cos(30) ~= 0.866)
				if (CosAngle >= 0.866f)
				{
					Player->TakeDamage(MachineGunDamage, DmgEvent, GetController(), this);
				}
			}
		}
		else if (PendingPattern == EBossAttackPattern::GroundShockwave)
		{
			if (FVector::Dist(GetActorLocation(), PlayerLoc) <= ShockwaveRadius)
			{
				Player->TakeDamage(ShockwaveDamage, DmgEvent, GetController(), this);
			}
		}
		else if (PendingPattern == EBossAttackPattern::ArtilleryStrike)
		{
			if (FVector::Dist(PendingTargetLoc, PlayerLoc) <= ArtilleryRadius)
			{
				Player->TakeDamage(ArtilleryDamage, DmgEvent, GetController(), this);
			}
		}
	}
}

float ACentralBoss::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
                               AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || !bIsAlive || DamageAmount <= 0.f)
	{
		return 0.f;
	}

	// Preemptive attack provokes TITAN from Standby -> Active combat!
	if (!bIsActive && bActivateOnFirstHit)
	{
		ActivateBoss();
	}

	FVector HitLoc = GetActorLocation();
	const bool bWeakpoint = IsWeakpointHit(DamageEvent, HitLoc);
	const float Multiplier = bWeakpoint ? WeakpointDamageMultiplier : HeavyArmorDamageMultiplier;
	const float ScaledDamage = DamageAmount * Multiplier;

	const float ActualDamage = FMath::Min(CurrentHP, ScaledDamage);
	CurrentHP = FMath::Clamp(CurrentHP - ActualDamage, 0.f, MaxHP);
	OnHealthChanged.Broadcast(CurrentHP, MaxHP);

	if (bWeakpoint)
	{
		Multicast_NotifyWeakpointHit(HitLoc, ActualDamage);
	}
	UpdateStatusText();

	if (CurrentHP <= 0.f)
	{
		bIsAlive = false;
		bIsActive = false;
		if (GetWorld() != nullptr)
		{
			GetWorld()->GetTimerManager().ClearTimer(TelegraphTimerHandle);
		}
		Multicast_SetBossActive(false);

		if (ATPSAOSGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATPSAOSGameState>() : nullptr)
		{
			GS->bIsBossActive = false;
		}

		// Last-hit team wins boss reward (Design doc 11.4)
		ETeamType KillerTeam = TPSAOSTeamUtils::GetActorTeam(DamageCauser);
		if (KillerTeam == ETeamType::None && EventInstigator != nullptr)
		{
			KillerTeam = TPSAOSTeamUtils::GetActorTeam(EventInstigator->GetPawn());
		}

		if (ATPSAOSGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATPSAOSGameMode>() : nullptr)
		{
			GM->GrantBossReward(KillerTeam);
		}

		if (GetWorld() != nullptr)
		{
			GetWorld()->GetTimerManager().SetTimer(RespawnTimerHandle, this, &ACentralBoss::RespawnBossStandby, RespawnTime, false);
		}
	}

	return ActualDamage;
}

void ACentralBoss::Multicast_SetBossActive_Implementation(bool bAliveVisible)
{
	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionEnabled(bAliveVisible ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}
	if (CoreWeakpointSphere != nullptr)
	{
		CoreWeakpointSphere->SetCollisionEnabled(bAliveVisible ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	}
	if (GetMesh() != nullptr)
	{
		GetMesh()->SetVisibility(bAliveVisible, true);
	}
	if (StatusText != nullptr)
	{
		StatusText->SetVisibility(bAliveVisible);
	}
}

void ACentralBoss::Multicast_NotifyTelegraph_Implementation(EBossAttackPattern Pattern, FVector_NetQuantize TargetLocation, float Radius)
{
	OnPatternTelegraph.Broadcast(Pattern, TargetLocation, Radius);

	if (UWorld* World = GetWorld())
	{
		const FVector GroundCenter(TargetLocation.X, TargetLocation.Y, 20.f);
		if (Pattern == EBossAttackPattern::GroundShockwave)
		{
			DrawDebugCircle(World, GroundCenter, Radius, 48, FColor::Orange, false, PatternTelegraphDelay, 0, 12.f, FVector(1, 0, 0), FVector(0, 1, 0), false);
		}
		else if (Pattern == EBossAttackPattern::ArtilleryStrike)
		{
			DrawDebugCircle(World, GroundCenter, Radius, 36, FColor::Red, false, PatternTelegraphDelay, 0, 12.f, FVector(1, 0, 0), FVector(0, 1, 0), false);
		}
		else if (Pattern == EBossAttackPattern::MachineGunCone)
		{
			const FVector Start = GetActorLocation() + FVector(0.f, 0.f, 40.f);
			const FVector Dir = (FVector(TargetLocation) - GetActorLocation()).GetSafeNormal2D();
			DrawDebugCone(World, Start, Dir, Radius, FMath::DegreesToRadians(30.f), FMath::DegreesToRadians(5.f), 16, FColor::Yellow, false, PatternTelegraphDelay, 0, 6.f);
		}
	}
}

void ACentralBoss::Multicast_NotifyWeakpointHit_Implementation(FVector_NetQuantize HitLocation, float FinalDamage)
{
	OnWeakpointHit.Broadcast(HitLocation, FinalDamage);
	bShowWeakpointFlash = true;
	UpdateStatusText();

	if (UWorld* World = GetWorld())
	{
		DrawDebugSphere(World, HitLocation, 45.f, 12, FColor::Orange, false, 0.4f, 0, 5.f);
		World->GetTimerManager().SetTimer(
			WeakpointFlashTimerHandle,
			FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				bShowWeakpointFlash = false;
				UpdateStatusText();
			}),
			0.75f,
			false
		);
	}
}

void ACentralBoss::OnRep_Health()
{
	OnHealthChanged.Broadcast(CurrentHP, MaxHP);
	UpdateStatusText();
}

void ACentralBoss::OnRep_IsWalking()
{
	ApplyLocomotionAnim(bIsWalking);
}

void ACentralBoss::SetWalkingState(bool bNewWalking)
{
	if (bIsWalking == bNewWalking)
	{
		return;
	}
	bIsWalking = bNewWalking;
	ApplyLocomotionAnim(bIsWalking);
}

void ACentralBoss::ApplyLocomotionAnim(bool bWalking)
{
	if (GetMesh() == nullptr)
	{
		return;
	}
	UAnimSequence* TargetAnim = bWalking ? WalkAnim : IdleAnim;
	if (TargetAnim != nullptr)
	{
		GetMesh()->PlayAnimation(TargetAnim, true);
	}
}

void ACentralBoss::UpdateStatusText()
{
	if (StatusText == nullptr)
	{
		return;
	}

	if (bShowWeakpointFlash)
	{
		StatusText->SetTextRenderColor(FColor::Red);
		StatusText->SetText(FText::FromString(FString::Printf(TEXT("[SIEGE-01 : TITAN]\nWEAKPOINT x2!  %.0f / %.0f"), CurrentHP, MaxHP)));
	}
	else if (!bIsActive)
	{
		StatusText->SetTextRenderColor(FColor::Yellow);
		StatusText->SetText(FText::FromString(FString::Printf(TEXT("[SIEGE-01 : TITAN]\n[STANDBY] %.0f / %.0f"), CurrentHP, MaxHP)));
	}
	else
	{
		StatusText->SetTextRenderColor(FColor::Orange);
		StatusText->SetText(FText::FromString(FString::Printf(TEXT("[SIEGE-01 : TITAN]\n%.0f / %.0f"), CurrentHP, MaxHP)));
	}
}
