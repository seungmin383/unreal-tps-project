#include "ProductionCore.h"

#include "PlayerStatComp.h"
#include "TPSAOSGameMode.h"
#include "TPS_Player.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

AProductionCore::AProductionCore()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	CoreMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CoreMesh"));
	RootComponent = CoreMesh;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeAsset(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeAsset.Succeeded())
	{
		CoreMesh->SetStaticMesh(CubeAsset.Object);
		CoreMesh->SetWorldScale3D(FVector(2.5f, 2.5f, 2.5f));
	}

	StatusText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("StatusText"));
	StatusText->SetupAttachment(RootComponent);
	StatusText->SetRelativeLocation(FVector(0.f, 0.f, 80.f));
	StatusText->SetHorizontalAlignment(EHTA_Center);
	StatusText->SetWorldSize(42.f);
	StatusText->SetVisibility(false);
	StatusText->SetHiddenInGame(true);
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
	if (StatusText != nullptr)
	{
		StatusText->SetVisibility(false);
		StatusText->SetHiddenInGame(true);
	}
	UpdateStatusText();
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
	if (StatusText != nullptr)
	{
		StatusText->SetVisibility(false);
		StatusText->SetHiddenInGame(true);
	}
	UpdateStatusText();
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
	if (StatusText != nullptr)
	{
		StatusText->SetVisibility(false);
		StatusText->SetHiddenInGame(true);
	}
	UpdateStatusText();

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
	if (StatusText != nullptr)
	{
		StatusText->SetVisibility(false);
		StatusText->SetHiddenInGame(true);
	}
	UpdateStatusText();
}

void AProductionCore::OnRep_Immune()
{
	OnImmunityChanged.Broadcast(bIsImmune);
	if (StatusText != nullptr)
	{
		StatusText->SetVisibility(false);
		StatusText->SetHiddenInGame(true);
	}
	UpdateStatusText();
}

void AProductionCore::UpdateStatusText()
{
	if (StatusText == nullptr)
	{
		return;
	}
	const FString TeamLabel = (Team == ETeamType::Blue) ? TEXT("BLUE") : TEXT("RED");
	const FString ImmuneLabel = bIsImmune ? TEXT(" [IMMUNE]") : TEXT("");
	StatusText->SetTextRenderColor((Team == ETeamType::Blue) ? FColor::Cyan : FColor::Red);
	StatusText->SetText(FText::FromString(FString::Printf(TEXT("[%s CORE]%s\n%.0f / %.0f"), *TeamLabel, *ImmuneLabel, CurrentHP, MaxHP)));
}
