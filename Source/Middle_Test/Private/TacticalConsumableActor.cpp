#include "TacticalConsumableActor.h"

#include "ArmoryCatalog.h"
#include "CentralBoss.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "NeutralRobot.h"
#include "PlayerCombatComp.h"
#include "ProductionCore.h"
#include "RobotMinion.h"
#include "TPSAOSFeel.h"
#include "TPS_Player.h"
#include "TeamInterface.h"
#include "TurretActor.h"

ATacticalConsumableActor::ATacticalConsumableActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);

	CollisionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionSphere"));
	CollisionSphere->InitSphereRadius(24.f);
	CollisionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	CollisionSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	CollisionSphere->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	RootComponent = CollisionSphere;

	ItemMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ItemMesh"));
	ItemMesh->SetupAttachment(RootComponent);
	ItemMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	auto MakeVFXMesh = [&](const TCHAR* Name) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Comp = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Comp->SetupAttachment(RootComponent);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCastShadow(false);
		Comp->SetReceivesDecals(false);
		Comp->SetVisibility(false);
		return Comp;
	};

	SmokeCloudOuter = MakeVFXMesh(TEXT("SmokeCloudOuter"));
	SmokeCloudInner = MakeVFXMesh(TEXT("SmokeCloudInner"));
	SmokePuffA = MakeVFXMesh(TEXT("SmokePuffA"));
	SmokePuffB = MakeVFXMesh(TEXT("SmokePuffB"));
	SmokePuffC = MakeVFXMesh(TEXT("SmokePuffC"));
	EffectDomeMesh = MakeVFXMesh(TEXT("EffectDomeMesh"));
	ShockwaveRingMesh = MakeVFXMesh(TEXT("ShockwaveRingMesh"));

	BeaconLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BeaconLight"));
	BeaconLight->SetupAttachment(RootComponent);
	BeaconLight->SetRelativeLocation(FVector(0.f, 0.f, 36.f));
	BeaconLight->SetIntensity(0.f);
	BeaconLight->SetAttenuationRadius(260.f);
	BeaconLight->SetCastShadows(false);

	if (UStaticMesh* SphereMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")))
	{
		SmokeCloudOuter->SetStaticMesh(SphereMesh);
		SmokeCloudInner->SetStaticMesh(SphereMesh);
		SmokePuffA->SetStaticMesh(SphereMesh);
		SmokePuffB->SetStaticMesh(SphereMesh);
		SmokePuffC->SetStaticMesh(SphereMesh);
		EffectDomeMesh->SetStaticMesh(SphereMesh);
	}
	if (UStaticMesh* RingMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Asset/Boss/VFX/SM_Boss_ShockwaveRing.SM_Boss_ShockwaveRing")))
	{
		ShockwaveRingMesh->SetStaticMesh(RingMesh);
		const FVector Ext = RingMesh->GetBoundingBox().GetExtent();
		ShockwaveBaseRadius = FMath::Max(25.f, FMath::Max(Ext.X, Ext.Y));
	}
}

void ATacticalConsumableActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATacticalConsumableActor, ConsumableType);
	DOREPLIFETIME(ATacticalConsumableActor, OwnerTeam);
	DOREPLIFETIME(ATacticalConsumableActor, bEffectDeployed);
	DOREPLIFETIME(ATacticalConsumableActor, EffectValue);
	DOREPLIFETIME(ATacticalConsumableActor, EffectDuration);
	DOREPLIFETIME(ATacticalConsumableActor, SensorHP);
}

void ATacticalConsumableActor::BeginPlay()
{
	Super::BeginPlay();
	SetupVisualForType();
}

void ATacticalConsumableActor::OnRep_ConsumableType()
{
	SetupVisualForType();
}

