#include "ProductionCore.h"

#include "PlayerStatComp.h"
#include "TPSAOSGameMode.h"
#include "TPS_Player.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"

AProductionCore::AProductionCore()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	CoreMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CoreMesh"));
	RootComponent = CoreMesh;
}

void AProductionCore::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AProductionCore, Team);
	DOREPLIFETIME(AProductionCore, CurrentHP);
	DOREPLIFETIME(AProductionCore, bIsImmune);
	DOREPLIFETIME(AProductionCore, bIsDestroyed);
}

void AProductionCore::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		CurrentHP = MaxHP;
		bIsImmune = true;
		bIsDestroyed = false;
	}
}

void AProductionCore::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!HasAuthority() || bIsDestroyed || GetWorld() == nullptr)
	{
		return;
	}

	// Base healing for friendly players near core
	const float HealRadiusSq = FMath::Square(BaseHealRadius);
	const FVector MyLoc = GetActorLocation();

	for (TActorIterator<ATPS_Player> It(GetWorld()); It; ++It)
	{
		ATPS_Player* Player = *It;
		if (Player != nullptr && TPSAOSTeamUtils::GetActorTeam(Player) == Team && TPSAOSTeamUtils::IsActorAlive(Player))
		{
			if (FVector::DistSquared(MyLoc, Player->GetActorLocation()) <= HealRadiusSq)
			{
				if (Player->playerStatComponent != nullptr)
				{
					Player->playerStatComponent->Heal(BaseHealPerSecond * DeltaTime);
				}
			}
		}
	}
}

void AProductionCore::SetImmune(bool bNewImmune)
{
	if (!HasAuthority() || bIsImmune == bNewImmune)
	{
		return;
	}
	bIsImmune = bNewImmune;
	OnImmunityChanged.Broadcast(bIsImmune);
}

float AProductionCore::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
                                  AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || bIsDestroyed || bIsImmune || DamageAmount <= 0.f)
	{
		return 0.f;
	}
	if (DamageCauser != nullptr && !TPSAOSTeamUtils::AreEnemies(this, DamageCauser))
	{
		return 0.f;
	}

	float FinalDamage = DamageAmount;
	if (DamageCauser != nullptr && DamageCauser->IsA<ATPS_Player>())
	{
		FinalDamage *= PlayerDamageMultiplier;
	}

	const float ActualDamage = FMath::Min(CurrentHP, FinalDamage);
	CurrentHP = FMath::Clamp(CurrentHP - ActualDamage, 0.f, MaxHP);
	OnHealthChanged.Broadcast(CurrentHP, MaxHP);

	if (CurrentHP <= 0.f)
	{
		bIsDestroyed = true;
		if (ATPSAOSGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ATPSAOSGameMode>() : nullptr)
		{
			GM->NotifyCoreDestroyed(this);
		}
	}

	return ActualDamage;
}

void AProductionCore::OnRep_Health()
{
	OnHealthChanged.Broadcast(CurrentHP, MaxHP);
}

void AProductionCore::OnRep_Immune()
{
	OnImmunityChanged.Broadcast(bIsImmune);
}
