#include "ProductionCore.h"

#include "PlayerStatComp.h"
#include "TPSAOSFeel.h"
#include "TPSAOSGameMode.h"
#include "TPSAOSGameState.h"
#include "TPS_Player.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/DamageEvents.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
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

	ImmunityShieldMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ImmunityShieldMesh"));
	ImmunityShieldMesh->SetupAttachment(RootComponent);
	ImmunityShieldMesh->SetUsingAbsoluteScale(true);
	ImmunityShieldMesh->SetRelativeLocation(FVector::ZeroVector);
	const float InitialDomeScale = ShieldRadius / 50.f;
	ImmunityShieldMesh->SetWorldScale3D(FVector(InitialDomeScale, InitialDomeScale, InitialDomeScale * 0.88f));
	ImmunityShieldMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ImmunityShieldMesh->SetCastShadow(false);
	ImmunityShieldMesh->SetReceivesDecals(false);
	ImmunityShieldMesh->SetVisibility(true);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> ShieldSphereAsset(
		TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (ShieldSphereAsset.Succeeded())
	{
		ImmunityShieldMesh->SetStaticMesh(ShieldSphereAsset.Object);
	}

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShieldMatAsset(
		TEXT("/Game/Asset/Turret/M_TurretHexShield.M_TurretHexShield"));
	if (ShieldMatAsset.Succeeded())
	{
		ShieldMaterial = ShieldMatAsset.Object;
		ImmunityShieldMesh->SetMaterial(0, ShieldMaterial);
	}
}

void AProductionCore::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	EnsureShieldSetup();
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
	ShieldFadeAlpha = (bIsImmune && !bIsDestroyed) ? 1.f : 0.f;
	ShieldHitFlash = 0.f;
	EnsureShieldSetup();
	UpdateShieldVisual(0.f);
	UpdateStatusText();
}

void AProductionCore::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UpdateShieldVisual(DeltaTime);

	if (!HasAuthority() || bIsDestroyed || GetWorld() == nullptr)
	{
		return;
	}

	// Base healing for friendly players near core (throttled to ~5 Hz for performance)
	const float HealInterval = 0.2f;
	const float NowTime = GetWorld()->GetTimeSeconds();
	if (FMath::Fmod(NowTime, HealInterval) < DeltaTime)
	{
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
						Player->playerStatComponent->Heal(BaseHealPerSecond * HealInterval);
					}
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
	if (!HasAuthority() || bIsDestroyed || DamageAmount <= 0.f)
	{
		return 0.f;
	}
	if (const ATPSAOSGameState* GS = GetWorld() ? GetWorld()->GetGameState<ATPSAOSGameState>() : nullptr)
	{
		if (GS->MatchPhase == EMatchPhase::Ended)
		{
			return 0.f;
		}
	}
	if (DamageCauser != nullptr && !TPSAOSTeamUtils::AreEnemies(this, DamageCauser))
	{
		return 0.f;
	}
	if (bIsImmune)
	{
		Multicast_OnImmuneHit();
		return 0.f;
	}

	// Capture actual world-space Impact Point from the killing/latest attack
	if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		const FPointDamageEvent& PtEvent = static_cast<const FPointDamageEvent&>(DamageEvent);
		if (!PtEvent.HitInfo.ImpactPoint.IsNearlyZero())
		{
			LastHitImpactPoint = PtEvent.HitInfo.ImpactPoint;
			bHasValidLastImpact = true;
		}
	}
	else if (DamageEvent.IsOfType(FRadialDamageEvent::ClassID))
	{
		const FRadialDamageEvent& RadEvent = static_cast<const FRadialDamageEvent&>(DamageEvent);
		if (RadEvent.ComponentHits.Num() > 0 && !RadEvent.ComponentHits[0].ImpactPoint.IsNearlyZero())
		{
			LastHitImpactPoint = RadEvent.ComponentHits[0].ImpactPoint;
			bHasValidLastImpact = true;
		}
		else if (!RadEvent.Origin.IsNearlyZero())
		{
			LastHitImpactPoint = RadEvent.Origin;
			bHasValidLastImpact = true;
		}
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
		OnRep_Destroyed();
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
	if (!bIsImmune && !bIsDestroyed)
	{
		// Shield shatter audio cue when core becomes vulnerable
		TPSAOSFeel::PlaySound3D(GetWorld(), TEXT("/Game/Asset/StarterContent/Audio/Fire_Sparks01.Fire_Sparks01"), GetActorLocation(), ETPSAudioRange::BossGlobal, 0.95f, 0.72f, 0.80f);
	}
}