void ATacticalConsumableActor::InitConsumable(EConsumableType InType, ETeamType InTeam, AController* InInstigator,
                                              const FVector& InThrowVelocity, float InEffectValue, float InDuration)
{
	ConsumableType = InType;
	OwnerTeam = InTeam;
	InstigatorController = InInstigator;
	ProjectileVelocity = InThrowVelocity;
	EffectValue = InEffectValue;
	EffectDuration = InDuration;
	SensorHP = 40.f;

	if (InType == EConsumableType::ReconSensor)
	{
		bProjectileGrounded = true;
		bEffectDeployed = true;
		FuseDelay = 0.f;
		SetLifeSpan(FMath::Max(5.f, InDuration));
		Multicast_OnEffectDeployed(GetActorLocation());
	}
	else if (InType == EConsumableType::FragGrenade)
	{
		FuseDelay = 3.0f;
		SetLifeSpan(5.5f);
		Multicast_OnThrown(GetActorLocation());
	}
	else if (InType == EConsumableType::SmokeGrenade)
	{
		// Smoke deploys strictly upon hitting ground (12s void safety timeout only)
		FuseDelay = 12.0f;
		SetLifeSpan(InDuration + 14.0f);
		Multicast_OnThrown(GetActorLocation());
	}
	else if (InType == EConsumableType::EMPGrenade)
	{
		FuseDelay = 1.0f;
		SetLifeSpan(3.0f);
		Multicast_OnThrown(GetActorLocation());
	}

	SetupVisualForType();
}

