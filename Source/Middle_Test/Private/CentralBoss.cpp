#include "CentralBoss.h"

#include "TPSAOSGameMode.h"
#include "TPSAOSGameState.h"
#include "TPS_Player.h"
#include "Components/CapsuleComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/DamageEvents.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

ACentralBoss::ACentralBoss()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> DefaultSkMesh(
		TEXT("/Script/Engine.SkeletalMesh'/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple'"));
	if (DefaultSkMesh.Succeeded() && GetMesh() != nullptr)
	{
		GetMesh()->SetSkeletalMesh(DefaultSkMesh.Object);
		GetMesh()->SetRelativeLocation(FVector(0.0, 0.0, -90.0));
		GetMesh()->SetRelativeRotation(FRotator(0.0, -90.0, 0.0));
	}

	StatusText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("StatusText"));
	StatusText->SetupAttachment(RootComponent);
	StatusText->SetRelativeLocation(FVector(0.f, 0.f, 140.f));
	StatusText->SetHorizontalAlignment(EHTA_Center);
	StatusText->SetWorldSize(36.f);

	SetActorScale3D(FVector(2.2f));
}

void ACentralBoss::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ACentralBoss, CurrentHP);
	DOREPLIFETIME(ACentralBoss, bIsActive);
}

void ACentralBoss::BeginPlay()
{
	Super::BeginPlay();
	HomeLocation = GetActorLocation();

	if (HasAuthority())
	{
		bIsActive = false;
		CurrentHP = MaxHP;
		Multicast_SetBossActive(false);
	}
}

void ACentralBoss::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!HasAuthority() || GetWorld() == nullptr)
	{
		return;
	}

	ATPSAOSGameState* GS = GetWorld()->GetGameState<ATPSAOSGameState>();
	if (GS == nullptr || GS->MatchPhase != EMatchPhase::InProgress)
	{
		return;
	}

	if (!bInitialActivationDone)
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
		// Regenerate slowly if nobody is fighting the boss
		if (CurrentHP < MaxHP)
		{
			CurrentHP = FMath::Clamp(CurrentHP + (MaxHP * 0.05f * DeltaTime), 0.f, MaxHP);
			OnHealthChanged.Broadcast(CurrentHP, MaxHP);
		}
		return;
	}

	const FVector LookDir = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	if (!LookDir.IsNearlyZero())
	{
		SetActorRotation(LookDir.Rotation());
	}

	PatternCooldown -= DeltaTime;
	if (PatternCooldown <= 0.f)
	{
		StartNextAttackPattern(Target);
		PatternCooldown = PatternInterval;
	}
}

void ACentralBoss::ActivateBoss()
{
	if (!HasAuthority())
	{
		return;
	}

	SetActorLocation(HomeLocation, false, nullptr, ETeleportType::TeleportPhysics);
	CurrentHP = MaxHP;
	bIsActive = true;
	PatternCooldown = 2.0f;
	OnHealthChanged.Broadcast(CurrentHP, MaxHP);
	UpdateStatusText();
	Multicast_SetBossActive(true);

	if (ATPSAOSGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATPSAOSGameState>() : nullptr)
	{
		GS->bIsBossActive = true;
		GS->Multicast_BroadcastAnnouncement(FText::FromString(TEXT("Central Siege Boss Activated!")));
	}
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
	if (!HasAuthority() || !bIsActive || GetWorld() == nullptr)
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
	if (!HasAuthority() || !bIsActive || DamageAmount <= 0.f)
	{
		return 0.f;
	}

	const float ActualDamage = FMath::Min(CurrentHP, DamageAmount);
	CurrentHP = FMath::Clamp(CurrentHP - ActualDamage, 0.f, MaxHP);
	OnHealthChanged.Broadcast(CurrentHP, MaxHP);
	UpdateStatusText();

	if (CurrentHP <= 0.f)
	{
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
			GetWorld()->GetTimerManager().SetTimer(RespawnTimerHandle, this, &ACentralBoss::ActivateBoss, RespawnTime, false);
		}
	}

	return ActualDamage;
}

void ACentralBoss::Multicast_SetBossActive_Implementation(bool bActive)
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

void ACentralBoss::Multicast_NotifyTelegraph_Implementation(EBossAttackPattern Pattern, FVector_NetQuantize TargetLocation, float Radius)
{
	OnPatternTelegraph.Broadcast(Pattern, TargetLocation, Radius);
}

void ACentralBoss::OnRep_Health()
{
	OnHealthChanged.Broadcast(CurrentHP, MaxHP);
	UpdateStatusText();
}

void ACentralBoss::UpdateStatusText()
{
	if (StatusText == nullptr)
	{
		return;
	}
	StatusText->SetTextRenderColor(FColor::Orange);
	StatusText->SetText(FText::FromString(FString::Printf(TEXT("[CENTRAL BOSS]\n%.0f / %.0f"), CurrentHP, MaxHP)));
}
