#include "TurretActor.h"

#include "RobotMinion.h"
#include "TPSAOSGameMode.h"
#include "TPS_Player.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/DamageEvents.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

ATurretActor::ATurretActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	TurretMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TurretMesh"));
	RootComponent = TurretMesh;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderAsset(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (CylinderAsset.Succeeded())
	{
		TurretMesh->SetStaticMesh(CylinderAsset.Object);
		TurretMesh->SetWorldScale3D(FVector(1.3f, 1.3f, 3.0f));
	}

	StatusText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("StatusText"));
	StatusText->SetupAttachment(RootComponent);
	StatusText->SetRelativeLocation(FVector(0.f, 0.f, 80.f));
	StatusText->SetHorizontalAlignment(EHTA_Center);
	StatusText->SetWorldSize(36.f);
}

void ATurretActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATurretActor, Team);
	DOREPLIFETIME(ATurretActor, CurrentHP);
	DOREPLIFETIME(ATurretActor, bIsDestroyed);
}

void ATurretActor::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		CurrentHP = MaxHP;
		bIsDestroyed = false;
	}
	UpdateStatusText();
}

void ATurretActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!HasAuthority() || bIsDestroyed)
	{
		return;
	}

	AttackCooldown -= DeltaTime;
	if (AttackCooldown <= 0.f)
	{
		if (AActor* Target = FindBestTarget())
		{
			PerformAttack(Target);
			AttackCooldown = AttackInterval;
		}
	}
}

bool ATurretActor::HasEnemyMinionInRange() const
{
	if (GetWorld() == nullptr)
	{
		return false;
	}

	const float RangeSq = FMath::Square(AttackRange);
	const FVector MyLoc = GetActorLocation();

	for (TActorIterator<ARobotMinion> It(GetWorld()); It; ++It)
	{
		ARobotMinion* Minion = *It;
		if (Minion != nullptr && TPSAOSTeamUtils::IsActorAlive(Minion) && TPSAOSTeamUtils::AreEnemies(this, Minion))
		{
			if (FVector::DistSquared(MyLoc, Minion->GetActorLocation()) <= RangeSq)
			{
				return true;
			}
		}
	}
	return false;
}

AActor* ATurretActor::FindBestTarget() const
{
	if (GetWorld() == nullptr)
	{
		return nullptr;
	}

	const float RangeSq = FMath::Square(AttackRange);
	const FVector MyLoc = GetActorLocation();

	// Priority 1: Closest enemy minion in range
	AActor* BestMinion = nullptr;
	float BestMinionDistSq = RangeSq;
	for (TActorIterator<ARobotMinion> It(GetWorld()); It; ++It)
	{
		ARobotMinion* Minion = *It;
		if (Minion != nullptr && TPSAOSTeamUtils::IsActorAlive(Minion) && TPSAOSTeamUtils::AreEnemies(this, Minion))
		{
			const float DistSq = FVector::DistSquared(MyLoc, Minion->GetActorLocation());
			if (DistSq <= BestMinionDistSq)
			{
				BestMinionDistSq = DistSq;
				BestMinion = Minion;
			}
		}
	}
	if (BestMinion != nullptr)
	{
		return BestMinion;
	}

	// Priority 2: Closest enemy player in range
	AActor* BestPlayer = nullptr;
	float BestPlayerDistSq = RangeSq;
	for (TActorIterator<ATPS_Player> It(GetWorld()); It; ++It)
	{
		ATPS_Player* Player = *It;
		if (Player != nullptr && TPSAOSTeamUtils::IsActorAlive(Player) && TPSAOSTeamUtils::AreEnemies(this, Player))
		{
			const float DistSq = FVector::DistSquared(MyLoc, Player->GetActorLocation());
			if (DistSq <= BestPlayerDistSq)
			{
				BestPlayerDistSq = DistSq;
				BestPlayer = Player;
			}
		}
	}
	return BestPlayer;
}

void ATurretActor::PerformAttack(AActor* Target)
{
	if (Target == nullptr)
	{
		return;
	}
	FDamageEvent DmgEvent;
	Target->TakeDamage(AttackDamage, DmgEvent, nullptr, this);
	Multicast_OnAttackVisual(Target->GetActorLocation());
}

void ATurretActor::Multicast_OnAttackVisual_Implementation(FVector_NetQuantize TargetLocation)
{
	// Hook for Blueprint/VFX laser or muzzle tracer
}

float ATurretActor::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
                               AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || bIsDestroyed || DamageAmount <= 0.f)
	{
		return 0.f;
	}
	if (DamageCauser != nullptr && !TPSAOSTeamUtils::AreEnemies(this, DamageCauser))
	{
		return 0.f;
	}

	float FinalDamage = DamageAmount;

	// Design doc 12.3: players deal 35% to structures, and 8.75% without friendly minions in range
	if (DamageCauser != nullptr && DamageCauser->IsA<ATPS_Player>())
	{
		FinalDamage *= PlayerDamageMultiplier;
		if (!HasEnemyMinionInRange())
		{
			FinalDamage *= NoMinionProtectionMultiplier;
		}
	}

	const float ActualDamage = FMath::Min(CurrentHP, FinalDamage);
	CurrentHP = FMath::Clamp(CurrentHP - ActualDamage, 0.f, MaxHP);
	OnHealthChanged.Broadcast(CurrentHP, MaxHP);
	UpdateStatusText();

	if (CurrentHP <= 0.f)
	{
		bIsDestroyed = true;
		OnRep_Destroyed();
		OnTurretDestroyed.Broadcast(this);

		if (ATPSAOSGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATPSAOSGameMode>() : nullptr)
		{
			GM->NotifyTurretDestroyed(this);
		}
	}

	return ActualDamage;
}

void ATurretActor::OnRep_Health()
{
	OnHealthChanged.Broadcast(CurrentHP, MaxHP);
	UpdateStatusText();
}

void ATurretActor::OnRep_Destroyed()
{
	if (bIsDestroyed && TurretMesh != nullptr)
	{
		TurretMesh->SetVisibility(false, true);
		TurretMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	UpdateStatusText();
}

void ATurretActor::UpdateStatusText()
{
	if (StatusText == nullptr)
	{
		return;
	}
	const FString TeamLabel = (Team == ETeamType::Blue) ? TEXT("BLUE") : TEXT("RED");
	StatusText->SetTextRenderColor((Team == ETeamType::Blue) ? FColor::Cyan : FColor::Red);
	StatusText->SetText(FText::FromString(FString::Printf(TEXT("[%s TURRET]\n%.0f / %.0f"), *TeamLabel, CurrentHP, MaxHP)));
	StatusText->SetVisibility(!bIsDestroyed);
}