void ATacticalConsumableActor::SetupVisualForType()
{
	if (ItemMesh == nullptr) return;
	if (const FArmoryCatalogItem* Item = FArmoryCatalog::FindConsumableItem(ConsumableType))
	{
		if (!Item->MeshPath.IsEmpty())
		{
			if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Item->MeshPath))
			{
				ItemMesh->SetStaticMesh(Mesh);
			}
		}
	}

	if (ConsumableType == EConsumableType::ReconSensor)
	{
		CollisionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		if (BeaconLight != nullptr)
		{
			BeaconLight->SetLightColor((OwnerTeam == ETeamType::Blue) ? FLinearColor(0.2f, 0.8f, 1.f) : FLinearColor(1.f, 0.25f, 0.2f));
			BeaconLight->SetIntensity(900.f);
		}
	}
	else
	{
		CollisionSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

void ATacticalConsumableActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UWorld* World = GetWorld();
	if (World == nullptr) return;

	// Server-driven ballistic throw arc with bounce on floor/walls
	if (HasAuthority() && !bProjectileGrounded && !bEffectDeployed)
	{
		ProjectileVelocity.Z -= 1480.f * DeltaTime;
		const FVector CurLoc = GetActorLocation();
		const FVector NextLoc = CurLoc + ProjectileVelocity * DeltaTime;

		FHitResult Hit;
		FCollisionQueryParams QP;
		QP.AddIgnoredActor(this);
		if (InstigatorController.IsValid() && InstigatorController->GetPawn() != nullptr)
		{
			QP.AddIgnoredActor(InstigatorController->GetPawn());
		}

		if (World->LineTraceSingleByChannel(Hit, CurLoc, NextLoc, ECC_Visibility, QP))
		{
			SetActorLocation(Hit.ImpactPoint + Hit.ImpactNormal * 12.f);
			const float ImpactSpeed = ProjectileVelocity.Size();
			const float NowSec = World->GetTimeSeconds();
			if (ImpactSpeed > 120.f && (NowSec - LastBounceSoundTime) >= 0.14f)
			{
				LastBounceSoundTime = NowSec;
				Multicast_OnBounce(Hit.ImpactPoint, FMath::Clamp(ImpactSpeed / 900.f, 0.2f, 1.0f));
			}
			if (ConsumableType == EConsumableType::SmokeGrenade && Hit.ImpactNormal.Z > 0.55f)
			{
				// Smoke Grenade always deploys strictly when it touches the ground
				ProjectileVelocity = FVector::ZeroVector;
				bProjectileGrounded = true;
				DeployEffectServer();
			}
			else if (Hit.ImpactNormal.Z > 0.65f && ImpactSpeed < 260.f)
			{
				ProjectileVelocity = FVector::ZeroVector;
				bProjectileGrounded = true;
			}
			else
			{
				ProjectileVelocity = FMath::GetReflectionVector(ProjectileVelocity, Hit.ImpactNormal) * 0.42f;
			}
		}
		else
		{
			SetActorLocation(NextLoc);
		}
	}

	// Spin thrown grenade mesh mid-air for tactile ballistic visual readability
	if (!bProjectileGrounded && !bEffectDeployed && ItemMesh != nullptr && ConsumableType != EConsumableType::ReconSensor)
	{
		ItemMesh->AddLocalRotation(FRotator(380.f * DeltaTime, 220.f * DeltaTime, 140.f * DeltaTime));
	}

	// Blinking red warning LED during 3-second Frag Grenade fuse (accelerates in final second)
	if (!bEffectDeployed && ConsumableType == EConsumableType::FragGrenade && BeaconLight != nullptr)
	{
		const float FuseRatio = FMath::Clamp(FuseElapsed / FMath::Max(0.1f, FuseDelay), 0.f, 1.f);
		const float BlinkFreq = FMath::Lerp(6.f, 22.f, FuseRatio * FuseRatio);
		const bool bBlinkOn = FMath::Sin(FuseElapsed * BlinkFreq * 2.f * PI) > 0.f;
		BeaconLight->SetLightColor(FLinearColor(1.0f, 0.12f, 0.05f));
		BeaconLight->SetAttenuationRadius(180.f);
		BeaconLight->SetIntensity(bBlinkOn ? 2200.f : 120.f);
	}

	if (HasAuthority() && !bEffectDeployed)
	{
		FuseElapsed += DeltaTime;
		if (ConsumableType == EConsumableType::SmokeGrenade)
		{
			// Never detonate mid-air; quietly clean up only if thrown out of map bounds
			if (FuseElapsed >= FuseDelay)
			{
				Destroy();
			}
		}
		else if (FuseElapsed >= FuseDelay)
		{
			DeployEffectServer();
		}
	}
	else if (!bEffectDeployed)
	{
		// Keep client-side FuseElapsed advancing for Frag warning LED blink
		FuseElapsed += DeltaTime;
	}

	if (bEffectDeployed)
	{
		DeployedElapsed += DeltaTime;
		if (FlashLightDecay > 0.f && BeaconLight != nullptr && (ConsumableType == EConsumableType::FragGrenade || ConsumableType == EConsumableType::EMPGrenade))
		{
			FlashLightDecay = FMath::Max(0.f, FlashLightDecay - DeltaTime * 2.6f);
			const float BasePeak = (ConsumableType == EConsumableType::EMPGrenade) ? 9000.f : 12000.f;
			BeaconLight->SetIntensity(BasePeak * FlashLightDecay * FlashLightDecay);
		}

		if (ConsumableType == EConsumableType::FragGrenade)
		{
			// Fiery blast dome (0.32s) + ground shockwave ring sweeping full 580cm blast radius (0.46s)
			if (EffectDomeMesh != nullptr && EffectDomeMID != nullptr)
			{
				const float DomeT = FMath::Clamp(DeployedElapsed / 0.32f, 0.f, 1.f);
				const float DomeR = FMath::Lerp(40.f, 330.f, FMath::InterpEaseOut(0.f, 1.f, DomeT, 2.2f));
				EffectDomeMesh->SetRelativeScale3D(FVector(DomeR / 50.f));
				EffectDomeMID->SetScalarParameterValue(TEXT("FadeAlpha"), FMath::Square(1.f - DomeT));
				EffectDomeMesh->SetVisibility(DomeT < 0.99f);
			}
			if (ShockwaveRingMesh != nullptr && ShockwaveRingMID != nullptr)
			{
				const float RingT = FMath::Clamp(DeployedElapsed / 0.46f, 0.f, 1.f);
				const float RingR = FMath::Lerp(50.f, 580.f, FMath::InterpEaseOut(0.f, 1.f, RingT, 2.0f));
				const float ScaleXY = RingR / FMath::Max(25.f, ShockwaveBaseRadius);
				ShockwaveRingMesh->SetRelativeScale3D(FVector(ScaleXY, ScaleXY, FMath::Lerp(1.9f, 0.45f, RingT)));
				ShockwaveRingMID->SetScalarParameterValue(TEXT("FadeAlpha"), FMath::Square(1.f - RingT));
				ShockwaveRingMesh->SetVisibility(RingT < 0.99f);
			}
		}
		else if (ConsumableType == EConsumableType::EMPGrenade)
		{
			// 5.4m Electromagnetic pulse dome (0.58s) + ground electric shockwave ring (0.68s)
			const float TargetRadius = FMath::Max(320.f, EffectValue);
			if (EffectDomeMesh != nullptr && EffectDomeMID != nullptr)
			{
				const float DomeT = FMath::Clamp(DeployedElapsed / 0.58f, 0.f, 1.f);
				const float DomeR = FMath::Lerp(30.f, TargetRadius, FMath::InterpEaseOut(0.f, 1.f, DomeT, 2.4f));
				EffectDomeMesh->SetRelativeScale3D(FVector(DomeR / 50.f));
				EffectDomeMesh->AddLocalRotation(FRotator(0.f, 95.f * DeltaTime, 0.f));
				EffectDomeMID->SetScalarParameterValue(TEXT("FadeAlpha"), FMath::Pow(1.f - DomeT, 1.6f));
				EffectDomeMesh->SetVisibility(DomeT < 0.99f);
			}
			if (ShockwaveRingMesh != nullptr && ShockwaveRingMID != nullptr)
			{
				const float RingT = FMath::Clamp(DeployedElapsed / 0.68f, 0.f, 1.f);
				const float RingR = FMath::Lerp(40.f, TargetRadius * 1.04f, FMath::InterpEaseOut(0.f, 1.f, RingT, 2.0f));
				const float ScaleXY = RingR / FMath::Max(25.f, ShockwaveBaseRadius);
				ShockwaveRingMesh->SetRelativeScale3D(FVector(ScaleXY, ScaleXY, FMath::Lerp(2.2f, 0.4f, RingT)));
				ShockwaveRingMID->SetScalarParameterValue(TEXT("FadeAlpha"), FMath::Pow(1.f - RingT, 1.5f));
				ShockwaveRingMesh->SetVisibility(RingT < 0.99f);
			}
		}
		else if (ConsumableType == EConsumableType::SmokeGrenade && SmokeCloudOuter != nullptr && SmokeCloudInner != nullptr)
		{
			// 5-puff billowing translucent tactical smoke cluster with smooth opacity dissipation
			const float Expand = FMath::InterpEaseOut(0.14f, 1.0f, FMath::Clamp(DeployedElapsed / 0.90f, 0.f, 1.f), 2.3f);
			const float FadeOut = (DeployedElapsed > EffectDuration - 1.5f)
				? FMath::Clamp((EffectDuration - DeployedElapsed) / 1.5f, 0.f, 1.f)
				: 1.f;
			const float BaseR = (EffectValue / 50.f) * Expand;

			SmokeCloudOuter->SetRelativeLocation(FVector(0.f, 0.f, 55.f * Expand));
			SmokeCloudOuter->SetRelativeScale3D(FVector(BaseR * 0.86f, BaseR * 0.86f, BaseR * 0.64f));
			SmokeCloudOuter->AddLocalRotation(FRotator(0.f, 10.f * DeltaTime, 0.f));

			SmokeCloudInner->SetRelativeLocation(FVector(0.f, 0.f, 145.f * Expand));
			SmokeCloudInner->SetRelativeScale3D(FVector(BaseR * 0.66f, BaseR * 0.66f, BaseR * 0.56f));
			SmokeCloudInner->AddLocalRotation(FRotator(0.f, -14.f * DeltaTime, 0.f));

			const float PuffOffset = EffectValue * 0.34f * Expand;
			UStaticMeshComponent* Puffs[3] = { SmokePuffA, SmokePuffB, SmokePuffC };
			for (int32 p = 0; p < 3; ++p)
			{
				if (Puffs[p] != nullptr)
				{
					const float AngleRad = FMath::DegreesToRadians(p * 120.f + DeployedElapsed * 8.f);
					const float BobZ = 48.f + 16.f * FMath::Sin(DeployedElapsed * 1.4f + p * 2.1f);
					Puffs[p]->SetRelativeLocation(FVector(FMath::Cos(AngleRad) * PuffOffset, FMath::Sin(AngleRad) * PuffOffset, BobZ * Expand));
					const float PuffScale = BaseR * (0.62f + 0.05f * p);
					Puffs[p]->SetRelativeScale3D(FVector(PuffScale, PuffScale, PuffScale * 0.62f));
					Puffs[p]->AddLocalRotation(FRotator(0.f, (p % 2 == 0 ? 12.f : -15.f) * DeltaTime, 0.f));
				}
			}

			if (SmokeMID != nullptr)
			{
				const float TargetOpacity = FMath::Lerp(0.0f, 0.94f, FMath::Clamp(DeployedElapsed / 0.45f, 0.f, 1.f)) * FadeOut;
				SmokeMID->SetScalarParameterValue(TEXT("SmokeOpacity"), TargetOpacity);
			}

			if (World->GetNetMode() != NM_DedicatedServer && DeployedElapsed < (EffectDuration - 1.5f) && DeployedElapsed >= NextSmokePuffTime)
			{
				NextSmokePuffTime = DeployedElapsed + 1.8f;
				TPSAOSFeel::SpawnCascade(World, TEXT("/Game/Asset/StarterContent/Particles/P_Smoke.P_Smoke"), GetActorLocation() + FVector(0.f, 0.f, 75.f), FRotator::ZeroRotator, FVector(3.2f), 1.6f, 2.6f);
				TPSAOSFeel::SpawnCascade(World, TEXT("/Game/Asset/StarterContent/Particles/P_Steam_Lit.P_Steam_Lit"), GetActorLocation() + FVector(0.f, 0.f, 55.f), FRotator::ZeroRotator, FVector(2.8f), 1.5f, 2.5f);
			}
		}
		else if (ConsumableType == EConsumableType::ReconSensor)
		{
			if (BeaconLight != nullptr)
			{
				const float Pulse = 550.f + 550.f * FMath::Sin(DeployedElapsed * 5.0f);
				BeaconLight->SetIntensity(Pulse);
			}
			// Periodic expanding holographic radar scan ring (every 2.8s out to full 1600cm detection radius)
			constexpr float PulseCycle = 2.8f;
			constexpr float PulseDur = 1.35f;
			ReconPulseElapsed = FMath::Fmod(DeployedElapsed, PulseCycle);
			if (ShockwaveRingMesh != nullptr && ShockwaveRingMID != nullptr)
			{
				if (ReconPulseElapsed < PulseDur)
				{
					const float T = ReconPulseElapsed / PulseDur;
					const float TargetR = FMath::Max(600.f, EffectValue);
					const float CurR = FMath::Lerp(35.f, TargetR, FMath::InterpEaseOut(0.f, 1.f, T, 1.6f));
					const float ScaleXY = CurR / FMath::Max(25.f, ShockwaveBaseRadius);
					ShockwaveRingMesh->SetRelativeLocation(FVector(0.f, 0.f, 14.f));
					ShockwaveRingMesh->SetRelativeScale3D(FVector(ScaleXY, ScaleXY, 0.55f));
					ShockwaveRingMID->SetScalarParameterValue(TEXT("FadeAlpha"), 0.85f * FMath::Pow(1.f - T, 1.4f));
					ShockwaveRingMesh->SetVisibility(true);
				}
				else
				{
					ShockwaveRingMesh->SetVisibility(false);
				}
			}
			if (World->GetNetMode() != NM_DedicatedServer && DeployedElapsed >= NextReconPingTime)
			{
				NextReconPingTime = DeployedElapsed + PulseCycle;
				TPSAOSFeel::PlaySound3D(World, TEXT("/Game/Audio/Armory/S_Consumable_Recon.S_Consumable_Recon"), GetActorLocation(), ETPSAudioRange::Short, 0.28f, 1.12f, 1.18f);
			}
		}
	}
}