void AProductionCore::OnRep_Destroyed()
{
	if (!bIsDestroyed)
	{
		return;
	}
	// Keep CoreMesh visible during the pre-explosion cinematic destabilization phase!
	// Actual model hide + explosion occurs when TriggerCinematicExplosionVisual() fires at t = CoreExplosionDelay.
	if (ImmunityShieldMesh != nullptr)
	{
		ImmunityShieldMesh->SetVisibility(false);
	}
	if (StatusText != nullptr)
	{
		StatusText->SetVisibility(false);
		StatusText->SetHiddenInGame(true);
	}
}

FVector AProductionCore::GetLastHitImpactPoint() const
{
	if (bHasValidLastImpact)
	{
		return LastHitImpactPoint;
	}
	return GetActorLocation() + FVector(0.f, 0.f, 160.f);
}

void AProductionCore::TriggerCinematicOverloadVisual(float Intensity, const FVector& ImpactPos)
{
	if (bCinematicExplodedVisual || GetWorld() == nullptr)
	{
		return;
	}
	// Destabilizing core jitter & energy discharge at the final impact point
	if (CoreMesh != nullptr)
	{
		const float Jitter = 6.f * FMath::Clamp(Intensity, 0.f, 1.5f);
		CoreMesh->SetRelativeLocation(FVector(
			FMath::FRandRange(-Jitter, Jitter),
			FMath::FRandRange(-Jitter, Jitter),
			FMath::FRandRange(-Jitter * 0.5f, Jitter * 0.5f)));
	}
	TPSAOSFeel::SpawnCascade(GetWorld(), TEXT("/Game/Fab/SoulCity/EffectsMobileOpt/Sparks/ParticleSystems/P_WeldSparks.P_WeldSparks"), ImpactPos, FRotator::ZeroRotator, FVector(1.35f + Intensity * 0.45f), 0.28f, 0.75f);
	TPSAOSFeel::SpawnNiagara(GetWorld(), TEXT("/Game/Variant_Combat/VFX/NS_Damage.NS_Damage"), ImpactPos, FRotator::ZeroRotator, FVector(1.45f + Intensity * 0.55f), 0.28f, 0.75f);
	if (Intensity >= 0.75f)
	{
		TPSAOSFeel::SpawnNiagara(GetWorld(), TEXT("/Game/Fire_EXP_Vol01_Free/Niagara/EXP/NS_Sub_EXP_Small_002.NS_Sub_EXP_Small_002"), ImpactPos + FVector(FMath::FRandRange(-85.f, 85.f), FMath::FRandRange(-85.f, 85.f), FMath::FRandRange(-40.f, 60.f)), FRotator::ZeroRotator, FVector(0.95f));
	}
}

void AProductionCore::TriggerCinematicExplosionVisual()
{
	if (bCinematicExplodedVisual)
	{
		return;
	}
	bCinematicExplodedVisual = true;
	if (CoreMesh != nullptr)
	{
		CoreMesh->SetRelativeLocation(FVector::ZeroVector);
		CoreMesh->SetVisibility(false, true);
		CoreMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (ImmunityShieldMesh != nullptr)
	{
		ImmunityShieldMesh->SetVisibility(false);
	}
	TPSAOSFeel::PlayStructureExplosion(GetWorld(), GetActorLocation(), true);
}

void AProductionCore::Multicast_OnImmuneHit_Implementation()
{
	if (!bIsImmune || bIsDestroyed)
	{
		return;
	}
	EnsureShieldSetup();
	ShieldHitFlash = 1.f;
	ShieldFadeAlpha = 1.f;
	if (ImmunityShieldMesh != nullptr)
	{
		ImmunityShieldMesh->SetVisibility(true);
	}
	TPSAOSFeel::PlayBulletImpact(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 220.f), FVector::UpVector, ETPSImpactSurface::Shield);
}