void ATacticalConsumableActor::DeployEffectServer()
{
	if (!HasAuthority() || bEffectDeployed || GetWorld() == nullptr) return;
	bEffectDeployed = true;
	bProjectileGrounded = true;
	const FVector Loc = GetActorLocation();

	if (ConsumableType == EConsumableType::FragGrenade)
	{
		constexpr float FragRadius = 580.f;
		const float MaxDmg = FMath::Max(20.f, EffectValue);
		APawn* ThrowerPawn = InstigatorController.IsValid() ? InstigatorController->GetPawn() : nullptr;
		// Pass ThrowerPawn as DamageCauser so AreEnemies/aggro/kill-credit work cleanly (fallback to this which now implements ITeamInterface)
		AActor* DamageCauserActor = (ThrowerPawn != nullptr) ? static_cast<AActor*>(ThrowerPawn) : static_cast<AActor*>(this);

		float TotalFragDamage = 0.f;
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			AActor* Act = *It;
			if (Act == nullptr || Act == this || Act == ThrowerPawn) continue;

			const bool bIsPlayer = Act->IsA<ATPS_Player>();
			const bool bIsMinion = Act->IsA<ARobotMinion>();
			const bool bIsBoss = Act->IsA<ACentralBoss>();
			const bool bIsNeutralRobot = Act->IsA<ANeutralRobot>();
			const bool bIsStructure = Act->IsA<ATurretActor>() || Act->IsA<AProductionCore>();
			const bool bIsRecon = Act->IsA<ATacticalConsumableActor>();
			if (!bIsPlayer && !bIsMinion && !bIsBoss && !bIsNeutralRobot && !bIsStructure && !bIsRecon) continue;

			if (!TPSAOSTeamUtils::IsActorAlive(Act)) continue;

			const ETeamType TargetTeam = TPSAOSTeamUtils::GetActorTeam(Act);
			// Block friendly fire; allow enemy teams AND neutral boss/neutral robots
			if (TargetTeam == OwnerTeam) continue;
			const bool bHostileTeam = (TargetTeam == ETeamType::Blue || TargetTeam == ETeamType::Red)
				|| ((bIsBoss || bIsNeutralRobot) && TargetTeam == ETeamType::Neutral);
			if (!bHostileTeam) continue;

			FVector BoundsOrigin = Act->GetActorLocation();
			FVector BoundsExtent = FVector::ZeroVector;
			Act->GetActorBounds(true, BoundsOrigin, BoundsExtent);
			const float TargetRadiusOffset = FMath::Min(BoundsExtent.Size2D(), 180.f);
			const float EffectiveDist = FMath::Max(0.f, FVector::Dist(Loc, BoundsOrigin) - TargetRadiusOffset);

			if (EffectiveDist <= FragRadius)
			{
				const float Falloff = FMath::Lerp(1.0f, 0.45f, EffectiveDist / FragRadius);
				const float StructureMul = bIsStructure ? 0.6f : 1.0f;
				FDamageEvent DmgEvt;
				TotalFragDamage += Act->TakeDamage(MaxDmg * Falloff * StructureMul, DmgEvt, InstigatorController.Get(), DamageCauserActor);
			}
		}
		if (TotalFragDamage > 0.f && InstigatorController.IsValid())
		{
			if (ATPS_Player* Thrower = Cast<ATPS_Player>(InstigatorController->GetPawn()))
			{
				if (Thrower->playerCombatComponent != nullptr)
				{
					Thrower->playerCombatComponent->NotifyExternalHitMarker(TotalFragDamage, false);
				}
			}
		}
		Multicast_OnEffectDeployed(Loc);
		SetLifeSpan(1.4f);
	}
	else if (ConsumableType == EConsumableType::EMPGrenade)
	{
		const float EmpRadius = FMath::Max(300.f, EffectValue);
		const float StunDur = FMath::Max(1.0f, EffectDuration);
		// Disable enemy combat minions ONLY (Central Boss, Core, and Turrets are explicitly exempt!)
		for (TActorIterator<ARobotMinion> It(GetWorld()); It; ++It)
		{
			ARobotMinion* Minion = *It;
			if (Minion == nullptr || !Minion->IsAlive_Implementation()) continue;
			const ETeamType MinionTeam = Minion->GetTeam_Implementation();
			if (MinionTeam == OwnerTeam || (MinionTeam != ETeamType::Blue && MinionTeam != ETeamType::Red)) continue;
			if (FVector::Dist(Loc, Minion->GetActorLocation()) <= EmpRadius)
			{
				Minion->ApplyEMPStun(StunDur);
			}
		}
		Multicast_OnEffectDeployed(Loc);
		SetLifeSpan(1.5f);
	}
	else if (ConsumableType == EConsumableType::SmokeGrenade)
	{
		Multicast_OnEffectDeployed(Loc);
		SetLifeSpan(EffectDuration + 0.3f);
	}
}

void ATacticalConsumableActor::Multicast_OnThrown_Implementation(FVector_NetQuantize Location)
{
	TPSAOSFeel::PlayConsumableThrow(GetWorld(), FVector(Location));
}

void ATacticalConsumableActor::Multicast_OnBounce_Implementation(FVector_NetQuantize Location, float SpeedRatio)
{
	TPSAOSFeel::PlayConsumableBounce(GetWorld(), FVector(Location), SpeedRatio);
}

void ATacticalConsumableActor::Multicast_OnEffectDeployed_Implementation(FVector_NetQuantize Location)
{
	UWorld* World = GetWorld();
	if (World == nullptr) return;
	const FVector Loc(Location);
	bEffectDeployed = true;
	DeployedElapsed = 0.f;

	if (ConsumableType == EConsumableType::FragGrenade)
	{
		if (ItemMesh != nullptr) ItemMesh->SetVisibility(false, true);
		if (BeaconLight != nullptr)
		{
			BeaconLight->SetLightColor(FLinearColor(1.0f, 0.48f, 0.12f));
			BeaconLight->SetAttenuationRadius(1100.f);
			BeaconLight->SetIntensity(14000.f);
			FlashLightDecay = 1.0f;
		}
		if (UMaterialInterface* BlastMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/VFX/Consumables/M_VFX_FragBlast.M_VFX_FragBlast")))
		{
			if (EffectDomeMesh != nullptr)
			{
				EffectDomeMID = UMaterialInstanceDynamic::Create(BlastMat, this);
				EffectDomeMesh->SetMaterial(0, EffectDomeMID);
				EffectDomeMesh->SetRelativeLocation(FVector(0.f, 0.f, 20.f));
				EffectDomeMesh->SetVisibility(true);
			}
			if (ShockwaveRingMesh != nullptr)
			{
				ShockwaveRingMID = UMaterialInstanceDynamic::Create(BlastMat, this);
				ShockwaveRingMesh->SetMaterial(0, ShockwaveRingMID);
				ShockwaveRingMesh->SetRelativeLocation(FVector(0.f, 0.f, 12.f));
				ShockwaveRingMesh->SetVisibility(true);
			}
		}
		TPSAOSFeel::PlayFragExplosion(World, Loc);
	}
	else if (ConsumableType == EConsumableType::EMPGrenade)
	{
		if (ItemMesh != nullptr) ItemMesh->SetVisibility(false, true);
		if (BeaconLight != nullptr)
		{
			BeaconLight->SetLightColor(FLinearColor(0.14f, 0.80f, 1.0f));
			BeaconLight->SetAttenuationRadius(1050.f);
			BeaconLight->SetIntensity(11000.f);
			FlashLightDecay = 1.0f;
		}
		if (UMaterialInterface* EmpMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/VFX/Consumables/M_VFX_EMPWave.M_VFX_EMPWave")))
		{
			if (EffectDomeMesh != nullptr)
			{
				EffectDomeMID = UMaterialInstanceDynamic::Create(EmpMat, this);
				EffectDomeMesh->SetMaterial(0, EffectDomeMID);
				EffectDomeMesh->SetRelativeLocation(FVector(0.f, 0.f, 15.f));
				EffectDomeMesh->SetVisibility(true);
			}
			if (ShockwaveRingMesh != nullptr)
			{
				ShockwaveRingMID = UMaterialInstanceDynamic::Create(EmpMat, this);
				ShockwaveRingMesh->SetMaterial(0, ShockwaveRingMID);
				ShockwaveRingMesh->SetRelativeLocation(FVector(0.f, 0.f, 14.f));
				ShockwaveRingMesh->SetVisibility(true);
			}
		}
		TPSAOSFeel::PlayEMPDetonation(World, Loc);
	}
	else if (ConsumableType == EConsumableType::SmokeGrenade)
	{
		TPSAOSFeel::PlaySound3D(World, TEXT("/Game/Audio/Armory/S_Consumable_Smoke.S_Consumable_Smoke"), Loc, ETPSAudioRange::Weapon, 0.92f, 0.95f, 1.05f);
		TPSAOSFeel::SpawnCascade(World, TEXT("/Game/Asset/StarterContent/Particles/P_Smoke.P_Smoke"), Loc + FVector(0.f, 0.f, 45.f), FRotator::ZeroRotator, FVector(3.8f), 1.9f, 2.9f);
		TPSAOSFeel::SpawnCascade(World, TEXT("/Game/Asset/StarterContent/Particles/P_Steam_Lit.P_Steam_Lit"), Loc + FVector(0.f, 0.f, 35.f), FRotator::ZeroRotator, FVector(3.2f), 1.8f, 2.8f);
		NextSmokePuffTime = 1.6f;

		UMaterialInterface* SmokeMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/VFX/Consumables/M_VFX_SmokeCloud.M_VFX_SmokeCloud"));
		if (SmokeMat != nullptr)
		{
			SmokeMID = UMaterialInstanceDynamic::Create(SmokeMat, this);
			SmokeMID->SetScalarParameterValue(TEXT("SmokeOpacity"), 0.25f);
			SmokeMID->SetScalarParameterValue(TEXT("BillowAmount"), 28.f);

			UStaticMeshComponent* AllSmoke[5] = { SmokeCloudOuter, SmokeCloudInner, SmokePuffA, SmokePuffB, SmokePuffC };
			for (UStaticMeshComponent* Comp : AllSmoke)
			{
				if (Comp != nullptr)
				{
					Comp->SetMaterial(0, SmokeMID);
					Comp->SetVisibility(true);
				}
			}
		}
	}
	else if (ConsumableType == EConsumableType::ReconSensor)
	{
		TPSAOSFeel::PlaySound3D(World, TEXT("/Game/Audio/Armory/S_Consumable_Recon.S_Consumable_Recon"), Loc, ETPSAudioRange::Short, 0.82f, 0.98f, 1.04f);
		TPSAOSFeel::SpawnCascade(World, TEXT("/Game/Asset/StarterContent/Particles/P_Sparks.P_Sparks"), Loc + FVector(0.f, 0.f, 12.f), FRotator::ZeroRotator, FVector(0.55f), 0.15f, 0.45f);

		const FLinearColor TeamCol = (OwnerTeam == ETeamType::Blue)
			? FLinearColor(0.14f, 0.85f, 1.0f, 1.0f)
			: FLinearColor(1.0f, 0.24f, 0.18f, 1.0f);

		if (EffectDomeMesh != nullptr)
		{
			if (UMaterialInterface* HexMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Asset/Turret/M_TurretHexShield.M_TurretHexShield")))
			{
				EffectDomeMID = UMaterialInstanceDynamic::Create(HexMat, this);
				EffectDomeMID->SetVectorParameterValue(TEXT("ShieldColor"), TeamCol);
				EffectDomeMID->SetScalarParameterValue(TEXT("ShieldOpacity"), 0.52f);
				EffectDomeMID->SetScalarParameterValue(TEXT("EmissiveBoost"), 3.2f);
				EffectDomeMesh->SetMaterial(0, EffectDomeMID);
				EffectDomeMesh->SetRelativeLocation(FVector(0.f, 0.f, 18.f));
				EffectDomeMesh->SetRelativeScale3D(FVector(1.05f, 1.05f, 0.85f));
				EffectDomeMesh->SetVisibility(true);
			}
		}
		if (ShockwaveRingMesh != nullptr)
		{
			if (UMaterialInterface* PulseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/VFX/Consumables/M_VFX_ReconPulse.M_VFX_ReconPulse")))
			{
				ShockwaveRingMID = UMaterialInstanceDynamic::Create(PulseMat, this);
				ShockwaveRingMID->SetVectorParameterValue(TEXT("ColorTint"), TeamCol);
				ShockwaveRingMID->SetScalarParameterValue(TEXT("EmissiveBoost"), 9.5f);
				ShockwaveRingMesh->SetMaterial(0, ShockwaveRingMID);
				ShockwaveRingMesh->SetVisibility(true);
			}
		}
	}
}

float ATacticalConsumableActor::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
                                           AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || ConsumableType != EConsumableType::ReconSensor || SensorHP <= 0.f || DamageAmount <= 0.f)
	{
		return 0.f;
	}
	const ETeamType AttackerTeam = TPSAOSTeamUtils::GetActorTeam(DamageCauser != nullptr ? DamageCauser : (EventInstigator ? EventInstigator->GetPawn() : nullptr));
	if (AttackerTeam == OwnerTeam || (AttackerTeam != ETeamType::Blue && AttackerTeam != ETeamType::Red))
	{
		return 0.f;
	}
	SensorHP = FMath::Max(0.f, SensorHP - DamageAmount);
	if (SensorHP <= 0.f)
	{
		Multicast_OnSensorDestroyed(GetActorLocation());
		Destroy();
	}
	return DamageAmount;
}

void ATacticalConsumableActor::Multicast_OnSensorDestroyed_Implementation(FVector_NetQuantize Location)
{
	TPSAOSFeel::PlayReconDestroyed(GetWorld(), FVector(Location));
}

bool ATacticalConsumableActor::IsSightBlockedBySmoke(const UWorld* World, const FVector& Start, const FVector& End)
{
	if (World == nullptr) return false;
	for (TActorIterator<ATacticalConsumableActor> It(const_cast<UWorld*>(World)); It; ++It)
	{
		const ATacticalConsumableActor* Act = *It;
		if (Act == nullptr || !Act->IsSmokeActive()) continue;
		const FVector Center = Act->GetActorLocation();
		const float Radius = Act->GetEffectRadius();
		const FVector Closest = FMath::ClosestPointOnSegment(Center, Start, End);
		if (FVector::DistSquared(Center, Closest) <= FMath::Square(Radius))
		{
			return true;
		}
	}
	return false;
}