void AProductionCore::EnsureShieldSetup()
{
	if (ImmunityShieldMesh == nullptr && RootComponent != nullptr)
	{
		ImmunityShieldMesh = NewObject<UStaticMeshComponent>(this, TEXT("ImmunityShieldMesh"));
		if (ImmunityShieldMesh != nullptr)
		{
			ImmunityShieldMesh->SetupAttachment(RootComponent);
			ImmunityShieldMesh->RegisterComponent();
		}
	}
	if (ImmunityShieldMesh == nullptr)
	{
		return;
	}

	if (ImmunityShieldMesh->GetStaticMesh() == nullptr)
	{
		if (UStaticMesh* SphereMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")))
		{
			ImmunityShieldMesh->SetStaticMesh(SphereMesh);
		}
	}

	if (ShieldMaterial == nullptr)
	{
		ShieldMaterial = LoadObject<UMaterialInterface>(
			nullptr, TEXT("/Game/Asset/Turret/M_TurretHexShield.M_TurretHexShield"));
	}

	const float DomeScale = ShieldRadius / 50.f;
	ImmunityShieldMesh->SetUsingAbsoluteScale(true);
	ImmunityShieldMesh->SetWorldLocation(GetActorLocation());
	ImmunityShieldMesh->SetWorldScale3D(FVector(DomeScale, DomeScale, DomeScale * 0.88f));
	ImmunityShieldMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ImmunityShieldMesh->SetCastShadow(false);
	ImmunityShieldMesh->SetReceivesDecals(false);

	if (ShieldMaterial != nullptr)
	{
		if (ShieldMID == nullptr || ShieldMID->Parent != ShieldMaterial)
		{
			ShieldMID = UMaterialInstanceDynamic::Create(ShieldMaterial, this);
		}
		if (ShieldMID != nullptr)
		{
			const FLinearColor TeamShieldCol = (Team == ETeamType::Blue)
				? FLinearColor(0.10f, 0.65f, 1.0f, 1.0f)
				: FLinearColor(1.0f, 0.18f, 0.12f, 1.0f);
			ShieldMID->SetVectorParameterValue(TEXT("ShieldColor"), TeamShieldCol);
			ShieldMID->SetScalarParameterValue(TEXT("EmissiveBoost"), ShieldIdleEmissive);
			ShieldMID->SetScalarParameterValue(TEXT("ShieldOpacity"), (bIsImmune && !bIsDestroyed) ? ShieldIdleOpacity : 0.f);
			ImmunityShieldMesh->SetMaterial(0, ShieldMID);
		}
	}

	ImmunityShieldMesh->SetVisibility(bIsImmune && !bIsDestroyed);
}

void AProductionCore::UpdateShieldVisual(float DeltaTime)
{
	if (ImmunityShieldMesh == nullptr)
	{
		if (bIsImmune && !bIsDestroyed)
		{
			EnsureShieldSetup();
		}
		return;
	}

	if (bIsImmune && !bIsDestroyed)
	{
		ShieldFadeAlpha = FMath::FInterpTo(ShieldFadeAlpha, 1.f, DeltaTime, 6.f);
		if (ShieldHitFlash > 0.f)
		{
			ShieldHitFlash = FMath::Max(0.f, ShieldHitFlash - DeltaTime * 2.5f);
		}

		const float TimeSec = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
		const float Pulse = 0.5f + 0.5f * FMath::Sin(TimeSec * 2.4f);
		const float TargetOpacity = FMath::Lerp(ShieldIdleOpacity + Pulse * 0.08f, 1.0f, ShieldHitFlash) * ShieldFadeAlpha;
		const float TargetEmissive = FMath::Lerp(ShieldIdleEmissive + Pulse * 0.6f, 6.0f, ShieldHitFlash);

		if (ShieldMID != nullptr)
		{
			const FLinearColor TeamShieldCol = (Team == ETeamType::Blue)
				? FLinearColor(0.10f, 0.65f, 1.0f, 1.0f)
				: FLinearColor(1.0f, 0.18f, 0.12f, 1.0f);
			ShieldMID->SetVectorParameterValue(TEXT("ShieldColor"), TeamShieldCol);
			ShieldMID->SetScalarParameterValue(TEXT("ShieldOpacity"), TargetOpacity);
			ShieldMID->SetScalarParameterValue(TEXT("EmissiveBoost"), TargetEmissive);
		}
		if (!ImmunityShieldMesh->IsVisible())
		{
			ImmunityShieldMesh->SetVisibility(true);
		}
	}
	else if (ShieldFadeAlpha > 0.f)
	{
		ShieldFadeAlpha = FMath::Max(0.f, ShieldFadeAlpha - DeltaTime * 1.8f);
		if (ShieldMID != nullptr)
		{
			ShieldMID->SetScalarParameterValue(TEXT("ShieldOpacity"), ShieldIdleOpacity * ShieldFadeAlpha);
			ShieldMID->SetScalarParameterValue(TEXT("EmissiveBoost"), ShieldIdleEmissive * ShieldFadeAlpha);
		}
		if (ShieldFadeAlpha <= 0.01f)
		{
			ShieldFadeAlpha = 0.f;
			ImmunityShieldMesh->SetVisibility(false);
		}
	}
	else if (ImmunityShieldMesh->IsVisible())
	{
		ImmunityShieldMesh->SetVisibility(false);
	}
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
